# x86 Mutation Provenance Gate -- canonical manifest module.
#
# Owner: execution role. Consumed read-only by
#   scripts/ci/build_x86_mutation_chain.ps1 (writer)
#   scripts/ci/run_x86_mutation.ps1        (strict reader)
#
# Contract (`.opencode/design-ci-x86-schema.md`): ASCII `key=value`, exactly the
# 21 canonical keys in canonical order, LF separators, exactly one terminal LF,
# no BOM/NUL/CR/ TAB/high-bit bytes, no empty lines, no duplicate/unknown/
# missing/reordered keys, no empty values, no whitespace inside a value.
#
# Byte validation happens on the raw bytes before any string decoding, because
# `Get-Content`/`ConvertFrom-Json` normalise or collapse exactly the defects this
# parser has to reject.
#
# CANONICAL SIZE LIMIT (Q4): the maximum is computed mechanically from the
# per-field maximum legal value, never hard-coded. A separate defensive file cap
# rejects obviously abnormal input; it is NOT the canonical maximum.

Set-StrictMode -Version Latest

$script:SchemaKeys = @(
    'MAGIC', 'VERSION', 'STATE', 'ARCH', 'CONFIG', 'TEST_ID', 'SOURCE_ID',
    'SOURCE_SHA256', 'SOURCE_COMPILE_CMD_SHA256', 'OBJECT_SHA256',
    'ARCHIVE_SHA256', 'ARCHIVE_MEMBER_NAME', 'MEMBER_SHA256',
    'WRAPPER_SOURCE_SHA256', 'WRAPPER_COMPILE_CMD_SHA256', 'WRAPPER_OBJECT_SHA256',
    'LINK_CMD_SHA256', 'MAP_SHA256', 'MAP_ANCHOR_SYMBOL', 'EXE_SHA256', 'EXE_SIZE'
)

$script:HashKeys = @(
    'SOURCE_SHA256', 'SOURCE_COMPILE_CMD_SHA256', 'OBJECT_SHA256',
    'ARCHIVE_SHA256', 'MEMBER_SHA256', 'WRAPPER_SOURCE_SHA256',
    'WRAPPER_COMPILE_CMD_SHA256', 'WRAPPER_OBJECT_SHA256',
    'LINK_CMD_SHA256', 'MAP_SHA256', 'EXE_SHA256'
)

$script:MagicValue = 'CRPC-X86-MUTATION-PROVENANCE'
$script:FixedLiterals = [ordered]@{
    MAGIC     = $script:MagicValue
    VERSION   = '1'
    ARCH      = 'x86'
    CONFIG    = 'Debug'
    TEST_ID   = 'crpc_test_text_encoding'
    SOURCE_ID = 'src/text/charset.cpp'
}

$script:LineCapBytes = 256
# Defensive only: an abnormal-input guard, deliberately not called "canonical".
$script:DefensiveFileCapBytes = 4096

$script:MemberNamePattern = '^[A-Za-z0-9_.-]+\.obj$'
$script:AnchorPattern = '^(?:\?[A-Za-z0-9_@?$<>]+|[A-Za-z_][A-Za-z0-9_]*)$'
$script:HashPattern = '^[0-9a-f]{64}$'
$script:SizePattern = '^[1-9][0-9]{0,9}$'
# A 32-bit PE image cannot reach 2^32 bytes, so ten decimal digits is the
# mechanical ceiling for a legal EXE_SIZE. DEFENSIVE bound, not canonical.
$script:MaxExeSize = [uint64]4294967295

# The provenance anchor is a FIXED identity, never a value the manifest may
# choose. MSVC x86 decorates `crpc::text::codec_to_utf8` as
# `?codec_to_utf8@<scope>@@...`; the only legal spellings are therefore the
# bare source-level name and that decorated `?codec_to_utf8@` form. A manifest
# that names any other public (e.g. `?utf8_to_codec@`, `codec_to_utf8_stateful`)
# must be rejected even though such a symbol exists in the same module. This is
# D16: the anchor identity is hard-coded here and the manifest value is
# cross-checked against it bidirectionally, so the manifest cannot self-certify.
$script:AnchorPlainName = 'codec_to_utf8'
$script:AnchorDecoratedPrefix = '?codec_to_utf8@'
$script:AnchorForbiddenMarkers = @('codec_to_utf8_stateful', 'utf8_to_codec')

