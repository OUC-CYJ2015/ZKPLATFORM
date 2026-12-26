[CmdletBinding()]
param(
    [string]$Build = 'out/build/fix-d1503c2',
    [string]$Config = 'Release',
    [int[]]$Counts = @(1000,10000),
    [int[]]$Views = @(0,1,3,5),
    [ValidateSet('array','mixed')][string[]]$Patterns = @('array','mixed'),
    [ValidateRange(1,20)][int]$Repeat = 1,
    [ValidateRange(1,10000)][int]$Frames = 120,
    [ValidateRange(10,3600)][int]$TimeoutSec = 180,
    [switch]$Stress,
    [switch]$NoGpuCounters
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path -LiteralPath $Build).Path
$exe = (Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $Build "SceneBenchmark-$Config.txt")).Trim()
if (!(Test-Path -LiteralPath $exe)) { throw "Build ZKSceneBenchmark first" }
foreach ($n in $Counts) {
    if ($n -lt 1 -or $n -gt 1000000 -or ($n -gt 100000 -and !$Stress)) { throw "Invalid count or missing -Stress" }
}
foreach ($v in $Views) { if ($v -notin 0,1,3,5) { throw "Views must be 0,1,3,5" } }
$out = Join-Path $Build ("Testing/F01-07/{0}-{1}-{2}" -f $Config,(Get-Date -Format yyyyMMdd-HHmmss),$PID)
New-Item -ItemType Directory -Path $out | Out-Null
$commit = git -C $PSScriptRoot rev-parse HEAD
if ($LASTEXITCODE) { throw 'Cannot determine source revision' }
$machine = [ordered]@{ commit=$commit; config=$Config; cpu=$env:PROCESSOR_IDENTIFIER; gpu=@(); ramBytes=$null }
try {
    $machine.gpu = @(Get-CimInstance Win32_VideoController | Select-Object Name,DriverVersion)
    $machine.ramBytes = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory
} catch { Write-Warning 'Hardware inventory unavailable' }
$machine | ConvertTo-Json -Depth 5 | Set-Content "$out/machine.json" -Encoding UTF8
$rows = @()
foreach ($n in $Counts) {
 foreach ($pattern in $Patterns) {
  foreach ($v in $Views) {
   foreach ($round in 1..$Repeat) {
    $tag = "$pattern-$n-v$v-r$round"
    Write-Host $tag
    $arguments = "--pattern $pattern --count $n --views $v --frames $Frames"
    if ($Stress) { $arguments += ' --stress' }
    $p = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList $arguments -PassThru -NoNewWindow -RedirectStandardOutput "$out/$tag.json" -RedirectStandardError "$out/$tag.log"
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $gpu = @()
    $sample = ($v -gt 0 -and !$NoGpuCounters)
    $status = 'failed'
    $result = $null
    try {
        while (!$p.WaitForExit(500)) {
            if ($timer.Elapsed.TotalSeconds -ge $TimeoutSec) {
                $status = 'timeout'
                $p.Kill()
                break
            }
            if (!$sample) { continue }
            try {
                $filter = "Name LIKE 'pid[_]$($p.Id)[_]%'"
                $mem = @(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter $filter -OperationTimeoutSec 3)
                $eng = @(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter $filter -OperationTimeoutSec 3)
                if ($mem.Count -or $eng.Count) {
                    $gpu += [pscustomobject]@{ms=$timer.ElapsedMilliseconds
                        dedicatedBytes=($mem | Measure-Object DedicatedUsage -Sum).Sum
                        sharedBytes=($mem | Measure-Object SharedUsage -Sum).Sum
                        busiestEnginePct=($eng | Measure-Object UtilizationPercentage -Maximum).Maximum}
                }
            } catch { $sample = $false; Write-Warning 'GPU counters unavailable' }
        }
        $p.WaitForExit()
        if ($gpu.Count) { $gpu | Export-Csv "$out/$tag-gpu.csv" -NoTypeInformation -Encoding UTF8 }
        if ($status -ne 'timeout') {
            $result = Get-Content "$out/$tag.json" -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($p.ExitCode -eq 0 -and $result.passed -and $result.PSObject.Properties["count"].Value -eq $n -and $result.views -eq $v) { $status = 'pass' }
        }
    } catch { Write-Warning $_.Exception.Message }
    finally { if (!$p.HasExited) { $p.Kill() }; $p.Dispose() }
    $rows += [pscustomobject]@{caseId=$tag; status=$status; peakRssMiB=$result.peakRssMiB
        buildMs=$result.buildMs; rebuildMs=$result.editRebuildMs; hitP95=$result.hitMs.p95
        readyMs=$result.createAndReadyMs; editMs=$result.editAndRedrawMs; picksP95=$result.viewportPickMs.p95
        cyclesPerSec=$result.allViewCyclesPerSec; redrawP95=$result.redrawMs.p95
        idleFrames=$result.idleFrames500ms; gpuSamples=$gpu.Count}
    $rows | Export-Csv "$out/summary.csv" -NoTypeInformation -Encoding UTF8
    if ($status -ne 'pass') { throw "Stopped at $tag ($status). See $out" }
   }
  }
 }
}
Write-Host "Passed $($rows.Count) cases. Results in $out"
