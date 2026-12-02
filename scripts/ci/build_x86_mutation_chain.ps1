# x86 Mutation Provenance Build Chain
#
# Produces the layout-A artifact set consumed by scripts/ci/run_x86_mutation.ps1
# for both states (mutant / restored-control), and publishes a canonical 21-field
# manifest only after every provenance gate passed.
#
#   <BuildRoot>\mutation\<state>\
#       charset.cpp                         source snapshot (mutated or pristine)
#       charset.obj                         compiled by the derived CMake command
#       crpc-<state>.lib                    single-member archive of charset.obj
#       wrapper.cpp                         guarded stub (gate_stub.cpp copy)
#       wrapper.obj                         compiled by the derived CMake command
#       product-compile.txt                 exact product compile command bytes
#       wrapper-compile.txt                 exact wrapper compile command bytes
#       link.txt                            exact link command bytes
#       product-<state>-wrapped.exe/.map    link output
#       provenance.meta.txt                 canonical manifest (ready name)
#
# Gates: /W4 /WX present; unique compile/link command; object is the derived
# /Fo file; archive holds exactly the derived member; extracted member hash ==
# object hash; archive hash A before == B after link; one decorated
# codec_to_utf8 public definition in "Publics by Value" bound to
# <archive-stem>:<member>; EXE/map nonempty. Any failure leaves no ready
# manifest.
#
# Target: x86 Debug only (Release/LTCG map-anchor coverage is out of scope/W5).

