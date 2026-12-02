# x86 Mutation Provenance Gate -- executable contract matrix (audit-owned red tests).
#
# Owner: audit role. The execution role MAY NOT edit, weaken, skip or rename this
# file. The executor makes it pass by implementing scripts/ci/.
#
# Why the negatives are real (the anti-fake-green design):
#   * A *baseline* case runs first over REAL artifacts built here: real source,
#     real object, real single-member archive, real guarded stub link, real map.
#     Its manifest holds real hashes and MUST be accepted and MUST launch the
#     guarded stub (marker observed).
#   * Every negative differs from that baseline in exactly ONE field/byte/row,
#     so its pre-launch rejection is attributable to that difference. Where a
#     hash would otherwise mask the change (map content, link command text) the
#     manifest hash is recomputed, so the rejection can only come from parsing
#     and cross-checking, never from a stale hash.
#   * If the baseline does not launch the stub, every negative is BLOCKED, never
#     PASS, and the suite exits 2. A gate that rejects everything therefore
#     cannot produce a green suite.
#
# Pinned runner contract (the executor must implement exactly this; changing it
# invalidates the suite):
#   powershell -File <runner> -ManifestPath <manifest> -BuildRoot <root> [-TimeoutMs <ms>]
#   exit 0  => accepted, guarded stub launched
#   nonzero => rejected before launch (or propagated child exit code)
#   Artifacts are derived from BuildRoot + manifest STATE:
#     <root>\mutation\<STATE>\charset.cpp
#     <root>\mutation\<STATE>\charset.obj
#     <root>\mutation\<STATE>\crpc-<STATE>.lib
#     <root>\mutation\<STATE>\wrapper.cpp
#     <root>\mutation\<STATE>\wrapper.obj
#     <root>\mutation\<STATE>\product-<STATE>-wrapped.exe
#     <root>\mutation\<STATE>\product-<STATE>-wrapped.map
#     <root>\mutation\<STATE>\product-compile.txt
#     <root>\mutation\<STATE>\wrapper-compile.txt
#     <root>\mutation\<STATE>\link.txt
#     <root>\mutation\<STATE>\provenance.meta.txt
#   Command records are the exact single-line command bytes (no trailing LF).
#
# P-red (selector `pred`) is a separate control against the legacy temporary
# runner that actually launches its product EXE. It is copied into its own folder
# so its `$PSScriptRoot\mutation\<state>` layout is isolated from the fixture.
#
# Usage:
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File contract_tests.ps1 `
#     -RunnerPath scripts\ci\run_x86_mutation.ps1 `
#     -BuildRoot F:\crpc\.build-x86-mutation-gate -SourceRoot F:\crpc `
#     -State restored-control [-MutationSelector all|baseline|parser|provenance|map|pred]
#
# Exit codes: 0 green, 1 red, 2 baseline blocked.

