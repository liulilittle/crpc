# test.ps1 -- one-click test for CRPC (reference implementation).
# Location in the final repo: <repo>/scripts/test.ps1
#
# Usage:
#   .\scripts\test.ps1 [-Config Debug|Release|Both] [-Arch x86|x64]
#                      [-Sanitizer none|asan|ubsan|tsan|all] [-Filter <regex>]
#                      [-Repeat N] [-Shared] [-Examples] [-NoTests]
#                      [-SourceDir <path>]
#                      [-BuildRoot <path>]
#
# -Shared builds and tests CRPC_BUILD_SHARED=ON. In that mode the run also
# executes crpc_test_shared_link directly: it is the consumer link gate, and
# running it as a ctest entry as well keeps a filtered ctest invocation from
# silently skipping it.
#
# Behavior:
#   * runs CTest per build dir, then every test executable directly for per-case output
#   * -Sanitizer all builds+runs asan, ubsan, tsan in separate build dirs
#   * -NoTests configures with CRPC_BUILD_TESTS=OFF, for the examples-only
#     shape examples/README.md documents. It is separate from -Examples on
#     purpose: enable_testing() used to be called only inside the
#     CRPC_BUILD_TESTS branch, so EXAMPLES=ON with TESTS=OFF registered zero
#     tests while every TESTS=ON job stayed green. A CI job that only ever ran
#     the TESTS=ON shape could not have caught that.
#   * -Examples also builds CRPC_BUILD_EXAMPLES=ON and runs the example
#     binaries through CTest. It exists because examples/ is off by default,
#     so without a job that turns it on nothing would notice an example that
#     stopped compiling or started exiting non-zero. The examples index in
#     examples/README.md also claims a build proves they run; this switch is
#     what makes that claim checkable.
#   * detects ASan/LSan/UBSan/TSan reports in output -> failure
#   * UTF-8 logs, non-zero exit on any failure

[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release', 'Both')] [string]$Config = 'Debug',
    [ValidateSet('x86', 'x64')] [string]$Arch = 'x64',
    # Platform boundary: 'all' (asan+ubsan+tsan) and each named sanitizer are
    # Linux/GCC/Clang workflows. MSVC only implements /fsanitize=address, so
    # the Windows script rejects any non-'none' sanitizer (and 'all') before
    # the three-segment build loop, which would otherwise waste three builds
    # on a linker error / D9002 fake red. The set is kept intact; the gate is
    # driven by the runtime compiler detection, not a trimmed parameter list.
    [ValidateSet('none', 'asan', 'ubsan', 'tsan', 'all')] [string]$Sanitizer = 'none',
    [string]$Filter = '',
    [int]$Repeat = 1,
    [switch]$Shared,
    [switch]$Examples,
    [switch]$NoTests,
    # Language standard; forwarded to build.ps1 and used to locate the build
    # directory (the standard is part of its name).
    [ValidateSet('17', '20')] [string]$CxxStandard = '17',
    # Resolved below, not here: with [CmdletBinding()] PowerShell evaluates
    # parameter defaults before $PSScriptRoot is populated, so a default of
    # `(Resolve-Path (Join-Path $PSScriptRoot '..'))` throws "Cannot bind
    # argument to parameter 'Path' because it is an empty string" on 5.1.
    [string]$SourceDir = '',
    [string]$BuildRoot = ''
)

$ErrorActionPreference = 'Stop'
if (-not $SourceDir) {
    $SourceDir = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
}
$script:Failures = 0
$script:LogPath = $null

function Write-Log {
    param([string]$Message, [string]$Level = 'INFO')
    $line = ('[{0}] [{1}] {2}' -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), $Level, $Message)
    Write-Host $line
    if ($script:LogPath) {
        [System.IO.File]::AppendAllText($script:LogPath, $line + "`r`n", [System.Text.UTF8Encoding]::new($false))
    }
}

function Find-CMake {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($c in @(
        (Join-Path ${env:ProgramFiles} 'CMake\bin\cmake.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'CMake\bin\cmake.exe'),
        (Join-Path ${env:ProgramFiles} 'Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'))) {
        if (Test-Path -LiteralPath $c) { return $c }
    }
    return $null
}

function Find-CTest {
    $cmake = Find-CMake
    if (-not $cmake) { return $null }
    $c = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
    if (Test-Path -LiteralPath $c) { return $c }
    $cmd = Get-Command ctest -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return $null
}

function Get-CTestVersion {
    # `--no-tests=<action>` only exists in ctest >= 3.26. Below that the flag
    # is refused, and dropping it silently would turn "the filter matched
    # nothing" into exit 0 (the exact false green this gate exists to close).
    # Returns $null when the version cannot be parsed.
    $ctest = Find-CTest
    if (-not $ctest) { return $null }
    $out = & $ctest --version 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $out) { return $null }
    # ctest --version prints a banner after the version line, so $out is an
    # array; -match on an array can leave $Matches empty even when the if()
    # is truthy. Flatten to one string first.
    $flat = (@($out) -join "`n")
    if ($flat -match 'ctest version\s+(\d+)\.(\d+)') {
        return [int]$Matches[1] * 1000 + [int]$Matches[2]
    }
    return $null
}