function New-X86ManifestError {
    param([string]$Code, [string]$Detail)
    throw [System.FormatException]::new(('X86_MANIFEST|' + $Code + '|' + $Detail))
}

function Split-X86ManifestError {
    param([string]$Message)
    $parts = $Message -split '\|', 3
    if ($parts.Length -ge 2 -and $parts[0] -eq 'X86_MANIFEST') {
        return [pscustomobject]@{ Code = $parts[1]; Detail = $(if ($parts.Length -ge 3) { $parts[2] } else { '' }) }
    }
    return [pscustomobject]@{ Code = 'UNCLASSIFIED'; Detail = $Message }
}

function Get-X86MutationSchemaKeys { return @($script:SchemaKeys) }
function Get-X86MutationHashKeys { return @($script:HashKeys) }
function Get-X86MutationLineCap { return $script:LineCapBytes }
function Get-X86MutationDefensiveFileCap { return $script:DefensiveFileCapBytes }

function Get-X86MutationMaxValueLength {
    # Per-key maximum legal value length. Every entry is derived from a rule the
    # validator below actually enforces, so the total is the true canonical max.
    param([string]$Key)
    if ($script:HashKeys -contains $Key) { return 64 }
    if ($Key -eq 'STATE') { return 16 }                    # 'restored-control'
    if ($script:FixedLiterals.Contains($Key)) { return ([string]$script:FixedLiterals[$Key]).Length }
    if ($Key -eq 'ARCHIVE_MEMBER_NAME') { return ($script:LineCapBytes - ('ARCHIVE_MEMBER_NAME=').Length) }
    if ($Key -eq 'MAP_ANCHOR_SYMBOL') { return ($script:LineCapBytes - ('MAP_ANCHOR_SYMBOL=').Length) }
    if ($Key -eq 'EXE_SIZE') { return ([string]$script:MaxExeSize).Length }
    throw ('No maximum rule for schema key: ' + $Key)
}

function Get-X86MutationSizeLimits {
    # Mechanically computed canonical maximum M:
    #   M = sum over 21 keys of (len(key) + 1('=') + maxValueLen + 1(LF))
    $total = 0
    $perKey = [ordered]@{}
    foreach ($key in $script:SchemaKeys) {
        $max = Get-X86MutationMaxValueLength -Key $key
        $perKey[$key] = ($key.Length + 1 + $max + 1)
        $total += ($key.Length + 1 + $max + 1)
    }
    # Maintenance invariant: the canonical maximum is enforced only through the
    # per-line cap, so the defensive file cap must never undercut it.
    if ($script:DefensiveFileCapBytes -lt $total) {
        throw ('Defensive file cap ' + $script:DefensiveFileCapBytes + ' is below the canonical maximum ' + $total)
    }
    return [pscustomobject]@{
        CanonicalMaxBytes      = $total
        LineCapBytes           = $script:LineCapBytes
        DefensiveFileCapBytes  = $script:DefensiveFileCapBytes
        PerKeyBytes            = $perKey
    }
}

function Get-X86MutationFileHash {
    param([Parameter(Mandatory = $true)][string]$Path)
    $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::Read)
    try {
        $sha = [System.Security.Cryptography.SHA256]::Create()
        try { $digest = $sha.ComputeHash($stream) } finally { $sha.Dispose() }
    } finally { $stream.Dispose() }
    return ([System.BitConverter]::ToString($digest)).Replace('-', '').ToLowerInvariant()
}

function Test-X86MutationHashText {
    param([string]$Value)
    return ($Value -cmatch $script:HashPattern)
}

