param(
    [Parameter(Mandatory)][string]$Build,
    [string]$Config='Release'
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
$dir=Join-Path $Build ("Testing/CadGeometry/{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$common=@('--test-dir',$Build,'-C',$Config)
$names='ZKCadGeometryTests','ZKCadProjectTests','ZKCadViewportTests','ZKCadGeometryBenchmark'
$pattern='^('+($names -join '|')+')$'
$inventory=& ctest @common -R $pattern --show-only=json-v1
if ($LASTEXITCODE -ne 0) { throw 'CTest inventory failed' }
$available=(($inventory -join "`n") | ConvertFrom-Json).tests.name
foreach ($name in $names) { if ($name -notin $available) { throw "Missing $name. Check ZKApp, VSG and the build configuration." } }
& ctest @common -R $pattern --no-tests=error -V | Tee-Object -FilePath (Join-Path $dir 'tests.log')
if ($LASTEXITCODE -ne 0) { throw 'CAD checks failed' }
$rows=foreach ($i in 1..5) {
    $log=& ctest @common -R '^ZKCadGeometryBenchmark$' --no-tests=error -V
    $exit=$LASTEXITCODE
    $log | Set-Content -LiteralPath (Join-Path $dir "benchmark-$i.log") -Encoding UTF8
    if ($exit -ne 0) { throw "CAD benchmark failed in round $i" }
    $line=@($log | Where-Object { $_ -like '*intersect+toPlane n=*' })
    if ($line.Count -ne 1 -or $line[0] -notmatch 'n=1000000 ms=([0-9.]+) checksum=1098000000\.000000') {
        throw "Missing or invalid benchmark output in round $i"
    }
    [pscustomobject]@{round=$i; count=1000000; ms=[double]::Parse($Matches[1],[cultureinfo]::InvariantCulture)}
}
$rows | Export-Csv -LiteralPath (Join-Path $dir 'benchmark.csv') -NoTypeInformation -Encoding UTF8
Write-Host "Median ms: $(($rows.ms | Sort-Object)[2]). Results: $dir"