function Find-VcVars {
    param([string]$TargetArch)
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        $vswhere = Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    if (-not (Test-Path -LiteralPath $vswhere)) { return $null }
    $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
    if (-not $install) { return $null }
    $install = ($install | Select-Object -First 1).Trim()
    $name = if ($TargetArch -eq 'x86') { 'vcvars32.bat' } else { 'vcvars64.bat' }
    $bat = Join-Path $install "VC\Auxiliary\Build\$name"
    if (Test-Path -LiteralPath $bat) { return $bat }
    return $null
}

$cmake = Find-CMake
$ctest = Find-CTest
$vcvars = Find-VcVars -TargetArch $Arch
if (-not $cmake) { Write-Host 'cmake not found'; exit 2 }

if (-not $BuildRoot) { $BuildRoot = Join-Path $SourceDir '.opencode/tmp/out' }
$logDir = Join-Path $BuildRoot 'logs'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$script:LogPath = Join-Path $logDir "test-$Arch-$Config-$Sanitizer-$stamp.log"
Write-Log "source=$SourceDir arch=$Arch config=$Config sanitizer=$Sanitizer repeat=$Repeat shared=$([bool]$Shared) examples=$([bool]$Examples) noTests=$([bool]$NoTests)"

# --- Unattended-run guards ---------------------------------------------------
#
# A Debug build that hits a CRT assertion, an invalid parameter, a pure virtual
# call or an access violation will normally raise a modal dialog. In an
# unattended run that dialog blocks the whole desktop and the test never
# returns: ctest hangs instead of failing. Two independent guards are applied so
# that a test binary which does not link the CRPC test harness is still safe:
#
#   1. Windows Error Reporting is told not to show its UI for this user.
#   2. Every ctest entry gets a hard timeout, so a process that is blocked on
#      something else cannot wedge the run either.
#
# The in-process guard (SetErrorMode + report-mode redirection + minidump) lives
# in tests/test_framework.hpp and covers the normal case; these are the backstop.

$werKey = 'HKCU:\Software\Microsoft\Windows\Windows Error Reporting'
try {
    if (-not (Test-Path -LiteralPath $werKey)) {
        New-Item -Path $werKey -Force | Out-Null
    }
    New-ItemProperty -Path $werKey -Name 'DontShowUI' -Value 1 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $werKey -Name 'Disabled' -Value 1 -PropertyType DWord -Force | Out-Null
} catch {
    Write-Log "could not disable WER UI: $($_.Exception.Message)" 'WARN'
}

$dumpDir = Join-Path $BuildRoot 'dumps'
New-Item -ItemType Directory -Force -Path $dumpDir | Out-Null
$env:CRPC_TEST_MINIDUMP_DIR = $dumpDir

# Per-test ceiling. A test that needs longer must raise it explicitly rather than
# relying on the runner to hang forever.
$testTimeoutSeconds = 30


# Windows/MSVC sanitizer gate (W11 adjudication (a)+(e)). MSVC only implements
# /fsanitize=address; the Windows sanitizer gate is unavailable and coverage is
# provided by the Linux CI three-gate job (ci.yml linux-sanitizers /
# test.sh --sanitizer all). Reject any non-'none' sanitizer (including 'all',
# which would otherwise run three doomed builds) explicitly with a non-zero
# exit before the build loop. `-Sanitizer` stays intact; the gate follows the
# runtime compiler detection ($vcvars is MSVC), not a trimmed parameter list.
if ($Sanitizer -ne 'none' -and $vcvars) {
    $reason = ("MSVC does not support sanitizer '" + $Sanitizer + "': MSVC only implements /fsanitize=address; " +
               "the Windows sanitizer gate is unavailable and sanitizer coverage is provided by " +
               "the Linux CI three-gate job (asan/ubsan/tsan). Use the POSIX scripts for sanitizer builds.")
    Write-Log $reason 'ERROR'
    Write-Log "refusing -Sanitizer $Sanitizer on MSVC (all/asan/ubsan/tsan are Linux/Clang workflows); re-run with -Sanitizer none" 'ERROR'
    exit 4
}