function Test-X86MutationAnchorIdentity {
    # Returns $null when the value is the fixed codec_to_utf8 identity, or a
    # short reason string when it is not. Hard-coded identity (D16): a manifest
    # may describe only the anchor this gate actually requires, so a manifest
    # naming `?utf8_to_codec@...` or a `codec_to_utf8_stateful` overload is
    # rejected even though such symbols exist in the same archive member.
    param([string]$Value)
    foreach ($marker in $script:AnchorForbiddenMarkers) {
        if ($Value.IndexOf($marker, [System.StringComparison]::Ordinal) -ge 0) {
            return ('forbidden marker=' + $marker)
        }
    }
    if ($Value -ceq $script:AnchorPlainName) { return $null }
    if ($Value.StartsWith($script:AnchorDecoratedPrefix, [System.StringComparison]::Ordinal)) { return $null }
    return ('not the fixed anchor identity; expected ' + $script:AnchorPlainName + ' or a ' + $script:AnchorDecoratedPrefix + '* spelling')
}

function Get-X86MutationAnchorIdentity {
    return [pscustomobject]@{
        PlainName        = $script:AnchorPlainName
        DecoratedPrefix  = $script:AnchorDecoratedPrefix
        ForbiddenMarkers = @($script:AnchorForbiddenMarkers)
    }
}

