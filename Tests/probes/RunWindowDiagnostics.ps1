param(
    [string]$Build = 'out/build/fix-d1503c2',
    [string]$Config = 'Release',
    [switch]$CaptureDump,
    [string]$CdbPath,
    [string]$ProbeOnly,
    [string]$ReportDir
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false

# Keep stderr out of the Windows PowerShell 5.1 error pipeline, even with Tee-Object.
# Arguments here are fixed case names or quoted filesystem paths, never a shell command.
function Invoke-DiagnosticProcess($exe, $arguments, $cwd, $log, $timeoutMs) {
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $exe
    $info.Arguments = $arguments
    $info.WorkingDirectory = $cwd
    $info.UseShellExecute = $false
    $info.RedirectStandardError = $true
    $info.RedirectStandardOutput = $true
    $info.EnvironmentVariables['ZK_RENDER_TRACE'] = '1'
    $info.EnvironmentVariables['QT_FORCE_STDERR_LOGGING'] = '1'
    $info.EnvironmentVariables['ZK_PROBE_DUMP'] = ([int]$CaptureDump.IsPresent).ToString()
    if ($CaptureDump) { $info.EnvironmentVariables['ZK_DUMP_DIR'] = $privateDir }
    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo = $info
    try {
        [void]$proc.Start()
        $stdout = $proc.StandardOutput.ReadToEndAsync()
        $stderr = $proc.StandardError.ReadToEndAsync()
        if ($proc.WaitForExit($timeoutMs)) { $code = "$($proc.ExitCode)" }
        else { $proc.Kill(); $proc.WaitForExit(); $code = 'timeout' }
        # An orphaned descendant may still hold a redirected pipe after a timeout.
        if ($timeoutMs -ge 0 -and (!$stdout.Wait(500) -or !$stderr.Wait(500))) {
            [IO.File]::WriteAllText($log, "Child pipe still open after exit ($code)")
        } else {
            [IO.File]::WriteAllText($log, $stdout.GetAwaiter().GetResult() + "`n" + $stderr.GetAwaiter().GetResult())
        }
        return $code
    } catch {
        [IO.File]::WriteAllText($log, $_.Exception.Message)
        return 'launch-error'
    } finally { $proc.Dispose() }
}

$tag = '{0}-{1}-{2}' -f $Config,(Get-Date -Format yyyyMMdd-HHmmss),$PID
if ($ProbeOnly) {
    $render = (Resolve-Path -LiteralPath $ProbeOnly).Path
    $dir = [IO.Path]::GetFullPath($ReportDir)
} else {
    $Build = (Resolve-Path -LiteralPath $Build).Path
    $dir = Join-Path $Build "Testing/F01-03-05/$tag"
}
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Write-Host "Report directory $dir"
if ($CaptureDump) {
    $privateDir = "$dir-private"
    New-Item -ItemType Directory -Path $privateDir | Out-Null
    Write-Host "Local only: $privateDir"
}
if (!$ProbeOnly) {
    $cmake = (Get-Command cmake -CommandType Application).Source
    $buildCode = Invoke-DiagnosticProcess $cmake "--build . --config $Config --target ZKWindowDiagnostics" $Build "$dir/build.log" -1
    if ($buildCode -ne '0') { throw "Build failed. See $dir/build.log" }
    $qt, $render = Get-Content -Encoding UTF8 -LiteralPath (Join-Path $Build "WindowDiagnostics-$Config.txt")
}
$cases = @(1..8 | ForEach-Object { "EX0$_" })
if (!$ProbeOnly) {
    $cases = @('single','five','stagger','activate') + $cases
    foreach ($n in 1..5) { $cases += @("T$n","Q$n") }
}
$failures = 0
foreach ($case in $cases) {
    $exe = $render
    if ($case -notmatch '^(EX0|T|Q)\d$') { $exe = $qt }
    $log = Join-Path $dir "$case.log"
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $code = Invoke-DiagnosticProcess $exe $case $dir $log 25000
    $state = 'FAIL'
    if ($code -eq '0' -and (Select-String -LiteralPath $log -Pattern "^RESULT $case PASS$" -Quiet)) { $state = 'PASS' }
    elseif ($code -eq '2' -and (Select-String -LiteralPath $log -Pattern "^WATCHDOG $case " -Quiet)) { $state = 'WATCHDOG' }
    elseif ($code -eq '3' -and (Select-String -LiteralPath $log -Pattern "^RESULT $case UNSUPPORTED " -Quiet)) { $state = 'UNSUPPORTED' }
    elseif ($code -eq 'timeout') { $state = 'TIMEOUT' }
    if ($state -ne 'PASS') { $failures++ }
    $row = [pscustomobject]@{case=$case;status=$state;exitCode=$code;ms=$clock.ElapsedMilliseconds;log="$case.log"}
    if ($case -eq $cases[0]) { $row | Export-Csv "$dir/summary.csv" -NoTypeInformation -Encoding UTF8 }
    else { $row | Export-Csv "$dir/summary.csv" -Append -NoTypeInformation -Encoding UTF8 }
    Write-Host "$case $state ($code)"
}
$testExit = '0'
$count = 0
$results = @()
if (!$ProbeOnly) {
    $ctest = (Get-Command ctest -CommandType Application).Source
    $filter = '^ZK(SceneLayers|FrameScheduler|RenderDevice|RenderView)Tests$'
    $started = [DateTime]::UtcNow.AddSeconds(-1)
    $testExit = Invoke-DiagnosticProcess $ctest "-C $Config -R $filter --output-on-failure" $Build "$dir/CTest.log" -1
    $last = Get-Item -LiteralPath "$Build/Testing/Temporary/LastTest.log" -ErrorAction SilentlyContinue
    if ($last -and $last.LastWriteTimeUtc -ge $started) { Copy-Item -LiteralPath $last.FullName -Destination $dir }
    $results = @(Select-String -LiteralPath "$dir/CTest.log" -Pattern '\d+/4 Test\s+#\d+:' | ForEach-Object { $_.Line })
    $count = $results.Count
    if ($count -ne 4) { $testExit = "incomplete-$testExit" }
    $results | ForEach-Object { Write-Host $_ }
}
$rows = Import-Csv -LiteralPath "$dir/summary.csv"
$matrix = @()
if (!$ProbeOnly) {
    foreach ($n in 1..5) {
        $timer = ($rows | Where-Object { $_.case -eq "T$n" }).status
        $queued = ($rows | Where-Object { $_.case -eq "Q$n" }).status
        $matrix += "views=$n timer=$timer queued=$queued"
    }
}
@("probes=$($cases.Count) nonPass=$failures ctestExit=$testExit tests=$count") + $matrix + $results |
    Set-Content -LiteralPath "$dir/result.txt" -Encoding UTF8
if ($CaptureDump -and $CdbPath) {
    foreach ($dump in Get-ChildItem -LiteralPath $privateDir -Filter '*.dmp') {
        $argsText = '-y "' + (Split-Path $render) + '" -z "' + $dump.FullName + '" -c "~* kb;q"'
        $rc = Invoke-DiagnosticProcess $CdbPath $argsText $privateDir "$($dump.FullName).stack.txt" 60000
        Write-Host "Stack extraction $($dump.Name) exit=$rc"
    }
}
if ($failures -or $testExit -ne '0') { throw "Diagnostics incomplete or failed. See $dir/result.txt" }
