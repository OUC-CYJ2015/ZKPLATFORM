param(
    [Parameter(Mandatory)][string]$Build,
    [string]$Config='Release'
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
$exe=(Get-Content -LiteralPath (Join-Path $Build "HostSelection-$Config.txt") -Raw).Trim()
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing viewport test executable: $exe" }
$dir=Join-Path $Build ("Testing/CadPreview/{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$log=Join-Path $dir 'desktop.log'
Write-Host 'Keep the window unobstructed on one monitor. The test will move and restore the pointer.'
& $exe --cad-desktop | Tee-Object -FilePath $log
if ($LASTEXITCODE -ne 0) { throw "CAD preview desktop probe failed: $log" }
foreach ($phase in 'baseline','snap-free','free','cleared','polyline','snap-point','cancel') {
    if (!(Select-String -LiteralPath $log -Pattern "^desktop $phase ")) { throw "Missing phase $phase in $log" }
}
Write-Host "PASS $log"