function Read-X86MutationManifest {
    # Strict byte-level parse. Returns an ordered dictionary of validated values.
    param([Parameter(Mandatory = $true)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { New-X86ManifestError 'MANIFEST_MISSING' $Path }
    $info = Get-Item -LiteralPath $Path
    if ($info.Length -le 0) { New-X86ManifestError 'FILE_EMPTY' 'bytes=0' }
    if ($info.Length -gt $script:DefensiveFileCapBytes) {
        New-X86ManifestError 'FILE_TOO_LARGE' ('bytes=' + $info.Length + ' cap=' + $script:DefensiveFileCapBytes)
    }

    $bytes = [System.IO.File]::ReadAllBytes($Path)

    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        New-X86ManifestError 'BOM_PRESENT' 'UTF-8 BOM'
    }
    for ($i = 0; $i -lt $bytes.Length; $i++) {
        $b = [int]$bytes[$i]
        if ($b -ge 0x80) { New-X86ManifestError 'BYTE_NOT_ALLOWED' ('offset=' + $i + ' high-bit=0x' + $b.ToString('X2')) }
        if ($b -eq 0x0A) { continue }
        if ($b -lt 0x20) { New-X86ManifestError 'BYTE_NOT_ALLOWED' ('offset=' + $i + ' control=0x' + $b.ToString('X2')) }
        if ($b -eq 0x7F) { New-X86ManifestError 'BYTE_NOT_ALLOWED' ('offset=' + $i + ' DEL') }
    }
    if ($bytes[$bytes.Length - 1] -ne 0x0A) { New-X86ManifestError 'TERMINAL_LF_MISSING' 'last byte is not LF' }
    if ($bytes.Length -ge 2 -and $bytes[$bytes.Length - 2] -eq 0x0A) {
        New-X86ManifestError 'TERMINAL_LF_DOUBLE' 'blank line before EOF'
    }

    $text = [System.Text.Encoding]::ASCII.GetString($bytes)
    $parts = $text.Split("`n")
    $lineCount = $parts.Length - 1   # the element after the terminal LF is empty
    if ($lineCount -ne $script:SchemaKeys.Count) {
        New-X86ManifestError 'LINE_COUNT' ('lines=' + $lineCount + ' expected=' + $script:SchemaKeys.Count)
    }

    $fields = [ordered]@{}
    for ($i = 0; $i -lt $lineCount; $i++) {
        $line = $parts[$i]
        if ([System.Text.Encoding]::ASCII.GetByteCount($line) -gt $script:LineCapBytes) {
            New-X86ManifestError 'LINE_TOO_LONG' ('line=' + ($i + 1) + ' bytes=' + [System.Text.Encoding]::ASCII.GetByteCount($line))
        }
        if ($line.Length -eq 0) { New-X86ManifestError 'EMPTY_LINE' ('line=' + ($i + 1)) }
        $eq = $line.IndexOf('=')
        if ($eq -lt 0) { New-X86ManifestError 'LINE_NO_EQUALS' ('line=' + ($i + 1)) }
        $key = $line.Substring(0, $eq)
        $value = $line.Substring($eq + 1)

        if ($key -cnotmatch '^[A-Z][A-Z0-9_]*$') { New-X86ManifestError 'KEY_SYNTAX' ('line=' + ($i + 1)) }
        if ($value.Length -eq 0) { New-X86ManifestError 'EMPTY_VALUE' $key }
        if ($value -match '\s') { New-X86ManifestError 'VALUE_WHITESPACE' $key }
        if ($fields.Contains($key)) { New-X86ManifestError 'DUPLICATE_KEY' $key }
        if ($script:SchemaKeys -notcontains $key) { New-X86ManifestError 'UNKNOWN_KEY' $key }
        if ($key -cne $script:SchemaKeys[$i]) {
            New-X86ManifestError 'KEY_ORDER' ('index=' + $i + ' expected=' + $script:SchemaKeys[$i] + ' actual=' + $key)
        }
        $fields[$key] = $value
    }

    foreach ($key in $script:HashKeys) {
        if (-not (Test-X86MutationHashText -Value ([string]$fields[$key]))) {
            New-X86ManifestError 'HASH_FORMAT' ($key + '=' + [string]$fields[$key])
        }
    }

    if ([string]$fields['EXE_SIZE'] -cnotmatch $script:SizePattern) {
        New-X86ManifestError 'EXE_SIZE_FORMAT' ([string]$fields['EXE_SIZE'])
    }
    if ([uint64]$fields['EXE_SIZE'] -gt $script:MaxExeSize) {
        New-X86ManifestError 'EXE_SIZE_RANGE' ([string]$fields['EXE_SIZE'])
    }
    if ([string]$fields['EXE_SIZE'] -cne [string]([uint64]$fields['EXE_SIZE'])) {
        New-X86ManifestError 'EXE_SIZE_NOT_CANONICAL' ([string]$fields['EXE_SIZE'])
    }

    foreach ($key in @($script:FixedLiterals.Keys)) {
        if ([string]$fields[$key] -cne [string]$script:FixedLiterals[$key]) {
            New-X86ManifestError 'FIXED_LITERAL' ($key + '=' + [string]$fields[$key])
        }
    }

    if ([string]$fields['STATE'] -cne 'mutant' -and [string]$fields['STATE'] -cne 'restored-control') {
        New-X86ManifestError 'STATE_ENUM' ([string]$fields['STATE'])
    }

    if ([string]$fields['ARCHIVE_MEMBER_NAME'] -cnotmatch $script:MemberNamePattern) {
        New-X86ManifestError 'MEMBER_NAME_SYNTAX' ([string]$fields['ARCHIVE_MEMBER_NAME'])
    }
    $anchorValue = [string]$fields['MAP_ANCHOR_SYMBOL']
    if ($anchorValue -cnotmatch $script:AnchorPattern) {
        # D12: name the rejected character and its code point so a future
        # toolset change is diagnosable instead of an opaque rejection.
        $offender = $null
        for ($ci = 0; $ci -lt $anchorValue.Length; $ci++) {
            $ch = $anchorValue[$ci]
            if ($ch -notmatch '[A-Za-z0-9_@?$<>]') {
                $offender = ('char=' + [string]$ch + ' codepoint=U+' + ([int][char]$ch).ToString('X4') + ' index=' + $ci)
                break
            }
        }
        if (-not $offender) { $offender = 'shape mismatch (empty or over-long)' }
        New-X86ManifestError 'MAP_ANCHOR_SYNTAX' ($anchorValue + ' | ' + $offender)
    }
    # D16: the anchor must actually BE the fixed codec_to_utf8 identity.
    $anchorFailure = Test-X86MutationAnchorIdentity -Value $anchorValue
    if ($anchorFailure) { New-X86ManifestError 'MAP_ANCHOR_IDENTITY' ($anchorValue + ' | ' + $anchorFailure) }

    return $fields
}

function Format-X86MutationManifest {
    # Canonical serialisation: 21 lines in schema order plus one terminal LF.
    param([Parameter(Mandatory = $true)][System.Collections.IDictionary]$Fields)

    foreach ($key in $Fields.Keys) {
        if ($script:SchemaKeys -notcontains $key) { New-X86ManifestError 'UNKNOWN_KEY' ([string]$key) }
    }
    $builder = New-Object System.Text.StringBuilder
    foreach ($key in $script:SchemaKeys) {
        if (-not $Fields.Contains($key)) { New-X86ManifestError 'MISSING_KEY' $key }
        $value = [string]$Fields[$key]
        if ($value.Length -eq 0) { New-X86ManifestError 'EMPTY_VALUE' $key }
        if ($value -match '\s') { New-X86ManifestError 'VALUE_WHITESPACE' $key }
        [void]$builder.Append($key).Append('=').Append($value).Append("`n")
    }
    return $builder.ToString()
}

function Write-X86MutationManifest {
    # Validate, flush to a same-volume temporary file, then atomically rename.
    # Any failure leaves no ready manifest behind.
    param(
        [Parameter(Mandatory = $true)][System.Collections.IDictionary]$Fields,
        [Parameter(Mandatory = $true)][string]$ReadyPath
    )

    $text = Format-X86MutationManifest -Fields $Fields
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($text)

    $dir = Split-Path -Parent $ReadyPath
    if (-not $dir) { $dir = '.' }
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    $temp = Join-Path $dir ('.' + (Split-Path -Leaf $ReadyPath) + '.tmp-' + $PID)

    $stream = $null
    try {
        $stream = New-Object System.IO.FileStream($temp, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
        $stream.Write($bytes, 0, $bytes.Length)
        $stream.Flush($true)
        $stream.Dispose()
        $stream = $null
        # Re-read through the strict parser so a writer bug can never publish a
        # manifest the reader would reject.
        [void](Read-X86MutationManifest -Path $temp)
        if (Test-Path -LiteralPath $ReadyPath) { Remove-Item -LiteralPath $ReadyPath -Force }
        [System.IO.File]::Move($temp, $ReadyPath)
    } finally {
        if ($null -ne $stream) { $stream.Dispose() }
        if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force -ErrorAction SilentlyContinue }
    }
}

function Get-X86MutationArtifactLayout {
    # Deterministic layout derivation (D7). Layout A is the pinned contract
    # layout (unsuffixed member names); layout B is the state-suffixed audit
    # fixture. Both are recognised; anything else fails closed.
    param(
        [Parameter(Mandatory = $true)][string]$ArtifactDir,
        [Parameter(Mandatory = $true)][string]$State
    )

    $dir = $ArtifactDir
    if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
        New-X86ManifestError 'ARTIFACT_DIR_MISSING' $dir
    }
    $dir = (Resolve-Path -LiteralPath $dir).Path

    $aMarkers = @('charset.cpp', 'wrapper.cpp', 'product-compile.txt')
    $bMarkers = @(('charset-' + $State + '.cpp'), ('test_text_encoding-' + $State + '.cpp'), ('charset-' + $State + '.compile.command.txt'))
    $hasA = $true
    foreach ($m in $aMarkers) { if (-not (Test-Path -LiteralPath (Join-Path $dir $m))) { $hasA = $false } }
    $hasB = $true
    foreach ($m in $bMarkers) { if (-not (Test-Path -LiteralPath (Join-Path $dir $m))) { $hasB = $false } }

    if ($hasA -and $hasB) { New-X86ManifestError 'ARTIFACT_LAYOUT_AMBIGUOUS' $dir }
    if (-not $hasA -and -not $hasB) { New-X86ManifestError 'ARTIFACT_LAYOUT_UNDETERMINED' $dir }

    if ($hasA) {
        return [pscustomobject]@{
            Layout        = 'A'
            Dir           = $dir
            Source        = Join-Path $dir 'charset.cpp'
            Object        = Join-Path $dir 'charset.obj'
            Archive       = Join-Path $dir ('crpc-' + $State + '.lib')
            WrapperSource = Join-Path $dir 'wrapper.cpp'
            WrapperObject = Join-Path $dir 'wrapper.obj'
            ProductCmd    = Join-Path $dir 'product-compile.txt'
            WrapperCmd    = Join-Path $dir 'wrapper-compile.txt'
            LinkCmd       = Join-Path $dir 'link.txt'
            Exe           = Join-Path $dir ('product-' + $State + '-wrapped.exe')
            Map           = Join-Path $dir ('product-' + $State + '-wrapped.map')
        }
    }

    return [pscustomobject]@{
        Layout        = 'B'
        Dir           = $dir
        Source        = Join-Path $dir ('charset-' + $State + '.cpp')
        Object        = Join-Path $dir ('charset-' + $State + '.obj')
        Archive       = Join-Path $dir ('crpc-' + $State + '.lib')
        WrapperSource = Join-Path $dir ('test_text_encoding-' + $State + '.cpp')
        WrapperObject = Join-Path $dir ('test_text_encoding-' + $State + '.obj')
        ProductCmd    = Join-Path $dir ('charset-' + $State + '.compile.command.txt')
        WrapperCmd    = Join-Path $dir ('test_text_encoding-' + $State + '.compile.command.txt')
        LinkCmd       = Join-Path $dir ('product-' + $State + '-wrapped.link.command.txt')
        Exe           = Join-Path $dir ('product-' + $State + '-wrapped.exe')
        Map           = Join-Path $dir ('product-' + $State + '-wrapped.map')
    }
}

