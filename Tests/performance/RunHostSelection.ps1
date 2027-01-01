param(
    [string]$Build = 'out/build/develop-triplets',
    [ValidateRange(10,1000000)][int[]]$Counts = @(10000,100000)
)
$ErrorActionPreference = 'Stop'
$exe = (Get-Content -LiteralPath (Join-Path $Build 'HostSelection-Release.txt') -Raw).Trim()
if (!(Test-Path -LiteralPath $exe)) { throw "Missing executable: $exe" }
$dir = Join-Path $Build ("Testing/HostSelection/{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'),$PID)
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$results = foreach ($n in $Counts) {
    $log = Join-Path $dir "$n.log"
    & $exe --selection-scale $n > $log
    if ($LASTEXITCODE -ne 0) { throw "Host failed ($LASTEXITCODE): $log" }
    $samples = @(Get-Content -LiteralPath $log | Where-Object { $_ -like 'selection-host {*' } |
        ForEach-Object { $_.Substring('selection-host '.Length) | ConvertFrom-Json })
    if ($samples.Count -ne 15) { throw "Incomplete results: $log" }
    $samples | Export-Csv -LiteralPath (Join-Path $dir "$n.csv") -NoTypeInformation -Encoding UTF8
    $samples | Where-Object { $_.round -eq 1 } |
        Export-Csv -LiteralPath (Join-Path $dir "$n-first.csv") -NoTypeInformation -Encoding UTF8
    foreach ($op in 'all','remove','add','single','clear') {
        $rows = @($samples | Where-Object { $_.op -eq $op })
        if (($rows.round -join ',') -ne '1,2,3') { throw "Missing rounds for $op in $log" }
        $median = [ordered]@{n=$n; op=$op; firstHostMs=[Math]::Round([double]$rows[0].hostMs,3)}
        foreach ($field in 'commitMs','queueMs','rowsMs','selectionMs','scrollMs','mirrorMs','treeMs','propertiesMs','hostMs') {
            $values = @($rows | ForEach-Object {
                if ($null -eq $_.$field -or $_.$field -lt 0) { throw "Invalid $field in $log" }
                [double]$_.$field
            } | Sort-Object)
            $median[$field] = [Math]::Round($values[1],3)
        }
        [pscustomobject]$median
    }
}
$results | Export-Csv -LiteralPath (Join-Path $dir 'summary.csv') -NoTypeInformation -Encoding UTF8
$results | Format-Table n,op,firstHostMs,hostMs,selectionMs,scrollMs,treeMs -AutoSize
Write-Host "Results: $dir"
