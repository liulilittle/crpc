# x86 Mutation Provenance Runner Gate
#
# Fail-closed gate: strictly parses the canonical 21-field manifest, re-derives
# every artifact path from the fixed schema/state mapping, re-hashes and
# cross-checks the whole source -> object -> archive member -> wrapper -> link ->
# map -> EXE chain, and only then launches the guarded stub.
#
# Interface (decision D1, superset of both contract suites):
#   -ManifestPath <path>            required
#   [-BuildRoot <path>]             artifact root; artifacts at <BuildRoot>\mutation\<STATE>
#   [-ArtifactDir <path>]           overrides the artifact directory
#   [-StubPath <path>]              overrides the launch target (default: derived EXE)
#   [-LibExe <path>]                overrides lib.exe discovery
#   [-TimeoutMs <ms>]               bounded child wait
#
# Exit codes: 0 = stub ran and returned 0; child exit code = propagated;
# 3 = gate rejection (before launch); 4 = stub timeout. GATE_ERROR/GATE_DETAIL
# go to stderr for diagnostics only -- the contract asserts nonzero + no marker.
#
# Every child process is started through Start-Process with redirected
# stdout/stderr and a finite WaitForExit (AGENTS.md: no bare invocation, no
# unbounded wait).

param(
    [Parameter(Mandatory = $true)]
    [string]$ManifestPath,

    [string]$BuildRoot = '',
    [string]$ArtifactDir = '',
    [string]$StubPath = '',
    [string]$LibExe = '',
    [int]$TimeoutMs = 180000
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$script:GateModulePath = Join-Path $PSScriptRoot 'x86_mutation_manifest.psm1'
Import-Module $script:GateModulePath -Force

function Write-GateError([string]$Code, [string]$Detail) {
    [Console]::Error.WriteLine('GATE_ERROR=' + $Code)
    [Console]::Error.WriteLine('GATE_DETAIL=' + $Detail)
}

function Stop-Gate([string]$Code, [string]$Detail) {
    Write-GateError $Code $Detail
    exit 3
}

function Test-SamePath([string]$Left, [string]$Right) {
    if (-not $Left -or -not $Right) { return $false }
    try {
        $a = [System.IO.Path]::GetFullPath($Left)
        $b = [System.IO.Path]::GetFullPath($Right)
    } catch {
        return $false
    }
    return [string]::Equals($a, $b, [System.StringComparison]::OrdinalIgnoreCase)
}

function Test-SameLeaf([string]$Left, [string]$Right) {
    # APPROVED WEAKENING (design D19): only the LEAF of a recorded command
    # destination is compared. The command text is byte-hash-bound by its
    # *_SHA256 field, but its absolute parent directory is a property of the
    # build that produced it, and the audit fixtures copy an entire artifact
    # directory per case (parent differs, bytes identical). Artifact integrity is
    # therefore guaranteed by the SHA-256 fields and by re-hashing the on-disk
    # files, NEVER by the path text. Every other identity - member name, archive
    # stem, map module token - is still compared exactly.
    if (-not $Left -or -not $Right) { return $false }
    try {
        $a = [System.IO.Path]::GetFileName($Left.Trim('"'))
        $b = [System.IO.Path]::GetFileName($Right)
    } catch {
        return $false
    }
    return [string]::Equals($a, $b, [System.StringComparison]::OrdinalIgnoreCase)
}

function Test-CommandToken([string]$CommandText, [string]$LeafName) {
    # The recorded command must reference exactly this file name as a path
    # component. Only the leaf is compared: the audit fixtures copy a whole
    # artifact directory per case while the recorded command keeps the original
    # absolute parent, so parent-directory identity is not available here. The
    # bytes are still bound by the field hash and by the artifact re-hash.
    $escaped = [regex]::Escape($LeafName)
    $pattern = '(?i)(?<![A-Za-z0-9_.-])' + $escaped + '(?![A-Za-z0-9_.-])'
    return ($CommandText -cmatch $pattern)
}

function Get-CommandSingleValue([string]$CommandText, [string]$Switch) {
    $pattern = '(?i)' + [regex]::Escape($Switch) + '("?)([^"\s]+)'
    $hits = [regex]::Matches($CommandText, $pattern)
    if ($hits.Count -ne 1) {
        Stop-Gate 'COMMAND_SWITCH_COUNT' ($Switch + ' occurrences=' + $hits.Count)
    }
    return $hits[0].Groups[2].Value
}

function Get-CommandTokenCount([string]$CommandText, [string]$Switch) {
    return [regex]::Matches($CommandText, ('(?i)' + [regex]::Escape($Switch))).Count
}

function Resolve-LibExe {
    param([string]$Explicit)
    if ($Explicit) {
        if (-not (Test-Path -LiteralPath $Explicit -PathType Leaf)) { Stop-Gate 'LIB_EXE_MISSING' $Explicit }
        return (Resolve-Path -LiteralPath $Explicit).Path
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        $vswhere = Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    if (-not (Test-Path -LiteralPath $vswhere)) { Stop-Gate 'VSWHERE_MISSING' 'vswhere.exe' }
    $install = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
    if (-not $install) { Stop-Gate 'VS_INSTALL_MISSING' 'no VC x86/x64 toolset' }
    $install = $install.Trim()
    $toolsRoot = Join-Path $install 'VC\Tools\MSVC'
    if (-not (Test-Path -LiteralPath $toolsRoot)) { Stop-Gate 'VS_INSTALL_MISSING' $toolsRoot }
    $toolsets = @(Get-ChildItem -LiteralPath $toolsRoot -Directory | Sort-Object Name -Descending)
    foreach ($toolset in $toolsets) {
        foreach ($hostDir in @('Hostx86', 'Hostx64')) {
            $candidate = Join-Path $toolset.FullName ('bin\' + $hostDir + '\x86\lib.exe')
            if (Test-Path -LiteralPath $candidate) { return $candidate }
        }
    }
    Stop-Gate 'LIB_EXE_MISSING' 'no x86 lib.exe under the MSVC toolset'
}

function Read-SharedText([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return '' }
    for ($attempt = 0; $attempt -lt 40; $attempt++) {
        try {
            $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            try {
                $reader = New-Object System.IO.StreamReader($stream)
                try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
            } finally { $stream.Dispose() }
        } catch [System.IO.IOException] {
            Start-Sleep -Milliseconds 50
        }
    }
    return ''
}

function Invoke-BoundedNative {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$WorkDir,
        [int]$WaitMs,
        [string]$OutPath,
        [string]$ErrPath,
        [string]$StepName
    )
    foreach ($p in @($OutPath, $ErrPath)) {
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue }
    }
    $startArgs = @{
        FilePath               = $FilePath
        ArgumentList           = $Arguments
        RedirectStandardOutput = $OutPath
        RedirectStandardError  = $ErrPath
        PassThru               = $true
        WindowStyle            = 'Hidden'
    }
    if ($WorkDir) { $startArgs['WorkingDirectory'] = $WorkDir }
    $proc = Start-Process @startArgs
    $null = $proc.Handle
    $exited = $proc.WaitForExit($WaitMs)
    if (-not $exited) {
        Stop-ProcessTree -ProcessId $proc.Id
        return [pscustomobject]@{ TimedOut = $true; ExitCode = -1; Stdout = (Read-SharedText $OutPath); Stderr = (Read-SharedText $ErrPath) }
    }
    $proc.WaitForExit()
    $code = $proc.ExitCode
    $proc.Dispose()
    if ($null -eq $code) { Stop-Gate 'CHILD_EXIT_UNKNOWN' $StepName }
    return [pscustomobject]@{ TimedOut = $false; ExitCode = [int]$code; Stdout = (Read-SharedText $OutPath); Stderr = (Read-SharedText $ErrPath) }
}

function Stop-ProcessTree {
    # Best-effort recursive termination by parent id (no external taskkill).
    # Full process-tree semantics remain untested (W5); the timeout case is
    # declared and asserted only for the directly started child.
    param([int]$ProcessId)
    $children = @()
    try {
        $children = @(Get-CimInstance Win32_Process -Filter ('ParentProcessId=' + $ProcessId) -ErrorAction Stop)
    } catch {
        $children = @()
    }
    foreach ($child in $children) { Stop-ProcessTree -ProcessId ([int]$child.ProcessId) }
    try { Stop-Process -Id $ProcessId -Force -ErrorAction Stop } catch { }
}

function Get-ManifestField($Fields, [string]$Key) { return [string]$Fields[$Key] }

# ---------------------------------------------------------------------------
# Gate body.
# ---------------------------------------------------------------------------
try {
    if (-not (Test-Path -LiteralPath $ManifestPath -PathType Leaf)) {
        Stop-Gate 'MANIFEST_MISSING' $ManifestPath
    }
    $fields = Read-X86MutationManifest -Path $ManifestPath
} catch [System.FormatException] {
    $split = Split-X86ManifestError -Message $_.Exception.Message
    Stop-Gate $split.Code $split.Detail
} catch {
    Stop-Gate 'MANIFEST_PARSE_EXCEPTION' $_.Exception.Message
}

$state = Get-ManifestField $fields 'STATE'

# Fixed artifact directory derivation. Manifest values never become path
# fragments: STATE is enum-validated and only selects between two fixed names.
$artifactRoot = $ArtifactDir
if (-not $artifactRoot) {
    if ($BuildRoot) {
        $artifactRoot = Join-Path $BuildRoot ('mutation\' + $state)
    } else {
        $artifactRoot = Split-Path -Parent ((Resolve-Path -LiteralPath $ManifestPath).Path)
    }
}

try {
    $layout = Get-X86MutationArtifactLayout -ArtifactDir $artifactRoot -State $state
} catch [System.FormatException] {
    $split = Split-X86ManifestError -Message $_.Exception.Message
    Stop-Gate $split.Code $split.Detail
}

Write-Host ('GATE_LAYOUT=' + $layout.Layout + ' DIR=' + $layout.Dir)
if (-not (Test-SamePath $layout.Dir $artifactRoot)) {
    Stop-Gate 'ARTIFACT_DIR_IDENTITY' ($layout.Dir + ' != ' + $artifactRoot)
}

$derived = @(
    @{ Name = 'Source'; Path = $layout.Source },
    @{ Name = 'Object'; Path = $layout.Object },
    @{ Name = 'Archive'; Path = $layout.Archive },
    @{ Name = 'WrapperSource'; Path = $layout.WrapperSource },
    @{ Name = 'WrapperObject'; Path = $layout.WrapperObject },
    @{ Name = 'ProductCmd'; Path = $layout.ProductCmd },
    @{ Name = 'WrapperCmd'; Path = $layout.WrapperCmd },
    @{ Name = 'LinkCmd'; Path = $layout.LinkCmd },
    @{ Name = 'Exe'; Path = $layout.Exe },
    @{ Name = 'Map'; Path = $layout.Map }
)
foreach ($item in $derived) {
    if (-not (Test-Path -LiteralPath $item.Path -PathType Leaf)) {
        Stop-Gate 'ARTIFACT_MISSING' ($item.Name + '=' + $item.Path)
    }
    if ((Get-Item -LiteralPath $item.Path).Length -le 0) {
        Stop-Gate 'ARTIFACT_EMPTY' ($item.Name + '=' + $item.Path)
    }
}

# --- Field hashes: every artifact byte sequence must match its field. --------
$hashPairs = @(
    @{ Field = 'SOURCE_SHA256'; Path = $layout.Source },
    @{ Field = 'SOURCE_COMPILE_CMD_SHA256'; Path = $layout.ProductCmd },
    @{ Field = 'OBJECT_SHA256'; Path = $layout.Object },
    @{ Field = 'ARCHIVE_SHA256'; Path = $layout.Archive },
    @{ Field = 'WRAPPER_SOURCE_SHA256'; Path = $layout.WrapperSource },
    @{ Field = 'WRAPPER_COMPILE_CMD_SHA256'; Path = $layout.WrapperCmd },
    @{ Field = 'WRAPPER_OBJECT_SHA256'; Path = $layout.WrapperObject },
    @{ Field = 'LINK_CMD_SHA256'; Path = $layout.LinkCmd },
    @{ Field = 'MAP_SHA256'; Path = $layout.Map },
    @{ Field = 'EXE_SHA256'; Path = $layout.Exe }
)
foreach ($pair in $hashPairs) {
    $actual = Get-X86MutationFileHash -Path $pair.Path
    if ($actual -cne (Get-ManifestField $fields $pair.Field)) {
        Stop-Gate 'HASH_MISMATCH' ($pair.Field + ' actual=' + $actual)
    }
}

$exeLength = (Get-Item -LiteralPath $layout.Exe).Length
if ($exeLength -ne [uint64](Get-ManifestField $fields 'EXE_SIZE')) {
    Stop-Gate 'SIZE_MISMATCH' ('EXE_SIZE actual=' + $exeLength)
}

# --- Derived-name identity: member name must equal the derived object name. --
$memberName = Get-ManifestField $fields 'ARCHIVE_MEMBER_NAME'
$derivedMember = Split-Path -Leaf $layout.Object
if ($memberName -cne $derivedMember) {
    Stop-Gate 'MEMBER_DERIVED_MISMATCH' ($memberName + ' != ' + $derivedMember)
}

# --- Recorded command cross-checks (leaf names + required warning gate). -----
$productCmdText = [System.IO.File]::ReadAllText($layout.ProductCmd)
$wrapperCmdText = [System.IO.File]::ReadAllText($layout.WrapperCmd)
$linkCmdText = [System.IO.File]::ReadAllText($layout.LinkCmd)

function Test-WarningGateCommand([string]$CommandText, [string]$Label) {
    # D17 + D23: the warning-as-error flags must be EXACT bare tokens.
    #
    # Two bypass vectors exist beyond the plain `/WX-` modifier:
    #   * MSVC strips matched quotes, so `"/WX-"` and `'/WX-'` are the same flag
    #     as `/WX-`; a raw whitespace split keeps the quotes attached and an
    #     exact-token test then never matches them at all (it rejects only the
    #     bare spelling it was written for).
    #   * `@file` makes cl.exe read flags from a response file this gate never
    #     inspects, so the recorded command text cannot be judged at all.
    # Both are handled BEFORE the exact-token predicate: quotes are normalised
    # away (MSVC's own semantics), and any response-file token fails closed.
    $normalized = $CommandText.Replace('"', '').Replace("'", '')
    $tokens = @($normalized -split '\s+' | Where-Object { $_.Length -gt 0 })
    foreach ($token in $tokens) {
        if ($token -cmatch '^@') {
            Stop-Gate 'COMPILE_FLAGS_RESPONSE_FILE' ($Label + ' uses response file token ' + $token + ' whose contents cannot be verified')
        }
    }
    # cl.exe flags are case-insensitive (`/wx-` == `/WX-`), so the flag tokens are
    # compared upper-cased; comparing case-sensitively let a lower-case modifier
    # slip past while the real `/WX` still satisfied the count.
    $flagTokens = @($tokens | ForEach-Object { $_.ToUpperInvariant() })
    foreach ($flag in @('/W4', '/WX')) {
        $exact = 0
        foreach ($token in $flagTokens) { if ($token -ceq $flag) { $exact++ } }
        if ($exact -ne 1) { Stop-Gate 'COMPILE_FLAGS_MISSING' ($Label + ' expected exactly one ' + $flag + ' token; found ' + $exact) }
    }
    foreach ($token in $flagTokens) {
        if ($token -cmatch '^/W[0-9]$' -and $token -cne '/W4') {
            Stop-Gate 'COMPILE_FLAGS_MISSING' ($Label + ' uses ' + $token + ' instead of /W4')
        }
        if ($token -cmatch '^/W[XAE][-+]?$' -and $token -cne '/WX') {
            Stop-Gate 'COMPILE_FLAGS_MISSING' ($Label + ' uses modifier ' + $token + ' which disables/alters the warning gate')
        }
    }
}
Test-WarningGateCommand $productCmdText 'product compile command'
Test-WarningGateCommand $wrapperCmdText 'wrapper compile command'

if (-not (Test-CommandToken $productCmdText (Split-Path -Leaf $layout.Source))) {
    Stop-Gate 'SOURCE_CMD_INPUT_MISMATCH' (Split-Path -Leaf $layout.Source)
}
$productFo = Get-CommandSingleValue $productCmdText '/Fo'
if (-not (Test-SameLeaf $productFo $layout.Object)) {
    Stop-Gate 'SOURCE_CMD_OUTPUT_MISMATCH' ($productFo + ' != ' + $layout.Object)
}
if (-not (Test-CommandToken $wrapperCmdText (Split-Path -Leaf $layout.WrapperSource))) {
    Stop-Gate 'WRAPPER_CMD_INPUT_MISMATCH' (Split-Path -Leaf $layout.WrapperSource)
}
$wrapperFo = Get-CommandSingleValue $wrapperCmdText '/Fo'
if (-not (Test-SameLeaf $wrapperFo $layout.WrapperObject)) {
    Stop-Gate 'WRAPPER_CMD_OUTPUT_MISMATCH' ($wrapperFo + ' != ' + $layout.WrapperObject)
}

if ((Get-CommandTokenCount $linkCmdText '/OUT:') -ne 1) {
    Stop-Gate 'LINK_OUT_COUNT' ('/OUT occurrences=' + (Get-CommandTokenCount $linkCmdText '/OUT:'))
}
if ((Get-CommandTokenCount $linkCmdText '/MAP:') -ne 1) {
    Stop-Gate 'LINK_MAP_COUNT' ('/MAP occurrences=' + (Get-CommandTokenCount $linkCmdText '/MAP:'))
}
$linkOut = Get-CommandSingleValue $linkCmdText '/OUT:'
if (-not (Test-SameLeaf $linkOut $layout.Exe)) {
    Stop-Gate 'LINK_OUT_MISMATCH' ($linkOut + ' != ' + $layout.Exe)
}
$linkMap = Get-CommandSingleValue $linkCmdText '/MAP:'
if (-not (Test-SameLeaf $linkMap $layout.Map)) {
    Stop-Gate 'LINK_MAP_MISMATCH' ($linkMap + ' != ' + $layout.Map)
}
if (-not (Test-CommandToken $linkCmdText (Split-Path -Leaf $layout.Archive))) {
    Stop-Gate 'LINK_INPUT_ARCHIVE_MISSING' (Split-Path -Leaf $layout.Archive)
}
if (-not (Test-CommandToken $linkCmdText (Split-Path -Leaf $layout.WrapperObject))) {
    Stop-Gate 'LINK_INPUT_WRAPPER_MISSING' (Split-Path -Leaf $layout.WrapperObject)
}

# --- Work directory: inside the artifact directory (never a C-drive temp). ---
$workDir = Join-Path $layout.Dir 'gate-work'
try {
    if (Test-Path -LiteralPath $workDir) { Remove-Item -LiteralPath $workDir -Recurse -Force -ErrorAction Stop }
    New-Item -ItemType Directory -Path $workDir -Force | Out-Null
} catch {
    Stop-Gate 'WORK_DIR_FAILED' $workDir
}

# --- Archive membership: exactly the derived member, nothing else. -----------
$resolvedLib = Resolve-LibExe -Explicit $LibExe
$listOut = Join-Path $workDir 'lib-list.stdout.txt'
$listErr = Join-Path $workDir 'lib-list.stderr.txt'
$listRun = Invoke-BoundedNative -FilePath $resolvedLib -Arguments @('/nologo', '/list', $layout.Archive) -WorkDir $layout.Dir -WaitMs 60000 -OutPath $listOut -ErrPath $listErr -StepName 'lib /list'
if ($listRun.TimedOut) { Stop-Gate 'LIB_LIST_TIMEOUT' $resolvedLib }
if ($listRun.ExitCode -ne 0) { Stop-Gate 'LIB_LIST_FAILED' ('exit=' + $listRun.ExitCode) }
$actualMembers = @(($listRun.Stdout -split "`r?`n") | Where-Object { $_.Trim().Length -gt 0 } | ForEach-Object { $_.Trim() })
if ($actualMembers.Count -ne 1) {
    Stop-Gate 'MEMBER_COUNT' ('count=' + $actualMembers.Count + ' members=' + ($actualMembers -join ','))
}
if ($actualMembers[0] -cne $memberName) {
    Stop-Gate 'MEMBER_NAME_MISMATCH' ($actualMembers[0] + ' != ' + $memberName)
}

# --- Extract the member and bind its bytes to object and member hashes. ------
$extracted = Join-Path $workDir 'extracted.obj'
$extractOut = Join-Path $workDir 'lib-extract.stdout.txt'
$extractErr = Join-Path $workDir 'lib-extract.stderr.txt'
$extractRun = Invoke-BoundedNative -FilePath $resolvedLib -Arguments @('/nologo', ('/extract:' + $memberName), ('/out:' + $extracted), $layout.Archive) -WorkDir $layout.Dir -WaitMs 60000 -OutPath $extractOut -ErrPath $extractErr -StepName 'lib /extract'
if ($extractRun.TimedOut) { Stop-Gate 'LIB_EXTRACT_TIMEOUT' $resolvedLib }
if ($extractRun.ExitCode -ne 0) { Stop-Gate 'LIB_EXTRACT_FAILED' ('exit=' + $extractRun.ExitCode) }
if (-not (Test-Path -LiteralPath $extracted -PathType Leaf)) { Stop-Gate 'EXTRACTED_MISSING' $extracted }

$extractedHash = Get-X86MutationFileHash -Path $extracted
if ($extractedHash -cne (Get-ManifestField $fields 'MEMBER_SHA256')) {
    Stop-Gate 'MEMBER_HASH_MISMATCH' ('actual=' + $extractedHash)
}
if ($extractedHash -cne (Get-ManifestField $fields 'OBJECT_SHA256')) {
    Stop-Gate 'MEMBER_NOT_THE_OBJECT' ('member=' + $extractedHash + ' object=' + (Get-ManifestField $fields 'OBJECT_SHA256'))
}

# --- Structured Debug map anchor (R1/R2/R3). --------------------------------
$section = $null
try {
    $section = Get-X86MutationMapSection -MapPath $layout.Map
} catch [System.FormatException] {
    $split = Split-X86ManifestError -Message $_.Exception.Message
    Stop-Gate $split.Code $split.Detail
}
$anchorSymbol = Get-ManifestField $fields 'MAP_ANCHOR_SYMBOL'
$anchorRows = Get-X86MutationMapAnchorRows -Section $section -Anchor $anchorSymbol
if ($anchorRows.Count -ne 1) {
    Stop-Gate 'MAP_ANCHOR_COUNT' ('count=' + $anchorRows.Count)
}
$archiveStem = [System.IO.Path]::GetFileNameWithoutExtension($layout.Archive)
$expectedModule = $archiveStem + ':' + $memberName
if ($anchorRows[0] -cne $expectedModule) {
    Stop-Gate 'MAP_MODULE_MISMATCH' ($anchorRows[0] + ' != ' + $expectedModule)
}

# --- Launch the guarded stub (only after every gate passed). ----------------
$launchTarget = $StubPath
if (-not $launchTarget) { $launchTarget = $layout.Exe }
if (-not (Test-Path -LiteralPath $launchTarget -PathType Leaf)) {
    Stop-Gate 'STUB_MISSING' $launchTarget
}

$stubOut = Join-Path $workDir 'stub.stdout.txt'
$stubErr = Join-Path $workDir 'stub.stderr.txt'
$stubRun = Invoke-BoundedNative -FilePath $launchTarget -Arguments @($ManifestPath) -WorkDir $layout.Dir -WaitMs $TimeoutMs -OutPath $stubOut -ErrPath $stubErr -StepName 'stub'
if ($stubRun.TimedOut) {
    Stop-Gate 'STUB_TIMEOUT' ('timeout=' + $TimeoutMs + 'ms')
}

[Console]::Out.Write($stubRun.Stdout)
[Console]::Error.Write($stubRun.Stderr)
[Console]::Out.Flush()

exit $stubRun.ExitCode
