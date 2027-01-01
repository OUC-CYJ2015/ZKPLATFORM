param(
    [Parameter(Mandatory)][string]$Build,
    [string]$Config='Release'
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
$dir=Join-Path $Build ("Testing/CadSnap/{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$names='ZKCadGeometryTests','ZKCadProjectTests','ZKCadViewportTests','ZKCadGeometryBenchmark',
    'ZKCadSnapTests','ZKCadSnapUiTests','ZKCadSnapViewportTests','ZKCadSnapBenchmark'
$pattern='^('+($names -join '|')+')$'
$common=@('--test-dir',$Build,'-C',$Config,'-R',$pattern)
$inventory=& ctest @common --show-only=json-v1
if ($LASTEXITCODE -ne 0) { throw 'CTest inventory failed' }
$available=(($inventory -join "`n") | ConvertFrom-Json).tests.name
foreach ($name in $names) { if ($name -notin $available) { throw "Missing $name. Check ZKApp, VSG and the build configuration." } }
$path=Join-Path $dir 'tests.log'
& ctest @common --no-tests=error -V | Tee-Object -FilePath $path
if ($LASTEXITCODE -ne 0) { throw "CAD checks failed: $path" }
$targets=@{'10000'=2;'100000'=5;'1000000'=10}
$rows=foreach ($line in Get-Content -LiteralPath $path) {
    if ($line -notmatch 'objects=(\d+) buildMs=([0-9.]+) queries=100 p50Ms=([0-9.]+) p95Ms=([0-9.]+) maxMs=([0-9.]+) testedMax=(\d+) hits=(\d+) intersections=(\d+) scanMatches=10/10') { continue }
    $n=$Matches[1]
    $p95=[double]::Parse($Matches[4],[cultureinfo]::InvariantCulture)
    [pscustomobject]@{objects=$n;buildMs=$Matches[2];p50Ms=$Matches[3];p95Ms=$p95;maxMs=$Matches[5];
        testedMax=$Matches[6];hits=$Matches[7];intersections=$Matches[8];targetMs=$targets[$n];withinTarget=($p95 -le $targets[$n])}
}
if (($rows.objects -join ',') -ne '10000,100000,1000000') { throw "Incomplete benchmark: $path" }
$rows | Export-Csv -LiteralPath (Join-Path $dir 'summary.csv') -NoTypeInformation -Encoding UTF8
$rows | Format-Table -AutoSize
Write-Host "Results: $dir"
if ($rows | Where-Object { !$_.withinTarget }) { Write-Warning 'At least one query P95 exceeded its proposed target.' }