function Get-X86MutationMapSection {
    # R1: locate the header by "line contains `Publics by Value`", never by
    # equality (MSVC column widths vary between toolsets).
    # R2: section end is structural - the first non-blank line whose Address
    # column shape does not match. The blank line MSVC emits between the header
    # and the first record must not terminate the section.
    param([Parameter(Mandatory = $true)][string]$MapPath)

    $bytes = [System.IO.File]::ReadAllBytes($MapPath)
    $latin1 = [System.Text.Encoding]::GetEncoding(28591)
    $text = $latin1.GetString($bytes)
    $lines = @($text -split "`r?`n")

    $headerIndex = -1
    for ($i = 0; $i -lt $lines.Length; $i++) {
        if ($lines[$i].IndexOf('Publics by Value', [System.StringComparison]::Ordinal) -ge 0) { $headerIndex = $i; break }
    }
    if ($headerIndex -lt 0) { New-X86ManifestError 'MAP_SECTION_MISSING' 'Publics by Value' }

    $entryShape = '^\s*[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}\s'
    $start = -1
    $end = -1
    for ($i = $headerIndex + 1; $i -lt $lines.Length; $i++) {
        $line = $lines[$i]
        if ($line.Trim().Length -eq 0) { continue }
        if ($line -notmatch $entryShape) { break }
        if ($start -lt 0) { $start = $i }
        $end = $i
    }
    if ($start -lt 0) { New-X86ManifestError 'MAP_SECTION_EMPTY' 'Publics by Value has no records' }

    return [pscustomobject]@{ HeaderIndex = $headerIndex; Start = $start; End = $end; Lines = $lines }
}

