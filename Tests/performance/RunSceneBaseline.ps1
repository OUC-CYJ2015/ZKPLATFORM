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
    [string]$OutputIndex,
    [switch]$StartupPair,
    [switch]$Stress,
    [switch]$HighlightAll,
    [switch]$NoGpuCounters
)
$ErrorActionPreference = 'Stop'
if ($StartupPair -and ($Views.Count -ne 1 -or $Views[0] -ne 1)) { throw 'StartupPair requires -Views 1' }
if ($HighlightAll -and ($StartupPair -or $Views.Count -ne 1 -or $Views[0] -ne 1 -or $Counts -contains 1)) {
    throw 'HighlightAll requires -Views 1, at least two objects and no StartupPair'
}
$Build = (Resolve-Path -LiteralPath $Build).Path
$exe = (Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $Build "SceneBenchmark-$Config.txt")).Trim()
if (!(Test-Path -LiteralPath $exe)) { throw "Build ZKSceneBenchmark first" }
foreach ($n in $Counts) {
    if ($n -lt 1 -or $n -gt 1000000 -or ($n -gt 100000 -and !$Stress)) { throw "Invalid count or missing -Stress" }
}
foreach ($v in $Views) { if ($v -notin 0,1,3,5) { throw "Views must be 0,1,3,5" } }
$out = Join-Path $Build ("Testing/F01-07/{0}-{1}-{2}" -f $Config,(Get-Date -Format yyyyMMdd-HHmmss),$PID)
New-Item -ItemType Directory -Path $out | Out-Null
$commit = git -C $PSScriptRoot rev-parse --verify --quiet HEAD
if ($LASTEXITCODE) {
    $commit = 'unversioned'
    Write-Warning 'Missing Git HEAD. Use the binary SHA256 to identify this local build.'
}
$machine = [ordered]@{ commit=$commit; binarySha256=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash; config=$Config; cpu=$env:PROCESSOR_IDENTIFIER; gpu=@(); ramBytes=$null }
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
    if ($StartupPair) { $arguments += ' --startup-pair' }
    if ($HighlightAll) { $arguments += ' --highlight-all' }
    if ($Stress) { $arguments += ' --stress' }
    $p = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList $arguments -PassThru -NoNewWindow -RedirectStandardOutput "$out/$tag.json" -RedirectStandardError "$out/$tag.log"
    # Windows PowerShell 5.1 needs an open process handle before a redirected child exits.
    $processHandle = $p.Handle
    $exitCode = $null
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
        $exitCode = $p.ExitCode
        if ($gpu.Count) { $gpu | Export-Csv "$out/$tag-gpu.csv" -NoTypeInformation -Encoding UTF8 }
        if ($status -ne 'timeout') {
            $result = Get-Content "$out/$tag.json" -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($null -eq $exitCode) {
                $status = 'missing-exit-code'
                Write-Warning "ExitCode unavailable for $tag (handle $processHandle)"
            } elseif ($exitCode -eq 0 -and $result.passed -eq $true -and
                      $result.PSObject.Properties["count"].Value -eq $n -and
                      $result.pattern -eq $pattern -and $result.views -eq $v -and
                      ($v -eq 0 -or $result.centerId -ceq '0')) {
                $status = 'pass'
            }
        }
    } catch { Write-Warning $_.Exception.Message }
    finally { if (!$p.HasExited) { $p.Kill() }; $p.Dispose() }
    $first = $null
    $warm = $null
    if ($v -gt 0 -and $result.perView) { $first = $result.perView[0] }
    if ($StartupPair -and $result.warm.perView) { $warm = $result.warm.perView[0] }
    if ($StartupPair -and $status -eq 'pass' -and (!$warm -or $result.warm.centerId -cne '0')) { $status='missing-warm' }
    if ($HighlightAll -and $status -eq 'pass' -and
        (!$result.yellowAllConfirmed -or !$result.yellowRestoredConfirmed -or
         !$result.highlightView.highlightReady -or $result.highlightView.highlightCount -ne $n -or
         $result.yellowAll -le $result.yellowBefore -or $result.yellowAll -le $result.yellowRestored)) {
        $status='invalid-highlight'
    }
    $rows += [pscustomobject]@{caseId=$tag; status=$status; exitCode=$exitCode
        centerId=$result.centerId; failedView=$result.failedView; error=$result.error
        sharing=$result.sharing; uniqueGeometryBytes=$result.uniqueGeometryBytes; geometryRatio=$result.geometryRatio
        sharedTransferBytes=$result.sharedTransferBytes
        initialBuilds=$result.initialBuilds; editBuilds=$result.editBuilds
        orderedBuild=$result.orderedBuild; createWidgetsMs=$result.createWidgetsMs; showMs=$result.showMs
        waitRevisionFrameMs=$result.waitRevisionFrameMs; confirmFrameMs=$result.confirmFrameMs
        windowMs=$first.windowMs; deviceSurfaceMs=$first.deviceSurfaceMs; pipelineMs=$first.pipelineMs
        sceneCpuMs=$first.sceneCpuMs; compileTransferMs=$first.compileTransferMs
        gpuRangeBytes=$first.gpuRangeBytes; gpuReservedBytes=$first.gpuReservedBytes
        gpuBufferBytes=$first.gpuBufferBytes; gpuPoolBytes=$first.gpuPoolBytes
        warmReadyMs=$result.warm.createAndReadyMs; warmSceneCpuMs=$warm.sceneCpuMs
        warmCompileTransferMs=$warm.compileTransferMs; warmGpuReservedBytes=$warm.gpuReservedBytes
        culling=$first.culling; lod=$first.lod; displayBlocks=$first.displayBlocks
        culledBlocks=$first.culledBlocks; lodBlocks=$first.lodBlocks; submittedDraws=$first.submittedDraws
        submittedVertices=$first.submittedVertices; fullVertices=$first.fullVertices
        bvh=$result.bvh; instancing=$result.instancing; instances=$result.instances; baseDraws=$result.baseDraws
        templateBytes=$result.templateBytes; instanceBytes=$result.instanceBytes
        ordinaryBytes=$result.ordinaryBytes; geometryBytes=$result.geometryBytes
        editStreamBytes=$result.editStreamBytes; vertexPayloadMiB=$result.vertexPayloadMiB
        peakRssMiB=$result.peakRssMiB
        buildMs=$result.buildMs; rebuildMs=$result.editRebuildMs; hitP95=$result.hitMs.p95
        gridBuildMs=$result.gridBuildMs; incrementalEditMs=$result.incrementalEditMs
        rebuiltBlocks=$result.rebuiltBlocks; reusedBlocks=$result.reusedBlocks
        selectionMs=$result.selectionMs; hideMs=$result.hideMs; chunkHitP95=$result.chunkHitMs.p95
        blockTint=$result.highlightView.blockTint; fullTintBlocks=$result.highlightView.fullTintBlocks
        cachedTintBlocks=$result.highlightView.cachedTintBlocks; rebuiltTintBlocks=$result.highlightView.rebuiltTintBlocks
        tintBytes=$result.highlightView.tintBytes; removeOneMs=$result.removeOneMs; addOneMs=$result.addOneMs
        removeCached=$result.removeOneView.cachedTintBlocks; removeRebuilt=$result.removeOneView.rebuiltTintBlocks
        removeTintBytes=$result.removeOneView.tintBytes; addRebuilt=$result.addOneView.rebuiltTintBlocks
        sampleSource=$result.sampleSource; selectionListMs=$result.selectionListMs
        selectionCommitMs=$result.selectionCommitMs; revisionWaitMs=$result.revisionWaitMs
        confirmFrameAfterSelectionMs=$result.confirmHighlightFrameMs
        selectionResolveMs=$result.highlightView.selectionResolveMs; tintBuildMs=$result.highlightView.tintBuildMs
        tintBoundsMs=$result.highlightView.tintBoundsMs; fenceWaitMs=$result.highlightView.fenceWaitMs
        submitMs=$result.highlightView.submitMs; presentMs=$result.highlightView.presentMs
        highlightAllMs=$result.highlightAllAndRedrawMs; restoreSingleMs=$result.restoreSingleAndRedrawMs
        highlightCount=$result.highlightView.highlightCount; highlightCpuMs=$result.highlightView.sceneCpuMs
        highlightTransferMs=$result.highlightView.compileTransferMs
        yellowBefore=$result.yellowBefore; yellowAll=$result.yellowAll; yellowRestored=$result.yellowRestored
        selectRedrawMs=$result.selectAndRedrawMs; hideRedrawMs=$result.hideAndRedrawMs
        readyMs=$result.createAndReadyMs; editMs=$result.editAndRedrawMs; picksP95=$result.viewportPickMs.p95
        cyclesPerSec=$result.allViewCyclesPerSec; redrawP95=$result.redrawMs.p95
        idleFrames=$result.idleFrames500ms; gpuSamples=$gpu.Count}
    $rows | Export-Csv "$out/summary.csv" -NoTypeInformation -Encoding UTF8
    if ($status -ne 'pass') { throw "Stopped at $tag ($status). See $out" }
   }
  }
 }
}
if ($OutputIndex) { $out | Out-File -LiteralPath $OutputIndex -Encoding UTF8 -NoClobber }
Write-Host "Passed $($rows.Count) cases. Results in $out"
