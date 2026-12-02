# Audit-B executable contract matrix for the x86 mutation provenance gate.
#
# Independent of audit A (never reads or writes audit A's files). This harness
# never edits product scripts; it drives an audit oracle (candidate_gate_b.ps1)
# built on a real x86 fixture (fixture_build_b.ps1) and asserts:
#   * the valid control launches the guarded stub (exit 0 + STUB_EXECUTED=True);
#   * every malformed/mismatched case exits non-zero with a GATE_ERROR and
#     leaves no stub marker;
#   * the legacy runner is RED on a manifest with corrupted EXE+archive hashes
#     (P-red, raw evidence preserved);
#   * attribution: for each tampered field, flipping exactly the owning
#     predicate in the oracle makes ONLY that case reach the stub, sibling
#     cases stay rejected, and restoring the oracle rejects it again.
#
# All children run under Start-Process + bounded WaitForExit. No C-drive paths.

param(
    [Parameter(Mandatory = $true)]
    [string]$RunnerPath,

    [Parameter(Mandatory = $true)]
    [string]$BuildRoot,

    [string]$SourceRoot = 'F:\crpc',

    [ValidateSet('mutant', 'restored-control')]
    [string]$State = 'mutant',

    [ValidateSet('', 'all', 'attribution', 'matrix', 'pred')]
    [string]$MutationSelector = '',

    [string]$OutRoot = '',

    [int]$TimeoutMs = 60000,

    [string]$LegacyRunnerPath = '',

    [string]$OracleRoot = '',

    [string]$GatePath = '',

    [string]$StubPath = '',

    [switch]$SkipAttribution,

    [switch]$SkipRed
)

$ErrorActionPreference = 'Stop'

# The oracle is evidence-only machinery (design line 7), never product code, so
# it lives in the audit scratch domain instead of the tracked tests/ tree.
$script:OracleRoot = if ($OracleRoot) { $OracleRoot } else { Join-Path $PSScriptRoot '..\..\..\.opencode\tmp\ci-audit-x86-exec-b\oracle' }
if (-not (Test-Path -LiteralPath $script:OracleRoot)) { throw ('Oracle root not found: ' + $script:OracleRoot) }
$script:OracleRoot = (Resolve-Path -LiteralPath $script:OracleRoot).Path
$script:GatePath = if ($GatePath) { $GatePath } else { Join-Path $script:OracleRoot 'candidate_gate_b.ps1' }
$script:FixtureBuilder = Join-Path $script:OracleRoot 'fixture_build_b.ps1'
# The stub is a build output, never tracked. Prefer the out-of-tree build
# product; if it is absent, compile it on demand into the same out-of-tree
# stub directory (never into the tracked tests/ tree).
$script:StubDir = Join-Path (Split-Path -Parent $script:OracleRoot) 'stub'
$script:StubPath = if ($StubPath) { $StubPath } else { Join-Path $script:StubDir 'runner_stub_b.exe' }
$script:StubSource = Join-Path $PSScriptRoot 'runner_stub_b.cpp'
if (-not (Test-Path -LiteralPath $script:StubPath)) {
    $buildCmd = Join-Path $script:StubDir 'build-stub.cmd'
    if (-not (Test-Path -LiteralPath $buildCmd)) { throw ('Stub build script not found: ' + $buildCmd) }
    if (-not (Test-Path -LiteralPath $script:StubDir)) { New-Item -ItemType Directory -Path $script:StubDir -Force | Out-Null }
    $bp = Start-Process -FilePath $buildCmd -PassThru -WindowStyle Hidden
    $null = $bp.Handle
    if (-not $bp.WaitForExit(300000)) { Stop-Process -Id $bp.Id -Force -ErrorAction SilentlyContinue; throw 'Stub build timed out' }
    if ($bp.ExitCode -ne 0) { throw ('Stub build failed with exit ' + $bp.ExitCode) }
}
if (-not (Test-Path -LiteralPath $script:StubPath)) { throw ('Stub not found after build: ' + $script:StubPath) }
if ($script:StubPath.StartsWith($PSScriptRoot, [StringComparison]::OrdinalIgnoreCase)) {
    throw ('Stub must not be produced inside the tracked tests tree: ' + $script:StubPath)
}

if (-not $OutRoot) { $OutRoot = Join-Path $BuildRoot 'contract-b' }
$script:OutRoot = $OutRoot
$script:FixtureRoot = Join-Path $OutRoot 'fixture'
$script:CasesRoot = Join-Path $OutRoot 'cases'
$script:RawRoot = Join-Path $OutRoot 'raw'
$script:MarkerRoot = Join-Path $OutRoot 'markers'
foreach ($dir in @($OutRoot, $script:FixtureRoot, $script:CasesRoot, $script:RawRoot, $script:MarkerRoot)) {
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
}

$script:Results = New-Object System.Collections.ArrayList
$script:Failures = New-Object System.Collections.ArrayList
$script:FixtureMeta = $null
$script:LibExe = ''

# ---------------------------------------------------------------------------
# Byte/file helpers.
# ---------------------------------------------------------------------------
function Write-AsciiFile([string]$Path, [string]$Text) {
    $dir = Split-Path -Parent $Path
    if ($dir -and -not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    [IO.File]::WriteAllBytes($Path, [Text.Encoding]::ASCII.GetBytes($Text))
}

function Get-BaseFields([string]$ManifestPath) {
    $fields = [ordered]@{}
    foreach ($line in [IO.File]::ReadAllLines($ManifestPath)) {
        if ($line.Length -eq 0) { continue }
        $eq = $line.IndexOf('=')
        $fields[$line.Substring(0, $eq)] = $line.Substring($eq + 1)
    }
    return $fields
}

$script:SchemaKeys = @(
    'MAGIC', 'VERSION', 'STATE', 'ARCH', 'CONFIG', 'TEST_ID', 'SOURCE_ID',
    'SOURCE_SHA256', 'SOURCE_COMPILE_CMD_SHA256', 'OBJECT_SHA256',
    'ARCHIVE_SHA256', 'ARCHIVE_MEMBER_NAME', 'MEMBER_SHA256',
    'WRAPPER_SOURCE_SHA256', 'WRAPPER_COMPILE_CMD_SHA256', 'WRAPPER_OBJECT_SHA256',
    'LINK_CMD_SHA256', 'MAP_SHA256', 'MAP_ANCHOR_SYMBOL', 'EXE_SHA256', 'EXE_SIZE'
)

function Write-ManifestFields([string]$Path, [System.Collections.IDictionary]$Fields, [string[]]$Order = $null) {
    if (-not $Order) { $Order = @($Fields.Keys) }
    $lines = @()
    foreach ($key in $Order) { $lines += ($key + '=' + [string]$Fields[$key]) }
    Write-AsciiFile $Path (($lines -join "`n") + "`n")
}

# ---------------------------------------------------------------------------
# Fixture.
# ---------------------------------------------------------------------------
function Ensure-Fixture() {
    $metaPath = Join-Path $script:FixtureRoot 'fixture-b-meta.json'
    if (-not (Test-Path -LiteralPath $metaPath)) {
        $outFile = Join-Path $OutRoot 'fixture-build.stdout.txt'
        $errFile = Join-Path $OutRoot 'fixture-build.stderr.txt'
        $proc = Start-Process -FilePath 'powershell.exe' -ArgumentList @(
            '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"' + $script:FixtureBuilder + '"'),
            '-BuildRoot', ('"' + $script:FixtureRoot + '"'), '-State', 'both'
        ) -RedirectStandardOutput $outFile -RedirectStandardError $errFile -PassThru -WindowStyle Hidden
        $null = $proc.Handle
        if (-not $proc.WaitForExit(900000)) {
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            throw 'Fixture build timed out'
        }
        $proc.WaitForExit()
        if ($proc.ExitCode -ne 0) { throw ('Fixture build failed: ' + [IO.File]::ReadAllText($errFile)) }
    }
    $script:FixtureMeta = [IO.File]::ReadAllText($metaPath) | ConvertFrom-Json
    $script:LibExe = $script:FixtureMeta.Toolchain.LibExe
    if (-not (Test-Path -LiteralPath $script:StubPath)) { throw ('Runner stub missing: ' + $script:StubPath) }
}