function Get-X86MutationMapAnchorRows {
    # Every record in the section whose symbol is EXACTLY $Anchor and whose row
    # carries the public `f` flag. Returns the module tokens of those rows.
    param(
        [Parameter(Mandatory = $true)]$Section,
        [Parameter(Mandatory = $true)][string]$Anchor
    )

    $hits = New-Object System.Collections.Generic.List[string]
    for ($i = $Section.Start; $i -le $Section.End; $i++) {
        $line = [string]$Section.Lines[$i]
        if ($line -notmatch '^\s*[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}\s') { continue }
        $tokens = @($line.Trim() -split '\s+')
        if ($tokens.Length -lt 5) { continue }
        if ($tokens[1] -cne $Anchor) { continue }
        $module = $tokens[$tokens.Length - 1]
        $flags = @($tokens[3..($tokens.Length - 2)])
        if (-not ($flags -ccontains 'f')) { continue }
        $hits.Add($module)
    }
    return , $hits.ToArray()
}

Export-ModuleMember -Function @(
    'New-X86ManifestError', 'Split-X86ManifestError',
    'Get-X86MutationSchemaKeys', 'Get-X86MutationHashKeys',
    'Get-X86MutationLineCap', 'Get-X86MutationDefensiveFileCap',
    'Get-X86MutationMaxValueLength', 'Get-X86MutationSizeLimits',
    'Get-X86MutationFileHash', 'Test-X86MutationHashText',
    'Test-X86MutationAnchorIdentity', 'Get-X86MutationAnchorIdentity',
    'Read-X86MutationManifest', 'Format-X86MutationManifest', 'Write-X86MutationManifest',
    'Get-X86MutationArtifactLayout',
    'Get-X86MutationMapSection', 'Get-X86MutationMapAnchorRows'
)
