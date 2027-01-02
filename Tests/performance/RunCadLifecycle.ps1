param(
    [Parameter(Mandatory)][string]$Build,
    [string]$Config='Release',
    [switch]$CurveMatrix,
    [switch]$Desktop
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
$Build=(Resolve-Path -LiteralPath $Build).Path
$dir=Join-Path $Build ("Testing/CadLifecycle/{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$cad='ZKCadPropertyTests','ZKCadShortcutTests','ZKCadEntryFocusTests','ZKCadCommandTests','ZKCadDrawingTests','ZKCadSnapIntegrationTests',
     'ZKCadCommandIntegrationTests','ZKCadLifecycleTests'
$platform='ZKProjectIntegrationTests','ZKProjectConflictTests','ZKProjectStorageTests',
    'ZKProjectStorageScaleTests','ZKProjectEditTests','ZKProjectHistoryTests','ZKProjectSceneTests',
    'ZKSceneIntegrationTests','ZKSelectionTests','ZKCameraIntegrationTests','ZKNavigationIntegrationTests',
    'ZKViewportRayTests','ZKBvhTests','ZKVisibilityTests'
function Invoke-CadChecks([string]$group,[string[]]$names) {
    $pattern='^('+($names -join '|')+')$'
    $xml=Join-Path $dir "$group.xml"
    $log=Join-Path $dir "$group.log"
    & ctest --test-dir $Build -C $Config -R $pattern --no-tests=error -V --output-junit $xml |
        Tee-Object -FilePath $log
    if ($LASTEXITCODE -ne 0) { throw "CTest failed: $log" }
    [xml]$report=Get-Content -LiteralPath $xml -Raw -Encoding UTF8
    $passed=@($report.testsuite.testcase | Where-Object { $_.status -eq 'run' -and !$_.failure -and !$_.skipped } |
        ForEach-Object { $_.name })
    foreach ($name in $names) {
        if ($name -notin $passed) { throw "Missing or unsuccessful test $name in $xml" }
    }
}
$previous=$env:ZK_CAD_CURVE_MATRIX
try {
    $env:ZK_CAD_CURVE_MATRIX=if ($CurveMatrix) {'1'} else {'0'}
    Invoke-CadChecks 'commands' $cad
} finally {
    $env:ZK_CAD_CURVE_MATRIX=$previous
}
$commandLog=Join-Path $dir 'commands.log'
if (!(Select-String -LiteralPath $commandLog -SimpleMatch 'CAD properties edited=100 undo=100 protected=PASS hidden=PASS')) {
    throw 'Property edit counters not found'
}
if ($CurveMatrix) {
    foreach ($n in 10000,100000,1000000) {
        if (!(Select-String -LiteralPath $commandLog -SimpleMatch "curves=$n centers=100 ")) {
            throw "Missing curve results for $n"
        }
    }
}
if (!(Select-String -LiteralPath (Join-Path $dir 'commands.log') -SimpleMatch 'cad lifecycle completed=100 cancelled=100 undo=100')) {
    throw 'Host lifecycle counters not found'
}
Invoke-CadChecks 'platform' $platform
& "$PSScriptRoot/RunCadSnap.ps1" -Build $Build -Config $Config
if ($Desktop) { & "$PSScriptRoot/RunCadPreview.ps1" -Build $Build -Config $Config }
Write-Host "PASS commands=8 curves=$($CurveMatrix.IsPresent) platform=14 snap=8 desktop=$($Desktop.IsPresent) results=$dir"