param(
    [Parameter(Mandatory = $true)][string]$RunnerPath,
    [string]$BuildRoot = 'F:\crpc\.build-x86-mutation-gate',
    [string]$SourceRoot = 'F:\crpc',
    [ValidateSet('mutant', 'restored-control')][string]$State = 'restored-control',
    [ValidateSet('all', 'baseline', 'parser', 'provenance', 'map', 'pred')]
    [string]$MutationSelector = 'all',
    [string]$LegacyRunnerPath = '',
    [int]$RunnerTimeoutMs = 180000,
    [int]$BuildTimeoutMs = 300000,
    [string]$EvidenceDir = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------------------
# Guard rails: never use a C-drive path, never run a bare executable.
# ---------------------------------------------------------------------------
foreach ($p in @($BuildRoot, $SourceRoot, $RunnerPath, $EvidenceDir)) {
    if ($p -ne '' -and $p -match '^[A-Za-z]:') {
        if ($p.Substring(0, 1) -match '[Cc]') { throw "Refusing C-drive path: $p (AGENTS.md)" }
    }
}
if (-not (Test-Path -LiteralPath $BuildRoot)) { New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null }
$env:TEMP = Join-Path $BuildRoot '_tmp'
$env:TMP = $env:TEMP
if (-not (Test-Path -LiteralPath $env:TEMP)) { New-Item -ItemType Directory -Path $env:TEMP -Force | Out-Null }

# The contract suite owns its own build root so it never collides with a real
# mutation-chain build in the same tree.
$ContractRoot = Join-Path $BuildRoot 'contract-root'
if (-not (Test-Path -LiteralPath $ContractRoot)) { New-Item -ItemType Directory -Path $ContractRoot -Force | Out-Null }
if ($EvidenceDir -eq '') { $EvidenceDir = Join-Path $BuildRoot 'contract-evidence' }
if (-not (Test-Path -LiteralPath $EvidenceDir)) { New-Item -ItemType Directory -Path $EvidenceDir -Force | Out-Null }

$stubSource = Join-Path $SourceRoot 'tests\support\x86_mutation_gate\runner_stub.cpp'
$MarkerName = 'stub-launch-marker.txt'

# Provisional caps from the approved design; the canonical maximum is far
# smaller, so these can only ever be exercised as reject cases (see W5 note).
$FileCapBytes = 4096
$LineCapBytes = 256

$Ascii = New-Object System.Text.ASCIIEncoding
$Latin1 = [System.Text.Encoding]::GetEncoding(28591)

function Get-Sha256Bytes([byte[]]$Bytes) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($sha.ComputeHash($Bytes))).Replace('-', '').ToLowerInvariant() }
    finally { $sha.Dispose() }
}
function Get-Sha256File([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function New-Dir([string]$Path) { if (-not (Test-Path -LiteralPath $Path)) { New-Item -ItemType Directory -Path $Path -Force | Out-Null } }
function Write-TextNoNewline([string]$Path, [string]$Text) { [System.IO.File]::WriteAllText($Path, $Text, $Ascii) }
function Write-AsciiBytes([string]$Path, [byte[]]$Bytes) { [System.IO.File]::WriteAllBytes($Path, $Bytes) }
function Write-AsciiText([string]$Path, [string]$Text) { [System.IO.File]::WriteAllBytes($Path, $Ascii.GetBytes($Text)) }

# ---------------------------------------------------------------------------
# Bounded, redirected process invocation (never bare).
#
# Two Windows PowerShell 5.1 traps are handled explicitly:
#   * WaitForExit(ms) returns before the redirected writers are flushed, so the
#     log files stay locked and File.ReadAllText throws. A second no-arg
#     WaitForExit() plus a shared-mode reader fixes it.
#   * $proc.ExitCode can be null/empty once the Process object is closed, so the
#     real exit code is read with GetExitCodeProcess through a duplicated handle.
# ---------------------------------------------------------------------------
if (-not ('CrpcContractNative' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CrpcContractNative {
    [DllImport("kernel32.dll", SetLastError = true)] public static extern IntPtr GetCurrentProcess();
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool DuplicateHandle(IntPtr srcProc, IntPtr srcHandle, IntPtr dstProc, out IntPtr dstHandle, uint access, bool inherit, uint options);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool GetExitCodeProcess(IntPtr process, out uint code);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool CloseHandle(IntPtr handle);
    public static IntPtr Duplicate(IntPtr handle) {
        IntPtr copy; IntPtr self = GetCurrentProcess();
        if (!DuplicateHandle(self, handle, self, out copy, 0, false, 2)) {
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
        }
        return copy;
    }
    public static int ReadExit(IntPtr handle) {
        uint code;
        if (!GetExitCodeProcess(handle, out code)) {
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
        }
        return unchecked((int)code);
    }
}
'@
}

function Read-SharedText([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return '' }
    for ($attempt = 0; $attempt -lt 60; $attempt++) {
        try {
            $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            try {
                $reader = New-Object System.IO.StreamReader($stream)
                try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
            } finally { $stream.Dispose() }
        } catch [System.IO.IOException] {
            Start-Sleep -Milliseconds 100
        }
    }
    return ''
}

function Invoke-Bounded([string]$File, [string[]]$Arguments, [string]$WorkDir, [int]$TimeoutMs, [string]$OutPath, [string]$ErrPath) {
    foreach ($x in @($OutPath, $ErrPath)) { if (Test-Path -LiteralPath $x) { Remove-Item -LiteralPath $x -Force } }
    $proc = Start-Process -FilePath $File -ArgumentList $Arguments -WorkingDirectory $WorkDir `
        -RedirectStandardOutput $OutPath -RedirectStandardError $ErrPath -PassThru -WindowStyle Hidden
    $handle = [CrpcContractNative]::Duplicate($proc.Handle)
    try {
        if (-not $proc.WaitForExit($TimeoutMs)) {
            try { Stop-Process -Id $proc.Id -Force -ErrorAction Stop } catch { }
            throw "TIMEOUT after $TimeoutMs ms: $File"
        }
        try { $proc.WaitForExit() } catch { }
        $exit = [CrpcContractNative]::ReadExit($handle)
    } finally {
        [void][CrpcContractNative]::CloseHandle($handle)
        $proc.Dispose()
    }
    return [pscustomobject]@{ ExitCode = $exit; Stdout = (Read-SharedText $OutPath); Stderr = (Read-SharedText $ErrPath) }
}

# ---------------------------------------------------------------------------
# Toolchain discovery (MSVC x86).
# ---------------------------------------------------------------------------
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { $vswhere = Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe' }
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'vswhere.exe not found' }
$vsInstall = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
if (-not $vsInstall) { throw 'No VS installation with VC x86 tools' }
$vsInstall = $vsInstall.Trim()
$vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path -LiteralPath $vcvars)) { throw "vcvars32.bat missing: $vcvars" }
$msvcVer = Get-ChildItem -LiteralPath (Join-Path $vsInstall 'VC\Tools\MSVC') -Directory | Sort-Object Name -Descending | Select-Object -First 1
if (-not $msvcVer) { throw 'No MSVC toolset found' }
$clExe = Join-Path $msvcVer.FullName 'bin\Hostx86\x86\cl.exe'
$libExe = Join-Path $msvcVer.FullName 'bin\Hostx86\x86\lib.exe'
$linkExe = Join-Path $msvcVer.FullName 'bin\Hostx86\x86\link.exe'
foreach ($t in @($clExe, $libExe, $linkExe)) { if (-not (Test-Path -LiteralPath $t)) { throw "Toolchain tool missing: $t" } }
$cmdExe = Join-Path $env:WINDIR 'System32\cmd.exe'

function Invoke-BuildStep([string]$Name, [string]$CommandLine, [string]$WorkDir) {
    $cmdPath = Join-Path $EvidenceDir ($Name + '.cmd')
    $outPath = Join-Path $EvidenceDir ($Name + '.stdout.txt')
    $errPath = Join-Path $EvidenceDir ($Name + '.stderr.txt')
    $lines = @('@echo off', ('call "' + $vcvars + '" >nul'), 'if errorlevel 1 exit /b 1', $CommandLine, 'exit /b %ERRORLEVEL%')
    [System.IO.File]::WriteAllText($cmdPath, (($lines -join "`r`n") + "`r`n"), $Ascii)
    $r = Invoke-Bounded -File $cmdExe -Arguments @('/d', '/c', ('"' + $cmdPath + '"')) -WorkDir $WorkDir -TimeoutMs $BuildTimeoutMs -OutPath $outPath -ErrPath $errPath
    [System.IO.File]::WriteAllText((Join-Path $EvidenceDir ($Name + '.meta.txt')),
        ("NAME=$Name`r`nCOMMAND=$CommandLine`r`nEXIT=$($r.ExitCode)`r`nSTDOUT=$outPath`r`nSTDERR=$errPath`r`n"), $Ascii)
    if ($r.ExitCode -ne 0) {
        throw ("build step $Name exited $($r.ExitCode); see $errPath`r`nSTDOUT:`r`n" + $r.Stdout + "`r`nSTDERR:`r`n" + $r.Stderr)
    }
    return $r
}

# ---------------------------------------------------------------------------
# Fixture source: real shape, two public symbols sharing the anchor substring.
# ---------------------------------------------------------------------------
function Get-FixtureSource([bool]$Mutant) {
    $offset = if ($Mutant) { 'offset + 1' } else { 'offset' }
    $text = @'
// Contract fixture for the x86 mutation provenance gate.
namespace crpc {
namespace text {

struct codec_view {
    int id;
};

struct codec_utf8_result {
    const char* text;
};

static const char* describe(int id, int offset) {
    return offset >= 0 ? (id == 0 ? "zero" : "nonzero") : "negative";
}

codec_utf8_result codec_to_utf8(codec_view view) {
    const int offset = view.id;
    return codec_utf8_result{ describe(view.id, __OFFSET__) };
}

codec_utf8_result codec_to_utf8_stateful(codec_view view) {
    return codec_utf8_result{ describe(view.id, view.id) };
}

const char* fixture_probe_alpha() { return "alpha"; }
const char* fixture_probe_beta() { return "beta"; }

} // namespace text
} // namespace crpc

extern "C" int crpc_mutation_fixture_keep() {
    crpc::text::codec_view view{1};
    return static_cast<int>(crpc::text::codec_to_utf8(view).text[0]);
}
'@
    return $text.Replace('__OFFSET__', $offset)
}

# ---------------------------------------------------------------------------
# Map helpers: structural Publics by Value parsing.
# ---------------------------------------------------------------------------
function Find-PublicsSection([string[]]$Lines) {
    for ($i = 0; $i -lt $Lines.Length; $i++) {
        if ($Lines[$i] -match '^\s+Address\s+Publics by Value\s+Rva\+Base\s+Lib:Object\s*$') {
            $j = $i + 1
            while ($j -lt $Lines.Length -and $Lines[$j].Trim().Length -eq 0) { $j++ }
            if ($j -ge $Lines.Length) { return $null }
            $start = $j
            while ($j -lt $Lines.Length -and $Lines[$j].Trim().Length -ne 0) { $j++ }
            return [pscustomobject]@{ HeaderIndex = $i; Start = $start; End = ($j - 1) }
        }
    }
    return $null
}

function Get-MapRows([string[]]$Lines, $Section) {
    $rows = New-Object System.Collections.Generic.List[object]
    for ($i = $Section.Start; $i -le $Section.End; $i++) {
        $text = $Lines[$i].Trim()
        if ($text.Length -eq 0) { continue }
        $tokens = @($text -split '\s+')
        if ($tokens.Length -lt 4) { continue }
        $flag = if ($tokens.Length -ge 5) { $tokens[3] } else { '' }
        $rows.Add([pscustomobject]@{
                Index = $i; Address = $tokens[0]; Symbol = $tokens[1]; Flag = $flag
                Module = $tokens[$tokens.Length - 1]
            })
    }
    return , $rows
}

function Select-AnchorRows([object[]]$Rows, [string]$Stem, [string]$Member) {
    $hits = @($Rows | Where-Object {
            $_.Symbol.StartsWith('?codec_to_utf8@') -and
            ($_.Symbol -notmatch 'codec_to_utf8_stateful') -and
            $_.Flag -ceq 'f' -and
            $_.Module -eq ($Stem + ':' + $Member)
        })
    return , $hits
}

# ---------------------------------------------------------------------------
# Fixture builder.
# ---------------------------------------------------------------------------
function New-Fixture([string]$FixtureState) {
    $dir = Join-Path $ContractRoot ('mutation\' + $FixtureState)
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    New-Dir $dir

    $stem = 'crpc-' + $FixtureState
    # The pinned layout fixes the object/member basename to 'charset.obj'
    # (see the contract block at the top of this file). The P-red control does
    # NOT reuse this map; it uses the real legacy artifact set, which carries
    # the legacy 'charset-<state>.obj' member spelling.
    $member = 'charset.obj'
    $srcPath = Join-Path $dir 'charset.cpp'
    $objPath = Join-Path $dir $member
    $libPath = Join-Path $dir ($stem + '.lib')
    $wrapSrc = Join-Path $dir 'wrapper.cpp'
    $wrapObj = Join-Path $dir 'wrapper.obj'
    $exePath = Join-Path $dir ('product-' + $FixtureState + '-wrapped.exe')
    $mapPath = Join-Path $dir ('product-' + $FixtureState + '-wrapped.map')
    $productCmd = Join-Path $dir 'product-compile.txt'
    $wrapperCmd = Join-Path $dir 'wrapper-compile.txt'
    $linkCmd = Join-Path $dir 'link.txt'

    [System.IO.File]::WriteAllText($srcPath, (Get-FixtureSource -Mutant ($FixtureState -eq 'mutant')), (New-Object System.Text.UTF8Encoding($false)))
    Copy-Item -LiteralPath $stubSource -Destination $wrapSrc -Force

    $common = '/nologo /TP /c /EHsc /Zi /Od /MDd /W4 /WX /utf-8 /permissive- /Zc:preprocessor'
    # wrapper.cpp is a copy of runner_stub.cpp, which includes
    # "../../support/seh_guard.hpp". Point the include path at the stub's own
    # directory so the copy resolves the same header without moving or editing
    # the tracked stub.
    $stubDir = Split-Path -Parent $stubSource
    $productLine = '"' + $clExe + '" ' + $common + ' /Fo"' + $objPath + '" /Fd"' + (Join-Path $dir 'charset.pdb') + '" "' + $srcPath + '"'
    $wrapperLine = '"' + $clExe + '" ' + $common + ' /I"' + $stubDir + '" /Fo"' + $wrapObj + '" /Fd"' + (Join-Path $dir 'wrapper.pdb') + '" "' + $wrapSrc + '"'
    # The gate is x86-only, so an `extern "C"` symbol carries one leading
    # underscore in the object. /INCLUDE must use the decorated spelling or the
    # linker reports LNK2001 and the archive is never pulled in.
    $anchorProbe = '_crpc_mutation_fixture_keep'
    $linkLine = '"' + $linkExe + '" /nologo /INCREMENTAL:NO /DEBUG /machine:X86 /subsystem:console /out:"' + $exePath + '" /pdb:"' + (Join-Path $dir ('product-' + $FixtureState + '-wrapped.pdb')) + '" /MAP:"' + $mapPath + '" "' + $wrapObj + '" "' + $libPath + '" /INCLUDE:' + $anchorProbe

    Write-TextNoNewline $productCmd $productLine
    Write-TextNoNewline $wrapperCmd $wrapperLine
    Write-TextNoNewline $linkCmd $linkLine

    Invoke-BuildStep ('fixture-' + $FixtureState + '-product-compile') $productLine $dir | Out-Null
    Invoke-BuildStep ('fixture-' + $FixtureState + '-wrapper-compile') $wrapperLine $dir | Out-Null
    # Archive from the working directory using the relative member name, so the
    # LIB member is exactly 'charset.obj' (an absolute path would be embedded
    # verbatim in the archive's member table).
    Invoke-BuildStep ('fixture-' + $FixtureState + '-archive') ('cd /d "' + $dir + '" && "' + $libExe + '" /nologo /out:"' + $libPath + '" ' + $member) $dir | Out-Null
    Invoke-BuildStep ('fixture-' + $FixtureState + '-link') $linkLine $dir | Out-Null

    foreach ($required in @($objPath, $libPath, $wrapObj, $exePath, $mapPath)) {
        if (-not (Test-Path -LiteralPath $required)) { throw "Fixture build did not produce $required" }
    }

    $listOut = Join-Path $EvidenceDir ('fixture-' + $FixtureState + '-lib-list.stdout.txt')
    $listErr = Join-Path $EvidenceDir ('fixture-' + $FixtureState + '-lib-list.stderr.txt')
    $listRun = Invoke-Bounded -File $libExe -Arguments @('/nologo', '/list', ('"' + $libPath + '"')) -WorkDir $dir -TimeoutMs $BuildTimeoutMs -OutPath $listOut -ErrPath $listErr
    if ($listRun.ExitCode -ne 0) { throw 'lib /list failed' }
    $members = @(($listRun.Stdout -split "`r?`n") | Where-Object { $_.Trim().Length -gt 0 } | ForEach-Object { $_.Trim() })
    if ($members.Count -ne 1) { throw "Fixture archive must hold exactly one member, found: $($members -join ',')" }
    if ($members[0] -ne $member) { throw "Fixture archive member '$($members[0])' != derived '$member'" }

    $extracted = Join-Path $dir 'extracted.obj'
    Invoke-BuildStep ('fixture-' + $FixtureState + '-extract') ('cd /d "' + $dir + '" && "' + $libExe + '" /nologo /EXTRACT:' + $member + ' /OUT:"' + $extracted + '" "' + $libPath + '"') $dir | Out-Null
    if (-not (Test-Path -LiteralPath $extracted)) { throw 'Member extraction produced no file' }

    $mapText = $Latin1.GetString([System.IO.File]::ReadAllBytes($mapPath))
    $mapLines = @($mapText -split "`r?`n")
    $section = Find-PublicsSection -Lines $mapLines
    if ($null -eq $section) { throw 'Fixture map has no Publics by Value section' }
    $rows = Get-MapRows -Lines $mapLines -Section $section
    $anchorHits = Select-AnchorRows -Rows $rows -Stem $stem -Member $member
    if ($anchorHits.Count -ne 1) { throw "Fixture map must contain exactly one anchor row, found $($anchorHits.Count)" }
    $anchor = $anchorHits[0].Symbol
    if ($anchor -match '\s') { throw 'Derived anchor symbol must not contain whitespace' }
    if ($anchor.Length -lt 40) { throw "Derived anchor symbol looks wrong: $anchor" }
    $stateful = @($rows | Where-Object { $_.Symbol -match 'codec_to_utf8_stateful' })
    if ($stateful.Count -lt 1) { throw 'Fixture map must keep the codec_to_utf8_stateful substring decoy' }

    return [pscustomobject]@{
        State = $FixtureState; Dir = $dir; Member = $member; Stem = $stem
        Source = $srcPath; Object = $objPath; Archive = $libPath
        WrapperSource = $wrapSrc; WrapperObject = $wrapObj
        Exe = $exePath; Map = $mapPath; Extracted = $extracted
        ProductCmd = $productCmd; WrapperCmd = $wrapperCmd; LinkCmd = $linkCmd
        Anchor = $anchor; Marker = (Join-Path $dir $MarkerName)
        Manifest = (Join-Path $dir 'provenance.meta.txt')
    }
}

# ---------------------------------------------------------------------------
# Canonical manifest.
# ---------------------------------------------------------------------------
$CanonicalKeys = @(
    'MAGIC', 'VERSION', 'STATE', 'ARCH', 'CONFIG', 'TEST_ID', 'SOURCE_ID',
    'SOURCE_SHA256', 'SOURCE_COMPILE_CMD_SHA256', 'OBJECT_SHA256', 'ARCHIVE_SHA256',
    'ARCHIVE_MEMBER_NAME', 'MEMBER_SHA256', 'WRAPPER_SOURCE_SHA256',
    'WRAPPER_COMPILE_CMD_SHA256', 'WRAPPER_OBJECT_SHA256', 'LINK_CMD_SHA256',
    'MAP_SHA256', 'MAP_ANCHOR_SYMBOL', 'EXE_SHA256', 'EXE_SIZE'
)

function Get-BaselineFields($Fixture) {
    $f = New-Object System.Collections.Specialized.OrderedDictionary
    $f['MAGIC'] = 'CRPC-X86-MUTATION-PROVENANCE'
    $f['VERSION'] = '1'
    $f['STATE'] = $Fixture.State
    $f['ARCH'] = 'x86'
    $f['CONFIG'] = 'Debug'
    $f['TEST_ID'] = 'crpc_test_text_encoding'
    $f['SOURCE_ID'] = 'src/text/charset.cpp'
    $f['SOURCE_SHA256'] = Get-Sha256File $Fixture.Source
    $f['SOURCE_COMPILE_CMD_SHA256'] = Get-Sha256File $Fixture.ProductCmd
    $f['OBJECT_SHA256'] = Get-Sha256File $Fixture.Object
    $f['ARCHIVE_SHA256'] = Get-Sha256File $Fixture.Archive
    $f['ARCHIVE_MEMBER_NAME'] = $Fixture.Member
    $f['MEMBER_SHA256'] = Get-Sha256File $Fixture.Extracted
    $f['WRAPPER_SOURCE_SHA256'] = Get-Sha256File $Fixture.WrapperSource
    $f['WRAPPER_COMPILE_CMD_SHA256'] = Get-Sha256File $Fixture.WrapperCmd
    $f['WRAPPER_OBJECT_SHA256'] = Get-Sha256File $Fixture.WrapperObject
    $f['LINK_CMD_SHA256'] = Get-Sha256File $Fixture.LinkCmd
    $f['MAP_SHA256'] = Get-Sha256File $Fixture.Map
    $f['MAP_ANCHOR_SYMBOL'] = $Fixture.Anchor
    $f['EXE_SHA256'] = Get-Sha256File $Fixture.Exe
    $f['EXE_SIZE'] = (Get-Item -LiteralPath $Fixture.Exe).Length.ToString([System.Globalization.CultureInfo]::InvariantCulture)
    return $f
}

function Format-Manifest($Fields) {
    $sb = New-Object System.Text.StringBuilder
    foreach ($k in $CanonicalKeys) { [void]$sb.Append($k).Append('=').Append([string]$Fields[$k]).Append("`n") }
    return $sb.ToString()
}

function Set-Field($Fields, [string]$Key, [string]$Value) {
    $copy = New-Object System.Collections.Specialized.OrderedDictionary
    foreach ($k in $CanonicalKeys) { $copy[$k] = $Fields[$k] }
    $copy[$Key] = $Value
    return $copy
}

function Write-Manifest([string]$Name, [string]$Text) {
    $path = Join-Path $EvidenceDir ('manifest-' + $Name + '.meta.txt')
    Write-AsciiText $path $Text
    return $path
}

function Write-ManifestLines([string]$Name, [string[]]$Lines) {
    $text = (($Lines | Where-Object { $null -ne $_ }) -join "`n") + "`n"
    return (Write-Manifest $Name $text)
}

function Get-Flip([string]$Hash) {
    $first = $Hash.Substring(0, 1)
    $replacement = if ($first -eq '0') { '1' } else { '0' }
    return $replacement + $Hash.Substring(1)
}

# ---------------------------------------------------------------------------
# Runner invocation.
# ---------------------------------------------------------------------------
$runnerFull = (Resolve-Path -LiteralPath $RunnerPath).Path
$runnerText = [System.IO.File]::ReadAllText($runnerFull)
$runnerIsContract = ($runnerText -match '\$ManifestPath')

function Invoke-Gate([string]$ManifestPath, [string]$Tag) {
    $outPath = Join-Path $EvidenceDir ('gate-' + $Tag + '.stdout.txt')
    $errPath = Join-Path $EvidenceDir ('gate-' + $Tag + '.stderr.txt')
    $metaPath = Join-Path $EvidenceDir ('gate-' + $Tag + '.meta.txt')
    if (-not (Test-Path -LiteralPath $ManifestPath)) { throw "Manifest missing: $ManifestPath" }
    if ($runnerIsContract) {
        $procArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $runnerFull,
            '-ManifestPath', $ManifestPath, '-BuildRoot', $ContractRoot, '-TimeoutMs', "$RunnerTimeoutMs")
    } else {
        $procArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $runnerFull, '-State', $State)
    }
    $r = Invoke-Bounded -File 'powershell.exe' -Arguments $procArgs -WorkDir $ContractRoot -TimeoutMs $RunnerTimeoutMs -OutPath $outPath -ErrPath $errPath
    [System.IO.File]::WriteAllText($metaPath,
        ("TAG=$Tag`r`nRUNNER=$runnerFull`r`nCONTRACT_INTERFACE=$runnerIsContract`r`nCOMMAND=powershell.exe " + ($procArgs -join ' ') +
            "`r`nMANIFEST=$ManifestPath`r`nEXIT=$($r.ExitCode)`r`nSTDOUT=$outPath`r`nSTDERR=$errPath`r`n"), $Ascii)
    return [pscustomobject]@{ ExitCode = $r.ExitCode; Stdout = $r.Stdout; Stderr = $r.Stderr; Tag = $Tag; OutPath = $outPath; ErrPath = $errPath }
}

function Test-StubLaunch($Fixture, [string]$Stdout, [string]$Stderr) {
    $markerText = ''
    if (Test-Path -LiteralPath $Fixture.Marker) {
        $markerText = [System.IO.File]::ReadAllText($Fixture.Marker)
        Remove-Item -LiteralPath $Fixture.Marker -Force
    }
    $inStream = (($Stdout + "`n" + $Stderr) -match 'STUB_EXECUTED=True')
    $inMarker = ($markerText -match 'STUB_EXECUTED=True')
    return [pscustomobject]@{ Launched = ($inStream -or $inMarker); MarkerFile = $inMarker; InStream = $inStream }
}

# ---------------------------------------------------------------------------
# Result recording.
# ---------------------------------------------------------------------------
$script:Results = New-Object System.Collections.Generic.List[object]
$script:BaselineOk = $false

function Add-Row([string]$Name, [string]$Group, [string]$Expect, [string]$Verdict, $Run, $Launch, [string]$Note) {
    $row = [pscustomobject]@{
        Name   = $Name; Group = $Group; Expect = $Expect; Verdict = $Verdict
        Exit   = if ($null -ne $Run) { [string]$Run.ExitCode } else { 'n/a' }
        Stub   = if ($null -ne $Launch) { [string]$Launch.Launched } else { 'n/a' }
        Tag    = if ($null -ne $Run) { $Run.Tag } else { '' }
        Note   = $Note
    }
    $script:Results.Add($row)
    Write-Host ('{0,-13} {1,-46} exit={2,-6} stub={3,-6} {4}' -f $Verdict, $Name, $row.Exit, $row.Stub, $Note)
}

function Invoke-Case([string]$Name, [string]$Group, [string]$Expect, [string]$ManifestPath, $Fixture, [string]$Note) {
    if (-not $script:BaselineOk) { Add-Row $Name $Group $Expect 'BLOCKED' $null $null 'baseline did not launch the stub'; return }
    if (Test-Path -LiteralPath $Fixture.Marker) { Remove-Item -LiteralPath $Fixture.Marker -Force }
    $run = Invoke-Gate -ManifestPath $ManifestPath -Tag $Name
    $launch = Test-StubLaunch -Fixture $Fixture -Stdout $run.Stdout -Stderr $run.Stderr
    if ($Expect -eq 'reject') {
        if ($run.ExitCode -ne 0 -and -not $launch.Launched) {
            Add-Row $Name $Group $Expect 'PASS' $run $launch $Note
        } else {
            Add-Row $Name $Group $Expect 'FAIL' $run $launch ("expected nonzero + no stub, got exit=$($run.ExitCode) stub=$($launch.Launched)")
        }
    } else {
        if ($run.ExitCode -eq 0 -and $launch.Launched) {
            Add-Row $Name $Group $Expect 'PASS' $run $launch $Note
        } else {
            Add-Row $Name $Group $Expect 'FAIL' $run $launch ("expected exit 0 + stub, got exit=$($run.ExitCode) stub=$($launch.Launched)")
        }
    }
}

# ---------------------------------------------------------------------------
# P-red control: legacy temporary runner that really launches its product EXE.
# ---------------------------------------------------------------------------
function Invoke-PredControl($Fixture) {
    $legacySrc = $LegacyRunnerPath
    if ($legacySrc -eq '') {
        $legacySrc = Join-Path $SourceRoot '.opencode\tmp\ci-exec-x86\supplement\run-mutation.ps1'
    }
    if (-not (Test-Path -LiteralPath $legacySrc)) {
        Add-Row 'P-red-corrupt-exe-archive-launches-stub' 'pred' 'red' 'BLOCKED' $null $null "legacy runner not found: $legacySrc (W5)"
        return
    }
    $legacyRoot = Join-Path $ContractRoot 'legacy-runner'
    if (Test-Path -LiteralPath $legacyRoot) { Remove-Item -LiteralPath $legacyRoot -Recurse -Force }
    New-Dir $legacyRoot
    $legacyRunner = Join-Path $legacyRoot 'run-mutation.ps1'
    Copy-Item -LiteralPath $legacySrc -Destination $legacyRunner -Force

    $stateDir = Join-Path $legacyRoot ('mutation\' + $State)
    New-Dir $stateDir

    # The legacy runner checks the map for the legacy member spelling
    # 'charset-<state>.obj' (probe: "Final map does not reference the exact
    # source object; refusing execution" when only a 'charset.obj' fixture map is
    # supplied). Reusing the contract fixture map would therefore make the P-red
    # control unobservable: the run would stop at the map check before ever
    # reaching the manifest-hash defect. Use the real legacy artifact set when it
    # is present, and fall back to a clearly-labelled W5 block otherwise.
    $legacyArtifacts = Join-Path $SourceRoot ('.opencode\tmp\ci-exec-x86\supplement\mutation\' + $State)
    $legacyMap = Join-Path $legacyArtifacts ('product-' + $State + '-wrapped.map')
    $legacyLib = Join-Path $legacyArtifacts ('crpc-' + $State + '.lib')
    # Probe note: with -SimpleMatch the pattern is literal, so '.obj' must NOT be
    # written as '\.obj'. Using '\.' here matched 0 rows even though the map has
    # 1225 hits, which falsely reported this control as BLOCKED.
    $legacyMapOk = (Test-Path -LiteralPath $legacyMap) -and
        (Select-String -LiteralPath $legacyMap -Pattern ('charset-' + $State + '.obj') -SimpleMatch -Quiet)

    Copy-Item -LiteralPath $Fixture.Exe -Destination (Join-Path $stateDir ('product-' + $State + '-wrapped.exe')) -Force
    if ($legacyMapOk) {
        Copy-Item -LiteralPath $legacyMap -Destination (Join-Path $stateDir ('product-' + $State + '-wrapped.map')) -Force
    } else {
        Copy-Item -LiteralPath $Fixture.Map -Destination (Join-Path $stateDir ('product-' + $State + '-wrapped.map')) -Force
    }
    if (Test-Path -LiteralPath $legacyLib) {
        Copy-Item -LiteralPath $legacyLib -Destination (Join-Path $stateDir ('crpc-' + $State + '.lib')) -Force
    } else {
        Copy-Item -LiteralPath $Fixture.Archive -Destination (Join-Path $stateDir ('crpc-' + $State + '.lib')) -Force
    }
    if (-not $legacyMapOk) {
        Add-Row 'P-red-corrupt-exe-archive-launches-stub' 'pred' 'red' 'BLOCKED' $null $null "legacy map with 'charset-$State.obj' not found under $legacyArtifacts (W5: P-red not attributable)"
        return
    }

    $fields = Get-BaselineFields $Fixture
    $fields = Set-Field $fields 'EXE_SHA256' ('0' * 64)
    $fields = Set-Field $fields 'ARCHIVE_SHA256' ('f' * 64)
    $manifestPath = Join-Path $stateDir 'provenance.meta.txt'
    Write-AsciiText $manifestPath (Format-Manifest $fields)

    $outPath = Join-Path $EvidenceDir 'pred-legacy.stdout.txt'
    $errPath = Join-Path $EvidenceDir 'pred-legacy.stderr.txt'
    $r = Invoke-Bounded -File 'powershell.exe' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $legacyRunner, '-State', $State) -WorkDir $legacyRoot -TimeoutMs $RunnerTimeoutMs -OutPath $outPath -ErrPath $errPath

    $marker = Join-Path $stateDir $MarkerName
    $markerText = if (Test-Path -LiteralPath $marker) { [System.IO.File]::ReadAllText($marker) } else { '' }
    $childStdoutPath = Join-Path $legacyRoot ('mutation-' + $State + '.stdout.txt')
    $childStdout = if (Test-Path -LiteralPath $childStdoutPath) { [System.IO.File]::ReadAllText($childStdoutPath) } else { '' }
    $launched = ($markerText -match 'STUB_EXECUTED=True') -or ($childStdout -match 'STUB_EXECUTED=True')
    $launch = [pscustomobject]@{ Launched = $launched; MarkerFile = ($markerText -match 'STUB_EXECUTED=True'); InStream = ($childStdout -match 'STUB_EXECUTED=True') }
    $run = [pscustomobject]@{ ExitCode = $r.ExitCode; Tag = 'pred-legacy' }

    [System.IO.File]::WriteAllText((Join-Path $EvidenceDir 'pred-legacy.meta.txt'),
        ("LEGACY_RUNNER=$legacyRunner`r`nSOURCE_RUNNER=$legacySrc`r`nCOMMAND=powershell.exe -NoProfile -ExecutionPolicy Bypass -File $legacyRunner -State $State`r`nMANIFEST=$manifestPath`r`nEXE_SHA256=$($fields['EXE_SHA256'])`r`nARCHIVE_SHA256=$($fields['ARCHIVE_SHA256'])`r`nRUNNER_EXIT=$($r.ExitCode)`r`nSTUB_EXECUTED=$launched`r`nMARKER_FILE=$marker`r`nSTDOUT=$outPath`r`nSTDERR=$errPath`r`nCHILD_STDOUT=$childStdoutPath`r`n"), $Ascii)

    if ($r.ExitCode -eq 0 -and $launched) {
        Add-Row 'P-red-corrupt-exe-archive-launches-stub' 'pred' 'red' 'RED-CONFIRMED' $run $launch 'legacy runner accepted corrupt EXE+archive hashes and launched the stub'
    } else {
        Add-Row 'P-red-corrupt-exe-archive-launches-stub' 'pred' 'red' 'FAIL' $run $launch ("legacy defect not reproduced: exit=$($r.ExitCode) stub=$launched")
    }
}

# ===========================================================================
# Main
# ===========================================================================
Write-Host "runner      = $runnerFull"
Write-Host "interface   = $(if ($runnerIsContract) { 'contract' } else { 'legacy' })"
Write-Host "build root  = $ContractRoot"
Write-Host "source root = $SourceRoot"
Write-Host "state       = $State"
Write-Host "selector    = $MutationSelector"
Write-Host ''

if (-not (Test-Path -LiteralPath $stubSource)) { throw "Stub source missing: $stubSource" }

$fixture = New-Fixture $State
$baselineFields = Get-BaselineFields $fixture
$baselineRaw = Format-Manifest $baselineFields
$baselinePath = Write-Manifest 'baseline' $baselineRaw
$baselineBytes = [System.IO.File]::ReadAllBytes($baselinePath)
$baselineLines = @($baselineRaw.Substring(0, $baselineRaw.Length - 1) -split "`n")
$maxLine = 0
foreach ($l in $baselineLines) { if ($l.Length -gt $maxLine) { $maxLine = $l.Length } }

Write-Host ("fixture     = " + $fixture.Dir)
Write-Host ("anchor      = " + $fixture.Anchor)
Write-Host ("manifest    = " + $baselinePath + " (" + $baselineBytes.Length + " bytes, maxline " + $maxLine + ")")
Write-Host ''

# Structural self-checks (these are properties of the fixture, not the gate).
$nonAscii = @($baselineBytes | Where-Object { $_ -gt 127 -or $_ -eq 13 -or $_ -eq 0 })
Add-Row 'schema-baseline-under-provisional-caps' 'schema' 'accept' $(if ($baselineBytes.Length -lt $FileCapBytes -and $maxLine -lt $LineCapBytes) { 'PASS' } else { 'FAIL' }) $null $null ("file=$($baselineBytes.Length)/$FileCapBytes maxline=$maxLine/$LineCapBytes")
Add-Row 'schema-baseline-ascii-lf-only' 'schema' 'accept' $(if ($nonAscii.Count -eq 0) { 'PASS' } else { 'FAIL' }) $null $null 'printable ASCII, LF only'
Add-Row 'schema-anchor-no-whitespace' 'schema' 'accept' $(if ($fixture.Anchor -notmatch '\s') { 'PASS' } else { 'FAIL' }) $null $null ('len=' + $fixture.Anchor.Length)
Add-Row 'schema-member-equals-object' 'schema' 'accept' $(if ($baselineFields['MEMBER_SHA256'] -eq $baselineFields['OBJECT_SHA256']) { 'PASS' } else { 'FAIL' }) $null $null 'extracted member == compiled object'
Add-Row 'schema-map-has-stateful-decoy' 'schema' 'accept' $(if ((Select-String -LiteralPath $fixture.Map -Pattern 'codec_to_utf8_stateful' -SimpleMatch -Quiet)) { 'PASS' } else { 'FAIL' }) $null $null 'substring decoy present'
Add-Row 'schema-map-anchor-outside-stateful' 'schema' 'accept' $(if ($fixture.Anchor -notmatch 'codec_to_utf8_stateful') { 'PASS' } else { 'FAIL' }) $null $null 'anchor is the non-stateful overload'

# Baseline: the only case allowed to establish the launch state.
$baselineRun = Invoke-Gate -ManifestPath $baselinePath -Tag 'baseline'
$baselineLaunch = Test-StubLaunch -Fixture $fixture -Stdout $baselineRun.Stdout -Stderr $baselineRun.Stderr
$script:BaselineOk = ($baselineRun.ExitCode -eq 0 -and $baselineLaunch.Launched)
Add-Row 'baseline-valid-manifest-launches-stub' 'baseline' 'accept' $(if ($script:BaselineOk) { 'PASS' } else { 'FAIL' }) $baselineRun $baselineLaunch ("exit=$($baselineRun.ExitCode) stub=$($baselineLaunch.Launched)")

if (-not $script:BaselineOk) {
    Write-Host ''
    Write-Host 'BASELINE BLOCKED: without a launching baseline no negative is attributable.'
    Write-Host ('baseline stderr: ' + $baselineRun.Stderr)
}

if ($MutationSelector -eq 'pred') {
    Invoke-PredControl $fixture
}

$needParser = ($MutationSelector -eq 'all' -or $MutationSelector -eq 'parser')
$needProv = ($MutationSelector -eq 'all' -or $MutationSelector -eq 'provenance')
$needMap = ($MutationSelector -eq 'all' -or $MutationSelector -eq 'map')

# ---------------------------------------------------------------------------
# Parser / byte contract.
# ---------------------------------------------------------------------------
if ($needParser) {
    $drop = {
        param([string]$Key, [string]$Name)
        $kept = @($baselineLines | Where-Object { -not $_.StartsWith($Key + '=') })
        return (Write-ManifestLines $Name $kept)
    }
    $setValue = {
        param([string]$Key, [string]$Value, [string]$Name)
        $out = @()
        foreach ($l in $baselineLines) {
            if ($l.StartsWith($Key + '=')) { $out += ($Key + '=' + $Value) } else { $out += $l }
        }
        return (Write-ManifestLines $Name $out)
    }

    Invoke-Case 'parser-missing-first-key' 'parser' 'reject' (& $drop 'MAGIC' 'missing-magic') $fixture 'MAGIC removed'
    Invoke-Case 'parser-missing-middle-key' 'parser' 'reject' (& $drop 'OBJECT_SHA256' 'missing-object') $fixture 'OBJECT_SHA256 removed'
    Invoke-Case 'parser-missing-last-key' 'parser' 'reject' (& $drop 'EXE_SIZE' 'missing-size') $fixture 'EXE_SIZE removed'

    $dupMagic = @($baselineLines) + @('MAGIC=CRPC-X86-MUTATION-PROVENANCE')
    Invoke-Case 'parser-duplicate-key' 'parser' 'reject' (Write-ManifestLines 'duplicate-magic' $dupMagic) $fixture 'MAGIC present twice (22 lines)'

    $dupObj = @()
    foreach ($l in $baselineLines) { $dupObj += $l; if ($l.StartsWith('OBJECT_SHA256=')) { $dupObj += $l } }
    Invoke-Case 'parser-duplicate-hash-key' 'parser' 'reject' (Write-ManifestLines 'duplicate-object' $dupObj) $fixture 'OBJECT_SHA256 twice'

    $unknownReplace = @($baselineLines | ForEach-Object { if ($_ -like 'MAGIC=*') { 'EXTRA_KEY=value' } else { $_ } })
    Invoke-Case 'parser-unknown-key' 'parser' 'reject' (Write-ManifestLines 'unknown-key' $unknownReplace) $fixture 'EXTRA_KEY where MAGIC belongs'
    $unknownAppend = @($baselineLines) + @('EXTRA_KEY=value')
    Invoke-Case 'parser-unknown-key-appended' 'parser' 'reject' (Write-ManifestLines 'unknown-appended' $unknownAppend) $fixture '22nd line EXTRA_KEY'

    $swap = @($baselineLines)
    $tmp = $swap[1]; $swap[1] = $swap[2]; $swap[2] = $tmp
    Invoke-Case 'parser-reordered-adjacent' 'parser' 'reject' (Write-ManifestLines 'reorder-adjacent' $swap) $fixture 'VERSION/STATE swapped'
    $move = @($baselineLines[20]) + @($baselineLines[0..19])
    Invoke-Case 'parser-reordered-last-first' 'parser' 'reject' (Write-ManifestLines 'reorder-last-first' $move) $fixture 'EXE_SIZE moved to line 1'

    Invoke-Case 'parser-empty-value' 'parser' 'reject' (& $setValue 'MAGIC' '' 'empty-magic') $fixture 'MAGIC= (empty)'
    Invoke-Case 'parser-empty-hash' 'parser' 'reject' (& $setValue 'EXE_SHA256' '' 'empty-exe-sha') $fixture 'EXE_SHA256= (empty)'
    Invoke-Case 'parser-hash-uppercase' 'parser' 'reject' (& $setValue 'EXE_SHA256' ($baselineFields['EXE_SHA256'].ToUpperInvariant()) 'hash-uppercase') $fixture 'uppercase hex'
    Invoke-Case 'parser-hash-63' 'parser' 'reject' (& $setValue 'EXE_SHA256' ('a' * 63) 'hash-63') $fixture '63 hex chars'
    Invoke-Case 'parser-hash-65' 'parser' 'reject' (& $setValue 'EXE_SHA256' ('a' * 65) 'hash-65') $fixture '65 hex chars'
    Invoke-Case 'parser-hash-nonhex' 'parser' 'reject' (& $setValue 'EXE_SHA256' ('g' * 64) 'hash-nonhex') $fixture 'non-hex digits'
    Invoke-Case 'parser-version-unknown' 'parser' 'reject' (& $setValue 'VERSION' '2' 'version-2') $fixture 'VERSION=2'
    Invoke-Case 'parser-state-invalid' 'parser' 'reject' (& $setValue 'STATE' 'baseline' 'state-invalid') $fixture 'STATE not mutant/restored-control'
    Invoke-Case 'parser-state-other-valid' 'parser' 'reject' (& $setValue 'STATE' $(if ($State -eq 'mutant') { 'restored-control' } else { 'mutant' }) 'state-other') $fixture 'valid enum, artifacts absent for that state'
    Invoke-Case 'parser-arch-invalid' 'parser' 'reject' (& $setValue 'ARCH' 'x64' 'arch-x64') $fixture 'ARCH=x64'
    Invoke-Case 'parser-config-invalid' 'parser' 'reject' (& $setValue 'CONFIG' 'Release' 'config-release') $fixture 'CONFIG=Release'
    Invoke-Case 'parser-testid-invalid' 'parser' 'reject' (& $setValue 'TEST_ID' 'crpc_test_text' 'testid') $fixture 'TEST_ID mismatch'
    Invoke-Case 'parser-sourceid-escape' 'parser' 'reject' (& $setValue 'SOURCE_ID' '..\..\evil.cpp' 'sourceid') $fixture 'path escape in SOURCE_ID'
    Invoke-Case 'parser-exe-size-zero' 'parser' 'reject' (& $setValue 'EXE_SIZE' '0' 'size-zero') $fixture 'EXE_SIZE=0'
    Invoke-Case 'parser-exe-size-leading-zero' 'parser' 'reject' (& $setValue 'EXE_SIZE' ('0' + $baselineFields['EXE_SIZE']) 'size-leading-zero') $fixture 'non-canonical decimal'
    Invoke-Case 'parser-exe-size-plus' 'parser' 'reject' (& $setValue 'EXE_SIZE' ('+' + $baselineFields['EXE_SIZE']) 'size-plus') $fixture 'signed decimal'
    Invoke-Case 'parser-exe-size-space' 'parser' 'reject' (& $setValue 'EXE_SIZE' (' ' + $baselineFields['EXE_SIZE']) 'size-space') $fixture 'leading space in value'
    Invoke-Case 'parser-separator-not-equals' 'parser' 'reject' (Write-ManifestLines 'no-equals' @($baselineLines | ForEach-Object { if ($_ -like 'VERSION=*') { 'VERSION:1' } else { $_ } })) $fixture 'VERSION:1'
    Invoke-Case 'parser-value-contains-equals' 'parser' 'reject' (& $setValue 'VERSION' '1=2' 'value-equals') $fixture 'VERSION=1=2'

    # Byte-level cases operate on the exact baseline bytes.
    $bom = New-Object byte[] ($baselineBytes.Length + 3)
    $bom[0] = 0xEF; $bom[1] = 0xBB; $bom[2] = 0xBF
    [Array]::Copy($baselineBytes, 0, $bom, 3, $baselineBytes.Length)
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-bom.meta.txt') $bom
    Invoke-Case 'parser-bom' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-bom.meta.txt') $fixture 'UTF-8 BOM'

    $nul = [byte[]]$baselineBytes.Clone(); $nul[5] = 0
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-nul.meta.txt') $nul
    Invoke-Case 'parser-nul-inside-line' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-nul.meta.txt') $fixture 'NUL inside MAGIC'

    $nulEnd = New-Object byte[] ($baselineBytes.Length + 1)
    [Array]::Copy($baselineBytes, 0, $nulEnd, 0, $baselineBytes.Length)
    $nulEnd[$baselineBytes.Length] = 0
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-nul-end.meta.txt') $nulEnd
    Invoke-Case 'parser-nul-after-terminal-lf' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-nul-end.meta.txt') $fixture 'NUL after terminal LF'

    Write-AsciiText (Join-Path $EvidenceDir 'manifest-crlf.meta.txt') ($baselineRaw.Replace("`n", "`r`n"))
    Invoke-Case 'parser-crlf' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-crlf.meta.txt') $fixture 'CRLF separators'

    $noLf = New-Object byte[] ($baselineBytes.Length - 1)
    [Array]::Copy($baselineBytes, 0, $noLf, 0, $noLf.Length)
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-no-terminal-lf.meta.txt') $noLf
    Invoke-Case 'parser-missing-terminal-lf' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-no-terminal-lf.meta.txt') $fixture 'canonical length -1: no terminal LF'

    $doubleLf = New-Object byte[] ($baselineBytes.Length + 1)
    [Array]::Copy($baselineBytes, 0, $doubleLf, 0, $baselineBytes.Length)
    $doubleLf[$baselineBytes.Length] = 10
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-double-terminal-lf.meta.txt') $doubleLf
    Invoke-Case 'parser-double-terminal-lf' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-double-terminal-lf.meta.txt') $fixture 'canonical length +1: two terminal LFs'

    $high = [byte[]]$baselineBytes.Clone(); $high[4] = 0x80
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-high-bit.meta.txt') $high
    Invoke-Case 'parser-non-ascii-high-bit' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-high-bit.meta.txt') $fixture '0x80 byte'
    $ff = [byte[]]$baselineBytes.Clone(); $ff[10] = 0xFF
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-ff.meta.txt') $ff
    Invoke-Case 'parser-non-ascii-ff' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-ff.meta.txt') $fixture '0xFF byte'
    $tab = [byte[]]$baselineBytes.Clone(); $tab[8] = 9
    Write-AsciiBytes (Join-Path $EvidenceDir 'manifest-tab.meta.txt') $tab
    Invoke-Case 'parser-tab' 'parser' 'reject' (Join-Path $EvidenceDir 'manifest-tab.meta.txt') $fixture 'TAB byte'

    $withBlank = @()
    foreach ($l in $baselineLines) { $withBlank += $l; if ($l.StartsWith('VERSION=')) { $withBlank += '' } }
    Invoke-Case 'parser-empty-line' 'parser' 'reject' (Write-ManifestLines 'blank-line' $withBlank) $fixture 'blank line inserted'

    # Oversize: canonical max is fixed, so these can only be reject cases.
    $big = @()
    foreach ($l in $baselineLines) {
        if ($l.StartsWith('ARCHIVE_MEMBER_NAME=')) { $big += ('ARCHIVE_MEMBER_NAME=charset' + ('.' * 5000) + '.obj') } else { $big += $l }
    }
    Invoke-Case 'parser-oversize-file' 'parser' 'reject' (Write-ManifestLines 'oversize-file' $big) $fixture 'value pushes file past the 4096-byte cap'
    $longAnchor = $fixture.Anchor + ('A' * ($LineCapBytes - $fixture.Anchor.Length + 1))
    Invoke-Case 'parser-oversize-line' 'parser' 'reject' (& $setValue 'MAP_ANCHOR_SYMBOL' $longAnchor 'oversize-line') $fixture 'anchor line past the 256-byte cap'
}

# ---------------------------------------------------------------------------
# Provenance: single-field hashes plus live-artifact cross-checks.
# ---------------------------------------------------------------------------
if ($needProv) {
    $tamper = {
        param([string]$Key, [string]$Name)
        $value = Get-Flip ([string]$baselineFields[$Key])
        $fields = Set-Field $baselineFields $Key $value
        return (Write-Manifest $Name (Format-Manifest $fields))
    }
    Invoke-Case 'field-tamper-exe-sha' 'provenance' 'reject' (& $tamper 'EXE_SHA256' 'tamper-exe') $fixture 'valid-format wrong EXE hash'
    Invoke-Case 'field-tamper-archive-sha' 'provenance' 'reject' (& $tamper 'ARCHIVE_SHA256' 'tamper-archive') $fixture 'valid-format wrong archive hash'
    Invoke-Case 'field-tamper-source-sha' 'provenance' 'reject' (& $tamper 'SOURCE_SHA256' 'tamper-source') $fixture 'wrong source hash'
    Invoke-Case 'field-tamper-source-cmd-sha' 'provenance' 'reject' (& $tamper 'SOURCE_COMPILE_CMD_SHA256' 'tamper-source-cmd') $fixture 'wrong source command hash'
    Invoke-Case 'field-tamper-object-sha' 'provenance' 'reject' (& $tamper 'OBJECT_SHA256' 'tamper-object') $fixture 'wrong object hash'
    Invoke-Case 'field-tamper-member-sha' 'provenance' 'reject' (& $tamper 'MEMBER_SHA256' 'tamper-member') $fixture 'wrong extracted member hash'
    Invoke-Case 'field-tamper-wrapper-source-sha' 'provenance' 'reject' (& $tamper 'WRAPPER_SOURCE_SHA256' 'tamper-wrapper-source') $fixture 'wrong wrapper source hash'
    Invoke-Case 'field-tamper-wrapper-cmd-sha' 'provenance' 'reject' (& $tamper 'WRAPPER_COMPILE_CMD_SHA256' 'tamper-wrapper-cmd') $fixture 'wrong wrapper command hash'
    Invoke-Case 'field-tamper-wrapper-object-sha' 'provenance' 'reject' (& $tamper 'WRAPPER_OBJECT_SHA256' 'tamper-wrapper-object') $fixture 'wrong wrapper object hash'
    Invoke-Case 'field-tamper-link-cmd-sha' 'provenance' 'reject' (& $tamper 'LINK_CMD_SHA256' 'tamper-link-cmd') $fixture 'wrong link command hash'
    Invoke-Case 'field-tamper-map-sha' 'provenance' 'reject' (& $tamper 'MAP_SHA256' 'tamper-map') $fixture 'wrong map hash'

    $sizeMinus = ([int64]([string]$baselineFields['EXE_SIZE']) - 1).ToString([System.Globalization.CultureInfo]::InvariantCulture)
    $sizePlus = ([int64]([string]$baselineFields['EXE_SIZE']) + 1).ToString([System.Globalization.CultureInfo]::InvariantCulture)
    Invoke-Case 'field-tamper-exe-size-minus-one' 'provenance' 'reject' (Write-Manifest 'size-minus-one' (Format-Manifest (Set-Field $baselineFields 'EXE_SIZE' $sizeMinus))) $fixture 'EXE_SIZE one byte short'
    Invoke-Case 'field-tamper-exe-size-plus-one' 'provenance' 'reject' (Write-Manifest 'size-plus-one' (Format-Manifest (Set-Field $baselineFields 'EXE_SIZE' $sizePlus))) $fixture 'EXE_SIZE one byte long'
    Invoke-Case 'field-tamper-member-name' 'provenance' 'reject' (Write-Manifest 'member-name' (Format-Manifest (Set-Field $baselineFields 'ARCHIVE_MEMBER_NAME' 'other.obj'))) $fixture 'member name absent from archive'
    Invoke-Case 'field-tamper-anchor-symbol' 'provenance' 'reject' (Write-Manifest 'anchor-symbol' (Format-Manifest (Set-Field $baselineFields 'MAP_ANCHOR_SYMBOL' ($fixture.Anchor + 'X')))) $fixture 'anchor symbol not in map'

    # Archive mutated after the manifest was written (hash no longer matches).
    $archiveBytes = [System.IO.File]::ReadAllBytes($fixture.Archive)
    Copy-Item -LiteralPath $fixture.Archive -Destination ($fixture.Archive + '.bak') -Force
    try {
        $tampered = [byte[]]$archiveBytes.Clone()
        $tampered[$tampered.Length - 1] = $tampered[$tampered.Length - 1] -bxor 0xFF
        Write-AsciiBytes $fixture.Archive $tampered
        Invoke-Case 'provenance-archive-changed-after-manifest' 'provenance' 'reject' (Write-Manifest 'archive-changed' $baselineRaw) $fixture 'archive bytes changed, ARCHIVE_SHA256 stale'
    } finally {
        Copy-Item -LiteralPath ($fixture.Archive + '.bak') -Destination $fixture.Archive -Force
        Remove-Item -LiteralPath ($fixture.Archive + '.bak') -Force -ErrorAction SilentlyContinue
    }

    # Archive replaced and hash updated consistently: member/object binding must reject.
    # The decoy object keeps the SAME member name (charset.obj) so that the only
    # predicate able to reject is "extracted member bytes == compiled object";
    # otherwise the first-offending member-name predicate would mask attribution
    # (probe evidence: REJECT "archive member name mismatch" for a decoy.obj).
    Copy-Item -LiteralPath $fixture.Object -Destination ($fixture.Object + '.bak') -Force
    try {
        $decoyDir = Join-Path $fixture.Dir 'decoy'
        New-Dir $decoyDir
        $decoySrc = Join-Path $decoyDir 'charset.cpp'
        [System.IO.File]::WriteAllText($decoySrc, (Get-FixtureSource ($State -eq 'mutant')).Replace('"alpha"', '"ALPHA"'), (New-Object System.Text.UTF8Encoding($false)))
        $decoyObj = Join-Path $decoyDir $fixture.Member
        Invoke-BuildStep 'decoy-object' ('"' + $clExe + '" /nologo /TP /c /EHsc /Zi /Od /MDd /W4 /WX /utf-8 /permissive- /Zc:preprocessor /Fo"' + $decoyObj + '" "' + $decoySrc + '"') $decoyDir | Out-Null
        Invoke-BuildStep 'decoy-archive' ('cd /d "' + $decoyDir + '" && "' + $libExe + '" /nologo /out:"' + $fixture.Archive + '" ' + $fixture.Member) $decoyDir | Out-Null
        # Attribution: MEMBER_SHA256 tracks the *new* member while OBJECT_SHA256
        # keeps the compiled object hash, so the only failing relation is
        # "extracted member == object".
        $decoyMemberHash = Get-Sha256Bytes ([System.IO.File]::ReadAllBytes($decoyObj))
        $fields = Set-Field $baselineFields 'ARCHIVE_SHA256' (Get-Sha256File $fixture.Archive)
        $fields = Set-Field $fields 'MEMBER_SHA256' $decoyMemberHash
        Invoke-Case 'provenance-member-not-the-object' 'provenance' 'reject' (Write-Manifest 'member-not-object' (Format-Manifest $fields)) $fixture 'archive and member hashes consistent, but member bytes != compiled object'
    } finally {
        Invoke-BuildStep 'restore-archive' ('cd /d "' + $fixture.Dir + '" && "' + $libExe + '" /nologo /out:"' + $fixture.Archive + '" ' + $fixture.Member) $fixture.Dir | Out-Null
        Remove-Item -LiteralPath ($fixture.Object + '.bak') -Force -ErrorAction SilentlyContinue
    }

    # Source mutated after the manifest was written.
    Copy-Item -LiteralPath $fixture.Source -Destination ($fixture.Source + '.bak') -Force
    try {
        $srcText = [System.IO.File]::ReadAllText($fixture.Source)
        [System.IO.File]::WriteAllText($fixture.Source, ($srcText + "`n// tampered`n"), (New-Object System.Text.UTF8Encoding($false)))
        Invoke-Case 'provenance-source-changed-after-manifest' 'provenance' 'reject' (Write-Manifest 'source-changed' $baselineRaw) $fixture 'source bytes changed, SOURCE_SHA256 stale'
    } finally {
        Copy-Item -LiteralPath ($fixture.Source + '.bak') -Destination $fixture.Source -Force
        Remove-Item -LiteralPath ($fixture.Source + '.bak') -Force -ErrorAction SilentlyContinue
    }

    # Link command text changed with a consistent hash: token checks must reject.
    Copy-Item -LiteralPath $fixture.LinkCmd -Destination ($fixture.LinkCmd + '.bak') -Force
    try {
        $wrongOut = [System.IO.File]::ReadAllText($fixture.LinkCmd).Replace(('"' + $fixture.Exe + '"'), ('"' + (Join-Path $fixture.Dir 'other.exe') + '"'))
        Write-TextNoNewline $fixture.LinkCmd $wrongOut
        $fields = Set-Field $baselineFields 'LINK_CMD_SHA256' (Get-Sha256File $fixture.LinkCmd)
        Invoke-Case 'provenance-link-cmd-wrong-output' 'provenance' 'reject' (Write-Manifest 'link-wrong-out' (Format-Manifest $fields)) $fixture 'hash consistent, /OUT does not name the manifest EXE'

        $noArchive = [System.IO.File]::ReadAllText($fixture.LinkCmd).Replace(('"' + $fixture.Archive + '"'), '')
        Write-TextNoNewline $fixture.LinkCmd $noArchive
        $fields = Set-Field $baselineFields 'LINK_CMD_SHA256' (Get-Sha256File $fixture.LinkCmd)
        Invoke-Case 'provenance-link-cmd-missing-archive' 'provenance' 'reject' (Write-Manifest 'link-no-archive' (Format-Manifest $fields)) $fixture 'hash consistent, link does not consume the derived archive'
    } finally {
        Copy-Item -LiteralPath ($fixture.LinkCmd + '.bak') -Destination $fixture.LinkCmd -Force
        Remove-Item -LiteralPath ($fixture.LinkCmd + '.bak') -Force -ErrorAction SilentlyContinue
    }

    Copy-Item -LiteralPath $fixture.ProductCmd -Destination ($fixture.ProductCmd + '.bak') -Force
    try {
        $wrongSrc = [System.IO.File]::ReadAllText($fixture.ProductCmd).Replace(('"' + $fixture.Source + '"'), ('"' + (Join-Path $fixture.Dir 'other.cpp') + '"'))
        Write-TextNoNewline $fixture.ProductCmd $wrongSrc
        $fields = Set-Field $baselineFields 'SOURCE_COMPILE_CMD_SHA256' (Get-Sha256File $fixture.ProductCmd)
        Invoke-Case 'provenance-source-cmd-wrong-source' 'provenance' 'reject' (Write-Manifest 'source-cmd-wrong' (Format-Manifest $fields)) $fixture 'hash consistent, compile command does not name the derived source'
    } finally {
        Copy-Item -LiteralPath ($fixture.ProductCmd + '.bak') -Destination $fixture.ProductCmd -Force
        Remove-Item -LiteralPath ($fixture.ProductCmd + '.bak') -Force -ErrorAction SilentlyContinue
    }
}

# ---------------------------------------------------------------------------
# Map anchor contract.
# ---------------------------------------------------------------------------
if ($needMap) {
    $mapOriginalBytes = [System.IO.File]::ReadAllBytes($fixture.Map)
    $mapText = $Latin1.GetString($mapOriginalBytes)
    $mapLines = [string[]]@($mapText -split "`r?`n")
    $section = Find-PublicsSection -Lines $mapLines
    $rows = Get-MapRows -Lines $mapLines -Section $section
    $anchorHits = Select-AnchorRows -Rows $rows -Stem $fixture.Stem -Member $fixture.Member
    $anchorIdx = $anchorHits[0].Index

    try {
        # The gate resolves the map from the pinned fixture layout, not from this
        # evidence directory. Writing the mutation to $EvidenceDir therefore made
        # every map case fail on "map hash" instead of on the anchor predicates
        # (probe: REJECT: map hash, EXIT=70 for map-anchor-duplicated while the
        # anchor row was genuinely duplicated). The mutation must replace the
        # fixture map itself and MAP_SHA256 must describe that same file, so the
        # only remaining difference from the baseline is map content.
        $writeMap = {
            param([string[]]$Lines, [string]$Name)
            Write-AsciiBytes $fixture.Map ($Latin1.GetBytes(($Lines -join "`r`n")))
            $fields = Set-Field $baselineFields 'MAP_SHA256' (Get-Sha256File $fixture.Map)
            return (Write-Manifest ('map-' + $Name) (Format-Manifest $fields))
        }

    $l = [string[]]$mapLines.Clone()
    $l[$section.HeaderIndex] = $l[$section.HeaderIndex].Replace('Publics by Value', 'Publics by Symbol')
    Invoke-Case 'map-section-missing' 'map' 'reject' (& $writeMap $l 'section-missing') $fixture 'Publics by Value header renamed, hash consistent'

    $l = [string[]]$mapLines.Clone()
    $l[$anchorIdx] = ''
    Invoke-Case 'map-anchor-absent' 'map' 'reject' (& $writeMap $l 'anchor-absent') $fixture 'anchor row blanked, hash consistent'

    $l = @()
    for ($i = 0; $i -lt $mapLines.Length; $i++) {
        $l += $mapLines[$i]
        if ($i -eq $anchorIdx) { $l += $mapLines[$anchorIdx] }
    }
    Invoke-Case 'map-anchor-duplicated' 'map' 'reject' (& $writeMap $l 'anchor-duplicated') $fixture 'anchor row present twice in section'

    $l = [string[]]$mapLines.Clone()
    $l[$anchorIdx] = $l[$anchorIdx].Replace(($fixture.Stem + ':' + $fixture.Member), ('otherlib:' + $fixture.Member))
    Invoke-Case 'map-anchor-module-mismatch' 'map' 'reject' (& $writeMap $l 'module-mismatch') $fixture 'module != archive-stem:member'

    $l = [string[]]$mapLines.Clone()
    $l[$anchorIdx] = $l[$anchorIdx].Replace($fixture.Member, 'different.obj')
    Invoke-Case 'map-anchor-member-mismatch' 'map' 'reject' (& $writeMap $l 'member-mismatch') $fixture 'member in map != ARCHIVE_MEMBER_NAME'

    $l = [string[]]$mapLines.Clone()
    $l[$anchorIdx] = $l[$anchorIdx] -replace '\sf\s', '   '
    Invoke-Case 'map-anchor-not-public-definition' 'map' 'reject' (& $writeMap $l 'not-public') $fixture 'anchor loses the public f flag'

    # Correct anchor text only outside the Publics by Value section.
    $l = [string[]]$mapLines.Clone()
    $decoy = $l[$anchorIdx]
    $l[$anchorIdx] = ''
    $l = @($l) + @('') + @($decoy) + @('')
    Invoke-Case 'map-anchor-only-outside-section' 'map' 'reject' (& $writeMap $l 'outside-section') $fixture 'correct anchor row moved after the section'

    # Anchor text present ONLY in a comment-shaped row: the real anchor row is
    # removed, so a strict `Publics by Value` row parser has no valid anchor and
    # must reject, while a substring/section-loose matcher would wrongly accept.
    # Probe note: an earlier version kept the real anchor row and only added the
    # comment, which left exactly one valid anchor (MUTATED_ANCHOR_ROWS=1) and
    # made this a false negative; the gate accepted it correctly.
    $comment = '  0000:00000000       ; ' + $fixture.Anchor + ' 00000000 f   ' + $fixture.Stem + ':' + $fixture.Member
    $l = [string[]]$mapLines.Clone()
    $l[$anchorIdx] = ''
    $l = @($l[0..($section.Start - 1)]) + @($comment) + @($l[$section.Start..($l.Length - 1)])
    Invoke-Case 'map-comment-decoy' 'map' 'reject' (& $writeMap $l 'comment-decoy') $fixture 'anchor text only in a comment-shaped row; real anchor row removed'
    } finally {
        # Restore the real map so later selectors (and any reuse of this build
        # root) see the baseline bytes again.
        Write-AsciiBytes $fixture.Map $mapOriginalBytes
    }
}

# ===========================================================================
# Summary + exit code.
# ===========================================================================
$pass = @($script:Results | Where-Object { $_.Verdict -eq 'PASS' }).Count
$fail = @($script:Results | Where-Object { $_.Verdict -eq 'FAIL' }).Count
$blocked = @($script:Results | Where-Object { $_.Verdict -eq 'BLOCKED' }).Count
$red = @($script:Results | Where-Object { $_.Verdict -eq 'RED-CONFIRMED' }).Count

$script:Results | Export-Csv -LiteralPath (Join-Path $EvidenceDir 'summary.csv') -NoTypeInformation -Encoding ASCII
$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("runner=$runnerFull")
[void]$sb.AppendLine("contract_interface=$runnerIsContract")
[void]$sb.AppendLine("build_root=$ContractRoot")
[void]$sb.AppendLine("state=$State")
[void]$sb.AppendLine("selector=$MutationSelector")
[void]$sb.AppendLine("baseline_ok=$script:BaselineOk")
[void]$sb.AppendLine("pass=$pass fail=$fail blocked=$blocked red=$red total=$($script:Results.Count)")
foreach ($row in $script:Results) {
    [void]$sb.AppendLine(('{0}|{1}|{2}|exit={3}|stub={4}|{5}' -f $row.Verdict, $row.Name, $row.Expect, $row.Exit, $row.Stub, $row.Note))
}
[System.IO.File]::WriteAllText((Join-Path $EvidenceDir 'summary.txt'), $sb.ToString(), $Ascii)

Write-Host ''
Write-Host ("RESULT pass=$pass fail=$fail blocked=$blocked red=$red total=$($script:Results.Count)")
Write-Host ("EVIDENCE " + $EvidenceDir)

if ($MutationSelector -eq 'pred') {
    if ($red -eq 1 -and $fail -eq 0) { exit 0 }
    exit 1
}
if ($blocked -gt 0) { exit 2 }
if ($fail -gt 0) { exit 1 }
exit 0
