$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot '../../../scripts/NativeCandidateBinding.ps1')

function Assert([bool]$Condition, [string]$Message) { if (-not $Condition) { throw "ASSERTION FAILED: $Message" } }
function Hash([byte[]]$Bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes)).ToLowerInvariant() }
function Copy-Binding([object]$Binding) {
    $copy = [ordered]@{}
    foreach ($key in $Binding.Keys) { $copy[$key] = $Binding[$key] }
    return $copy
}

$root = Join-Path ([IO.Path]::GetTempPath()) ('astro-native-binding-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $exe = Join-Path $root 'astro_editor.exe'
    $exeBytes = [Text.UTF8Encoding]::new($false).GetBytes('fixture bytes; never executable')
    [IO.File]::WriteAllBytes($exe, $exeBytes)
    $exeHash = Hash $exeBytes
    $manifestFileHash = '1' * 64
    $provenance = [pscustomobject]@{
        manifestSha256 = '2' * 64
        manifestFileSha256 = $manifestFileHash
        manifest = [pscustomobject]@{
            sourceKind = 'native-candidate-snapshot'
            sourceInputs = [pscustomobject]@{
                kind = 'candidate-snapshot-full-tree'
                proposalId = 'fixture-proposal'
                proposalSha256 = '3' * 64
                candidateManifestSha256 = '4' * 64
                sha256 = '5' * 64
            }
        }
    }
    $result = [ordered]@{
        format = 'astro-native-candidate-build-result'; version = 1; status = 'built-not-executed'
        proposalId = 'fixture-proposal'; candidateSourceTreeSha256 = '5' * 64
        candidateSnapshotManifestSha256 = '4' * 64; executableSha256 = $exeHash
        provenanceFileSha256 = $manifestFileHash; configuration = 'Release'; generator = 'Ninja'
        candidateWasExecuted = $false
    }
    $resultPath = Join-Path $root 'candidate-build-result.json'
    $utf8 = [Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText($resultPath, (ConvertTo-Json $result -Depth 8) + "`n", $utf8)
    $binding = Get-NativeCandidateBinding $resultPath $exeHash $provenance
    Assert (Test-NativeCandidateBinding $binding $provenance $exeHash) 'valid build result binds proposal, snapshot, provenance and executable'

    $tamperedBytes = [Convert]::FromBase64String($binding.buildResultBase64)
    $tamperedBytes[10] = $tamperedBytes[10] -bxor 1
    $tampered = Copy-Binding $binding
    $tampered.buildResultBase64 = [Convert]::ToBase64String($tamperedBytes)
    Assert (-not (Test-NativeCandidateBinding $tampered $provenance $exeHash)) 'tampered embedded build result is rejected'

    $wrongProposal = Copy-Binding $binding
    $wrongProposal.proposalSha256 = '6' * 64
    Assert (-not (Test-NativeCandidateBinding $wrongProposal $provenance $exeHash)) 'proposal digest mismatch is rejected'

    $wrongExecutable = Copy-Binding $binding
    $wrongExecutable.executableSha256 = '7' * 64
    Assert (-not (Test-NativeCandidateBinding $wrongExecutable $provenance $exeHash)) 'executable digest mismatch is rejected'
    Write-Output 'PASS: candidate build-result, proposal, snapshot, provenance and executable binding; tamper and identity mismatch rejection.'
} finally {
    Remove-Item -LiteralPath $root -Recurse -Force
}
