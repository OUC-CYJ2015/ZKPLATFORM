param(
    [Parameter(Mandatory=$true)][string]$Build,
    [string]$Config = 'Release'
)
$ErrorActionPreference = 'Stop'
& cmake "-DBUILD_DIR=$Build" "-DCONFIG=$Config" -P "$PSScriptRoot/RunPluginAcceptance.cmake"
exit $LASTEXITCODE
