[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$SourceRoot,
    [string]$BuildDirectory,
    [string]$Executable,
    [string]$GitExecutable = 'git',
    [string]$CandidateSnapshotManifest,
    [string]$Configuration,
    [switch]$ValidateSnapshotOnly
)

$ErrorActionPreference = 'Stop'

function Get-Sha256([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    try { return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)).ToLowerInvariant() }
    finally { $stream.Dispose() }
}

function Get-CacheValue([string]$CacheText, [string]$Name) {
    $match = [regex]::Match($CacheText, '(?m)^' + [regex]::Escape($Name) + ':[^=]*=(.*)$')
    if ($match.Success) { return $match.Groups[1].Value.Trim() }
    return ''
}

function Get-CanonicalTreeHash([System.Collections.Generic.List[object]]$Entries) {
    $treeHash = [Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
    try {
        $byPath = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
        foreach ($entry in $Entries) { $byPath.Add($entry.Path, $entry) }
        $paths = [string[]]@($byPath.Keys)
        [Array]::Sort($paths, [StringComparer]::Ordinal)
        foreach ($path in $paths) {
            $entry = $byPath[$path]
            $bytes = [Text.UTF8Encoding]::new($false).GetBytes($entry.Path + [char]0 + $entry.Sha256 + "`n")
            $treeHash.AppendData($bytes)
        }
        return [Convert]::ToHexString($treeHash.GetHashAndReset()).ToLowerInvariant()
    } finally { $treeHash.Dispose() }
}

function Read-QuotedProposalRecord([string]$Line, [string]$Key) {
    $prefix = $Key + ' "'
    if (-not $Line.StartsWith($prefix, [StringComparison]::Ordinal)) { throw "Invalid proposal $Key record." }
    $builder = [Text.StringBuilder]::new()
    $escaped = $false
    for ($index = $prefix.Length; $index -lt $Line.Length; $index++) {
        $character = $Line[$index]
        if ($escaped) { [void]$builder.Append($character); $escaped = $false; continue }
        if ($character -eq '\') { $escaped = $true; continue }
        if ($character -eq '"') {
            if ($index -ne $Line.Length - 1) { throw "Trailing bytes in proposal $Key record." }
            return $builder.ToString()
        }
        [void]$builder.Append($character)
    }
    throw "Unterminated proposal $Key record."
}

function Read-ProposalPayload([byte[]]$Bytes, [ref]$Cursor, [string]$Key, [int]$Limit, [Text.UTF8Encoding]$Encoding) {
    $start = [int]$Cursor.Value
    $newline = $start
    while ($newline -lt $Bytes.Length -and $Bytes[$newline] -ne 10) { $newline++ }
    if ($newline -ge $Bytes.Length) { throw "Proposal $Key length is truncated." }
    $line = [Text.Encoding]::ASCII.GetString($Bytes, $start, $newline - $start).TrimEnd("`r")
    if ($line -notmatch ('^' + [regex]::Escape($Key) + ' (0|[1-9][0-9]*)$')) { throw "Proposal $Key length is malformed." }
    $length = [int64]$Matches[1]
    $payloadStart = $newline + 1
    if ($length -gt $Limit -or $length -gt ($Bytes.Length - $payloadStart - 1)) { throw "Proposal $Key payload is truncated or oversized." }
    $payload = [byte[]]::new([int]$length)
    [Array]::Copy($Bytes, $payloadStart, $payload, 0, $payload.Length)
    $after = $payloadStart + $payload.Length
    if ($Bytes[$after] -ne 10) { throw "Proposal $Key payload lacks its LF delimiter." }
    $Cursor.Value = $after + 1
    $text = $Encoding.GetString($payload)
    if ($text.Contains([char]0)) { throw "Proposal $Key payload contains NUL." }
    return @{ Bytes = $payload; Text = $text }
}

function Read-SnapshotProposal([string]$SnapshotRoot, [object]$Manifest) {
    $id = [string]$Manifest.proposalId
    if ($id -notmatch '^[A-Za-z0-9_-]{1,64}$') { throw 'Candidate snapshot proposal ID is invalid.' }
    $proposalPath = Join-Path $SnapshotRoot "AI/Plans/$id.astro-native-optimization-change"
    if (-not (Test-Path -LiteralPath $proposalPath -PathType Leaf)) { throw 'The hash-bound native proposal is missing from the snapshot.' }
    Assert-NoReparseAncestors $proposalPath
    if (([IO.FileInfo]::new($proposalPath)).Length -gt 262144) { throw 'Snapshot proposal exceeds the 256 KiB format limit.' }
    if ((Get-Sha256 $proposalPath) -cne [string]$Manifest.proposalSha256) { throw 'Snapshot proposal file does not match the recorded proposal digest.' }
    $proposalBytes = [IO.File]::ReadAllBytes($proposalPath)
    $utf8 = [Text.UTF8Encoding]::new($false, $true)
    $text = $utf8.GetString($proposalBytes)
    if ($text.Contains([char]0)) { throw 'Snapshot proposal contains NUL.' }
    $cursorChars = 0
    $lines = [Collections.Generic.List[string]]::new()
    for ($index = 0; $index -lt 6; $index++) {
        $newline = $text.IndexOf("`n", $cursorChars)
        if ($newline -lt 0) { throw 'Snapshot proposal header is truncated.' }
        $lines.Add($text.Substring($cursorChars, $newline - $cursorChars).TrimEnd("`r"))
        $cursorChars = $newline + 1
    }
    if (($lines[0] -cne 'ASTRO_NATIVE_OPTIMIZATION_CHANGE 1' -and $lines[0] -cne 'ASTRO_NATIVE_OPTIMIZATION_CHANGE 2') -or
        $lines[4] -notmatch '^EXPECTED_SHA256 ([0-9a-f]{64})$') {
        throw 'Snapshot proposal header does not match a supported envelope.'
    }
    $proposalVersion = if ($lines[0].EndsWith(' 2', [StringComparison]::Ordinal)) { 2 } else { 1 }
    $headerId = Read-QuotedProposalRecord $lines[1] 'ID'
    $summary = Read-QuotedProposalRecord $lines[2] 'SUMMARY'
    $sourcePath = Read-QuotedProposalRecord $lines[3] 'FILE'
    if ($headerId -cne $id -or $summary.Length -eq 0 -or
        $utf8.GetByteCount($summary) -gt 512 -or $summary.Contains([char]0)) {
        throw 'Snapshot proposal ID or summary is invalid.'
    }
    $expectedBaseHash = $lines[4].Substring('EXPECTED_SHA256 '.Length)
    $targetAllowed = if ($proposalVersion -eq 1) {
        $sourcePath -cmatch '^engine/(runtime|scene)/.+\.(cpp|hpp)$'
    } else { $sourcePath -ceq 'editor/main.cpp' }
    if ($sourcePath -cne [string]$Manifest.sourcePath -or -not $targetAllowed -or
        $expectedBaseHash -cne [string]$Manifest.expectedBaseSourceSha256) {
        throw 'Snapshot proposal target/base does not match its candidate manifest.'
    }
    $cursorBytes = $utf8.GetByteCount($text.Substring(0, $cursorChars))
    if ($proposalVersion -eq 1) {
        if ($lines[5] -notmatch '^SOURCE_BYTES (0|[1-9][0-9]*)$') { throw 'Snapshot replacement byte length is malformed.' }
        $payloadLength = [int64]($lines[5].Substring('SOURCE_BYTES '.Length))
        if ($payloadLength -gt 225280 -or $payloadLength -gt ($proposalBytes.Length - $cursorBytes)) { throw 'Snapshot proposal replacement is truncated or oversized.' }
        $replacement = [byte[]]::new([int]$payloadLength)
        [Array]::Copy($proposalBytes, $cursorBytes, $replacement, 0, $replacement.Length)
        $cursorBytes += $replacement.Length
        $suffix = $utf8.GetBytes("`nEND`n")
        if ($proposalBytes.Length - $cursorBytes -ne $suffix.Length) { throw 'Snapshot proposal contains trailing bytes.' }
        for ($index = 0; $index -lt $suffix.Length; $index++) {
            if ($proposalBytes[$cursorBytes + $index] -ne $suffix[$index]) { throw 'Snapshot proposal terminator is invalid.' }
        }
    } else {
        if ($lines[5] -notmatch '^EDIT_OLD_BYTES (0|[1-9][0-9]*)$') { throw 'Snapshot old-fragment length is malformed.' }
        $oldLength = [int64]$Matches[1]
        if ($oldLength -lt 1 -or $oldLength -gt 131072 -or $oldLength -ge ($proposalBytes.Length - $cursorBytes)) { throw 'Snapshot old fragment is truncated or oversized.' }
        $oldBytes = [byte[]]::new([int]$oldLength)
        [Array]::Copy($proposalBytes, $cursorBytes, $oldBytes, 0, $oldBytes.Length)
        $cursorBytes += $oldBytes.Length
        if ($proposalBytes[$cursorBytes] -ne 10) { throw 'Snapshot old fragment lacks its LF delimiter.' }
        $cursorBytes++
        $oldText = $utf8.GetString($oldBytes)
        if ($oldText.Contains([char]0)) { throw 'Snapshot old fragment contains NUL.' }
        $newPayload = Read-ProposalPayload $proposalBytes ([ref]$cursorBytes) 'EDIT_NEW_BYTES' 131072 $utf8
        if ($newPayload.Bytes.Length -lt 1) { throw 'Snapshot new fragment must be nonempty.' }
        if ($newPayload.Text -ceq $oldText) { throw 'Snapshot proposal patch is a no-op.' }
        $suffix = $utf8.GetBytes("END`n")
        if ($proposalBytes.Length - $cursorBytes -ne $suffix.Length) { throw 'Snapshot proposal contains trailing bytes.' }
        for ($index = 0; $index -lt $suffix.Length; $index++) {
            if ($proposalBytes[$cursorBytes + $index] -ne $suffix[$index]) { throw 'Snapshot proposal terminator is invalid.' }
        }
        $candidateSourcePath = Join-Path $SnapshotRoot $sourcePath
        $candidateBytes = [IO.File]::ReadAllBytes($candidateSourcePath)
        if ((Get-Sha256Bytes $candidateBytes) -cne [string]$Manifest.candidateSourceSha256) { throw 'Candidate source hash does not match its snapshot manifest.' }
        $candidateText = $utf8.GetString($candidateBytes)
        $newPosition = $candidateText.IndexOf($newPayload.Text, [StringComparison]::Ordinal)
        if ($newPosition -lt 0 -or $candidateText.IndexOf($newPayload.Text, $newPosition + $newPayload.Text.Length, [StringComparison]::Ordinal) -ge 0) {
            throw 'Candidate source does not contain one unique reverse patch anchor.'
        }
        $reconstructedBase = $candidateText.Substring(0, $newPosition) + $oldText + $candidateText.Substring($newPosition + $newPayload.Text.Length)
        $baseHash = Get-Sha256Bytes ($utf8.GetBytes($reconstructedBase))
        $oldPosition = $reconstructedBase.IndexOf($oldText, [StringComparison]::Ordinal)
        if (($baseHash -cne $expectedBaseHash) -or ($oldPosition -lt 0) -or
            ($reconstructedBase.IndexOf($oldText, $oldPosition + $oldText.Length, [StringComparison]::Ordinal) -ge 0)) {
            throw 'Candidate patch does not reconstruct the exact hash-bound base source.'
        }
        $replacement = $candidateBytes
    }
    if ((Get-Sha256Bytes $replacement) -cne [string]$Manifest.replacementSha256) {
        throw 'Snapshot proposal replacement digest does not match the candidate manifest.'
    }
}

function Get-Sha256Bytes([byte[]]$Bytes) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes)).ToLowerInvariant()
}