function New-CaseDir([string]$CaseId) {
    $target = Join-Path $script:CasesRoot $CaseId
    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $script:FixtureRoot ('mutation\' + $State)) -Destination $target -Recurse -Force
    return $target
}

function Get-CaseManifest([string]$CaseDir) { return Join-Path $CaseDir 'provenance.manifest.txt' }
function Get-CaseMap([string]$CaseDir) { return Join-Path $CaseDir ('product-' + $State + '-wrapped.map') }
function Get-CaseArchive([string]$CaseDir) { return Join-Path $CaseDir ('crpc-' + $State + '.lib') }
function Get-CaseExe([string]$CaseDir) { return Join-Path $CaseDir ('product-' + $State + '-wrapped.exe') }

# ---------------------------------------------------------------------------
# Process driving (SEH-safe, bounded).
# ---------------------------------------------------------------------------
function Invoke-GateProcess([string]$GatePath, [string]$ManifestPath, [string]$ArtifactDir, [string]$RawDir, [string]$CaseId, [hashtable]$ExtraEnv = @{}) {
    New-Item -ItemType Directory -Path $RawDir -Force | Out-Null
    $out = Join-Path $RawDir 'gate.stdout.txt'
    $err = Join-Path $RawDir 'gate.stderr.txt'
    $marker = Join-Path $script:MarkerRoot ($CaseId + '.marker.txt')
    Remove-Item -LiteralPath $marker -Force -ErrorAction SilentlyContinue
    $saved = @{}
    $env:CRPC_X86_STUB_MARKER = $marker
    foreach ($k in $ExtraEnv.Keys) { $saved[$k] = [Environment]::GetEnvironmentVariable($k); [Environment]::SetEnvironmentVariable($k, $ExtraEnv[$k]) }
    try {
        $proc = Start-Process -FilePath 'powershell.exe' -ArgumentList @(
            '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"' + $GatePath + '"'),
            '-ManifestPath', ('"' + $ManifestPath + '"'),
            '-BuildRoot', ('"' + $script:FixtureRoot + '"'),
            '-ArtifactDir', ('"' + $ArtifactDir + '"'),
            '-StubPath', ('"' + $script:StubPath + '"'),
            '-LibExe', ('"' + $script:LibExe + '"'),
            '-TimeoutMs', [string]$TimeoutMs
        ) -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
        $null = $proc.Handle
        if (-not $proc.WaitForExit($TimeoutMs + 60000)) {
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            return [pscustomobject]@{ ExitCode = -999; Timeout = $true; Marker = $false; Stdout = $out; Stderr = $err }
        }
        $proc.WaitForExit()
        $code = $proc.ExitCode
    } finally {
        Remove-Item Env:\CRPC_X86_STUB_MARKER -ErrorAction SilentlyContinue
        foreach ($k in $saved.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k]) }
    }
    $markerFile = Test-Path -LiteralPath $marker
    $stdoutText = ''
    if (Test-Path -LiteralPath $out) { $stdoutText = [IO.File]::ReadAllText($out) }
    $markerPrinted = $stdoutText -match 'STUB_EXECUTED=True'
    return [pscustomobject]@{
        ExitCode = $code; Timeout = $false
        Marker = ($markerFile -or $markerPrinted)
        MarkerFile = $markerFile; MarkerPrinted = $markerPrinted
        Stdout = $out; Stderr = $err
    }
}

function Get-GateCodes([string]$StderrPath) {
    if (-not (Test-Path -LiteralPath $StderrPath)) { return @() }
    return @([IO.File]::ReadAllLines($StderrPath) | Where-Object { $_ -like 'GATE_ERROR=*' } | ForEach-Object { $_.Substring('GATE_ERROR='.Length) })
}

# ---------------------------------------------------------------------------
# Case registry.
# ---------------------------------------------------------------------------
# Each case: Id, Kind ('positive' | 'reject'), ArtifactDir, Manifest,
# Expected (positive: 'exit0+marker'; reject: array of acceptable codes),
# MinAcceptable / UniquelyAttributable flags, OwnerMutations (array of
# @{Search;Replace}), Controls (default global siblings), Description.
$script:Cases = New-Object System.Collections.ArrayList

function Add-Case([hashtable]$Case) {
    $script:Cases.Add([pscustomobject]$Case) | Out-Null
}

function Add-PositiveCase([string]$Id, [string]$CaseDir, [string]$Note = '') {
    Add-Case @{
        Id = $Id; Kind = 'positive'; ArtifactDir = $CaseDir; Manifest = (Get-CaseManifest $CaseDir)
        Expected = @(); Note = $Note; OwnerMutations = @(); Description = $Id
    }
}

function Add-RejectCase([string]$Id, [string]$CaseDir, [string[]]$ExpectedCodes, [array]$OwnerMutations = @(), [string]$Note = '') {
    Add-Case @{
        Id = $Id; Kind = 'reject'; ArtifactDir = $CaseDir; Manifest = (Get-CaseManifest $CaseDir)
        Expected = $ExpectedCodes; Note = $Note; OwnerMutations = $OwnerMutations; Description = $Id
    }
}

function Run-Cases([string]$GatePath, [array]$Cases, [string]$RawPrefix) {
    $outcomes = @{}
    foreach ($case in $Cases) {
        $raw = Join-Path $script:RawRoot ($RawPrefix + $case.Id)
        $r = Invoke-GateProcess -GatePath $GatePath -ManifestPath $case.Manifest -ArtifactDir $case.ArtifactDir -RawDir $raw -CaseId ($RawPrefix + $case.Id)
        $codes = @(Get-GateCodes $r.Stderr)
        if ($case.Kind -eq 'positive') {
            $ok = ($r.ExitCode -eq 0) -and $r.Marker
            $expected = 'exit 0 + STUB_EXECUTED=True'
        } else {
            # Frozen contract (R-errorcode ruling): rejection requires BOTH a
            # nonzero exit AND the absence of the stub marker. Diagnostic codes
            # are recorded but never asserted, so renaming a code cannot fail a
            # semantically correct gate. Ownership is proven separately by
            # flipping the owning predicate (see Run-Attribution), not by code.
            $ok = ($r.ExitCode -ne 0) -and (-not $r.Marker)
            $expected = 'nonzero + no marker'
        }
        $outcomes[$case.Id] = [pscustomobject]@{
            Id = $case.Id; Kind = $case.Kind; Ok = $ok; Expected = $expected
            ExitCode = $r.ExitCode; Marker = $r.Marker; Codes = $codes
            Timeout = $r.Timeout; Stdout = $r.Stdout; Stderr = $r.Stderr
            Actual = ('exit=' + $r.ExitCode + ' marker=' + $r.Marker + ' codes=[' + ($codes -join ',') + '] timeout=' + $r.Timeout)
        }
    }
    return $outcomes
}

# ---------------------------------------------------------------------------
# Fixture-derived building blocks.
# ---------------------------------------------------------------------------
function Get-FixtureAnchors() {
    $meta = $script:FixtureMeta.States.$State
    $manifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')
    $fields = Get-BaseFields $manifest
    return [pscustomobject]@{
        Anchor = $fields['MAP_ANCHOR_SYMBOL']
        Member = $fields['ARCHIVE_MEMBER_NAME']
        ArchiveStem = [IO.Path]::GetFileNameWithoutExtension($meta.ArchivePath)
        MapPath = $meta.MapPath
        Meta = $meta
    }
}

