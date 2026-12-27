[CmdletBinding()]
param(
    [string]$Build = 'out/build/fix-d1503c2',
    [string]$Config = 'Release',
    [ValidateRange(1,10)][int]$Repeat = 3
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path -LiteralPath $Build).Path
$root = Join-Path $Build 'Testing/F01-07'
$previous = $env:ZK_RENDER_INSTANCING
$order = $env:ZK_RENDER_ORDERED_BUILD
$cases = @(
    @{name='plain'; inst='0'; ordered='0'},
    @{name='legacy'; inst='1'; ordered='0'},
    @{name='ordered'; inst='1'; ordered='1'}
)
function Get-StartupMedian($Rows, [string]$Field) {
    $numbers = @($Rows | ForEach-Object {
        if ([string]::IsNullOrEmpty($_.$Field)) { throw "Missing $Field" }
        [double]::Parse($_.$Field,[Globalization.CultureInfo]::InvariantCulture)
    } | Sort-Object)
    $mid = [int][Math]::Floor($numbers.Count/2)
    if ($numbers.Count % 2) { return $numbers[$mid] }
    return ($numbers[$mid-1]+$numbers[$mid])/2
}
try {
    $dest = Join-Path $root ("comparison-{0}-{1}" -f (Get-Date -Format yyyyMMdd-HHmmss),$PID)
    New-Item -ItemType Directory -Path $dest | Out-Null
    $medians = @()
    foreach ($case in $cases) {
        $env:ZK_RENDER_INSTANCING = $case.inst
        $env:ZK_RENDER_ORDERED_BUILD = $case.ordered
        $index = Join-Path $dest ($case.name+'.txt')
        & "$PSScriptRoot/RunSceneBaseline.ps1" -Build $Build -Config $Config -StartupPair -Views 1 -Counts 1000,10000,50000,100000 -Repeat $Repeat -NoGpuCounters -OutputIndex $index
        $folder = Get-Content -LiteralPath $index -Encoding UTF8 | Select-Object -First 1
        $rows = @(Import-Csv (Join-Path $folder 'summary.csv') -Encoding UTF8)
        if ($rows.Count -ne 8*$Repeat) { throw 'Incomplete matrix' }
        foreach ($group in ($rows | Group-Object { $_.caseId -replace '-v1-r[0-9]+$','' })) {
            if ($group.Count -ne $Repeat) { throw 'Incomplete repeats' }
            $row = [ordered]@{mode=$case.name; scene=$group.Name}
            foreach ($field in 'readyMs','warmReadyMs','createWidgetsMs','showMs','waitRevisionFrameMs','confirmFrameMs','windowMs','deviceSurfaceMs','pipelineMs','sceneCpuMs','compileTransferMs','gpuReservedBytes','gpuBufferBytes','gpuPoolBytes') {
                $row[$field] = Get-StartupMedian $group.Group $field
            }
            $medians += [pscustomobject]$row
        }
    }
    $medians | Export-Csv (Join-Path $dest 'medians.csv') -NoTypeInformation -Encoding UTF8
    $comparisons = foreach ($item in ($medians | Where-Object mode -eq 'ordered')) {
        $base = $medians | Where-Object { $_.mode -eq 'plain' -and $_.scene -eq $item.scene }
        $old = $medians | Where-Object { $_.mode -eq 'legacy' -and $_.scene -eq $item.scene }
        $gain = 100*(1-$item.readyMs/$base.readyMs)
        [pscustomobject]@{scene=$item.scene; plainMs=$base.readyMs; legacyMs=$old.readyMs; orderedMs=$item.readyMs
            readyGainPct=$gain; orderedVsLegacyPct=100*(1-$item.readyMs/$old.readyMs)
            warmGainPct=100*(1-$item.warmReadyMs/$base.warmReadyMs)
            reservedGainPct=100*(1-$item.gpuReservedBytes/$base.gpuReservedBytes)
            readyTarget20=($gain -ge 20)}
    }
    $comparisons | Export-Csv (Join-Path $dest 'comparison.csv') -NoTypeInformation -Encoding UTF8
    $comparisons | Format-Table
    Write-Host "Comparison: $dest"
} finally {
    $env:ZK_RENDER_INSTANCING = $previous
    $env:ZK_RENDER_ORDERED_BUILD = $order
}