param(
    [ValidateSet('mutant', 'restored-control', 'both')]
    [string]$State = 'both',

    [ValidateSet('x86')]
    [string]$Arch = 'x86',

    [ValidateSet('Debug')]
    [string]$Config = 'Debug',

    [string]$BuildRoot = '',
    [string]$SourceRoot = '',
    [int]$TimeoutMs = 300000
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$script:ModulePath = Join-Path $PSScriptRoot 'x86_mutation_manifest.psm1'
Import-Module $script:ModulePath -Force

if (-not $SourceRoot) { $SourceRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }
if (-not $BuildRoot -and $env:CRPC_X86_GATE_BUILD_ROOT) { $BuildRoot = $env:CRPC_X86_GATE_BUILD_ROOT }
if (-not $BuildRoot) { $BuildRoot = Join-Path $SourceRoot ('.build-x86-mutation-gate') }
if (-not (Test-Path -LiteralPath $BuildRoot)) { New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null }
$BuildRoot = (Resolve-Path -LiteralPath $BuildRoot).Path
$SourceRoot = (Resolve-Path -LiteralPath $SourceRoot).Path

# Keep every temporary file inside the repository build root (never the C-drive).
$env:TEMP = Join-Path $BuildRoot '_tmp'
$env:TMP = $env:TEMP
if (-not (Test-Path -LiteralPath $env:TEMP)) { New-Item -ItemType Directory -Path $env:TEMP -Force | Out-Null }

function Write-AsciiNoNewline([string]$Path, [string]$Text) {
    [System.IO.File]::WriteAllBytes($Path, [System.Text.Encoding]::ASCII.GetBytes($Text))
}

function Write-AsciiText([string]$Path, [string]$Text) {
    [System.IO.File]::WriteAllBytes($Path, [System.Text.Encoding]::ASCII.GetBytes($Text))
}

function Resolve-VsInstall {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        $vswhere = Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    if (-not (Test-Path -LiteralPath $vswhere)) { throw 'vswhere.exe not found; cannot locate MSVC' }
    $install = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
    if (-not $install) { throw 'No Visual Studio installation with VC x86/x64 tools' }
    return $install.Trim()
}

function Resolve-BuildTools {
    # The build tree is bootstrapped with a .cmd executed through Start-Process,
    # never with an in-session `& cmake` / `cmd /c` call. Reason (D21): MSVC
    # dependency generation prints CMake policy warnings on stderr, and Windows
    # PowerShell 5.1 turns native stderr into an ErrorRecord; under
    # $ErrorActionPreference='Stop' that aborts the script even though the tool
    # exited 0. A child process with redirected streams cannot leak that into
    # this script's error handling, and its real exit code is what decides.
    $vsInstall = Resolve-VsInstall
    $vcvars = Join-Path $vsInstall ('VC\Auxiliary\Build\vcvars' + $(if ($Arch -eq 'x86') { '32' } else { '64' }) + '.bat')
    if (-not (Test-Path -LiteralPath $vcvars)) { throw ('vcvars script missing: ' + $vcvars) }

    # Prefer the CMake/Ninja shipped with Visual Studio so the toolset is a
    # function of the VS installation, not of whatever PATH happens to hold.
    $vsCmake = Join-Path $vsInstall 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    $vsNinja = Join-Path $vsInstall 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
    $cmakePath = if (Test-Path -LiteralPath $vsCmake) { $vsCmake } else { '' }
    if (-not $cmakePath) {
        $found = Get-Command cmake -ErrorAction SilentlyContinue
        if (-not $found) { throw 'cmake not found (VS bundle or PATH)' }
        $cmakePath = $found.Source
    }
    $ninjaPath = if (Test-Path -LiteralPath $vsNinja) { $vsNinja } else { '' }
    if (-not $ninjaPath) {
        $found = Get-Command ninja -ErrorAction SilentlyContinue
        if (-not $found) { throw 'ninja not found (VS bundle or PATH)' }
        $ninjaPath = $found.Source
    }
    return [pscustomobject]@{ VsInstall = $vsInstall; VcVars = $vcvars; CMake = $cmakePath; Ninja = $ninjaPath }
}

$tools = Resolve-BuildTools
$vcvars = $tools.VcVars
$cmakeExe = $tools.CMake
$ninjaExe = $tools.Ninja

$buildDir = Join-Path $BuildRoot ('build\' + $Arch + '-' + $Config)
$buildNinja = Join-Path $buildDir 'build.ninja'
if (-not (Test-Path -LiteralPath $buildNinja)) {
    $bootstrapDir = Join-Path $BuildRoot 'bootstrap'
    if (-not (Test-Path -LiteralPath $bootstrapDir)) { New-Item -ItemType Directory -Path $bootstrapDir -Force | Out-Null }
    $configureCmd = Join-Path $bootstrapDir 'configure.cmd'
    $configureBody = @(
        '@echo off',
        ('call "' + $vcvars + '" >nul'),
        'if errorlevel 1 exit /b 1',
        ('"' + $cmakeExe + '" -S "' + $SourceRoot + '" -B "' + $buildDir + '" -G Ninja -DCMAKE_MAKE_PROGRAM="' + $ninjaExe + '"' +
            ' -DCMAKE_BUILD_TYPE=' + $Config + ' -DCRPC_WARNINGS_AS_ERRORS=ON -DCMAKE_CXX_STANDARD=17 -DCRPC_BUILD_TESTS=ON -DCRPC_BUILD_SHARED=OFF'),
        'exit /b %ERRORLEVEL%'
    ) -join "`r`n"
    Write-AsciiText $configureCmd ($configureBody + "`r`n")

    $configureOut = Join-Path $bootstrapDir 'configure.stdout.txt'
    $configureErr = Join-Path $bootstrapDir 'configure.stderr.txt'
    foreach ($p in @($configureOut, $configureErr)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
    $configureProc = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\cmd.exe') -ArgumentList @('/d', '/c', ('"' + $configureCmd + '"')) `
        -WorkingDirectory $SourceRoot -RedirectStandardOutput $configureOut -RedirectStandardError $configureErr -PassThru -WindowStyle Hidden
    $null = $configureProc.Handle
    if (-not $configureProc.WaitForExit($TimeoutMs)) {
        Stop-Process -Id $configureProc.Id -Force -ErrorAction SilentlyContinue
        throw ('CMake configure timed out after ' + $TimeoutMs + ' ms')
    }
    $configureProc.WaitForExit()
    $configureExit = $configureProc.ExitCode
    $configureProc.Dispose()
    if ($configureExit -ne 0) {
        $tail = if (Test-Path -LiteralPath $configureErr) { [System.IO.File]::ReadAllText($configureErr) } else { '' }
        $also = if (Test-Path -LiteralPath $configureOut) { [System.IO.File]::ReadAllText($configureOut) } else { '' }
        throw ('CMake configure exited ' + $configureExit + '; stderr: ' + $tail + ' stdout: ' + $also)
    }
    if (-not (Test-Path -LiteralPath $buildNinja)) { throw ('CMake configure produced no build.ninja: ' + $buildDir) }

    $buildCmd = Join-Path $bootstrapDir 'build.cmd'
    $buildBody = @(
        '@echo off',
        ('call "' + $vcvars + '" >nul'),
        'if errorlevel 1 exit /b 1',
        ('"' + $cmakeExe + '" --build "' + $buildDir + '" --target crpc crpc_test_text_encoding'),
        'exit /b %ERRORLEVEL%'
    ) -join "`r`n"
    Write-AsciiText $buildCmd ($buildBody + "`r`n")
    $buildOut = Join-Path $bootstrapDir 'build.stdout.txt'
    $buildErr = Join-Path $bootstrapDir 'build.stderr.txt'
    foreach ($p in @($buildOut, $buildErr)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
    $buildProc = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\cmd.exe') -ArgumentList @('/d', '/c', ('"' + $buildCmd + '"')) `
        -WorkingDirectory $SourceRoot -RedirectStandardOutput $buildOut -RedirectStandardError $buildErr -PassThru -WindowStyle Hidden
    $null = $buildProc.Handle
    if (-not $buildProc.WaitForExit($TimeoutMs * 10)) {
        Stop-Process -Id $buildProc.Id -Force -ErrorAction SilentlyContinue
        throw ('CMake build timed out')
    }
    $buildProc.WaitForExit()
    $bootstrapExit = $buildProc.ExitCode
    $buildProc.Dispose()
    if ($bootstrapExit -ne 0) {
        $tail = if (Test-Path -LiteralPath $buildOut) { [System.IO.File]::ReadAllText($buildOut) } else { '' }
        if ($tail.Length -gt 4000) { $tail = $tail.Substring($tail.Length - 4000) }
        throw ('CMake build exited ' + $bootstrapExit + '; tail: ' + $tail)
    }
    if (-not (Test-Path -LiteralPath $buildNinja)) { throw ('CMake build tree missing after bootstrap: ' + $buildDir) }
}

$cmake = Get-Command $cmakeExe -ErrorAction SilentlyContinue
$ninja = Get-Command $ninjaExe -ErrorAction SilentlyContinue
if (-not $ninja) { throw ('ninja unavailable at ' + $ninjaExe) }

$cacheFile = Join-Path $buildDir 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cacheFile)) { throw ('CMakeCache.txt missing: ' + $cacheFile) }
function Get-CacheVar([string]$Name) {
    $hit = Select-String -LiteralPath $cacheFile -Pattern ('^' + [regex]::Escape($Name) + ':FILEPATH=') | Select-Object -First 1
    if (-not $hit) { throw ('Cache var not found: ' + $Name) }
    return (($hit.Line -split '=', 2)[1]).Trim()
}
$clExe = Get-CacheVar 'CMAKE_CXX_COMPILER'
$libExe = Get-CacheVar 'CMAKE_AR'
$linkExe = Get-CacheVar 'CMAKE_LINKER'
foreach ($tool in @($clExe, $libExe, $linkExe)) {
    if (-not (Test-Path -LiteralPath $tool)) { throw ('Toolchain path invalid: ' + $tool) }
}

# Same D21 reasoning as the bootstrap: the command query runs as a child with
# redirected streams so a stderr warning cannot become a terminating error.
$commandsDir = Join-Path $BuildRoot 'bootstrap'
if (-not (Test-Path -LiteralPath $commandsDir)) { New-Item -ItemType Directory -Path $commandsDir -Force | Out-Null }
$commandsOut = Join-Path $commandsDir 'ninja-commands.stdout.txt'
$commandsErr = Join-Path $commandsDir 'ninja-commands.stderr.txt'
foreach ($p in @($commandsOut, $commandsErr)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
$commandsProc = Start-Process -FilePath $ninjaExe -ArgumentList @('-C', $buildDir, '-t', 'commands', 'crpc', 'crpc_test_text_encoding') `
    -RedirectStandardOutput $commandsOut -RedirectStandardError $commandsErr -PassThru -WindowStyle Hidden
$null = $commandsProc.Handle
if (-not $commandsProc.WaitForExit(120000)) {
    Stop-Process -Id $commandsProc.Id -Force -ErrorAction SilentlyContinue
    throw 'ninja -t commands timed out'
}
$commandsProc.WaitForExit()
$commandsExit = $commandsProc.ExitCode
$commandsProc.Dispose()
if ($commandsExit -ne 0) {
    $tail = if (Test-Path -LiteralPath $commandsErr) { [System.IO.File]::ReadAllText($commandsErr) } else { '' }
    throw ('ninja -t commands exited ' + $commandsExit + '; stderr: ' + $tail)
}
$ninjaCommands = @(([System.IO.File]::ReadAllText($commandsOut)) -split "`r?`n" | Where-Object { $_.Length -gt 0 })

function Get-UniqueCompileCommand([string]$SourceSuffix) {
    $pattern = '(?i)\s-c\s+' + [regex]::Escape($SourceSuffix) + '\s*$'
    $hits = @($ninjaCommands | Where-Object { $_ -match $pattern })
    if ($hits.Count -ne 1) { throw ('Expected exactly one compile command for ' + $SourceSuffix + '; found ' + $hits.Count) }
    return [string]$hits[0]
}

$ProductSource = Join-Path $SourceRoot 'src\text\charset.cpp'
$WrapperSourceBase = Join-Path $SourceRoot 'tests\test_text_encoding.cpp'
$productCompileBase = Get-UniqueCompileCommand $ProductSource
$wrapperCompileBase = Get-UniqueCompileCommand $WrapperSourceBase

# One final link command: the unique CMake link for the test executable.
$linkHits = @($ninjaCommands | Where-Object { $_ -match 'vs_link_exe' -and $_ -match 'crpc_test_text_encoding\.exe' })
if ($linkHits.Count -ne 1) { throw ('Expected exactly one link command; found ' + $linkHits.Count) }
$linkBase = [string]$linkHits[0]

$script:Phases = New-Object System.Collections.Generic.List[object]
function Invoke-Phase([string]$Name, [string]$CommandLine, [string]$WorkDir) {
    $phaseDir = Join-Path $BuildRoot 'phases'
    if (-not (Test-Path -LiteralPath $phaseDir)) { New-Item -ItemType Directory -Path $phaseDir -Force | Out-Null }
    $scriptPath = Join-Path $phaseDir ($Name + '.cmd')
    $outPath = Join-Path $phaseDir ($Name + '.stdout.txt')
    $errPath = Join-Path $phaseDir ($Name + '.stderr.txt')
    $body = @(
        '@echo off',
        ('call "' + $vcvars + '" >nul'),
        'if errorlevel 1 exit /b 1',
        $CommandLine,
        'exit /b %ERRORLEVEL%'
    ) -join "`r`n"
    Write-AsciiText $scriptPath ($body + "`r`n")
    foreach ($p in @($outPath, $errPath)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
    $proc = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\cmd.exe') -ArgumentList @('/d', '/c', ('"' + $scriptPath + '"')) `
        -WorkingDirectory $WorkDir -RedirectStandardOutput $outPath -RedirectStandardError $errPath -PassThru -WindowStyle Hidden
    $null = $proc.Handle
    if (-not $proc.WaitForExit($TimeoutMs)) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        throw ('Phase ' + $Name + ' timed out after ' + $TimeoutMs + ' ms')
    }
    $proc.WaitForExit()
    $exit = $proc.ExitCode
    $proc.Dispose()
    $script:Phases.Add([pscustomobject]@{ Name = $Name; ExitCode = $exit; Stdout = $outPath; Stderr = $errPath })
    if ($exit -ne 0) {
        $tail = if (Test-Path -LiteralPath $errPath) { [System.IO.File]::ReadAllText($errPath) } else { '' }
        throw ('Phase ' + $Name + ' exited ' + $exit + '; stderr: ' + $tail)
    }
}

function Get-DecoratedAnchorFromObject([string]$ObjectPath) {
    # The /INCLUDE probe must name the exact decorated public symbol, so it is
    # read out of the object's own symbol strings instead of being guessed for a
    # particular toolset. `?codec_to_utf8@` cannot match `codec_to_utf8_stateful`
    # because the latter has `_` where the pattern requires `@`.
    $bytes = [System.IO.File]::ReadAllBytes($ObjectPath)
    $latin1 = [System.Text.Encoding]::GetEncoding(28591)
    $text = $latin1.GetString($bytes)
    $needle = '?codec_to_utf8@'
    $found = New-Object System.Collections.Generic.List[string]
    $index = 0
    while ($true) {
        $at = $text.IndexOf($needle, $index, [System.StringComparison]::Ordinal)
        if ($at -lt 0) { break }
        $end = $at
        while ($end -lt $text.Length) {
            $code = [int][char]$text[$end]
            if ($code -lt 0x21 -or $code -gt 0x7E) { break }
            $end++
        }
        if ($end -gt $at) {
            $candidate = $text.Substring($at, $end - $at)
            # Object symbol tables also hold the COMDAT companion
            # (`...@@Z$1`); it is not a linkable public definition, so only the
            # unsuffixed spelling is a candidate.
            if ($candidate -match '\$\d+$') { $index = $at + $needle.Length; continue }
            if ($candidate -notmatch 'codec_to_utf8_stateful' -and -not $found.Contains($candidate)) { $found.Add($candidate) }
        }
        $index = $at + $needle.Length
    }
    if ($found.Count -ne 1) {
        throw ('Expected exactly one decorated codec_to_utf8 symbol in the object; found ' + $found.Count + ': ' + ($found -join ' | '))
    }
    return $found[0]
}

function Get-MapAnchorRow([string]$MapPath, [string]$ExpectedModule) {
    $section = Get-X86MutationMapSection -MapPath $MapPath
    $hits = New-Object System.Collections.Generic.List[string]
    $rows = @($section.Lines[$section.Start..$section.End])
    foreach ($line in $rows) {
        if ($line -notmatch '^\s*[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}\s') { continue }
        $tokens = @($line.Trim() -split '\s+')
        if ($tokens.Length -lt 5) { continue }
        $symbol = $tokens[1]
        if ($symbol -notmatch '^\?codec_to_utf8@') { continue }
        if ($symbol -match 'codec_to_utf8_stateful') { continue }
        $module = $tokens[$tokens.Length - 1]
        $flags = @($tokens[3..($tokens.Length - 2)])
        if (-not ($flags -ccontains 'f')) { continue }
        if ($module -cne $ExpectedModule) { throw ('codec_to_utf8 module ' + $module + ' != derived ' + $ExpectedModule) }
        $hits.Add($symbol)
    }
    if ($hits.Count -ne 1) {
        throw ('Expected exactly one public codec_to_utf8 definition for ' + $ExpectedModule + '; found ' + $hits.Count)
    }
    return $hits[0]
}

function ConvertTo-Quoted([string]$Path) { return ('"' + $Path + '"') }

function Build-State([string]$StateValue) {
    $mutant = ($StateValue -eq 'mutant')
    $dir = Join-Path $BuildRoot ('mutation\' + $StateValue)
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    New-Item -ItemType Directory -Path $dir -Force | Out-Null

    $readyPath = Join-Path $dir 'provenance.meta.txt'
    $sourcePath = Join-Path $dir 'charset.cpp'
    $objectPath = Join-Path $dir 'charset.obj'
    $archivePath = Join-Path $dir ('crpc-' + $StateValue + '.lib')
    $wrapperSource = Join-Path $dir 'wrapper.cpp'
    $wrapperObject = Join-Path $dir 'wrapper.obj'
    $exePath = Join-Path $dir ('product-' + $StateValue + '-wrapped.exe')
    $mapPath = Join-Path $dir ('product-' + $StateValue + '-wrapped.map')
    $productCmdPath = Join-Path $dir 'product-compile.txt'
    $wrapperCmdPath = Join-Path $dir 'wrapper-compile.txt'
    $linkCmdPath = Join-Path $dir 'link.txt'

    # Controlled source snapshot.
    #
    # D22: the snapshot is produced by BYTE operations only. The previous
    # ReadAllText + ASCII write silently replaced every non-ASCII byte with '?'
    # (charset.cpp holds UTF-8 comments), so the snapshot was 81984 B while the
    # source was 82001 B. restored-control now copies bytes verbatim; the mutant
    # rewrites UTF-8 text and then proves the rewrite is lossless by reversing
    # the substitution and requiring byte equality with the source.
    #
    # Mutation anchor: the two `std::to_string(offset)` error-message sites.
    $sourceFile = Join-Path $SourceRoot 'src\text\charset.cpp'
    if (-not (Test-Path -LiteralPath $sourceFile)) { throw ('source missing: ' + $sourceFile) }
    $sourceBytes = [System.IO.File]::ReadAllBytes($sourceFile)
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    if ($mutant) {
        $srcText = $utf8NoBom.GetString($sourceBytes)
        $anchor = '" at offset " + std::to_string(offset)'
        $hits = @([regex]::Matches($srcText, [regex]::Escape($anchor)))
        if ($hits.Count -ne 2) { throw ('Mutation anchor count ' + $hits.Count + ' != 2') }
        $replacement = '" at offset " + std::to_string(offset + 1)'
        $mutatedText = $srcText.Replace($anchor, $replacement)
        if ($mutatedText -ceq $srcText) { throw 'Mutation replacement had no effect' }
        if (@([regex]::Matches($mutatedText, 'std::to_string\(offset \+ 1\)')).Count -ne 2) {
            throw 'Mutant source does not contain exactly two offset+1 sites'
        }
        $mutatedBytes = $utf8NoBom.GetBytes($mutatedText)
        # Losslessness proof: reverse only the documented substitution and the
        # bytes must be identical to the source. Any lossy decode/encode (the
        # D22 defect) fails this immediately because `?` cannot be reversed.
        $revertedText = $mutatedText.Replace($replacement, $anchor)
        $revertedBytes = $utf8NoBom.GetBytes($revertedText)
        if ($revertedBytes.Length -ne $sourceBytes.Length) {
            throw ('Snapshot encoding is lossy: reverted length ' + $revertedBytes.Length + ' != source ' + $sourceBytes.Length)
        }
        for ($bi = 0; $bi -lt $sourceBytes.Length; $bi++) {
            if ($revertedBytes[$bi] -ne $sourceBytes[$bi]) {
                throw ('Snapshot encoding is lossy at offset ' + $bi + ': ' + $revertedBytes[$bi] + ' != ' + $sourceBytes[$bi])
            }
        }
        [System.IO.File]::WriteAllBytes($sourcePath, $mutatedBytes)
    } else {
        [System.IO.File]::WriteAllBytes($sourcePath, $sourceBytes)
    }

    # D15: the snapshot hash is recorded BEFORE compilation and must be
    # unchanged after compilation. The manifest reuses this pre-compile value
    # and it is re-verified once more immediately before the manifest is
    # published, so a post-compile edit cannot be laundered into the manifest.
    $sourceHashPreCompile = Get-X86MutationFileHash -Path $sourcePath

    # Product compile: the unique CMake command with only the input/output paths
    # redirected to this state directory.
    $productCompile = $productCompileBase
    $productCompile = $productCompile -replace [regex]::Escape('-c ' + $sourceFile), ('-c ' + (ConvertTo-Quoted $sourcePath))
    $productCompile = $productCompile -replace [regex]::Escape('/FoCMakeFiles\crpc.dir\src\text\charset.cpp.obj'), ('/Fo' + (ConvertTo-Quoted $objectPath))
    $productCompile = $productCompile -replace [regex]::Escape('/FdCMakeFiles\crpc.dir\crpc.pdb'), ('/Fd' + (ConvertTo-Quoted (Join-Path $dir 'charset.pdb')))
    # The snapshot lives outside src\text, so the quoted includes it resolves
    # relative to its own directory (codepages_table.inc and friends) need the
    # original source directory on the include path.
    $productCompile = $productCompile -replace ' /TP ', (' /TP /I' + (ConvertTo-Quoted (Split-Path -Parent $sourceFile)) + ' ')
    # D17: /W4 /WX are judged per token. A substring test accepts `/WX-`, which
    # MSVC reads as "disable warnings-as-errors"; the compile command would then
    # not be a warning-gated build at all. Split on whitespace, strip an
    # optional ,-quoted/,-unquoted target (`/Fo"..."`), and require an exact
    # `/W4` and `/WX` token with no trailing `-`/`+` modifier.
    function Test-WarningGateTokens([string]$CommandLine, [string]$Label) {
        # D17 + D23: exact bare tokens only. MSVC strips matched quotes, so an
        # added `"/WX-"` / `'/WX-'` is the same flag as `/WX-` while a raw
        # whitespace split would keep the quotes attached and never match it;
        # `@file` would hide the real flags in a response file. Normalise the
        # quotes away first (MSVC semantics) and fail closed on any `@` token.
        $normalized = $CommandLine.Replace('"', '').Replace("'", '')
        $tokens = @($normalized -split '\s+' | Where-Object { $_.Length -gt 0 })
        foreach ($token in $tokens) {
            if ($token -cmatch '^@') {
                throw ($Label + ' uses response file token ' + $token + ' whose contents cannot be verified')
            }
        }
        # cl.exe flags are case-insensitive (`/wx-` == `/WX-`), so the flag
        # tokens are compared upper-cased; comparing case-sensitively let a
        # lower-case modifier slip past while the real `/WX` satisfied the count.
        $flagTokens = @($tokens | ForEach-Object { $_.ToUpperInvariant() })
        foreach ($flag in @('/W4', '/WX')) {
            $exact = 0
            foreach ($token in $flagTokens) {
                if ($token -ceq $flag) { $exact++ }
            }
            if ($exact -ne 1) { throw ($Label + ' must contain exactly one exact ' + $flag + ' token; found ' + $exact) }
        }
        foreach ($token in $flagTokens) {
            if ($token -cmatch '^/W[0-9]$' -and $token -cne '/W4') { throw ($Label + ' uses ' + $token + ' instead of /W4') }
            if ($token -cmatch '^/W[XAE]$' -or $token -cmatch '^/W[XAE][-+]') {
                if ($token -cne '/WX') { throw ($Label + ' uses modifier ' + $token + ' which disables/alters the warning gate') }
            }
        }
    }
    if ($productCompile -cnotmatch [regex]::Escape($sourcePath)) { throw 'Product compile command does not name the derived source' }
    if ($productCompile -cnotmatch [regex]::Escape(('/Fo' + (ConvertTo-Quoted $objectPath)))) { throw 'Product compile command does not name the derived object' }
    Test-WarningGateTokens $productCompile 'Product compile command'
    Write-AsciiNoNewline $productCmdPath $productCompile
    Invoke-Phase ($StateValue + '-compile-product') $productCompile $buildDir
    if (-not (Test-Path -LiteralPath $objectPath)) { throw ('Product compile produced no object: ' + $objectPath) }

    # D15: the snapshot must still hash to its pre-compile value. A source edit
    # during compilation would make the object and the recorded hash describe
    # different bytes, which is exactly the laundering path the audit found.
    $sourceHashPostCompile = Get-X86MutationFileHash -Path $sourcePath
    if ($sourceHashPostCompile -cne $sourceHashPreCompile) {
        throw ('Source snapshot changed across compilation: ' + $sourceHashPreCompile + ' -> ' + $sourceHashPostCompile)
    }

    $objectHash = Get-X86MutationFileHash -Path $objectPath

    # Archive from the working directory with the relative member name so the
    # LIB member table records exactly `charset.obj`.
    $memberName = Split-Path -Leaf $objectPath
    $archiveCommand = 'cd /d ' + (ConvertTo-Quoted $dir) + ' && ' + (ConvertTo-Quoted $libExe) + ' /nologo /machine:X86 /out:' + (ConvertTo-Quoted $archivePath) + ' ' + $memberName
    Invoke-Phase ($StateValue + '-archive') $archiveCommand $dir

    $listOut = Join-Path $dir 'lib-list.txt'
    $listErr = Join-Path $dir 'lib-list.err.txt'
    foreach ($p in @($listOut, $listErr)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
    $listProc = Start-Process -FilePath $libExe -ArgumentList @('/nologo', '/list', (ConvertTo-Quoted $archivePath)) -WorkingDirectory $dir `
        -RedirectStandardOutput $listOut -RedirectStandardError $listErr -PassThru -WindowStyle Hidden
    $null = $listProc.Handle
    if (-not $listProc.WaitForExit(60000)) { Stop-Process -Id $listProc.Id -Force -ErrorAction SilentlyContinue; throw 'lib /list timed out' }
    $listProc.WaitForExit()
    $listExit = $listProc.ExitCode
    $listProc.Dispose()
    if ($listExit -ne 0) { throw ('lib /list exited ' + $listExit) }
    $members = @(([System.IO.File]::ReadAllText($listOut)) -split "`r?`n" | Where-Object { $_.Trim().Length -gt 0 } | ForEach-Object { $_.Trim() })
    if ($members.Count -ne 1 -or $members[0] -cne $memberName) {
        throw ('Archive members [' + ($members -join ',') + '] != exactly [' + $memberName + ']')
    }

    $archiveHashBefore = Get-X86MutationFileHash -Path $archivePath

    # Extract the member through LIB and bind its bytes to the compiled object.
    $extractedPath = Join-Path $dir 'extracted.obj'
    if (Test-Path -LiteralPath $extractedPath) { Remove-Item -LiteralPath $extractedPath -Force }
    $extractOut = Join-Path $dir 'lib-extract.txt'
    $extractErr = Join-Path $dir 'lib-extract.err.txt'
    $extractProc = Start-Process -FilePath $libExe -ArgumentList @('/nologo', (ConvertTo-Quoted $archivePath), ('/extract:' + $memberName), ('/out:' + (ConvertTo-Quoted $extractedPath))) `
        -WorkingDirectory $dir -RedirectStandardOutput $extractOut -RedirectStandardError $extractErr -PassThru -WindowStyle Hidden
    $null = $extractProc.Handle
    if (-not $extractProc.WaitForExit(60000)) { Stop-Process -Id $extractProc.Id -Force -ErrorAction SilentlyContinue; throw 'lib /extract timed out' }
    $extractProc.WaitForExit()
    $extractExit = $extractProc.ExitCode
    $extractProc.Dispose()
    if ($extractExit -ne 0) { throw ('lib /extract exited ' + $extractExit) }
    if (-not (Test-Path -LiteralPath $extractedPath)) { throw 'Member extraction produced no file' }
    $extractedHash = Get-X86MutationFileHash -Path $extractedPath
    if ($extractedHash -cne $objectHash) {
        throw ('Extracted member hash ' + $extractedHash + ' != object hash ' + $objectHash)
    }

    # Guarded wrapper: the product stub source, compiled by the unique CMake
    # test command with /I pointing at the stub directory so its
    # `../../support/seh_guard.hpp` include resolves.
    $stubSource = Join-Path $SourceRoot 'tests\support\x86_mutation_gate\gate_stub.cpp'
    if (-not (Test-Path -LiteralPath $stubSource)) { throw ('Guarded stub source missing: ' + $stubSource) }
    [System.IO.File]::WriteAllBytes($wrapperSource, [System.IO.File]::ReadAllBytes($stubSource))
    $stubDir = Split-Path -Parent $stubSource

    $wrapperCompile = $wrapperCompileBase
    $wrapperCompile = $wrapperCompile -replace [regex]::Escape('-c ' + (Join-Path $SourceRoot 'tests\test_text_encoding.cpp')), ('-c ' + (ConvertTo-Quoted $wrapperSource))
    $wrapperCompile = $wrapperCompile -replace [regex]::Escape('/Fotests\CMakeFiles\crpc_test_text_encoding.dir\test_text_encoding.cpp.obj'), ('/Fo' + (ConvertTo-Quoted $wrapperObject))
    $wrapperCompile = $wrapperCompile -replace [regex]::Escape('/Fdtests\CMakeFiles\crpc_test_text_encoding.dir\'), ('/Fd' + (ConvertTo-Quoted (Join-Path $dir 'wrapper.pdb')))
    $wrapperCompile = $wrapperCompile -replace ' /TP ', (' /TP /I' + (ConvertTo-Quoted $stubDir) + ' ')
    if ($wrapperCompile -cnotmatch [regex]::Escape($wrapperSource)) { throw 'Wrapper compile command does not name the derived source' }
    if ($wrapperCompile -cnotmatch [regex]::Escape(('/Fo' + (ConvertTo-Quoted $wrapperObject)))) { throw 'Wrapper compile command does not name the derived object' }
    Test-WarningGateTokens $wrapperCompile 'Wrapper compile command'
    Write-AsciiNoNewline $wrapperCmdPath $wrapperCompile
    Invoke-Phase ($StateValue + '-compile-wrapper') $wrapperCompile $buildDir
    if (-not (Test-Path -LiteralPath $wrapperObject)) { throw ('Wrapper compile produced no object: ' + $wrapperObject) }

    $anchorProbe = Get-DecoratedAnchorFromObject -ObjectPath $objectPath

    # Final link: the unique CMake link with the wrapper object, this state's
    # archive (listed before the pristine crpc.lib so its members win), unique
    # /OUT and /MAP, and an /INCLUDE probe for the anchor.
    # The CMake cache spells the toolchain with forward slashes while the
    # generated command uses backslashes, and a VS-bundled CMake writes the
    # link.exe path in 8.3 short form (`PROGRA~2\MICROS~2\...`). Both spellings
    # must resolve to the same file, so the comparison is done on the resolved
    # on-disk path, never on the raw text.
    $linkInner = $linkBase
    $linkMatch = [regex]::Match($linkInner, '"([^"]*link\.exe)"', [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
    if (-not $linkMatch.Success) {
        $linkMatch = [regex]::Match($linkInner, '(\S*link\.exe)', [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
    }
    if (-not $linkMatch.Success) { throw 'Link command does not contain a link.exe invocation' }
    $commandLinkExe = $linkMatch.Groups[1].Value
    if (-not (Test-Path -LiteralPath $commandLinkExe)) { throw ('Link command names a link.exe that does not exist: ' + $commandLinkExe) }
    $resolvedCommandTool = (Get-Item -LiteralPath $commandLinkExe).FullName
    $resolvedCacheTool = (Get-Item -LiteralPath $linkExe).FullName
    if (-not [string]::Equals($resolvedCommandTool, $resolvedCacheTool, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw ('Link command names ' + $resolvedCommandTool + ' but the cache linker is ' + $resolvedCacheTool)
    }
    $linkCommand = $linkInner.Substring($linkMatch.Groups[1].Index)
    $linkCommand = $linkCommand -replace [regex]::Escape('tests\CMakeFiles\crpc_test_text_encoding.dir\test_text_encoding.cpp.obj'), (ConvertTo-Quoted $wrapperObject)
    $linkCommand = $linkCommand -replace [regex]::Escape('/out:crpc_test_text_encoding.exe'), ('/out:' + (ConvertTo-Quoted $exePath))
    $linkCommand = $linkCommand -replace [regex]::Escape('/implib:tests\crpc_test_text_encoding.lib'), ('/implib:' + (ConvertTo-Quoted (Join-Path $dir ('product-' + $StateValue + '-wrapped.lib'))))
    $linkCommand = $linkCommand -replace [regex]::Escape('/pdb:crpc_test_text_encoding.pdb'), ('/pdb:' + (ConvertTo-Quoted (Join-Path $dir ('product-' + $StateValue + '-wrapped.pdb'))))
    $linkCommand = $linkCommand -replace '/INCREMENTAL ', '/INCREMENTAL:NO '
    $linkCommand = $linkCommand -replace [regex]::Escape('/machine:X86'), ('/machine:X86 /MAP:' + (ConvertTo-Quoted $mapPath))
    $linkCommand = $linkCommand -replace ' crpc\.lib ', (' ' + (ConvertTo-Quoted $archivePath) + ' crpc.lib ')
    $linkCommand = $linkCommand -replace '&& cd \."?\s*$', ''
    $linkCommand = $linkCommand + ' /INCLUDE:' + $anchorProbe
    if ($linkCommand -cnotmatch [regex]::Escape($wrapperObject)) { throw 'Link command does not consume the derived wrapper object' }
    if ($linkCommand -cnotmatch [regex]::Escape($archivePath)) { throw 'Link command does not consume the derived archive' }
    if ([regex]::Matches($linkCommand, '(?i)/OUT:').Count -ne 1) { throw 'Link command does not have exactly one /OUT' }
    if ([regex]::Matches($linkCommand, '(?i)/MAP:').Count -ne 1) { throw 'Link command does not have exactly one /MAP' }
    if ([regex]::Matches($linkCommand, '(?i)/INCLUDE:').Count -ne 1) { throw 'Link command does not have exactly one /INCLUDE probe' }
    Write-AsciiNoNewline $linkCmdPath $linkCommand

    Invoke-Phase ($StateValue + '-final-link') $linkCommand $buildDir
    if (-not (Test-Path -LiteralPath $exePath)) { throw ('Link produced no EXE: ' + $exePath) }
    if (-not (Test-Path -LiteralPath $mapPath)) { throw ('Link produced no MAP: ' + $mapPath) }
    if ((Get-Item -LiteralPath $exePath).Length -le 0) { throw 'Link produced an empty EXE' }
    if ((Get-Item -LiteralPath $mapPath).Length -le 0) { throw 'Link produced an empty MAP' }

    # Archive must be byte-identical across the link.
    $archiveHashAfter = Get-X86MutationFileHash -Path $archivePath
    if ($archiveHashBefore -cne $archiveHashAfter) {
        throw ('Archive changed during link: ' + $archiveHashBefore + ' -> ' + $archiveHashAfter)
    }

    # R3: module identity is the archive *stem*, never the `.lib` file name.
    $archiveStem = [System.IO.Path]::GetFileNameWithoutExtension($archivePath)
    $expectedModule = $archiveStem + ':' + $memberName
    $anchorSymbol = Get-MapAnchorRow -MapPath $mapPath -ExpectedModule $expectedModule

    $exeHash = Get-X86MutationFileHash -Path $exePath
    $mapHash = Get-X86MutationFileHash -Path $mapPath
    $exeSize = (Get-Item -LiteralPath $exePath).Length

    # D15 (final re-check): the manifest records the PRE-compile snapshot hash,
    # and the snapshot is hashed once more here so an edit during the remaining
    # phases cannot be laundered into the ready manifest.
    $sourceHashFinal = Get-X86MutationFileHash -Path $sourcePath
    if ($sourceHashFinal -cne $sourceHashPreCompile) {
        throw ('Source snapshot changed after compilation: ' + $sourceHashPreCompile + ' -> ' + $sourceHashFinal)
    }

    $fields = [ordered]@{
        MAGIC                      = 'CRPC-X86-MUTATION-PROVENANCE'
        VERSION                    = '1'
        STATE                      = $StateValue
        ARCH                       = 'x86'
        CONFIG                     = 'Debug'
        TEST_ID                    = 'crpc_test_text_encoding'
        SOURCE_ID                  = 'src/text/charset.cpp'
        SOURCE_SHA256              = $sourceHashPreCompile
        SOURCE_COMPILE_CMD_SHA256  = Get-X86MutationFileHash -Path $productCmdPath
        OBJECT_SHA256              = $objectHash
        ARCHIVE_SHA256             = $archiveHashAfter
        ARCHIVE_MEMBER_NAME        = $memberName
        MEMBER_SHA256              = $extractedHash
        WRAPPER_SOURCE_SHA256      = Get-X86MutationFileHash -Path $wrapperSource
        WRAPPER_COMPILE_CMD_SHA256 = Get-X86MutationFileHash -Path $wrapperCmdPath
        WRAPPER_OBJECT_SHA256      = Get-X86MutationFileHash -Path $wrapperObject
        LINK_CMD_SHA256            = Get-X86MutationFileHash -Path $linkCmdPath
        MAP_SHA256                 = $mapHash
        MAP_ANCHOR_SYMBOL          = $anchorSymbol
        EXE_SHA256                 = $exeHash
        EXE_SIZE                   = [string]$exeSize
    }

    # M.ARCHIVE_SHA256 = A, and A == B was asserted above.
    if ($fields.ARCHIVE_SHA256 -cne $archiveHashBefore) { throw 'Manifest archive hash is not the pre-link hash A' }
    Write-X86MutationManifest -Fields $fields -ReadyPath $readyPath

    Write-Host ('BUILD_STATE_READY=' + $StateValue + ' manifest=' + $readyPath + ' layout=A anchor=' + $anchorSymbol)

    return [pscustomobject]@{
        State        = $StateValue
        Dir          = $dir
        ManifestPath = $readyPath
        Archive      = $archivePath
        Object       = $objectPath
        Exe          = $exePath
        Map          = $mapPath
        Anchor       = $anchorSymbol
        ArchiveHashA = $archiveHashBefore
        ArchiveHashB = $archiveHashAfter
    }
}

$states = if ($State -eq 'both') { @('mutant', 'restored-control') } else { @($State) }
$results = @()
foreach ($stateValue in $states) {
    $results += Build-State $stateValue
}

$summaryPath = Join-Path $BuildRoot 'mutation\build-chain.meta.txt'
$lines = @(
    ('ARCH=' + $Arch),
    ('CONFIG=' + $Config),
    ('PHASE_COUNT=' + $script:Phases.Count),
    ('STATE_COUNT=' + $results.Count)
)
foreach ($result in $results) {
    $lines += ('STATE=' + $result.State + ' MANIFEST=' + $result.ManifestPath + ' ARCHIVE_A=' + $result.ArchiveHashA + ' ARCHIVE_B=' + $result.ArchiveHashB)
}
Write-AsciiText $summaryPath (($lines -join "`n") + "`n")

$results
exit 0
