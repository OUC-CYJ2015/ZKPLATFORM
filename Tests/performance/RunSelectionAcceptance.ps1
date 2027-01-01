param(
    [string]$Build='out/build/develop-triplets',
    [Parameter(Mandatory)][ValidateSet(100,150,175)][int]$DpiPercent,
    [switch]$CrossScreen
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
foreach ($key in 'QT_SCALE_FACTOR','QT_SCREEN_SCALE_FACTORS','QT_QPA_PLATFORM','ZK_RENDER_BLOCK_TINT','ZK_RENDER_BVH') {
    if ([Environment]::GetEnvironmentVariable($key)) { throw "Use a clean desktop session without $key" }
}
$exe=(Get-Content -LiteralPath (Join-Path $Build 'HostSelection-Release.txt') -Raw).Trim()
$dir=Join-Path $Build ("Testing/Selection/{0}-{1}-{2}" -f $DpiPercent,(Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$record=[ordered]@{dpi=$DpiPercent; regression='PENDING'; desktop='PENDING'; crossScreen='NOT_RUN'}
try {
    $record.regression='FAIL'
    $names='ZKSelectionTests','ZKWorkPlaneProbe','ZKSelectionDpi100','ZKSelectionDpi150','ZKSelectionDpi175',
        'ZKViewportRayTests','ZKBvhTests','ZKVisibilityTests','ZKSceneIntegrationTests','ZKProjectIntegrationTests'
    $pattern='^('+($names -join '|')+')$'
    $ctestArgs=@('--test-dir',$Build,'-C','Release','-R',$pattern)
    $inventory=& ctest @ctestArgs --show-only=json-v1
    if ($LASTEXITCODE -ne 0) { throw 'CTest inventory failed' }
    $available=(($inventory -join "`n") | ConvertFrom-Json).tests.name
    foreach ($name in $names) { if ($name -notin $available) { throw "Missing test: $name" } }
    & ctest @ctestArgs --no-tests=error -V | Tee-Object -FilePath (Join-Path $dir 'ctest.log')
    if ($LASTEXITCODE -ne 0) { throw 'Selection regression failed' }
    $record.regression='PASS'
    $record.desktop='FAIL'
    & $exe --scene --expect-dpi $DpiPercent | Tee-Object -FilePath (Join-Path $dir 'desktop.log')
    if ($LASTEXITCODE -ne 0) { throw 'Native DPR or scene check failed' }
    $record.desktop='PASS'
    if ($CrossScreen) {
        $record.crossScreen='FAIL'
        & $exe --scene --expect-dpi $DpiPercent --cross-screen | Tee-Object -FilePath (Join-Path $dir 'cross.log')
        if ($LASTEXITCODE -eq 77) {
            $record.crossScreen='SKIP'
            Write-Warning 'Different-DPR extended screens unavailable. Cross-screen acceptance remains open.'
        } elseif ($LASTEXITCODE -ne 0) { throw 'Cross-screen check failed' }
        else { $record.crossScreen='PASS' }
    }
} finally {
    $record | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir 'result.json') -Encoding UTF8
    Write-Host "Results: $dir"
}