# ---------------------------------------------------------------------------
# Schema / byte cases.
# ---------------------------------------------------------------------------
function Build-SchemaCases() {
    $baseManifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')
    $baseLines = [IO.File]::ReadAllLines($baseManifest)
    $baseText = [IO.File]::ReadAllText($baseManifest)

    # 21-line structural cases (manifest text stays 21 lines unless noted).
    $caseDir = New-CaseDir 'schema-missing-field'; $f = Get-BaseFields $baseManifest
    $order = @($script:SchemaKeys | Where-Object { $_ -ne 'MAP_SHA256' })
    Write-ManifestFields (Get-CaseManifest $caseDir) $f $order
    Add-RejectCase 'schema-missing-field' $caseDir @('LINE_COUNT')

    $caseDir = New-CaseDir 'schema-duplicate-key'; $f = Get-BaseFields $baseManifest
    $order = @($baseLines | ForEach-Object { $_.Split('=')[0] })
    $order = @($order | Where-Object { $_ -ne 'MAP_SHA256' }) + @('EXE_SIZE')
    Write-ManifestFields (Get-CaseManifest $caseDir) $f $order
    Add-RejectCase 'schema-duplicate-key' $caseDir @('DUPLICATE_KEY')

    $caseDir = New-CaseDir 'schema-unknown-key'; $f = Get-BaseFields $baseManifest
    $order = @($baseLines | ForEach-Object { $_.Split('=')[0] } | Where-Object { $_ -ne 'MAP_SHA256' })
    $order = @($order[0..9]) + @('BOGUS_KEY') + @($order[10..($order.Count - 1)])
    $f['BOGUS_KEY'] = 'value'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f $order
    Add-RejectCase 'schema-unknown-key' $caseDir @('UNKNOWN_KEY')

    $caseDir = New-CaseDir 'schema-reordered'; $f = Get-BaseFields $baseManifest
    $order = @($baseLines | ForEach-Object { $_.Split('=')[0] })
    $tmp = $order[6]; $order[6] = $order[7]; $order[7] = $tmp   # SOURCE_ID <-> SOURCE_SHA256
    Write-ManifestFields (Get-CaseManifest $caseDir) $f $order
    Add-RejectCase 'schema-reordered' $caseDir @('KEY_ORDER')

    $caseDir = New-CaseDir 'schema-empty-value'; $f = Get-BaseFields $baseManifest
    $f['MAP_SHA256'] = ''
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-empty-value' $caseDir @('EMPTY_VALUE')

    $caseDir = New-CaseDir 'schema-value-space'; $f = Get-BaseFields $baseManifest
    $f['TEST_ID'] = 'crpc_test_text_encoding '
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-value-space' $caseDir @('VALUE_WHITESPACE')

    foreach ($spec in @(
        @{ Id = 'schema-hash-upper'; Field = 'EXE_SHA256'; Value = { param($v) $v.ToUpperInvariant() } },
        @{ Id = 'schema-hash-short'; Field = 'EXE_SHA256'; Value = { param($v) $v.Substring(0, 63) } },
        @{ Id = 'schema-hash-long'; Field = 'EXE_SHA256'; Value = { param($v) $v + 'a' } },
        @{ Id = 'schema-hash-nonhex'; Field = 'EXE_SHA256'; Value = { param($v) ('g' * 64) } }
    )) {
        $caseDir = New-CaseDir $spec.Id; $f = Get-BaseFields $baseManifest
        $f[$spec.Field] = & $spec.Value $f[$spec.Field]
        Write-ManifestFields (Get-CaseManifest $caseDir) $f
        Add-RejectCase $spec.Id $caseDir @('HASH_FORMAT')
    }

    foreach ($spec in @(
        @{ Id = 'schema-bad-magic'; Field = 'MAGIC'; Value = 'CRPC-X86-MUTATION-PROVENANCX'; Search = 'if ($fields[''MAGIC''] -cne ''CRPC-X86-MUTATION-PROVENANCE'') { New-GateError ''FIXED_LITERAL'' ''MAGIC'' }' },
        @{ Id = 'schema-bad-version'; Field = 'VERSION'; Value = '2'; Search = 'if ($fields[''VERSION''] -cne ''1'') { New-GateError ''FIXED_LITERAL'' ''VERSION'' }' },
        @{ Id = 'schema-bad-arch'; Field = 'ARCH'; Value = 'x64'; Search = 'if ($fields[''ARCH''] -cne ''x86'') { New-GateError ''FIXED_LITERAL'' ''ARCH'' }' },
        @{ Id = 'schema-bad-config'; Field = 'CONFIG'; Value = 'Release'; Search = 'if ($fields[''CONFIG''] -cne ''Debug'') { New-GateError ''FIXED_LITERAL'' ''CONFIG'' }' },
        @{ Id = 'schema-bad-test-id'; Field = 'TEST_ID'; Value = 'crpc_test_other'; Search = 'if ($fields[''TEST_ID''] -cne ''crpc_test_text_encoding'') { New-GateError ''FIXED_LITERAL'' ''TEST_ID'' }' },
        @{ Id = 'schema-bad-source-id'; Field = 'SOURCE_ID'; Value = 'src/text/other.cpp'; Search = 'if ($fields[''SOURCE_ID''] -cne ''src/text/charset.cpp'') { New-GateError ''FIXED_LITERAL'' ''SOURCE_ID'' }' }
    )) {
        $caseDir = New-CaseDir $spec.Id; $f = Get-BaseFields $baseManifest
        $f[$spec.Field] = $spec.Value
        Write-ManifestFields (Get-CaseManifest $caseDir) $f
        $owner = @(@{ Search = $spec.Search; Replace = (Get-PermissiveMutation $spec.Search) })
        Add-RejectCase $spec.Id $caseDir @('FIXED_LITERAL') $owner
    }

    $caseDir = New-CaseDir 'schema-exe-size-zero'; $f = Get-BaseFields $baseManifest
    $f['EXE_SIZE'] = '0'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-exe-size-zero' $caseDir @('EXE_SIZE_FORMAT')

    $caseDir = New-CaseDir 'schema-exe-size-leading-zero'; $f = Get-BaseFields $baseManifest
    $f['EXE_SIZE'] = '0' + $f['EXE_SIZE']
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-exe-size-leading-zero' $caseDir @('EXE_SIZE_NOT_CANONICAL', 'EXE_SIZE_FORMAT')

    $caseDir = New-CaseDir 'schema-exe-size-nonnumeric'; $f = Get-BaseFields $baseManifest
    $f['EXE_SIZE'] = '12x'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-exe-size-nonnumeric' $caseDir @('EXE_SIZE_FORMAT')

    $caseDir = New-CaseDir 'schema-member-name-space'; $f = Get-BaseFields $baseManifest
    $f['ARCHIVE_MEMBER_NAME'] = 'charset mutant.obj'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    # A space hits VALUE_WHITESPACE in the parser before MEMBER_NAME_SYNTAX.
    Add-RejectCase 'schema-member-name-space' $caseDir @('VALUE_WHITESPACE', 'MEMBER_NAME_SYNTAX')

    $caseDir = New-CaseDir 'schema-anchor-space'; $f = Get-BaseFields $baseManifest
    $f['MAP_ANCHOR_SYMBOL'] = 'codec_to_utf8|symbol'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-anchor-space' $caseDir @('MAP_ANCHOR_SYNTAX')

    # Raw-byte cases.
    $caseDir = New-CaseDir 'schema-bom'
    Set-ContentBytes (Get-CaseManifest $caseDir) ([byte[]](0xEF, 0xBB, 0xBF) + [IO.File]::ReadAllBytes((Get-CaseManifest $caseDir)))
    Add-RejectCase 'schema-bom' $caseDir @('BOM_PRESENT')

    $caseDir = New-CaseDir 'schema-nul'
    $bytes = [IO.File]::ReadAllBytes((Get-CaseManifest $caseDir))
    Set-ContentBytes (Get-CaseManifest $caseDir) ($bytes + [byte[]](0x00))
    Add-RejectCase 'schema-nul' $caseDir @('BYTE_NOT_ALLOWED')

    $caseDir = New-CaseDir 'schema-crlf'
    $text = [IO.File]::ReadAllText((Get-CaseManifest $caseDir))
    Write-AsciiFile (Get-CaseManifest $caseDir) ($text -replace "`n", "`r`n")
    Add-RejectCase 'schema-crlf' $caseDir @('BYTE_NOT_ALLOWED')

    $caseDir = New-CaseDir 'schema-tab'
    $text = [IO.File]::ReadAllText((Get-CaseManifest $caseDir))
    Write-AsciiFile (Get-CaseManifest $caseDir) ($text -replace 'EXE_SIZE=', "EXE_SIZE=`t")
    Add-RejectCase 'schema-tab' $caseDir @('BYTE_NOT_ALLOWED')

    $caseDir = New-CaseDir 'schema-highbit'
    $bytes = [IO.File]::ReadAllBytes((Get-CaseManifest $caseDir))
    Set-ContentBytes (Get-CaseManifest $caseDir) ($bytes + [byte[]](0xC3, 0xA9))
    Add-RejectCase 'schema-highbit' $caseDir @('BYTE_NOT_ALLOWED')

    $caseDir = New-CaseDir 'schema-no-terminal-lf'
    $bytes = [IO.File]::ReadAllBytes((Get-CaseManifest $caseDir))
    $trimmed = New-Object byte[] ($bytes.Length - 1)
    [Array]::Copy($bytes, $trimmed, $trimmed.Length)
    Set-ContentBytes (Get-CaseManifest $caseDir) $trimmed
    Add-RejectCase 'schema-no-terminal-lf' $caseDir @('TERMINAL_LF_MISSING')

    $caseDir = New-CaseDir 'schema-double-terminal-lf'
    $bytes = [IO.File]::ReadAllBytes((Get-CaseManifest $caseDir))
    Set-ContentBytes (Get-CaseManifest $caseDir) ($bytes + [byte[]](0x0A))
    Add-RejectCase 'schema-double-terminal-lf' $caseDir @('TERMINAL_LF_DOUBLE')

    $caseDir = New-CaseDir 'schema-empty-line'
    $text = [IO.File]::ReadAllText((Get-CaseManifest $caseDir))
    $parts = $text.Split("`n")
    $rebuilt = @($parts[0..4]) + @('') + @($parts[5..($parts.Count - 1)])
    Write-AsciiFile (Get-CaseManifest $caseDir) (($rebuilt -join "`n"))
    Add-RejectCase 'schema-empty-line' $caseDir @('EMPTY_LINE', 'LINE_COUNT')

    $caseDir = New-CaseDir 'schema-file-4097'
    $text = [IO.File]::ReadAllText((Get-CaseManifest $caseDir))
    $junk = (@(1..25) | ForEach-Object { 'JUNK' + $_ + '=' + ('x' * 200) }) -join "`n"
    Write-AsciiFile (Get-CaseManifest $caseDir) ($text + $junk + "`n")
    Add-RejectCase 'schema-file-4097' $caseDir @('FILE_TOO_LARGE')

    # Line length boundary: 256-byte value passes the cap (rejected later by the
    # literal rule), 257-byte value is cut by LINE_TOO_LONG.
    $caseDir = New-CaseDir 'schema-line-256'; $f = Get-BaseFields $baseManifest
    $f['TEST_ID'] = 'x' * 248
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-line-256' $caseDir @('FIXED_LITERAL')

    $caseDir = New-CaseDir 'schema-line-257'; $f = Get-BaseFields $baseManifest
    $f['TEST_ID'] = 'x' * 249
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'schema-line-257' $caseDir @('LINE_TOO_LONG')
}

