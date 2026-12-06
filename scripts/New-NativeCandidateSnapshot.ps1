[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = 'High')]
param(
    [Parameter(Mandatory = $true)][string]$RepositoryRoot,
    [Parameter(Mandatory = $true)][string]$ProposalId,
    [string]$SnapshotRoot
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Get-Sha256Hex([byte[]]$Bytes) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { return ([Convert]::ToHexString($sha.ComputeHash($Bytes))).ToLowerInvariant() }
    finally { $sha.Dispose() }
}

function Read-QuotedRecord([string]$Line, [string]$ExpectedKey) {
    $prefix = $ExpectedKey + ' "'
    if (-not $Line.StartsWith($prefix, [StringComparison]::Ordinal) -or $Line.Length -lt $prefix.Length + 1) {
        throw "Invalid $ExpectedKey proposal record."
    }
    $builder = [Text.StringBuilder]::new()
    $escaped = $false
    for ($i = $prefix.Length; $i -lt $Line.Length; $i++) {
        $ch = $Line[$i]
        if ($escaped) { [void]$builder.Append($ch); $escaped = $false; continue }
        if ($ch -eq '\') { $escaped = $true; continue }
        if ($ch -eq '"') {
            if ($i -ne $Line.Length - 1) { throw "Trailing data in $ExpectedKey record." }
            return $builder.ToString()
        }
        [void]$builder.Append($ch)
    }
    throw "Unterminated $ExpectedKey proposal record."
}

function Read-BytePayload([byte[]]$Bytes, [ref]$Cursor, [string]$Key, [int]$MaxBytes, [Text.UTF8Encoding]$Encoding) {
    $lineStart = [int]$Cursor.Value
    $lineEnd = $lineStart
    while ($lineEnd -lt $Bytes.Length -and $Bytes[$lineEnd] -ne 10) { $lineEnd++ }
    if ($lineEnd -ge $Bytes.Length) { throw "Truncated $Key length record." }
    $line = [Text.Encoding]::ASCII.GetString($Bytes, $lineStart, $lineEnd - $lineStart).TrimEnd("`r")
    if ($line -notmatch ('^' + [Regex]::Escape($Key) + ' (0|[1-9][0-9]*)$')) { throw "Invalid $Key length record." }
    $length = [int64]$Matches[1]
    if ($length -gt $MaxBytes) { throw "$Key payload exceeds its byte limit." }
    $payloadStart = $lineEnd + 1
    if ($length -gt ($Bytes.Length - $payloadStart - 1)) { throw "$Key payload is truncated." }
    $payload = [byte[]]::new([int]$length)
    [Array]::Copy($Bytes, $payloadStart, $payload, 0, $payload.Length)
    $afterPayload = $payloadStart + $payload.Length
    if ($Bytes[$afterPayload] -ne 10) { throw "$Key payload must be followed by one LF byte." }
    $Cursor.Value = $afterPayload + 1
    $text = $Encoding.GetString($payload)
    if ($text.Contains([char]0)) { throw "$Key payload contains NUL." }
    return @{ Bytes = $payload; Text = $text }
}

function Assert-SafeRelativePath([string]$RelativePath) {
    if ([string]::IsNullOrWhiteSpace($RelativePath) -or $RelativePath.StartsWith('/') -or $RelativePath.Contains('\') -or $RelativePath.Contains(':')) {
        throw "Unsafe repository-relative path: $RelativePath"
    }
    $parts = $RelativePath.Split('/')
    foreach ($part in $parts) {
        if ($part -in @('', '.', '..') -or $part.EndsWith('.') -or $part.EndsWith(' ')) { throw "Unsafe path component in '$RelativePath'." }
        if ($part -match '^(?i:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?$') { throw "Windows-reserved path component in '$RelativePath'." }
        if ($part -match '[\x00-\x1f<>"|?*]') { throw "Invalid Windows path character in '$RelativePath'." }
    }
}

function Assert-NoReparsePath([string]$Root, [string]$RelativePath) {
    $current = $Root
    foreach ($part in $RelativePath.Split('/')) {
        $current = Join-Path $current $part
        if (Test-Path -LiteralPath $current) {
            $item = Get-Item -LiteralPath $current -Force
            if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw "Reparse points are not allowed in snapshot inputs: $RelativePath" }
        }
    }
}

function Get-TreeDigest([System.Collections.Generic.List[object]]$Entries) {
    $builder = [Text.StringBuilder]::new()
    $byPath = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    foreach ($entry in $Entries) { $byPath.Add($entry.Path, $entry) }
    $paths = [string[]]@($byPath.Keys)
    [Array]::Sort($paths, [StringComparer]::Ordinal)
    foreach ($path in $paths) {
        $entry = $byPath[$path]
        [void]$builder.Append($entry.Path).Append([char]0).Append($entry.Sha256).Append("`n")
    }
    return Get-Sha256Hex ([Text.UTF8Encoding]::new($false).GetBytes($builder.ToString()))
}

$root = (Resolve-Path -LiteralPath $RepositoryRoot).Path
$gitTop = (& git -C $root rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $gitTop) { throw 'RepositoryRoot is not inside a Git worktree.' }
$gitTop = (Resolve-Path -LiteralPath $gitTop.Trim()).Path
if (-not [StringComparer]::OrdinalIgnoreCase.Equals($root.TrimEnd('\'), $gitTop.TrimEnd('\'))) { throw 'RepositoryRoot must be the Git worktree root.' }
if ($ProposalId -notmatch '^[A-Za-z0-9_-]{1,64}$') { throw 'ProposalId must contain only ASCII letters, digits, underscore or hyphen.' }
if (-not $SnapshotRoot) { $SnapshotRoot = Join-Path $root 'build/native-candidate-snapshots' }
if (-not [IO.Path]::IsPathRooted($SnapshotRoot)) { $SnapshotRoot = Join-Path $root $SnapshotRoot }
$snapshotBase = [IO.Path]::GetFullPath($SnapshotRoot)
$allowedSnapshotRoot = [IO.Path]::GetFullPath((Join-Path $root 'build')).TrimEnd('\') + '\'
if (-not $snapshotBase.StartsWith($allowedSnapshotRoot, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'SnapshotRoot must remain inside this repository build/ directory.'
}
Assert-NoReparsePath $root 'build'

$proposalPath = Join-Path $root "AI/Plans/$ProposalId.astro-native-optimization-change"
if (-not (Test-Path -LiteralPath $proposalPath -PathType Leaf)) { throw 'Native optimization proposal does not exist.' }
$proposalBytes = [IO.File]::ReadAllBytes($proposalPath)
if ($proposalBytes.Length -gt 262144 -or $proposalBytes.Length -eq 0) { throw 'Proposal size is outside the 1..262144 byte limit.' }
$utf8Strict = [Text.UTF8Encoding]::new($false, $true)
$proposalText = $utf8Strict.GetString($proposalBytes)
if ($proposalText.Contains([char]0)) { throw 'Proposal contains NUL.' }
$cursor = 0
$records = [Collections.Generic.List[string]]::new()
for ($lineNo = 0; $lineNo -lt 6; $lineNo++) {
    $newline = $proposalText.IndexOf("`n", $cursor)
    if ($newline -lt 0) { throw 'Truncated proposal header.' }
    $line = $proposalText.Substring($cursor, $newline - $cursor).TrimEnd("`r")
    $records.Add($line)
    $cursor = $newline + 1
}
$cursor = $utf8Strict.GetByteCount($proposalText.Substring(0, $cursor))
if ($records[0] -cne 'ASTRO_NATIVE_OPTIMIZATION_CHANGE 1' -and $records[0] -cne 'ASTRO_NATIVE_OPTIMIZATION_CHANGE 2') { throw 'Unsupported native proposal format.' }
$proposalVersion = if ($records[0].EndsWith(' 2', [StringComparison]::Ordinal)) { 2 } else { 1 }
$id = Read-QuotedRecord $records[1] 'ID'
$summary = Read-QuotedRecord $records[2] 'SUMMARY'
$relativeSource = Read-QuotedRecord $records[3] 'FILE'
if ($id -cne $ProposalId -or $summary.Length -eq 0 -or [Text.Encoding]::UTF8.GetByteCount($summary) -gt 512) { throw 'Proposal ID or summary is invalid.' }
Assert-SafeRelativePath $relativeSource
$versionOneTargetAllowed = $relativeSource -cmatch '^engine/(runtime|scene)/.+\.(cpp|hpp)$'
if (($proposalVersion -eq 1 -and -not $versionOneTargetAllowed) -or
    ($proposalVersion -eq 2 -and $relativeSource -cne 'editor/main.cpp')) { throw 'Proposal source is outside the exact versioned source allowlist.' }
if ($records[4] -notmatch '^EXPECTED_SHA256 ([0-9a-f]{64})$') { throw 'Invalid expected source SHA-256.' }
$expectedSourceHash = $Matches[1]
if ($proposalVersion -eq 1) {
    if ($records[5] -notmatch '^SOURCE_BYTES (0|[1-9][0-9]*)$') { throw 'Invalid replacement byte length.' }
    $replacementLength = [int64]$Matches[1]
    if ($replacementLength -gt 225280 -or $replacementLength -gt ($proposalBytes.Length - $cursor)) { throw 'Replacement is truncated or exceeds its byte limit.' }
    $replacement = [byte[]]::new([int]$replacementLength)
    [Array]::Copy($proposalBytes, $cursor, $replacement, 0, $replacement.Length)
    $cursor += $replacement.Length
    $suffix = $utf8Strict.GetBytes("`nEND`n")
    if ($proposalBytes.Length - $cursor -ne $suffix.Length) { throw "Unexpected bytes after replacement payload (remaining $($proposalBytes.Length - $cursor), expected $($suffix.Length))." }
    for ($i = 0; $i -lt $suffix.Length; $i++) { if ($proposalBytes[$cursor + $i] -ne $suffix[$i]) { throw 'Invalid proposal terminator.' } }
    $replacementText = $utf8Strict.GetString($replacement)
    if ($replacementText.Contains([char]0)) { throw 'Replacement source contains NUL.' }
} else {
    if ($records[5] -notmatch '^EDIT_OLD_BYTES (0|[1-9][0-9]*)$') { throw 'Invalid old-fragment byte length.' }
    $oldLength = [int64]$Matches[1]
    if ($oldLength -lt 1 -or $oldLength -gt 131072 -or $oldLength -ge ($proposalBytes.Length - $cursor)) { throw 'Old fragment is truncated or exceeds its byte limit.' }
    $oldBytes = [byte[]]::new([int]$oldLength)
    [Array]::Copy($proposalBytes, $cursor, $oldBytes, 0, $oldBytes.Length)
    $cursor += $oldBytes.Length
    if ($proposalBytes[$cursor] -ne 10) { throw 'Old fragment must be followed by one LF byte.' }
    $cursor++
    $oldText = $utf8Strict.GetString($oldBytes)
    if ($oldText.Contains([char]0)) { throw 'Old fragment contains NUL.' }
    $newPayload = Read-BytePayload $proposalBytes ([ref]$cursor) 'EDIT_NEW_BYTES' 131072 $utf8Strict
    if ($newPayload.Bytes.Length -lt 1) { throw 'New fragment must be nonempty.' }
    $suffix = $utf8Strict.GetBytes("END`n")
    if ($proposalBytes.Length - $cursor -ne $suffix.Length) { throw 'Unexpected bytes after version-2 patch payload.' }
    for ($i = 0; $i -lt $suffix.Length; $i++) { if ($proposalBytes[$cursor + $i] -ne $suffix[$i]) { throw 'Invalid proposal terminator.' } }
    $newText = $newPayload.Text
    if ($oldText -ceq $newText) { throw 'Version-2 patch is a no-op.' }
}

$sourcePath = Join-Path $root ($relativeSource.Replace('/', [IO.Path]::DirectorySeparatorChar))
Assert-NoReparsePath $root $relativeSource
if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) { throw 'Proposal base source is missing.' }
$baseSourceBytes = [IO.File]::ReadAllBytes($sourcePath)
if ($proposalVersion -eq 2 -and $baseSourceBytes.Length -gt 2097152) { throw 'Version-2 base source exceeds 2 MiB.' }
if ((Get-Sha256Hex $baseSourceBytes) -cne $expectedSourceHash) { throw 'Proposal base source hash is stale.' }
if ($proposalVersion -eq 2) {
    $baseText = $utf8Strict.GetString($baseSourceBytes)
    $first = $baseText.IndexOf($oldText, [StringComparison]::Ordinal)
    if ($first -lt 0 -or $baseText.IndexOf($oldText, $first + $oldText.Length, [StringComparison]::Ordinal) -ge 0) {
        throw 'Version-2 patch anchor must occur exactly once in the hash-verified base source.'
    }
    $prefixBytes = $utf8Strict.GetBytes($baseText.Substring(0, $first))
    $suffixBytes = $utf8Strict.GetBytes($baseText.Substring($first + $oldText.Length))
    $replacement = [byte[]]::new($prefixBytes.Length + $newPayload.Bytes.Length + $suffixBytes.Length)
    [Array]::Copy($prefixBytes, 0, $replacement, 0, $prefixBytes.Length)
    [Array]::Copy($newPayload.Bytes, 0, $replacement, $prefixBytes.Length, $newPayload.Bytes.Length)
    [Array]::Copy($suffixBytes, 0, $replacement, $prefixBytes.Length + $newPayload.Bytes.Length, $suffixBytes.Length)
}
if ([Convert]::ToBase64String($baseSourceBytes) -ceq [Convert]::ToBase64String($replacement)) { throw 'Proposal replacement is a no-op.' }

$gitInfo = [Diagnostics.ProcessStartInfo]::new()
$gitInfo.FileName = 'git'
$gitInfo.UseShellExecute = $false
$gitInfo.RedirectStandardOutput = $true
$gitInfo.RedirectStandardError = $true
foreach ($argument in @('-C', $root, 'ls-files', '--cached', '--others', '--exclude-standard', '-z')) { [void]$gitInfo.ArgumentList.Add($argument) }
$gitProcess = [Diagnostics.Process]::new()
$gitProcess.StartInfo = $gitInfo
if (-not $gitProcess.Start()) { throw 'Unable to start Git for snapshot enumeration.' }
$pathStream = [IO.MemoryStream]::new()
$gitProcess.StandardOutput.BaseStream.CopyTo($pathStream)
$gitError = $gitProcess.StandardError.ReadToEnd()
$gitProcess.WaitForExit()
$pathBytes = $pathStream.ToArray()
$pathStream.Dispose()
if ($gitProcess.ExitCode -ne 0) { throw "git ls-files failed: $gitError" }
$gitProcess.Dispose()
$pathText = $utf8Strict.GetString($pathBytes)
$inputPaths = @($pathText.Split([char]0, [StringSplitOptions]::RemoveEmptyEntries))
if ($inputPaths.Count -gt 10000) { throw 'Snapshot exceeds the 10000-file safety limit.' }
$deniedSegments = @('.git', '.codex', '.astro', 'build', 'Build', 'dist', 'out', 'bin', 'obj', 'target', 'secrets')
$deniedExtensions = @('.pem', '.key', '.p12', '.pfx')
$entries = [Collections.Generic.List[object]]::new()
$totalBytes = [int64]0
foreach ($relative in $inputPaths) {
    Assert-SafeRelativePath $relative
    $parts = $relative.Split('/')
    if ($parts | Where-Object { $_ -in $deniedSegments }) { continue }
    if ($parts[-1] -match '^\.env(?:\..*)?$' -or [IO.Path]::GetExtension($parts[-1]) -in $deniedExtensions) { continue }
    $full = Join-Path $root ($relative.Replace('/', [IO.Path]::DirectorySeparatorChar))
    if (-not (Test-Path -LiteralPath $full)) { continue } # Current worktree deletion.
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { throw "Non-file Git input cannot be snapshotted safely: $relative" }
    Assert-NoReparsePath $root $relative
    $item = Get-Item -LiteralPath $full -Force
    $totalBytes += $item.Length
    if ($totalBytes -gt 1073741824) { throw 'Snapshot exceeds the 1 GiB safety limit.' }
    $entries.Add([pscustomobject]@{ Path = $relative; Source = $full; Sha256 = (Get-Sha256Hex ([IO.File]::ReadAllBytes($full))); Length = [int64]$item.Length })
}
if (-not ($entries | Where-Object { $_.Path -ceq $relativeSource })) { throw 'Proposal source is not in the allowed current worktree file set.' }
$capturedSource = $entries | Where-Object { $_.Path -ceq $relativeSource } | Select-Object -First 1
if ($capturedSource.Sha256 -cne $expectedSourceHash) { throw 'Proposal base source changed while the snapshot input list was being captured.' }
$casePaths = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($entry in $entries) { if (-not $casePaths.Add($entry.Path)) { throw "Windows case-insensitive path collision: $($entry.Path)" } }

$snapshotName = $ProposalId + '-' + [Guid]::NewGuid().ToString('N')
$snapshotPath = Join-Path $snapshotBase $snapshotName
if (Test-Path -LiteralPath $snapshotPath) { throw 'Snapshot destination already exists; refusing to overwrite.' }
if (-not $PSCmdlet.ShouldProcess($snapshotPath, 'Create isolated native candidate snapshot and apply the reviewed proposal to its copy')) {
    Write-Output 'Snapshot creation cancelled; no candidate files were written.'
    return
}
New-Item -ItemType Directory -Path $snapshotBase -Force | Out-Null
New-Item -ItemType Directory -Path $snapshotPath | Out-Null
$complete = $false
try {
    foreach ($entry in $entries) {
        $destination = Join-Path $snapshotPath ($entry.Path.Replace('/', [IO.Path]::DirectorySeparatorChar))
        New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
        $before = [IO.File]::ReadAllBytes($entry.Source)
        if ((Get-Sha256Hex $before) -cne $entry.Sha256) { throw "Input changed during snapshot copy: $($entry.Path)" }
        [IO.File]::WriteAllBytes($destination, $before)
        if ((Get-Sha256Hex ([IO.File]::ReadAllBytes($destination))) -cne $entry.Sha256) { throw "Copied input hash mismatch: $($entry.Path)" }
    }
    $baseTreeDigest = Get-TreeDigest $entries
    $candidateSourcePath = Join-Path $snapshotPath ($relativeSource.Replace('/', [IO.Path]::DirectorySeparatorChar))
    [IO.File]::WriteAllBytes($candidateSourcePath, $replacement)
    $candidateSourceHash = Get-Sha256Hex $replacement
    $candidateTotalBytes = $totalBytes - $capturedSource.Length + $replacement.Length
    if ($candidateTotalBytes -gt 1073741824) { throw 'Candidate snapshot exceeds the 1 GiB safety limit after applying the replacement.' }
    $candidateEntries = [Collections.Generic.List[object]]::new()
    foreach ($entry in $entries) {
        $hash = if ($entry.Path -ceq $relativeSource) { $candidateSourceHash } else { $entry.Sha256 }
        $candidateEntries.Add([pscustomobject]@{ Path = $entry.Path; Sha256 = $hash })
    }
    $manifest = [ordered]@{
        format = 'astro-native-candidate-snapshot'
        version = 1
        status = 'complete'
        proposalId = $ProposalId
        proposalSha256 = Get-Sha256Hex $proposalBytes
        replacementSha256 = Get-Sha256Hex $replacement
        sourcePath = $relativeSource
        expectedBaseSourceSha256 = $expectedSourceHash
        candidateSourceSha256 = $candidateSourceHash
        baseTreeSha256 = $baseTreeDigest
        candidateTreeSha256 = Get-TreeDigest $candidateEntries
        fileCount = $entries.Count
        baseTotalBytes = $totalBytes
        totalBytes = $candidateTotalBytes
        createdUtc = [DateTime]::UtcNow.ToString('O')
        buildOrExecutionPerformed = $false
    }
    $manifestBytes = [Text.UTF8Encoding]::new($false).GetBytes(($manifest | ConvertTo-Json -Depth 4) + "`n")
    $manifestPath = Join-Path $snapshotPath 'candidate-manifest.json'
    $stream = [IO.File]::Open($manifestPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try { $stream.Write($manifestBytes, 0, $manifestBytes.Length) } finally { $stream.Dispose() }
    $complete = $true
    Write-Output "Snapshot complete: $snapshotPath"
    Write-Output "Files: $($entries.Count); bytes: $totalBytes"
    Write-Output "Base tree SHA-256: $baseTreeDigest"
    Write-Output "Candidate tree SHA-256: $($manifest.candidateTreeSha256)"
    Write-Output 'Build and execution were not performed.'
} finally {
    if (-not $complete) {
        $markerPath = Join-Path $snapshotPath 'INCOMPLETE.txt'
        if (-not (Test-Path -LiteralPath $markerPath)) { [IO.File]::WriteAllText($markerPath, "Snapshot incomplete. Do not build or execute this directory.`n", [Text.UTF8Encoding]::new($false)) }
    }
}
