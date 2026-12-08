function Get-Sha256Bytes([byte[]]$Bytes) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes)).ToLowerInvariant()
}

function Assert-CandidateBindingFields([object]$Result, [object]$BuildProvenance, [string]$ExecutableSha256) {
    $inputs = $BuildProvenance.manifest.sourceInputs
    if ($Result.format -cne 'astro-native-candidate-build-result' -or $Result.version -ne 1 -or
        $Result.status -cne 'built-not-executed' -or $Result.candidateWasExecuted -ne $false -or
        $Result.configuration -cne 'Release' -or $Result.generator -cne 'Ninja' -or
        [string]$Result.proposalId -notmatch '^[A-Za-z0-9_-]{1,64}$' -or
        [string]$Result.executableSha256 -notmatch '^[0-9a-f]{64}$' -or
        [string]$Result.candidateSourceTreeSha256 -notmatch '^[0-9a-f]{64}$' -or
        [string]$Result.candidateSnapshotManifestSha256 -notmatch '^[0-9a-f]{64}$' -or
        [string]$Result.provenanceFileSha256 -notmatch '^[0-9a-f]{64}$' -or
        $Result.proposalId -cne $inputs.proposalId -or
        $Result.candidateSourceTreeSha256 -cne $inputs.sha256 -or
        $Result.candidateSnapshotManifestSha256 -cne $inputs.candidateManifestSha256 -or
        $Result.executableSha256 -cne $ExecutableSha256 -or
        $Result.provenanceFileSha256 -cne $BuildProvenance.manifestFileSha256 -or
        $BuildProvenance.manifest.sourceKind -cne 'native-candidate-snapshot' -or
        $inputs.kind -cne 'candidate-snapshot-full-tree' -or
        [string]$inputs.proposalSha256 -notmatch '^[0-9a-f]{64}$') {
        throw 'Candidate build result does not bind this Release executable to its native proposal and snapshot provenance.'
    }
}

function Get-NativeCandidateBinding([string]$ResultPath, [string]$ExecutableSha256, [object]$BuildProvenance) {
    if (-not (Test-Path -LiteralPath $ResultPath -PathType Leaf)) { throw 'Candidate build result file is missing.' }
    $info = [IO.FileInfo]::new($ResultPath)
    if ($info.Length -lt 2 -or $info.Length -gt 65536) { throw 'Candidate build result size is outside the 2-byte..64-KiB limit.' }
    $bytes = [IO.File]::ReadAllBytes($ResultPath)
    $text = [Text.UTF8Encoding]::new($false, $true).GetString($bytes)
    $result = ConvertFrom-Json -InputObject $text -AsHashtable -Depth 8
    Assert-CandidateBindingFields $result $BuildProvenance $ExecutableSha256
    return [ordered]@{
        format = 'ASTRO_NATIVE_CANDIDATE_BINDING'
        version = 1
        buildResultSha256 = Get-Sha256Bytes $bytes
        buildResultBase64 = [Convert]::ToBase64String($bytes)
        proposalId = $result.proposalId
        proposalSha256 = $BuildProvenance.manifest.sourceInputs.proposalSha256
        candidateSnapshotManifestSha256 = $result.candidateSnapshotManifestSha256
        candidateTreeSha256 = $result.candidateSourceTreeSha256
        buildProvenanceManifestSha256 = $BuildProvenance.manifestSha256
        buildProvenanceFileSha256 = $BuildProvenance.manifestFileSha256
        executableSha256 = $ExecutableSha256
    }
}

function Test-NativeCandidateBinding([object]$Binding, [object]$BuildProvenance, [string]$ExecutableSha256) {
    try {
        if ($Binding.format -cne 'ASTRO_NATIVE_CANDIDATE_BINDING' -or $Binding.version -ne 1 -or
            [string]$Binding.buildResultSha256 -notmatch '^[0-9a-f]{64}$' -or
            [string]$Binding.buildResultBase64 -notmatch '^[A-Za-z0-9+/]+={0,2}$') {
            throw 'Candidate binding envelope is invalid.'
        }
        $bytes = [Convert]::FromBase64String([string]$Binding.buildResultBase64)
        if ((Get-Sha256Bytes $bytes) -cne $Binding.buildResultSha256) { throw 'Embedded candidate build result digest mismatch.' }
        $text = [Text.UTF8Encoding]::new($false, $true).GetString($bytes)
        $result = ConvertFrom-Json -InputObject $text -AsHashtable -Depth 8
        Assert-CandidateBindingFields $result $BuildProvenance $ExecutableSha256
        $inputs = $BuildProvenance.manifest.sourceInputs
        if ($Binding.proposalId -cne $result.proposalId -or
            $Binding.proposalSha256 -cne $inputs.proposalSha256 -or
            $Binding.candidateSnapshotManifestSha256 -cne $inputs.candidateManifestSha256 -or
            $Binding.candidateTreeSha256 -cne $inputs.sha256 -or
            $Binding.buildProvenanceManifestSha256 -cne $BuildProvenance.manifestSha256 -or
            $Binding.buildProvenanceFileSha256 -cne $BuildProvenance.manifestFileSha256 -or
            $Binding.executableSha256 -cne $ExecutableSha256) {
            throw 'Candidate binding fields do not match the embedded build result and executable provenance.'
        }
        return $true
    } catch { return $false }
}