function Set-ContentBytes([string]$Path, [byte[]]$Bytes) { [IO.File]::WriteAllBytes($Path, $Bytes) }

# ---------------------------------------------------------------------------
# Single-field tamper cases (+ pairwise positive twin).
# ---------------------------------------------------------------------------
function Build-FieldCases() {
    $baseManifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')
    $baseFields = Get-BaseFields $baseManifest

    $defs = @(
        @{ Id = 'field-source-sha'; Field = 'SOURCE_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.Source) -ne $fields[''SOURCE_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''SOURCE_SHA256'' }' },
        @{ Id = 'field-compile-cmd-sha'; Field = 'SOURCE_COMPILE_CMD_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.CompileCmd) -ne $fields[''SOURCE_COMPILE_CMD_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''SOURCE_COMPILE_CMD_SHA256'' }' },
        @{ Id = 'field-object-sha'; Field = 'OBJECT_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.Object) -ne $fields[''OBJECT_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''OBJECT_SHA256'' }' },
        @{ Id = 'field-archive-sha'; Field = 'ARCHIVE_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.Archive) -ne $fields[''ARCHIVE_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''ARCHIVE_SHA256'' }' },
        @{ Id = 'field-member-sha'; Field = 'MEMBER_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $extractedPath) -ne $fields[''MEMBER_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''MEMBER_SHA256(extracted)'' }' },
        @{ Id = 'field-wrapper-source-sha'; Field = 'WRAPPER_SOURCE_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.WrapperSource) -ne $fields[''WRAPPER_SOURCE_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''WRAPPER_SOURCE_SHA256'' }' },
        @{ Id = 'field-wrapper-cmd-sha'; Field = 'WRAPPER_COMPILE_CMD_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.WrapperCmd) -ne $fields[''WRAPPER_COMPILE_CMD_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''WRAPPER_COMPILE_CMD_SHA256'' }' },
        @{ Id = 'field-wrapper-object-sha'; Field = 'WRAPPER_OBJECT_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.WrapperObject) -ne $fields[''WRAPPER_OBJECT_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''WRAPPER_OBJECT_SHA256'' }' },
        @{ Id = 'field-link-cmd-sha'; Field = 'LINK_CMD_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.LinkCmd) -ne $fields[''LINK_CMD_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''LINK_CMD_SHA256'' }' },
        @{ Id = 'field-map-sha'; Field = 'MAP_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.Map) -ne $fields[''MAP_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''MAP_SHA256'' }' },
        @{ Id = 'field-exe-sha'; Field = 'EXE_SHA256'; Tamper = { param($v) 'f' * 64 }
           Search = 'if ((Get-HashOf $derived.Exe) -ne $fields[''EXE_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''EXE_SHA256'' }' },
        @{ Id = 'field-exe-size'; Field = 'EXE_SIZE'; Tamper = { param($v) [string]([uint64]$v + 1) }
           Search = 'if (((Get-Item -LiteralPath $derived.Exe).Length) -ne [uint64]$fields[''EXE_SIZE'']) { New-GateError ''SIZE_MISMATCH'' ''EXE_SIZE'' }' },
        @{ Id = 'field-map-anchor'; Field = 'MAP_ANCHOR_SYMBOL'; Tamper = { param($v) $v + 'Z' }
           Search = @(
               @{ Search = 'if ($anchorHits.Count -ne 1) { New-GateError ''MAP_ANCHOR_COUNT'''; Replace = 'if ($false) { New-GateError ''MAP_ANCHOR_COUNT''' },
               @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
           ) }
    )

    foreach ($def in $defs) {
        $caseDir = New-CaseDir $def.Id
        $f = Get-BaseFields (Get-CaseManifest $caseDir)
        $f[$def.Field] = & $def.Tamper $f[$def.Field]
        Write-ManifestFields (Get-CaseManifest $caseDir) $f
        $owner = @()
        if ($def.Search -is [array]) { $owner = $def.Search } else { $owner = @(@{ Search = $def.Search; Replace = (Get-PermissiveMutation $def.Search) }) }
        Add-RejectCase $def.Id $caseDir @('HASH_MISMATCH', 'SIZE_MISMATCH', 'MAP_ANCHOR_COUNT', 'MAP_MODULE_MISMATCH') $owner

        # Pairwise twin: identical artifact copy, manifest restored to pristine
        # (only this field differs between the pair).
        $pairDir = New-CaseDir ('pair-' + $def.Id)
        Copy-Item -LiteralPath $baseManifest -Destination (Get-CaseManifest $pairDir) -Force
        Add-PositiveCase ('pair-' + $def.Id) $pairDir ('pristine twin of ' + $def.Id)
    }

    # Member-name tamper requires both cross-checks; keep it separate.
    $caseDir = New-CaseDir 'field-member-name'
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['ARCHIVE_MEMBER_NAME'] = [IO.Path]::GetFileNameWithoutExtension($f['ARCHIVE_MEMBER_NAME']) + '-wrong.obj'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    $owner = @(
        @{ Search = 'if ($actualMembers[0] -cne $fields[''ARCHIVE_MEMBER_NAME'']) {'; Replace = 'if ($false) {' },
        @{ Search = 'if ($actualMembers[0] -cne (Split-Path $derived.Object -Leaf)) {'; Replace = 'if ($false) {' },
        @{ Search = 'if ($extractProc.ExitCode -ne 0) { New-GateError ''LIB_EXTRACT_FAILED'' $extractProc.ExitCode }'; Replace = 'if ($false) { New-GateError ''LIB_EXTRACT_FAILED'' $extractProc.ExitCode }' },
        @{ Search = 'if (-not (Test-Path -LiteralPath $extractedPath)) { New-GateError ''EXTRACTED_MISSING'' $extractedPath }'; Replace = 'if ($false) { New-GateError ''EXTRACTED_MISSING'' $extractedPath }' },
        @{ Search = 'if ((Get-HashOf $extractedPath) -ne $fields[''MEMBER_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''MEMBER_SHA256(extracted)'' }'; Replace = 'if ($false) { New-GateError ''HASH_MISMATCH'' ''MEMBER_SHA256(extracted)'' }' },
        # A wrong member name also makes expectedModule wrong, so the map module
        # check rejects it too; that predicate must be part of the owner set.
        @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
    )
    Add-RejectCase 'field-member-name' $caseDir @('MEMBER_NAME_MISMATCH', 'MEMBER_DERIVED_MISMATCH') $owner 'owner set = every predicate that can independently reject this case'
    $pairDir = New-CaseDir 'pair-field-member-name'
    Copy-Item -LiteralPath $baseManifest -Destination (Get-CaseManifest $pairDir) -Force
    Add-PositiveCase 'pair-field-member-name' $pairDir 'pristine twin of field-member-name'
}