$sanList = if ($Sanitizer -eq 'all') { @('asan', 'ubsan', 'tsan') } else { @($Sanitizer) }
$cfgList = if ($Config -eq 'Both') { @('Debug', 'Release') } else { @($Config) }

$buildScript = Join-Path $PSScriptRoot 'build.ps1'

foreach ($san in $sanList) {
    foreach ($cfg in $cfgList) {
        Write-Log "=== build $Arch/$cfg/$san ==="
        $buildArgs = @{ Config = $cfg; Arch = $Arch; Sanitizer = $san
                        SourceDir = $SourceDir; BuildRoot = $BuildRoot }
        if ($Shared) { $buildArgs['Shared'] = $true }
        if ($Examples) { $buildArgs['Examples'] = $true }
        if ($NoTests) { $buildArgs['NoTests'] = $true }
        $buildArgs['CxxStandard'] = $CxxStandard
        & $buildScript @buildArgs
        if ($LASTEXITCODE -ne 0) {
            Write-Log "build failed for $Arch/$cfg/$san" 'ERROR'
            $script:Failures++
            continue
        }

        # The suffix order must match Get-BuildDirName in build.ps1 exactly
        # (`...$suffix$kind$std`: sanitizer, then shared, then language
        # standard). It used to append -cxx before -shared, so a
        # `-Shared -CxxStandard 20` run looked for `...-cxx20-shared` while
        # the build had created `...-shared-cxx20` and reported "build dir
        # missing" on a tree that was built correctly.
        $dirName = if ($san -eq 'none') { "build/$Arch-$cfg" } else { "build/$Arch-$cfg-$san" }
        if ($Shared) { $dirName = "$dirName-shared" }
        if ($CxxStandard -ne '17') { $dirName = "$dirName-cxx$CxxStandard" }
        $buildDir = Join-Path $BuildRoot $dirName
        if (-not (Test-Path -LiteralPath $buildDir)) {
            Write-Log "build dir missing: $buildDir" 'ERROR'
            $script:Failures++
            continue
        }
        # Resolve to an absolute path before it is used to name an executable.
        # `& $probe` with a relative path that does not start with `.\` is not
        # a path invocation: PowerShell reads the first segment as a module or
        # command name, so a `-BuildRoot .opencode\tmp\x` run fails the probe
        # with "cannot find module '.opencode'" even though the file is there
        # and `ctest --test-dir` (which accepts relative paths) passes.
        $buildDir = (Resolve-Path -LiteralPath $buildDir).Path

        # Refuse to run on ctest < 3.26, which cannot express
        # --no-tests=<action>. Dropping the flag silently would let a 0-test run
        # exit 0 (the exact false green this gate exists to close); failing on a
        # legitimately-built tree because of a version floor is the honest
        # failure, and test.sh takes the same exit 2 so both scripts agree.
        $ctestVersion = Get-CTestVersion
        if ($null -eq $ctestVersion -or $ctestVersion -lt 3026) {
            $verText = 'unknown'
            $rawVer = @(& (Find-CTest) --version 2>$null) -join "`n"
            if ($rawVer -match 'ctest version\s+(\d+)\.(\d+)') { $verText = $Matches[1] + '.' + $Matches[2] }
            Write-Log "ctest $verText has no --no-tests=<action>; a build with zero tests would exit 0 and pass the gate without running anything. Refusing to run rather than silently drop the guarantee (requires ctest >= 3.26)." 'ERROR'
            $script:Failures++
            continue
        }

        for ($r = 1; $r -le $Repeat; ++$r) {
            Write-Log "--- ctest $Arch/$cfg/$san run $r/$Repeat ---"
            $ctestArgs = @('--test-dir', $buildDir, '--output-on-failure',
                           '--timeout', "$testTimeoutSeconds",
                           '--no-tests=error')
            if ($Filter) { $ctestArgs += @('-R', $Filter) }
            # `2>&1` on a native command turns each stderr line into an
            # ErrorRecord, and with $ErrorActionPreference='Stop' (set at the
            # top of this script) the first one becomes a terminating error:
            # the remaining output, the log append and the failure report below
            # would all be skipped, so a red gate would print nothing about
            # why. `Continue` is scoped to this block only.
            $savedPreference = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'
            try {
                $out = & $ctest @ctestArgs 2>&1
                $ctestExit = $LASTEXITCODE
            } finally {
                $ErrorActionPreference = $savedPreference
            }
            $out | ForEach-Object { [System.IO.File]::AppendAllText($script:LogPath, "$_`r`n", [System.Text.UTF8Encoding]::new($false)) }
            $out | Where-Object { $_ -match 'Test\s+#|tests passed|tests failed|Failed|Timeout|\*\*\*' } | ForEach-Object { Write-Host $_ }

            if ($ctestExit -ne 0) {
                Write-Log "ctest FAILED $Arch/$cfg/$san run $r (exit $ctestExit)" 'ERROR'
                # --output-on-failure makes ctest print the failing test's own
                # output, but the filter above drops it, so a red CI run showed
                # only "85 - crpc_test_http_keepalive (Failed)" -- no case name,
                # no expression, no actual value, which is not enough to tell a
                # real defect from a timing flake. Surface everything the failed
                # run printed; it is already in the log file.
                Write-Log "--- full ctest output for this failed run ---" 'ERROR'
                $out | ForEach-Object { Write-Host $_ }
                Write-Log "--- end of failed run output ---" 'ERROR'
                $script:Failures++
            }

            # A timed-out ctest entry can leave the child process alive. Kill any
            # leftover test binary so the next run starts clean instead of
            # inheriting a wedged process.
            Get-Process -Name 'crpc_test_*' -ErrorAction SilentlyContinue |
                ForEach-Object {
                    Write-Log "killing leftover test process $($_.ProcessName) (pid $($_.Id))" 'WARN'
                    Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
                }

            # An examples run is a separate gate from the unit suite: the
            # examples are consumers of the public API and are off by
            # default, so nothing else would notice one that stopped building
            # or started exiting non-zero. Filtered by target-name prefix;
            # --no-tests=error keeps an empty filter from passing silently.
            if ($Examples) {
                Write-Log "--- examples $Arch/$cfg/$san run $r/$Repeat ---"
                $exArgs = @('--test-dir', $buildDir, '--output-on-failure',
                            '--timeout', "$testTimeoutSeconds", '--no-tests=error',
                            '-R', '^crpc_example_')
                $savedPreferenceEx = $ErrorActionPreference
                $ErrorActionPreference = 'Continue'
                try {
                    $exOut = & $ctest @exArgs 2>&1
                    $exExit = $LASTEXITCODE
                } finally {
                    $ErrorActionPreference = $savedPreferenceEx
                }
                $exOut | ForEach-Object { [System.IO.File]::AppendAllText($script:LogPath, "$_`r`n", [System.Text.UTF8Encoding]::new($false)) }
                $exOut | Where-Object { $_ -match 'Test\s+#|tests passed|tests failed' } | ForEach-Object { Write-Host $_ }
                if ($exExit -ne 0) {
                    Write-Log "examples FAILED $Arch/$cfg/$san run $r (exit $exExit)" 'ERROR'
                    $script:Failures++
                }
            }

            # The shared-build consumer gate is part of the ctest set, but a
            # -Filter run can exclude it. Execute it unconditionally in shared
            # mode so a filtered invocation cannot skip the export check.
            #
            # Every executable is written to the build root (see
            # tests/CMakeLists.txt), beside crpc.dll, so the probe is there too.
            if ($Shared) {
                $probe = Join-Path $buildDir "crpc_test_shared_link.exe"
                if (-not (Test-Path -LiteralPath $probe)) {
                    Write-Log "shared link gate missing: $probe" 'ERROR'
                    $script:Failures++
                } else {
                    Push-Location -LiteralPath $buildDir
                    try {
                        $probeOut = & $probe 2>&1
                    } finally {
                        Pop-Location
                    }
                    $probeOut | ForEach-Object { [System.IO.File]::AppendAllText($script:LogPath, "$_`r`n", [System.Text.UTF8Encoding]::new($false)) }
                    if ($LASTEXITCODE -ne 0) {
                        Write-Log "shared link gate FAILED" 'ERROR'
                        $probeOut | Select-Object -Last 20 | ForEach-Object { Write-Host $_ }
                        $script:Failures++
                    } else {
                        Write-Log "shared link gate OK"
                    }
                }

                # The consumer probe proves that the symbols it names are
                # exported. It cannot prove that the symbols it does NOT name
                # are exported, and a new public class with a forgotten
                # CRPC_API builds cleanly, exports nothing and passes every
                # suite. scripts/export_gate.py closes that gap by comparing the
                # headers against the export table; run it in the same place.
                $gate = Join-Path $SourceDir 'scripts\export_gate.py'
                if (Test-Path -LiteralPath $gate) {
                    $python = Get-Command python -ErrorAction SilentlyContinue
                    if (-not $python) {
                        Write-Log "export gate skipped: python not on PATH" 'WARN'
                    } else {
                        # Same guard as the ctest call above: export_gate.py
                        # writes diagnostics (and a red result) to stderr, so
                        # bare `2>&1` under $ErrorActionPreference='Stop'
                        # terminates the whole script on PS 5.1 with a
                        # NativeCommandError before the log append, the rc
                        # read and the failure report below can run. `Continue`
                        # is scoped to this block only, and $LASTEXITCODE is
                        # read inside `try`: a later pipeline would overwrite
                        # it. A non-zero rc must survive to the failure branch.
                        $savedPreferenceGate = $ErrorActionPreference
                        $ErrorActionPreference = 'Continue'
                        try {
                            $gateOut = & $python.Source $gate --root $SourceDir --build-dir $buildDir 2>&1
                            $gateExit = $LASTEXITCODE
                        } finally {
                            $ErrorActionPreference = $savedPreferenceGate
                        }
                        $gateOut | ForEach-Object { [System.IO.File]::AppendAllText($script:LogPath, "$_`r`n", [System.Text.UTF8Encoding]::new($false)) }
                        $gateOut | ForEach-Object { Write-Host $_ }
                        if ($gateExit -ne 0) {
                            Write-Log "export gate FAILED (exit $gateExit)" 'ERROR'
                            $script:Failures++
                        } else {
                            Write-Log "export gate OK"
                        }
                    }
                } else {
                    Write-Log "export gate missing: $gate" 'ERROR'
                    $script:Failures++
                }

                # The gate above is only as good as its parser, and every
                # historical blindness bug in that parser made it print OK.
                # Pin the parser's three real shapes (ILT suffix, annotation
                # suffix, a name wrapped across two lines) so a regression in
                # `read_exports` fails here rather than silently disabling the
                # export check. Same skip/WARN policy as the gate itself.
                $selftest = Join-Path $SourceDir 'scripts\export_gate_selftest.py'
                if (Test-Path -LiteralPath $selftest) {
                    # `python` on Windows, `python3` on Linux/macOS. A missing
                    # interpreter skips the self-test with a WARN, never a
                    # failure -- the same policy the gate itself uses, so one
                    # missing interpreter cannot make two checks fail
                    # differently.
                    $selftestPython = Get-Command python -ErrorAction SilentlyContinue
                    if (-not $selftestPython) {
                        $selftestPython = Get-Command python3 -ErrorAction SilentlyContinue
                    }
                    if (-not $selftestPython) {
                        Write-Log "export gate selftest skipped: no python interpreter on PATH" 'WARN'
                    } else {
                        # Same guard as the export gate above: the self-test
                        # prints failures to stderr, and a bare `2>&1` under
                        # $ErrorActionPreference='Stop' terminates the script on
                        # PS 5.1 (NativeCommandError) before the rc read. Read
                        # $LASTEXITCODE inside `try`; `Continue` is block-scoped.
                        $savedPreferenceSelftest = $ErrorActionPreference
                        $ErrorActionPreference = 'Continue'
                        try {
                            $selftestOut = & $selftestPython.Source $selftest 2>&1
                            $selftestExit = $LASTEXITCODE
                        } finally {
                            $ErrorActionPreference = $savedPreferenceSelftest
                        }
                        $selftestOut | ForEach-Object { [System.IO.File]::AppendAllText($script:LogPath, "$_`r`n", [System.Text.UTF8Encoding]::new($false)) }
                        $selftestOut | ForEach-Object { Write-Host $_ }
                        if ($selftestExit -ne 0) {
                            Write-Log "export gate selftest FAILED (exit $selftestExit)" 'ERROR'
                            $script:Failures++
                        } else {
                            Write-Log "export gate selftest OK"
                        }
                    }
                } else {
                    Write-Log "export gate selftest missing: $selftest" 'ERROR'
                    $script:Failures++
                }
            }

            $sanPattern = 'ERROR: (AddressSanitizer|LeakSanitizer|UndefinedBehaviorSanitizer|ThreadSanitizer)|runtime error:|SUMMARY: (AddressSanitizer|ThreadSanitizer|LeakSanitizer)'
            $sanHits = @($out | Select-String -Pattern $sanPattern)
            if ($sanHits.Count -gt 0) {
                Write-Log "sanitizer report detected ($($sanHits.Count) lines)" 'ERROR'
                $sanHits | Select-Object -First 20 | ForEach-Object { Write-Host $_ }
                $script:Failures++
            }
        }
    }
}

Write-Log ("done: failures={0}, log={1}" -f $script:Failures, $script:LogPath)
if ($script:Failures -gt 0) { exit 1 }
exit 0