function Get-SnapshotEntries([string]$SnapshotRoot) {
    $entries = [Collections.Generic.List[object]]::new()
    $casePaths = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $totalBytes = [int64]0
    $rootPrefix = $SnapshotRoot.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    $pending = [Collections.Generic.Stack[string]]::new()
    $pending.Push($SnapshotRoot)
    while ($pending.Count -gt 0) {
        $directory = $pending.Pop()
        foreach ($path in [IO.Directory]::EnumerateFileSystemEntries($directory)) {
            $attributes = [IO.File]::GetAttributes($path)
            if (($attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw "Candidate snapshot contains a reparse point: $path" }
            if (($attributes -band [IO.FileAttributes]::Directory) -ne 0) { $pending.Push($path); continue }
            $relative = $path.Substring($rootPrefix.Length).Replace('\', '/')
            if ($relative -ceq 'candidate-manifest.json') { continue }
            if ($relative -ceq 'INCOMPLETE.txt') { throw 'Candidate snapshot is marked incomplete.' }
            if (-not $casePaths.Add($relative)) { throw "Candidate snapshot contains a case-insensitive path collision: $relative" }
            $info = [IO.FileInfo]::new($path)
            $totalBytes += $info.Length
            if ($entries.Count -ge 10000 -or $totalBytes -gt 1073741824) { throw 'Candidate snapshot exceeds the 10000-file or 1-GiB limit.' }
            $entries.Add([pscustomobject]@{ Path = $relative; FullPath = $path; Length = [int64]$info.Length; Sha256 = Get-Sha256 $path })
        }
    }
    return [pscustomobject]@{ Entries = $entries; TotalBytes = $totalBytes }
}

function Assert-NoReparseAncestors([string]$Path) {
    $current = [IO.Path]::GetPathRoot($Path)
    $relative = $Path.Substring($current.Length)
    foreach ($part in ($relative -split '[\\/]')) {
        if ([string]::IsNullOrEmpty($part)) { continue }
        $current = Join-Path $current $part
        if (Test-Path -LiteralPath $current) {
            if (([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Candidate path contains a reparse point: $current"
            }
        }
    }
}

function Assert-CandidateSnapshot([string]$SnapshotRoot, [string]$ManifestPath) {
    $snapshot = [IO.Path]::GetFullPath($SnapshotRoot)
    $manifestFull = [IO.Path]::GetFullPath($ManifestPath)
    $expectedManifest = [IO.Path]::GetFullPath((Join-Path $snapshot 'candidate-manifest.json'))
    if (-not [StringComparer]::OrdinalIgnoreCase.Equals($manifestFull, $expectedManifest)) {
        throw 'Candidate manifest must be the root candidate-manifest.json inside SourceRoot.'
    }
    if (-not (Test-Path -LiteralPath $snapshot -PathType Container) -or
        -not (Test-Path -LiteralPath $manifestFull -PathType Leaf)) { throw 'Candidate source root or manifest does not exist.' }
    if (([IO.File]::GetAttributes($manifestFull) -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw 'Candidate manifest cannot be a reparse point.' }
    Assert-NoReparseAncestors $snapshot
    if (([IO.FileInfo]::new($manifestFull)).Length -gt 1048576) { throw 'Candidate manifest exceeds 1 MiB.' }
    $manifestBytes = [IO.File]::ReadAllBytes($manifestFull)
    $utf8 = [Text.UTF8Encoding]::new($false, $true)
    $manifest = $utf8.GetString($manifestBytes) | ConvertFrom-Json -ErrorAction Stop
    if ($manifest.format -cne 'astro-native-candidate-snapshot' -or $manifest.version -ne 1 -or
        $manifest.status -cne 'complete' -or $manifest.buildOrExecutionPerformed -ne $false) {
        throw 'Candidate manifest format/status is unsupported or incomplete.'
    }
    foreach ($hashField in @('proposalSha256','replacementSha256','expectedBaseSourceSha256','candidateSourceSha256','baseTreeSha256','candidateTreeSha256')) {
        if ([string]$manifest.$hashField -notmatch '^[0-9a-f]{64}$') { throw "Candidate manifest has an invalid $hashField." }
    }
    if ($manifest.fileCount -lt 1 -or $manifest.fileCount -gt 10000 -or
        $manifest.totalBytes -lt 0 -or $manifest.totalBytes -gt 1073741824 -or
        $manifest.baseTotalBytes -lt 0 -or $manifest.baseTotalBytes -gt 1073741824) { throw 'Candidate manifest file count or byte total is outside limits.' }
    Read-SnapshotProposal $snapshot $manifest
    $snapshotData = Get-SnapshotEntries $snapshot
    if ($snapshotData.Entries.Count -ne [int]$manifest.fileCount -or $snapshotData.TotalBytes -ne [int64]$manifest.totalBytes) {
        throw "Candidate source file count/size differs from its manifest (actual $($snapshotData.Entries.Count) files/$($snapshotData.TotalBytes) bytes; manifest $($manifest.fileCount) files/$($manifest.totalBytes) bytes)."
    }
    $treeSha256 = Get-CanonicalTreeHash $snapshotData.Entries
    if ($treeSha256 -cne [string]$manifest.candidateTreeSha256) { throw 'Candidate source tree digest differs from its manifest.' }
    $sourceRelative = [string]$manifest.sourcePath
    $sourceEntry = $snapshotData.Entries | Where-Object { $_.Path -ceq $sourceRelative } | Select-Object -First 1
    if (-not $sourceEntry -or $sourceEntry.Sha256 -cne [string]$manifest.candidateSourceSha256) {
        throw 'Candidate source file digest differs from its manifest.'
    }
    return [pscustomobject]@{ Manifest = $manifest; ManifestSha256 = Get-Sha256Bytes $manifestBytes; TreeSha256 = $treeSha256; Snapshot = $snapshotData }
}

$root = [IO.Path]::GetFullPath($SourceRoot)
if ($ValidateSnapshotOnly) {
    if (-not $CandidateSnapshotManifest) { throw 'ValidateSnapshotOnly requires CandidateSnapshotManifest.' }
    $snapshotValidation = Assert-CandidateSnapshot $root $CandidateSnapshotManifest
    [ordered]@{
        format = 'astro-native-candidate-validation'
        version = 1
        valid = $true
        sourceKind = 'native-candidate-snapshot'
        candidateTreeSha256 = $snapshotValidation.TreeSha256
        candidateManifestSha256 = $snapshotValidation.ManifestSha256
        proposalId = [string]$snapshotValidation.Manifest.proposalId
        proposalSha256 = [string]$snapshotValidation.Manifest.proposalSha256
        sourcePath = [string]$snapshotValidation.Manifest.sourcePath
        fileCount = $snapshotValidation.Snapshot.Entries.Count
        totalBytes = $snapshotValidation.Snapshot.TotalBytes
    } | ConvertTo-Json -Depth 4 -Compress
    return
}
if (-not $BuildDirectory -or -not $Executable -or -not $Configuration) {
    throw 'BuildDirectory, Executable and Configuration are required when writing build provenance.'
}
$build = [IO.Path]::GetFullPath($BuildDirectory)
$exe = [IO.Path]::GetFullPath($Executable)
$rootPrefix = $root.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
$buildPrefix = $build.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
if (-not $exe.StartsWith($buildPrefix, [StringComparison]::OrdinalIgnoreCase) -or
    -not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw 'The editor executable must be an existing file inside the supplied build directory.'
}
$cachePath = Join-Path $build 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf)) { throw 'The build directory has no CMakeCache.txt.' }
$cacheText = [IO.File]::ReadAllText($cachePath)
$cacheConfiguration = Get-CacheValue $cacheText 'CMAKE_BUILD_TYPE'
if ($cacheConfiguration -and $cacheConfiguration -cne $Configuration) {
    throw 'The requested build configuration does not match CMakeCache.txt.'
}

$gitHead = ''
$gitDirty = $false
$inputPaths = @()
$candidateSnapshot = $null
if ($CandidateSnapshotManifest) {
    $buildFull = [IO.Path]::GetFullPath($build)
    if ($buildFull.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase) -or
        $root.StartsWith($buildFull.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Candidate source and build directories must be separate, non-nested trees.'
    }
    $candidateSnapshot = Assert-CandidateSnapshot $root $CandidateSnapshotManifest
    $inputPaths = @($candidateSnapshot.Snapshot.Entries | ForEach-Object { $_.Path })
    $sourceTreeSha256 = $candidateSnapshot.TreeSha256
    $gitDirty = $true
} else {
$gitCommand = Get-Command $GitExecutable -ErrorAction Stop
$gitPath = $gitCommand.Source
$gitStart = [Diagnostics.ProcessStartInfo]::new()
$gitStart.FileName = $gitPath
$gitStart.WorkingDirectory = $root
$gitStart.UseShellExecute = $false
$gitStart.CreateNoWindow = $true
$gitStart.RedirectStandardOutput = $true
$gitStart.RedirectStandardError = $true
$gitStart.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
$gitStart.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
foreach ($argument in @('-C', $root, 'ls-files', '--cached', '--others', '--exclude-standard')) {
    [void]$gitStart.ArgumentList.Add($argument)
}
$gitProcess = [Diagnostics.Process]::new()
$gitProcess.StartInfo = $gitStart
if (-not $gitProcess.Start()) { throw 'Could not enumerate source files through Git.' }
$pathsTask = $gitProcess.StandardOutput.ReadToEndAsync()
$gitErrorTask = $gitProcess.StandardError.ReadToEndAsync()
if (-not $gitProcess.WaitForExit(30000)) {
    $gitProcess.Kill($true)
    $gitProcess.WaitForExit()
    throw 'Git source enumeration exceeded 30 seconds.'
}
$pathsText = $pathsTask.GetAwaiter().GetResult()
$gitError = $gitErrorTask.GetAwaiter().GetResult()
if ($gitProcess.ExitCode -ne 0) { throw "Git source enumeration failed: $($gitError.Trim())" }

$extensions = @('.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.cs', '.cmake', '.ps1', '.props', '.targets', '.sc', '.vs', '.fs')
foreach ($relative in ($pathsText -split "`r?`n")) {
    if ([string]::IsNullOrWhiteSpace($relative)) { continue }
    $extension = [IO.Path]::GetExtension($relative)
    if ($extension -notin $extensions -and [IO.Path]::GetFileName($relative) -notin @('CMakeLists.txt', 'CMakePresets.json')) { continue }
    if ($relative -match '(^|[\\/])(build|third_party|\.git)([\\/]|$)') { continue }
    $fullPath = [IO.Path]::GetFullPath((Join-Path $root $relative))
    if (-not $fullPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase) -or
        -not (Test-Path -LiteralPath $fullPath -PathType Leaf)) { throw "Source input path is missing or escapes the source root: $relative" }
    if (([IO.File]::GetAttributes($fullPath) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "Source inputs cannot be reparse points: $relative"
    }
    $inputPaths += $relative.Replace('\', '/')
}
$inputPaths = @($inputPaths | Sort-Object -CaseSensitive)
$treeHash = [Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
try {
    foreach ($relative in $inputPaths) {
        $fullPath = Join-Path $root $relative.Replace('/', [IO.Path]::DirectorySeparatorChar)
        $fileHash = Get-Sha256 $fullPath
        $entry = [Text.UTF8Encoding]::new($false).GetBytes($relative + [char]0 + $fileHash + "`n")
        $treeHash.AppendData($entry)
    }
    $sourceTreeSha256 = [Convert]::ToHexString($treeHash.GetHashAndReset()).ToLowerInvariant()
} finally { $treeHash.Dispose() }

$gitHeadProcess = [Diagnostics.ProcessStartInfo]::new()
$gitHeadProcess.FileName = $gitPath
$gitHeadProcess.WorkingDirectory = $root
$gitHeadProcess.UseShellExecute = $false
$gitHeadProcess.CreateNoWindow = $true
$gitHeadProcess.RedirectStandardOutput = $true
$gitHeadProcess.RedirectStandardError = $true
$gitHeadProcess.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
foreach ($argument in @('-C', $root, 'rev-parse', '--verify', 'HEAD')) { [void]$gitHeadProcess.ArgumentList.Add($argument) }
$headProcess = [Diagnostics.Process]::new()
$headProcess.StartInfo = $gitHeadProcess
if (-not $headProcess.Start()) { throw 'Could not read the Git commit identity.' }
$headTask = $headProcess.StandardOutput.ReadToEndAsync()
if (-not $headProcess.WaitForExit(15000)) { $headProcess.Kill($true); $headProcess.WaitForExit(); throw 'Reading Git commit identity timed out.' }
if ($headProcess.ExitCode -eq 0) { $gitHead = $headTask.GetAwaiter().GetResult().Trim().ToLowerInvariant() }

$statusStart = [Diagnostics.ProcessStartInfo]::new()
$statusStart.FileName = $gitPath
$statusStart.WorkingDirectory = $root
$statusStart.UseShellExecute = $false
$statusStart.CreateNoWindow = $true
$statusStart.RedirectStandardOutput = $true
$statusStart.RedirectStandardError = $true
$statusStart.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
foreach ($argument in @('-C', $root, 'status', '--porcelain', '--untracked-files=all')) { [void]$statusStart.ArgumentList.Add($argument) }
$statusProcess = [Diagnostics.Process]::new()
$statusProcess.StartInfo = $statusStart
if (-not $statusProcess.Start()) { throw 'Could not read Git working-tree state.' }
$statusTask = $statusProcess.StandardOutput.ReadToEndAsync()
if (-not $statusProcess.WaitForExit(30000)) { $statusProcess.Kill($true); $statusProcess.WaitForExit(); throw 'Reading Git working-tree state timed out.' }
if ($statusProcess.ExitCode -ne 0) { throw 'Git could not read working-tree state.' }
$gitDirty = -not [string]::IsNullOrWhiteSpace($statusTask.GetAwaiter().GetResult())
}

$configurationValue = if ($Configuration) { $Configuration } else { 'MultiConfig' }
$compilerPath = Get-CacheValue $cacheText 'CMAKE_CXX_COMPILER'
$compilerMetadataPath = Get-ChildItem (Join-Path $build 'CMakeFiles') -Filter 'CMakeCXXCompiler.cmake' -File -Recurse |
    Select-Object -First 1 -ExpandProperty FullName
$compilerMetadataText = if ($compilerMetadataPath) { [IO.File]::ReadAllText($compilerMetadataPath) } else { '' }
$compilerIdMatch = [regex]::Match($compilerMetadataText, '(?m)^set\(CMAKE_CXX_COMPILER_ID "([^"]+)"\)')
$compilerVersionMatch = [regex]::Match($compilerMetadataText, '(?m)^set\(CMAKE_CXX_COMPILER_VERSION "([^"]+)"\)')
$compilerId = if ($compilerIdMatch.Success) { $compilerIdMatch.Groups[1].Value } else { '' }
$compilerVersion = if ($compilerVersionMatch.Success) { $compilerVersionMatch.Groups[1].Value } else { '' }
if (-not $compilerId -or -not $compilerVersion -or -not $compilerMetadataPath) {
    throw 'CMake compiler identity/version metadata is unavailable; refusing an incomplete provenance snapshot.'
}
$rulesPath = Join-Path $build 'build.ninja'
$rulesSha256 = if (Test-Path -LiteralPath $rulesPath -PathType Leaf) { Get-Sha256 $rulesPath } else { '' }
$cmakeVersion = ''
$cmakeInfo = & cmake --version 2>$null
if ($LASTEXITCODE -eq 0 -and $cmakeInfo.Count -gt 0) {
    $cmakeMatch = [regex]::Match([string]$cmakeInfo[0], '^cmake version ([0-9]+\.[0-9]+\.[0-9]+)')
    if ($cmakeMatch.Success) { $cmakeVersion = $cmakeMatch.Groups[1].Value }
}
$gitManifest = [ordered]@{ head = $gitHead; dirty = $gitDirty }
$sourceInputsManifest = [ordered]@{ count = $inputPaths.Count; sha256 = $sourceTreeSha256 }
if ($candidateSnapshot) {
    $gitManifest['snapshotHasNoGitMetadata'] = $true
    $sourceInputsManifest['kind'] = 'candidate-snapshot-full-tree'
    $sourceInputsManifest['candidateManifestSha256'] = $candidateSnapshot.ManifestSha256
    $sourceInputsManifest['baseTreeSha256'] = [string]$candidateSnapshot.Manifest.baseTreeSha256
    $sourceInputsManifest['proposalId'] = [string]$candidateSnapshot.Manifest.proposalId
    $sourceInputsManifest['proposalSha256'] = [string]$candidateSnapshot.Manifest.proposalSha256
}
$manifest = [ordered]@{
    format = 'ASTRO_EDITOR_BUILD_PROVENANCE'
    version = 1
    createdUtc = [DateTime]::UtcNow.ToString('o', [Globalization.CultureInfo]::InvariantCulture)
    configuration = $configurationValue
    generator = Get-CacheValue $cacheText 'CMAKE_GENERATOR'
    cmakeVersion = $cmakeVersion
    compiler = [ordered]@{
        id = $compilerId
        version = $compilerVersion
        path = $compilerPath
        metadataSha256 = Get-Sha256 $compilerMetadataPath
    }
    git = $gitManifest
    sourceInputs = $sourceInputsManifest
    build = [ordered]@{
        cacheSha256 = Get-Sha256 $cachePath
        rulesSha256 = $rulesSha256
        buildDirectoryName = [IO.Path]::GetFileName($build)
    }
    executable = [ordered]@{
        fileName = [IO.Path]::GetFileName($exe)
        bytes = ([IO.FileInfo]::new($exe)).Length
        sha256 = Get-Sha256 $exe
    }
    statement = 'Unsigned post-build snapshot for traceability; it does not prove producer identity, exact compiler inputs, or approval.'
}
if ($candidateSnapshot) { $manifest['sourceKind'] = 'native-candidate-snapshot' }
$destination = $exe + '.provenance.json'
$temporary = $destination + '.' + [guid]::NewGuid().ToString('N') + '.tmp'
$json = ConvertTo-Json -InputObject $manifest -Depth 6
$bytes = [Text.UTF8Encoding]::new($false).GetBytes($json + "`n")
try {
    $stream = [IO.FileStream]::new($temporary, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None,
        4096, [IO.FileOptions]::WriteThrough)
    try { $stream.Write($bytes); $stream.Flush($true) } finally { $stream.Dispose() }
    [IO.File]::Move($temporary, $destination, $true)
} finally {
    if (Test-Path -LiteralPath $temporary -PathType Leaf) { [IO.File]::Delete($temporary) }
}
Write-Output "Wrote build provenance for $([IO.Path]::GetFileName($exe)): $($manifest.executable.sha256)"