# ---------------------------------------------------------------------------
# Cross-artifact cases.
# ---------------------------------------------------------------------------
function Build-CrossCases() {
    $meta = $script:FixtureMeta.States.$State
    $baseManifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')

    # Two-member archive, hash recomputed from the swapped archive.
    $caseDir = New-CaseDir 'cross-two-member'
    Copy-Item -LiteralPath $meta.TwoMemberArchive -Destination (Get-CaseArchive $caseDir) -Force
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['ARCHIVE_SHA256'] = Get-Sha256 (Get-CaseArchive $caseDir)
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'cross-two-member' $caseDir @('MEMBER_COUNT') @(
        @{ Search = 'if ($actualMembers.Count -ne 1) { New-GateError ''MEMBER_COUNT'''; Replace = 'if ($false) { New-GateError ''MEMBER_COUNT''' }
    )

    # Tampered member bytes inside the archive, hash recomputed.
    $caseDir = New-CaseDir 'cross-member-tampered'
    Copy-Item -LiteralPath $meta.TamperedArchive -Destination (Get-CaseArchive $caseDir) -Force
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['ARCHIVE_SHA256'] = Get-Sha256 (Get-CaseArchive $caseDir)
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'cross-member-tampered' $caseDir @('HASH_MISMATCH') @(
        @{ Search = 'if ((Get-HashOf $extractedPath) -ne $fields[''MEMBER_SHA256'']) { New-GateError ''HASH_MISMATCH'' ''MEMBER_SHA256(extracted)'' }'; Replace = 'if ($false) { New-GateError ''HASH_MISMATCH'' ''MEMBER_SHA256(extracted)'' }' }
    )

    # Post-link archive mutation: swap the archive after link, hash recomputed.
    $caseDir = New-CaseDir 'cross-post-link-swap'
    Copy-Item -LiteralPath $meta.TwoMemberArchive -Destination (Get-CaseArchive $caseDir) -Force
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['ARCHIVE_SHA256'] = Get-Sha256 (Get-CaseArchive $caseDir)
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'cross-post-link-swap' $caseDir @('MEMBER_COUNT', 'MEMBER_NAME_MISMATCH')

    # Same-basename decoy: archive holds a different object with the same name.
    $caseDir = New-CaseDir 'cross-decoy-basename'
    $decoyBin = Join-Path $caseDir 'decoy.bin'
    $bytes = [IO.File]::ReadAllBytes((Join-Path $caseDir ('charset-' + $State + '.obj')))
    $copy = New-Object byte[] ($bytes.Length + 1)
    [Array]::Copy($bytes, $copy, $bytes.Length)
    $copy[$copy.Length - 1] = 0x5A
    [IO.File]::WriteAllBytes($decoyBin, $copy)
    $decoyObj = Join-Path $caseDir ('charset-' + $State + '.obj')
    Copy-Item -LiteralPath $decoyBin -Destination $decoyObj -Force
    Add-RejectCase 'cross-decoy-basename' $caseDir @('HASH_MISMATCH', 'MEMBER_COUNT', 'MEMBER_NAME_MISMATCH')
}

