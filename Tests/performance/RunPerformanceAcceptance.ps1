[CmdletBinding()]
param([string]$Build='out/build/fix-d1503c2')
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (![IO.Path]::IsPathRooted($Build)) { $Build=Join-Path $root $Build }
$Build=[IO.Path]::GetFullPath($Build)
$cm=(Get-Command cmake -CommandType Application | Select-Object -First 1).Source
$ct=Join-Path (Split-Path $cm) 'ctest.exe'
if (!(Test-Path -LiteralPath $ct)) { throw 'Windows CMake and CTest required' }
$out=Join-Path $Build ("Testing/F01-07-12/{0}-{1}" -f (Get-Date -Format yyyyMMdd-HHmmss),$PID)
New-Item -ItemType Directory -Path $out | Out-Null
Write-Host "Acceptance directory: $out"
$stages=[Collections.Generic.List[object]]::new()
function Invoke-AcceptanceStage([string]$Name,[scriptblock]$Run) {
    $stage=[pscustomobject]@{stage=$Name;status='RUNNING';error=''}
    $stages.Add($stage)
    $stages | Export-Csv "$out/stages.csv" -Encoding UTF8 -NoTypeInformation
    try {
        & $Run
        $stage.status='PASS'
    } catch {
        $stage.status='FAIL'
        $stage.error=$_.Exception.Message
        throw
    } finally {
        $stages | Export-Csv "$out/stages.csv" -Encoding UTF8 -NoTypeInformation
    }
}
Invoke-AcceptanceStage 'Release' {
    & $cm -S $root -B $Build -DZK_BUILD_APPLICATION=ON -DZK_BUILD_TESTS=ON -DZK_TEST_VULKAN_VIEW=ON -DZK_BUILD_RENDER_PROBES=ON -DZK_BUILD_RENDER_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE) { throw 'Configuration failed' }
    & $cm --build $Build --config Release --target ZKNavigationTests ZKQualityTests ZKProjectStorageTests ZKVisibilityTests ZKCameraTests ZKBvhTests ZKWindowDiagnostics ZKInstanceTests ZKInstanceDeviceTests ZKFrame ZKChunkTests ZKSceneBenchmark ZKViewportRayTests ZKProjectEditTests ZKProjectSceneTests ZKSceneObjectTests ZKViewportInputTests ZKViewportIntegrationTests
    if ($LASTEXITCODE) { throw 'Build failed' }
}
Invoke-AcceptanceStage 'CTest' {
    $filter='^ZK(Navigation(Integration)?Tests|QualityTests|QualityDeviceTests|QualityIntegrationTests|Visibility(Device|Window)?Tests|Camera(Integration)?Tests|BvhTests|Shared(Geometry|Window)Tests|StartupPairTests|Instance(Device)?Tests|Chunk(Integration)?Tests|ViewportRayTests|Benchmark_(array|mixed)|(Project(Conflict|Storage|StorageScale|Scene|Edit|History|Integration)|Scene(Object|Device|Integration)|Viewport(Input|Integration))Tests)$'
    & $ct --test-dir $Build -C Release --no-tests=error -R $filter --output-on-failure --output-junit "$out/tests.xml" -O "$out/ctest.log"
    if ($LASTEXITCODE) { throw 'CTest failed' }
    [xml]$xml=Get-Content -Raw -Encoding UTF8 "$out/tests.xml"
    $tests=@($xml.SelectNodes('//testcase'))
    if ($tests.Count -ne 33 -or @($tests | Where-Object { $_.status -ne 'run' -or $_.skipped -or $_.failure }).Count) {
        throw 'Expected 31 regression and 2 navigation passes'
    }
}
Invoke-AcceptanceStage 'Focus' {
    & "$root/Tests/probes/RunWindowDiagnostics.ps1" -Build $Build -Config Release -FocusRegression -ReportDir "$out/focus"
    if ((Get-Content "$out/focus/result.txt" -First 1) -ne 'probes=2 nonPass=0 ctestExit=0 tests=4') { throw 'Incomplete focus regression' }
}
Invoke-AcceptanceStage 'Baseline' {
    & "$PSScriptRoot/RunSceneBaseline.ps1" -Build $Build -OutputIndex "$out/baseline.txt"
    & "$PSScriptRoot/RunSceneBaseline.ps1" -Build $Build -Counts 50000,100000 -Views 0,1 -Repeat 3 -OutputIndex "$out/scale.txt"
    foreach ($name in 'baseline','scale') {
        $path=(Get-Content "$out/$name.txt" -Raw -Encoding UTF8).Trim()
        $rows=@(Import-Csv "$path/summary.csv")
        $expected=if ($name -eq 'scale') { 24 } else { 16 }
        if ($rows.Count -ne $expected -or @($rows | Where-Object { $_.status -ne 'pass' }).Count) { throw "Incomplete $name" }
    }
}
Invoke-AcceptanceStage 'MillionCPU' {
    $exe=(Get-Content "$Build/Quality-Release.txt" -Raw -Encoding UTF8).Trim()
    & $exe --million | Out-File "$out/million.json" -Encoding UTF8
    if ($LASTEXITCODE) { throw 'Million CPU failed' }
    $m=Get-Content "$out/million.json" -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($m.peakRssMiB -le 0 -or $m.registerAndBuildMs -le 0) { throw 'Missing memory or build evidence' }
    foreach ($i in 0..3) {
        if ($m."cameraList${i}Ms".raw.Count -ne 120) { throw 'Missing camera samples' }
    }
}
Invoke-AcceptanceStage 'DualGPU' {
    & "$PSScriptRoot/RunQualityMatrix.ps1" -Build $Build -Million -OutputIndex "$out/quality.txt"
    $path=(Get-Content "$out/quality.txt" -Raw -Encoding UTF8).Trim()
    $rows=@(Import-Csv "$path/summary.csv")
    foreach ($gpu in 'integrated','discrete') {
        $ok=@($rows | Where-Object { $_.result -eq 'PASS' -and $_.actualType -eq $gpu })
        if ($ok.Count -ne 6) { throw "Incomplete $gpu" }
    }
}
Write-Host "Automated checks passed. Review GPU names, viewport interaction, storage messages and shutdown logs separately."
