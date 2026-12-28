[CmdletBinding()]
param(
    [string]$Build = 'out/build/fix-d1503c2',
    [string]$Config = 'Release',
    [ValidateSet('integrated','discrete','auto')][string[]]$Gpu = @('integrated','discrete'),
    [switch]$Million,
    [string]$OutputIndex,
    [ValidateRange(30,1800)][int]$TimeoutSec = 300
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path -LiteralPath $Build).Path
$exe = (Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $Build "SceneBenchmark-$Config.txt")).Trim()
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Build ZKSceneBenchmark first' }
$out = Join-Path $Build ("Testing/F01-07-11/{0}-{1}-{2}" -f $Config,(Get-Date -Format yyyyMMdd-HHmmss),$PID)
New-Item -ItemType Directory -Path $out | Out-Null
Write-Host $out
if ($OutputIndex) { $out | Out-File -LiteralPath $OutputIndex -Encoding UTF8 -NoClobber }
$old = @{}
$rows = @()
$failures = 0
try {
    foreach ($name in 'ZK_RENDER_GPU','ZK_RENDER_QUALITY','ZK_RENDER_CULL','ZK_RENDER_LOD','ZK_RENDER_BVH','ZK_RENDER_INSTANCING','ZK_RENDER_SHARE_GEOMETRY') {
        $old[$name] = [Environment]::GetEnvironmentVariable($name)
        if ($name -notin 'ZK_RENDER_GPU','ZK_RENDER_QUALITY') { [Environment]::SetEnvironmentVariable($name,'1') }
    }
    foreach ($adapter in $Gpu) {
        $env:ZK_RENDER_GPU = $adapter
        $cases = @('low','medium','high','ultra','auto')
        if ($Million) { $cases += 'million' }
        foreach ($case in $cases) {
            $key = "$adapter-$case"
            $level = if ($case -eq 'million') { 'low' } else { $case }
            $env:ZK_RENDER_QUALITY = $level
            $options = '--views 1 --pattern mixed --frames 30 --motion --count '
            $options += if ($case -eq 'million') { '1000000 --stress' } else { '100000' }
            $path = Join-Path $out "$key.json"
            $row = [ordered]@{case=$key; result='FAIL'; gpu=''; actualType=''; level=''; recommended='';
                samples=''; dragP95=''; redrawP95=''; readyMs=''; peakMiB=''; error=''}
            $proc = $null
            try {
                $proc = Start-Process -FilePath $exe -ArgumentList $options -PassThru -RedirectStandardOutput $path -RedirectStandardError "$out/$key.log"
                $handle = $proc.Handle
                if (!$proc.WaitForExit(1000*$TimeoutSec)) {
                    if (!$proc.HasExited) { $proc.Kill(); $proc.WaitForExit() }
                    throw 'benchmark timeout'
                }
                $proc.WaitForExit()
                if ($proc.ExitCode -ne 0) { throw "exit $($proc.ExitCode)" }
                $r = Get-Content -Raw -Encoding UTF8 -LiteralPath $path | ConvertFrom-Json
                $v = $r.perView[0]
                $row.gpu = $r.gpu
                $row.actualType = $v.gpuType
                $row.level = $v.quality
                $row.recommended = $v.recommended
                $row.samples = $v.samples
                $row.dragP95 = $r.dragToFrameMs.p95
                $row.redrawP95 = $r.redrawMs.p95
                $row.readyMs = $r.createAndReadyMs
                $row.peakMiB = $r.peakRssMiB
                $expected = if ($level -eq 'auto') { $v.recommended } else { [array]::IndexOf($cases,$level) }
                $count = if ($case -eq 'million') { 1000000 } else { 100000 }
                if ($r.count -ne $count -or !$r.gpu -or $r.dragToFrameMs.p95 -le 0 -or $r.redrawMs.p95 -le 0 -or
                    $r.createAndReadyMs -le 0 -or $r.peakRssMiB -le 0) { throw 'missing scale or timing evidence' }
                if (!$r.passed -or $r.centerId -ne '0' -or $r.rebuiltBlocks -ne 1 -or $r.dragToFrameMs.raw.Count -ne 40) {
                    throw 'missing motion, picking or editing evidence'
                }
                if ($expected -notin 0,1,2,3 -or $v.targetSamples -ne @(1,1,2,4)[$expected] -or
                    $v.quality -ne $expected -or $v.samples -notin 1,2,4 -or $v.samples -gt $v.targetSamples -or
                    $v.atmosphere -ne ($expected -gt 0) -or $v.shadowTriangles -ne 0) { throw 'invalid quality policy' }
                if ($adapter -ne 'auto' -and $adapter -ne $v.gpuType) { throw 'adapter fallback, requested GPU not verified' }
                $row.result = 'PASS'
            } catch {
                $failures++
                $row.error = $_.Exception.Message
                Write-Warning "$key $($row.error)"
            } finally {
                if ($proc) { $proc.Dispose() }
            }
            $rows += [pscustomobject]$row
            $rows | Export-Csv -NoTypeInformation -Encoding UTF8 -Path "$out/summary.csv"
        }
    }
} finally {
    foreach ($name in $old.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name]) }
}
$rows | Format-Table -AutoSize
if ($failures) { throw "$failures cases not verified. See $out" }