function Get-Sha256([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

# ---------------------------------------------------------------------------
# Map cases.
# ---------------------------------------------------------------------------
function Build-MapCases() {
    $anchors = Get-FixtureAnchors
    $baseManifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')

    # Anchor renamed -> count 0.
    $caseDir = New-CaseDir 'map-anchor-missing'
    $map = Get-CaseMap $caseDir
    $text = [IO.File]::ReadAllText($map)
    Write-AsciiFile $map $text.Replace($anchors.Anchor, $anchors.Anchor.Replace('codec_to_utf8@', 'codec_to_utf8_x@'))
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['MAP_SHA256'] = Get-Sha256 $map
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'map-anchor-missing' $caseDir @('MAP_ANCHOR_COUNT') @(
        @{ Search = 'if ($anchorHits.Count -ne 1) { New-GateError ''MAP_ANCHOR_COUNT'''; Replace = 'if ($false) { New-GateError ''MAP_ANCHOR_COUNT''' },
        @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
    )

    # Anchor duplicated -> count 2.
    $caseDir = New-CaseDir 'map-anchor-duplicate'
    $map = Get-CaseMap $caseDir
    $lines = [IO.File]::ReadAllLines($map)
    $idx = -1
    for ($i = 0; $i -lt $lines.Length; $i++) { if ($lines[$i].Contains($anchors.Anchor)) { $idx = $i; break } }
    if ($idx -lt 0) { throw 'fixture anchor line not found' }
    $new = New-Object System.Collections.Generic.List[string]
    for ($i = 0; $i -lt $lines.Length; $i++) { $new.Add($lines[$i]); if ($i -eq $idx) { $new.Add($lines[$i]) } }
    [IO.File]::WriteAllLines($map, $new.ToArray(), (New-Object Text.UTF8Encoding($false)))
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['MAP_SHA256'] = Get-Sha256 $map
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'map-anchor-duplicate' $caseDir @('MAP_ANCHOR_COUNT') @(
        @{ Search = 'if ($anchorHits.Count -ne 1) { New-GateError ''MAP_ANCHOR_COUNT'''; Replace = 'if ($false) { New-GateError ''MAP_ANCHOR_COUNT''' }
    )

    # Wrong module token.
    $caseDir = New-CaseDir 'map-wrong-module'
    $map = Get-CaseMap $caseDir
    $expectedModule = $anchors.ArchiveStem + ':' + $anchors.Member
    $text = [IO.File]::ReadAllText($map)
    Write-AsciiFile $map $text.Replace($expectedModule, 'wrong-stem:' + $anchors.Member)
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['MAP_SHA256'] = Get-Sha256 $map
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'map-wrong-module' $caseDir @('MAP_MODULE_MISMATCH') @(
        @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
    )

    # Exact anchor removed; longer-name substrings stay => count 0.
    $caseDir = New-CaseDir 'map-substring-only'
    $map = Get-CaseMap $caseDir
    $lines = [IO.File]::ReadAllLines($map)
    $kept = New-Object System.Collections.Generic.List[string]
    foreach ($line in $lines) {
        if ($line -match '^\s+[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}\s' -and $line.Contains(' ' + $anchors.Anchor + ' ')) { continue }
        $kept.Add($line)
    }
    [IO.File]::WriteAllLines($map, $kept.ToArray(), (New-Object Text.UTF8Encoding($false)))
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['MAP_SHA256'] = Get-Sha256 $map
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    # Owner set = every predicate that can independently reject this case.
    # With count 0 the module check still fires on $null, so both must be
    # disabled before the stub can be reached.
    Add-RejectCase 'map-substring-only' $caseDir @('MAP_ANCHOR_COUNT') @(
        @{ Search = 'if ($anchorHits.Count -ne 1) { New-GateError ''MAP_ANCHOR_COUNT'''; Replace = 'if ($false) { New-GateError ''MAP_ANCHOR_COUNT''' },
        @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
    ) 'owner set = anchor-count + anchor-module'

    # Real product decorated anchor is absent from the fixture map.
    $caseDir = New-CaseDir 'map-product-anchor'
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['MAP_ANCHOR_SYMBOL'] = '?codec_to_utf8@text@crpc@@YA?AV?$result@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@ABUcodec_view@12@V?$span@$$CBW4byte@std@@@2@@Z'
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    Add-RejectCase 'map-product-anchor' $caseDir @('MAP_ANCHOR_COUNT') @(
        @{ Search = 'if ($anchorHits.Count -ne 1) { New-GateError ''MAP_ANCHOR_COUNT'''; Replace = 'if ($false) { New-GateError ''MAP_ANCHOR_COUNT''' },
        @{ Search = 'if ($anchorHits[0].Module -cne $expectedModule) {'; Replace = 'if ($false) {' }
    ) 'owner set = anchor-count + anchor-module'
}

# ---------------------------------------------------------------------------
# P-red (legacy runner) and controls.
# ---------------------------------------------------------------------------
function Invoke-Legacy([string]$RunnerFile, [string]$ManifestPath, [string]$RawDir) {
    New-Item -ItemType Directory -Path $RawDir -Force | Out-Null
    $out = Join-Path $RawDir 'legacy.stdout.txt'
    $err = Join-Path $RawDir 'legacy.stderr.txt'
    $proc = Start-Process -FilePath 'powershell.exe' -ArgumentList @(
        '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"' + $RunnerFile + '"'),
        '-ManifestPath', ('"' + $ManifestPath + '"'),
        '-BuildRoot', ('"' + $script:FixtureRoot + '"')
    ) -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    $null = $proc.Handle
    if (-not $proc.WaitForExit($TimeoutMs + 30000)) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        return [pscustomobject]@{ ExitCode = -999; Timeout = $true; Stdout = $out; Stderr = $err }
    }
    $proc.WaitForExit()
    return [pscustomobject]@{ ExitCode = $proc.ExitCode; Timeout = $false; Stdout = $out; Stderr = $err }
}

function Build-LegacyRed() {
    # P-red target: -LegacyRunnerPath overrides; otherwise the runner under audit
    # (-RunnerPath) is the legacy implementation being tested.
    $legacy = if ($LegacyRunnerPath) { $LegacyRunnerPath } else { $RunnerPath }
    if ($legacy -and -not (Test-Path -LiteralPath $legacy)) {
        $candidate = Join-Path (Join-Path $SourceRoot 'scripts\ci') 'run_x86_mutation.ps1'
        if (Test-Path -LiteralPath $candidate) { $legacy = $candidate }
    }
    if (-not $legacy -or -not (Test-Path -LiteralPath $legacy)) {
        $script:Failures.Add([pscustomobject]@{ Id = 'P-RED'; Kind = 'p-red'; Actual = 'W5: legacy runner not found'; Expected = 'RED'; Ok = $false; Codes = @(); Stdout = ''; Stderr = '' }) | Out-Null
        return
    }
    $redRoot = Join-Path $script:OutRoot 'red-legacy'
    $redCi = Join-Path $redRoot 'scripts\ci'
    New-Item -ItemType Directory -Path $redCi -Force | Out-Null
    $sandbox = Join-Path $redCi 'run_x86_mutation.ps1'
    Copy-Item -LiteralPath $legacy -Destination $sandbox -Force
    # The legacy script resolves the stub as $PSScriptRoot\..\..\..\bin\x86-mutation-gate.
    $sandboxBin = Join-Path (Split-Path (Split-Path (Split-Path $redCi))) 'bin\x86-mutation-gate'
    New-Item -ItemType Directory -Path $sandboxBin -Force | Out-Null
    Copy-Item -LiteralPath $script:StubPath -Destination (Join-Path $sandboxBin 'x86-mutation-gate.exe') -Force

    # P-red: corrupt EXE+archive hashes only (canonical shape kept).
    $caseDir = New-CaseDir 'P-RED-double-hash'
    $f = Get-BaseFields (Get-CaseManifest $caseDir)
    $f['EXE_SHA256'] = 'f' * 64
    $f['ARCHIVE_SHA256'] = 'e' * 64
    Write-ManifestFields (Get-CaseManifest $caseDir) $f
    $marker = Join-Path $script:MarkerRoot 'P-RED-double-hash.marker.txt'
    Remove-Item -LiteralPath $marker -Force -ErrorAction SilentlyContinue
    $env:CRPC_X86_STUB_MARKER = $marker
    try {
        $r = Invoke-Legacy -RunnerFile $sandbox -ManifestPath (Get-CaseManifest $caseDir) -RawDir (Join-Path $script:RawRoot 'P-RED-double-hash')
    } finally {
        Remove-Item Env:\CRPC_X86_STUB_MARKER -ErrorAction SilentlyContinue
    }
    $markerPresent = Test-Path -LiteralPath $marker
    $accepted = ($r.ExitCode -eq 0)
    $ok = $accepted -and (-not $markerPresent)
    $script:Results.Add([pscustomobject]@{
        Id = 'P-RED-legacy-double-hash'; Kind = 'p-red'
        Expected = 'RED: legacy exit 0 accepts corrupt EXE+archive hashes and never launches'
        Actual = ('exit=' + $r.ExitCode + ' marker=' + $markerPresent + ' timeout=' + $r.Timeout)
        Ok = $ok; Codes = @(); Stdout = $r.Stdout; Stderr = $r.Stderr
    }) | Out-Null
    if (-not $ok) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }

    # Legacy fail-open probes: each of these is accepted by the legacy runner.
    # That is PROOF of the legacy fail-open set, not a defect of this harness.
    $legacyProbes = @(
        @{ Id = 'P-RED-legacy-uppercase-accepted'; Field = 'EXE_SHA256'; Value = { param($v) $v.ToUpperInvariant() } },
        @{ Id = 'P-RED-legacy-object-hash-accepted'; Field = 'OBJECT_SHA256'; Value = { param($v) 'a' * 64 } }
    )
    foreach ($probe in $legacyProbes) {
        $caseDir2 = New-CaseDir $probe.Id
        $f = Get-BaseFields (Get-CaseManifest $caseDir2)
        $f[$probe.Field] = & $probe.Value $f[$probe.Field]
        Write-ManifestFields (Get-CaseManifest $caseDir2) $f
        $r2 = Invoke-Legacy -RunnerFile $sandbox -ManifestPath (Get-CaseManifest $caseDir2) -RawDir (Join-Path $script:RawRoot $probe.Id)
        $ok2 = ($r2.ExitCode -eq 0)
        $script:Results.Add([pscustomobject]@{
            Id = $probe.Id; Kind = 'p-red-failopen'
            Expected = 'legacy fail-open: exit 0 (accepts tampered field)'
            Actual = ('exit=' + $r2.ExitCode); Ok = $ok2; Codes = @(); Stdout = $r2.Stdout; Stderr = $r2.Stderr
        }) | Out-Null
        if (-not $ok2) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }
    }

    # Contrast: the legacy runner DOES reject a line-count change (its only
    # structural check). This shows the fail-open probes are not a broken sandbox.
    $caseDir3 = New-CaseDir 'P-RED-legacy-linecount-control'
    $text = [IO.File]::ReadAllText((Get-CaseManifest $caseDir3))
    $parts = $text.Split("`n")
    Write-AsciiFile (Get-CaseManifest $caseDir3) (($parts[0..($parts.Count - 3)] -join "`n") + "`n")
    $r3 = Invoke-Legacy -RunnerFile $sandbox -ManifestPath (Get-CaseManifest $caseDir3) -RawDir (Join-Path $script:RawRoot 'P-RED-legacy-linecount-control')
    $ok3 = ($r3.ExitCode -ne 0)
    $script:Results.Add([pscustomobject]@{
        Id = 'P-RED-legacy-linecount-control'; Kind = 'p-red-control'
        Expected = 'nonzero (20 lines rejected)'
        Actual = ('exit=' + $r3.ExitCode); Ok = $ok3; Codes = @(); Stdout = $r3.Stdout; Stderr = $r3.Stderr
    }) | Out-Null
    if (-not $ok3) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }

    # Candidate gate rejects the same corrupt manifest.
    $g = Invoke-GateProcess -GatePath $script:GatePath -ManifestPath (Get-CaseManifest $caseDir) -ArtifactDir $caseDir -RawDir (Join-Path $script:RawRoot 'P-RED-candidate') -CaseId 'P-RED-candidate'
    $codes = @(Get-GateCodes $g.Stderr)
    $ok3 = ($g.ExitCode -ne 0) -and (-not $g.Marker)
    $script:Results.Add([pscustomobject]@{
        Id = 'P-RED-candidate-rejects'; Kind = 'p-red-control'
        Expected = 'nonzero + no marker'
        Actual = ('exit=' + $g.ExitCode + ' marker=' + $g.Marker + ' codes=[' + ($codes -join ',') + ']')
        Ok = $ok3; Codes = $codes; Stdout = $g.Stdout; Stderr = $g.Stderr
    }) | Out-Null
    if (-not $ok3) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }
}

