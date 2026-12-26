param([string]$Build = 'out/build/fix-d1503c2', [string]$Config = 'Release')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false  # Inspect every exit code, including failed probes.
$Build = (Resolve-Path $Build).Path
& cmake --build $Build --config $Config --target ZKWindowDiagnostics
if ($LASTEXITCODE) { throw 'Build failed. Check ZK_BUILD_TESTS, ZK_TEST_VULKAN_VIEW and ZK_BUILD_RENDER_PROBES.' }
$qt, $render = Get-Content -Encoding UTF8 (Join-Path $Build "WindowDiagnostics-$Config.txt")
$dir = Join-Path $Build ("Testing/F01-03-04/{0}-{1}-{2}" -f $Config,(Get-Date -Format yyyyMMdd-HHmmss),$PID)
New-Item -Type Directory -Path $dir | Out-Null
Write-Host "Report directory $dir"
$oldTrace = $env:ZK_RENDER_TRACE
$oldStderr = $env:QT_FORCE_STDERR_LOGGING
$env:ZK_RENDER_TRACE = '1'
$env:QT_FORCE_STDERR_LOGGING = '1'
$failed = $false
Push-Location $dir
try {
    foreach ($mode in 'single','five','stagger','activate') {
        foreach ($route in 'direct','cmake') {
            $log = Join-Path $dir "$route-$mode.log"
            if ($route -eq 'direct') {
                $info = New-Object System.Diagnostics.ProcessStartInfo
                $info.FileName = $qt
                $info.Arguments = $mode
                $info.WorkingDirectory = $dir
                $info.UseShellExecute = $false
                $info.RedirectStandardError = $true
                $proc = [System.Diagnostics.Process]::Start($info)
                try {
                    $read = $proc.StandardError.ReadToEndAsync()
                    if ($proc.WaitForExit(25000)) { $code = "$($proc.ExitCode)" }
                    else { $proc.Kill(); $proc.WaitForExit(); $code = 'timeout' }
                    [IO.File]::WriteAllText($log, $read.GetAwaiter().GetResult())
                } finally { $proc.Dispose() }
            } else {
                & cmake "-DPROBE=$qt" "-DMODE=$mode" "-DLOG=$log" -P "$PSScriptRoot/LaunchQt.cmake"
                if ($LASTEXITCODE) { throw 'Qt launcher failed' }
                $code = Get-Content "$log.exit"
            }
            $state = 'FAIL'
            if ($code -eq '0' -and (Select-String -LiteralPath $log -Pattern "^RESULT $mode PASS$" -Quiet)) { $state = 'PASS' }
            elseif ($code -eq '2' -and (Select-String -LiteralPath $log -Pattern "^WATCHDOG $mode " -Quiet)) { $state = 'WATCHDOG' }
            elseif ($code -match 'timeout') { $state = 'TIMEOUT' }
            if ($state -ne 'PASS') { $failed = $true }
            [pscustomobject]@{mode=$mode; route=$route; status=$state; exitCode=$code} |
                Export-Csv -Path qt.csv -Append -NoTypeInformation -Encoding UTF8
            Write-Host "$route $mode $state"
        }
    }
    & cmake "-DPROBE=$render" "-DREPORT_DIR=$dir/render" -P "$PSScriptRoot/RunProbes.cmake"
    $renderExit = $LASTEXITCODE
    Push-Location $Build
    try {
        & ctest -C $Config -R '^ZK(SceneLayers|FrameScheduler|RenderDevice|RenderView)Tests$' --output-on-failure -O "$dir/CTest.log"
        $testExit = $LASTEXITCODE
        Copy-Item Testing/Temporary/LastTest.log $dir
    } finally { Pop-Location }
    $count = @(Select-String -Path CTest.log -Pattern '\d+/4 Test\s+#\d+:').Count
    "renderExit=$renderExit ctestExit=$testExit tests=$count" | Set-Content result.txt
    if ($failed -or $renderExit -or $testExit -or $count -ne 4) { throw "Diagnostics incomplete or failed. See $dir" }
} finally {
    Pop-Location
    $env:ZK_RENDER_TRACE = $oldTrace
    $env:QT_FORCE_STDERR_LOGGING = $oldStderr
}