# ---------------------------------------------------------------------------
# Attribution (oracle mutation) proof.
# ---------------------------------------------------------------------------
function Get-PermissiveMutation([string]$Predicate) {
    # Turns a gate predicate into an always-false guard while keeping the body
    # syntactically intact: `if (COND) { BODY }` -> `if ($false) { BODY }`.
    $marker = ') {'
    $idx = $Predicate.LastIndexOf($marker)
    if ($idx -ge 0) {
        $tail = $Predicate.Substring($idx + 2)   # '{ BODY }'
        return ('if ($false) ' + $tail)
    }
    if ($Predicate.TrimEnd().EndsWith('{')) { return 'if ($false) {' }
    throw ('Cannot derive permissive mutation for: ' + $Predicate)
}

function Test-GateMutationApplies([string]$GateText, [array]$Mutations) {
    foreach ($m in $Mutations) { if ($GateText.IndexOf($m.Search) -lt 0) { return $false } }
    return $true
}

function Apply-GateMutations([string]$GateText, [array]$Mutations) {
    foreach ($m in $Mutations) { $GateText = $GateText.Replace($m.Search, $m.Replace) }
    return $GateText
}

function Run-Attribution([array]$AllOutcomes, [string]$GateText) {
    $mutRoot = Join-Path $script:OutRoot 'attribution'
    New-Item -ItemType Directory -Path $mutRoot -Force | Out-Null
    $attributable = @($script:Cases | Where-Object { $_.Kind -eq 'reject' -and $_.OwnerMutations.Count -gt 0 })
    if ($MutationSelector -and $MutationSelector -ne 'all') {
        $attributable = @($attributable | Where-Object { $_.Id -like ('*' + $MutationSelector + '*') })
    }

    # Controls that must NEVER flip while a single predicate is broken.
    $controlIds = @(
        'pair-field-source-sha', 'pair-field-exe-sha', 'schema-crlf', 'schema-bom'
    )

    foreach ($case in $attributable) {
        $applyOk = Test-GateMutationApplies $GateText $case.OwnerMutations
        $evidencePath = Join-Path $mutRoot ($case.Id + '.txt')
        if (-not $applyOk) {
            $lines = @('CASE=' + $case.Id, 'STATUS=MUTATION-ANCHOR-NOT-FOUND', 'OK=False')
            Write-AsciiFile $evidencePath (($lines -join "`n") + "`n")
            $script:Results.Add([pscustomobject]@{
                Id = ('attrib:' + $case.Id); Kind = 'attribution'
                Expected = 'owner flips, controls stay; restore rejects'
                Actual = 'MUTATION-ANCHOR-NOT-FOUND'; Ok = $false; Codes = @(); Stdout = $evidencePath; Stderr = ''
            }) | Out-Null
            $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null
            continue
        }
        $mutatedText = Apply-GateMutations $GateText $case.OwnerMutations
        $mutatedGate = Join-Path $mutRoot ($case.Id + '.gate.ps1')
        Write-AsciiFile $mutatedGate $mutatedText

        $probeCases = @($case)
        foreach ($id in $controlIds) {
            $c = $script:Cases | Where-Object { $_.Id -eq $id } | Select-Object -First 1
            if ($c) { $probeCases += $c }
        }
        $mutated = Run-Cases $mutatedGate $probeCases ('attrib-' + $case.Id + '-')

        $ownerOutcome = $mutated[$case.Id]
        # Owner must now FAIL its reject assertion (marker present or wrong code).
        $ownerFlipped = -not $ownerOutcome.Ok
        $controlsOk = $true
        foreach ($id in $controlIds) {
            if (-not $mutated.ContainsKey($id)) { continue }
            if (-not $mutated[$id].Ok) { $controlsOk = $false }
        }

        # Restore: original gate must reject the owner again.
        $restored = Invoke-GateProcess -GatePath $script:GatePath -ManifestPath $case.Manifest -ArtifactDir $case.ArtifactDir -RawDir (Join-Path $script:RawRoot ('restore-' + $case.Id)) -CaseId ('restore-' + $case.Id)
        $restoreCodes = @(Get-GateCodes $restored.Stderr)
        $restoredOk = ($restored.ExitCode -ne 0) -and (-not $restored.Marker)

        $ok = $ownerFlipped -and $controlsOk -and $restoredOk
        $lines = @(
            'CASE=' + $case.Id,
            'OWNER_MUTATED_OUTCOME=' + $ownerOutcome.Actual,
            'OWNER_FLIPPED=' + $ownerFlipped,
            'CONTROLS=' + (($controlIds | ForEach-Object { $_ + ':' + $(if ($mutated.ContainsKey($_)) { $mutated[$_].Ok } else { 'n/a' }) }) -join ';'),
            'CONTROLS_OK=' + $controlsOk,
            'RESTORED_OUTCOME=exit=' + $restored.ExitCode + ' marker=' + $restored.Marker + ' codes=[' + ($restoreCodes -join ',') + ']',
            'RESTORED_OK=' + $restoredOk,
            'MUTATED_GATE=' + $mutatedGate,
            'OK=' + $ok
        )
        Write-AsciiFile $evidencePath (($lines -join "`n") + "`n")
        $script:Results.Add([pscustomobject]@{
            Id = ('attrib:' + $case.Id); Kind = 'attribution'
            Expected = 'owner flips red, controls green, restore rejects'
            Actual = ('owner_flipped=' + $ownerFlipped + ' controls_ok=' + $controlsOk + ' restored_ok=' + $restoredOk + ' owner=[' + $ownerOutcome.Actual + ']')
            Ok = $ok; Codes = @(); Stdout = $evidencePath; Stderr = $mutatedGate
        }) | Out-Null
        if (-not $ok) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }
    }
}

# ---------------------------------------------------------------------------
# Main.
# ---------------------------------------------------------------------------
$startTime = Get-Date
Write-Host ('CONTRACT_B_START=' + $startTime.ToString('o'))
Write-Host ('RUNNER_PATH=' + $RunnerPath)
Write-Host ('BUILD_ROOT=' + $BuildRoot)
Write-Host ('OUT_ROOT=' + $OutRoot)
Write-Host ('STATE=' + $State)
Write-Host ('GATE_PATH=' + $script:GatePath)
Write-Host ('STUB_PATH=' + $script:StubPath)
Write-Host ('PS_VERSION=' + $PSVersionTable.PSVersion)

Ensure-Fixture
Write-Host ('LIB_EXE=' + $script:LibExe)

# Positive controls for both states (real artifacts, real map).
$stateSave = $State
$script:BaselineOk = $true
foreach ($sv in @('mutant', 'restored-control')) {
    $State = $sv
    $manifest = Join-Path $script:FixtureRoot ('mutation\' + $sv + '\provenance.manifest.txt')
    $r = Invoke-GateProcess -GatePath $script:GatePath -ManifestPath $manifest -ArtifactDir (Join-Path $script:FixtureRoot ('mutation\' + $sv)) -RawDir (Join-Path $script:RawRoot ('baseline-' + $sv)) -CaseId ('baseline-' + $sv)
    $ok = ($r.ExitCode -eq 0) -and $r.Marker
    if (-not $ok) { $script:BaselineOk = $false }
    $codes = @(Get-GateCodes $r.Stderr)
    $script:Results.Add([pscustomobject]@{
        Id = ('baseline-' + $sv); Kind = 'positive'
        Expected = 'exit 0 + STUB_EXECUTED=True'
        Actual = ('exit=' + $r.ExitCode + ' marker=' + $r.Marker + ' codes=[' + ($codes -join ',') + ']')
        Ok = $ok; Codes = $codes; Stdout = $r.Stdout; Stderr = $r.Stderr
    }) | Out-Null
    if (-not $ok) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }
}
# A17 baseline-first: if a valid manifest is not accepted, every rejection
# result is meaningless (a gate that rejects everything would look perfect).
# Record BLOCKED and exit 2 instead of reporting matrix green.
if (-not $script:BaselineOk) {
    $blockedReport = Join-Path $script:OutRoot 'contract-b-report.txt'
    $bl = @(
        'CONTRACT_B_REPORT=' + (Get-Date).ToString('o')
        'STATUS=BLOCKED'
        'BLOCKED_REASON=baseline valid manifest was not accepted; rejection matrix is meaningless'
        ('CASE_COUNT=' + $script:Results.Count)
        ('FAILURE_COUNT=' + $script:Failures.Count)
    )
    Write-AsciiFile $blockedReport (($bl -join "`n") + "`n")
    Write-Host 'CONTRACT_B_STATUS=BLOCKED'
    Write-Host 'BLOCKED_REASON=baseline valid manifest was not accepted'
    foreach ($f in $script:Failures) { Write-Host ('FAIL=' + $f.Id + '|ACTUAL=' + $f.Actual) }
    exit 2
}
$State = $stateSave

# Stub exit propagation.
$manifest = Join-Path $script:FixtureRoot ('mutation\' + $State + '\provenance.manifest.txt')
$r = Invoke-GateProcess -GatePath $script:GatePath -ManifestPath $manifest -ArtifactDir (Join-Path $script:FixtureRoot ('mutation\' + $State)) -RawDir (Join-Path $script:RawRoot 'stub-exit') -CaseId 'stub-exit' -ExtraEnv @{ 'CRPC_X86_STUB_EXIT' = '7' }
$ok = ($r.ExitCode -eq 7) -and $r.Marker
$script:Results.Add([pscustomobject]@{
    Id = 'stub-exit-propagation'; Kind = 'positive-exit'; Expected = 'exit 7 + marker'
    Actual = ('exit=' + $r.ExitCode + ' marker=' + $r.Marker)
    Ok = $ok; Codes = @(); Stdout = $r.Stdout; Stderr = $r.Stderr
}) | Out-Null
if (-not $ok) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }

$runMatrix = (-not $MutationSelector) -or ($MutationSelector -in @('all', 'matrix'))
if ($runMatrix) {
    Build-SchemaCases
    Build-FieldCases
    Build-CrossCases
    Build-MapCases
    $outcomes = Run-Cases $script:GatePath $script:Cases 'matrix-'
    foreach ($case in $script:Cases) {
        $o = $outcomes[$case.Id]
        $script:Results.Add([pscustomobject]@{
            Id = $o.Id; Kind = $o.Kind; Expected = $o.Expected; Actual = $o.Actual
            Ok = $o.Ok; Codes = $o.Codes; Stdout = $o.Stdout; Stderr = $o.Stderr
        }) | Out-Null
        if (-not $o.Ok) { $script:Failures.Add($script:Results[$script:Results.Count - 1]) | Out-Null }
    }
}

$gateText = [IO.File]::ReadAllText($script:GatePath)
$runAttribution = (-not $SkipAttribution)
if ($runAttribution -and $script:Cases.Count -eq 0) {
    Build-SchemaCases
    Build-FieldCases
    Build-CrossCases
    Build-MapCases
}
if ($runAttribution) { Run-Attribution $null $gateText }

if (-not $SkipRed) { Build-LegacyRed }

$reportPath = Join-Path $script:OutRoot 'contract-b-report.txt'
$lines = @()
$lines += ('CONTRACT_B_REPORT=' + (Get-Date).ToString('o'))
$lines += ('CASE_COUNT=' + $script:Results.Count)
$lines += ('FAILURE_COUNT=' + $script:Failures.Count)
foreach ($item in $script:Results) {
    $lines += ('CASE=' + $item.Id + '|KIND=' + $item.Kind + '|EXPECTED=' + $item.Expected + '|ACTUAL=' + $item.Actual + '|OK=' + $item.Ok + '|STDOUT=' + $item.Stdout + '|STDERR=' + $item.Stderr)
}
Write-AsciiFile $reportPath (($lines -join "`n") + "`n")

Write-Host ('CONTRACT_B_CASES=' + $script:Results.Count)
Write-Host ('CONTRACT_B_FAILURES=' + $script:Failures.Count)
foreach ($f in $script:Failures) { Write-Host ('FAIL=' + $f.Id + '|EXPECTED=' + $f.Expected + '|ACTUAL=' + $f.Actual) }
Write-Host ('REPORT=' + $reportPath)
if ($script:Failures.Count -gt 0) { exit 1 }
exit 0
