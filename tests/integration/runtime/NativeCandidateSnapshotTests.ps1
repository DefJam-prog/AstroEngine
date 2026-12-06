[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$RepositoryRoot,
    [Parameter(Mandatory = $true)][string]$SnapshotScript,
    [Parameter(Mandatory = $true)][string]$ProvenanceScript,
    [Parameter(Mandatory = $true)][string]$BuildScript,
    [Parameter(Mandatory = $true)][string]$ReferenceBuildDirectory
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$fixture = Join-Path ([IO.Path]::GetTempPath()) ('astro-native-snapshot-' + [Guid]::NewGuid().ToString('N'))
$utf8 = [Text.UTF8Encoding]::new($false)
function Invoke-Git([string]$Path, [string[]]$Arguments) {
    & git -C $Path @Arguments
    if ($LASTEXITCODE -ne 0) { throw "git $($Arguments -join ' ') failed with exit $LASTEXITCODE" }
}
function Assert([bool]$Condition, [string]$Message) { if (-not $Condition) { throw "ASSERTION FAILED: $Message" } }
function Hash([byte[]]$Bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return ([Convert]::ToHexString($sha.ComputeHash($Bytes))).ToLowerInvariant() }
    finally { $sha.Dispose() }
}
try {
    New-Item -ItemType Directory -Path $fixture -Force | Out-Null
    Invoke-Git $fixture @('init', '--quiet')
    Invoke-Git $fixture @('config', 'user.name', 'AstroEngine Test')
    Invoke-Git $fixture @('config', 'user.email', 'snapshot-test@example.invalid')
    [IO.File]::WriteAllText((Join-Path $fixture '.gitignore'), "/build/`n/.codex/`n", $utf8)
    $sourceRelative = 'engine/runtime/ScenePacket.cpp'
    $fixtureEditor = Join-Path $fixture 'editor'
    $fixtureScripts = Join-Path $fixture 'scripts'
    New-Item -ItemType Directory -Path $fixtureEditor,$fixtureScripts -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $fixture 'CMakeLists.txt'), @'
cmake_minimum_required(VERSION 3.24)
project(NativeCandidateFixture LANGUAGES CXX)
add_executable(astro_editor editor/main.cpp)
target_compile_features(astro_editor PRIVATE cxx_std_20)
set_target_properties(astro_editor PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/editor")
foreach(configuration DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(astro_editor PROPERTIES "RUNTIME_OUTPUT_DIRECTORY_${configuration}" "${CMAKE_BINARY_DIR}/editor")
endforeach()
add_custom_command(TARGET astro_editor POST_BUILD
    COMMAND "${ASTRO_PWSH_EXECUTABLE}" -NoLogo -NoProfile -File
        "${PROJECT_SOURCE_DIR}/scripts/write-optimization-build-provenance.ps1"
        -SourceRoot "${PROJECT_SOURCE_DIR}"
        -BuildDirectory "${PROJECT_BINARY_DIR}"
        -Executable "$<TARGET_FILE:astro_editor>"
        -Configuration "$<CONFIG>"
        -CandidateSnapshotManifest "${ASTRO_CANDIDATE_SNAPSHOT_MANIFEST}"
    VERBATIM)
'@, $utf8)
    [IO.File]::WriteAllText((Join-Path $fixtureEditor 'main.cpp'), "int main() { return 0; }`n", $utf8)
    Copy-Item -LiteralPath $ProvenanceScript -Destination (Join-Path $fixtureScripts 'write-optimization-build-provenance.ps1')
    $sourcePath = Join-Path $fixture $sourceRelative
    New-Item -ItemType Directory -Path (Split-Path -Parent $sourcePath) -Force | Out-Null
    [IO.File]::WriteAllText($sourcePath, "// committed baseline`nint f() { return 1; }`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $fixture 'README.md'), "fixture`n", $utf8)
    Invoke-Git $fixture @('add', '.gitignore', 'CMakeLists.txt', 'editor/main.cpp', 'scripts/write-optimization-build-provenance.ps1', 'README.md', $sourceRelative)
    Invoke-Git $fixture @('commit', '--quiet', '-m', 'fixture baseline')

    # Exercise dirty tracked, staged+unstaged, Unicode untracked, ignored build output and local config.
    [IO.File]::WriteAllText((Join-Path $fixture 'README.md'), "dirty staged`n", $utf8)
    Invoke-Git $fixture @('add', 'README.md')
    [IO.File]::WriteAllText((Join-Path $fixture 'README.md'), "dirty unstaged`n", $utf8)
    $baseSource = [IO.File]::ReadAllBytes($sourcePath)
    $replacement = $utf8.GetBytes("// proposal Ω`nint f() { return 2; }`n")
    $unicodePath = Join-Path $fixture 'notes/проверка.txt'
    New-Item -ItemType Directory -Path (Split-Path -Parent $unicodePath) -Force | Out-Null
    [IO.File]::WriteAllText($unicodePath, "локальный файл`n", $utf8)
    New-Item -ItemType Directory -Path (Join-Path $fixture 'build/generated') -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $fixture 'build/generated/large.bin'), 'ignored', $utf8)
    New-Item -ItemType Directory -Path (Join-Path $fixture '.codex') -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $fixture '.codex/config.toml'), 'private', $utf8)
    New-Item -ItemType Directory -Path (Join-Path $fixture 'AI/Plans') -Force | Out-Null

    $proposal = "ASTRO_NATIVE_OPTIMIZATION_CHANGE 1`nID `"fixture-change`"`nSUMMARY `"Unicode candidate Ω`"`nFILE `"$sourceRelative`"`nEXPECTED_SHA256 $(Hash $baseSource)`nSOURCE_BYTES $($replacement.Length)`n"
    $proposalBytes = $utf8.GetBytes($proposal) + $replacement + $utf8.GetBytes("`nEND`n")
    $proposalPath = Join-Path $fixture 'AI/Plans/fixture-change.astro-native-optimization-change'
    [IO.File]::WriteAllBytes($proposalPath, $proposalBytes)
    $statusBefore = (& git -C $fixture status --porcelain=v1 --untracked-files=all | Out-String)
    $originalSourceHash = Hash ([IO.File]::ReadAllBytes($sourcePath))
    $snapshots = Join-Path $fixture 'build/snapshot-output'
    & pwsh -NoLogo -NoProfile -File $SnapshotScript -RepositoryRoot $fixture -ProposalId 'fixture-change' -SnapshotRoot $snapshots -Confirm:$false
    if ($LASTEXITCODE -ne 0) { throw 'Snapshot script rejected the valid fixture.' }
    $snapshot = Get-ChildItem -LiteralPath $snapshots -Directory | Select-Object -First 1
    Assert ($null -ne $snapshot) 'snapshot directory was created'
    $manifestPath = Join-Path $snapshot.FullName 'candidate-manifest.json'
    Assert (Test-Path -LiteralPath $manifestPath -PathType Leaf) 'complete manifest exists'
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    Assert ($manifest.status -ceq 'complete') 'manifest marks snapshot complete'
    Assert ($manifest.buildOrExecutionPerformed -eq $false) 'manifest does not claim build or execution'
    Assert ((Hash ([IO.File]::ReadAllBytes((Join-Path $snapshot.FullName $sourceRelative)))) -ceq (Hash $replacement)) 'replacement appears only in candidate snapshot'
    Assert (([IO.File]::ReadAllText((Join-Path $snapshot.FullName 'README.md'))) -ceq "dirty unstaged`n") 'unstaged current source state was captured'
    Assert (([IO.File]::ReadAllText((Join-Path $snapshot.FullName 'notes/проверка.txt'))) -ceq "локальный файл`n") 'Unicode untracked filename and contents were copied'
    Assert (-not (Test-Path -LiteralPath (Join-Path $snapshot.FullName '.git'))) '.git is excluded'
    Assert (-not (Test-Path -LiteralPath (Join-Path $snapshot.FullName '.codex'))) 'local Codex configuration is excluded'
    Assert (-not (Test-Path -LiteralPath (Join-Path $snapshot.FullName 'build'))) 'ignored build output is excluded'
    Assert ((Hash ([IO.File]::ReadAllBytes($sourcePath))) -ceq $originalSourceHash) 'live source remains byte-identical'
    Assert ((& git -C $fixture status --porcelain=v1 --untracked-files=all | Out-String) -ceq $statusBefore) 'Git status remains unchanged'

    $editorRelative = 'editor/main.cpp'
    $editorSourcePath = Join-Path $fixtureEditor 'main.cpp'
    $editorBase = ('// Unicode source Ω' + "`n" + ('// bounded filler`n' * 9000) + "int main() { return 0; }`n")
    [IO.File]::WriteAllText($editorSourcePath, $editorBase, $utf8)
    $editorOld = 'int main() { return 0; }'
    $editorNew = 'int main() { return 1; } // candidate Ω'
    $editorBaseBytes = $utf8.GetBytes($editorBase)
    $editorProposal = "ASTRO_NATIVE_OPTIMIZATION_CHANGE 2`nID `"fixture-editor`"`nSUMMARY `"Bounded editor patch Ω`"`nFILE `"$editorRelative`"`nEXPECTED_SHA256 $(Hash $editorBaseBytes)`nEDIT_OLD_BYTES $($utf8.GetByteCount($editorOld))`n$editorOld`nEDIT_NEW_BYTES $($utf8.GetByteCount($editorNew))`n$editorNew`nEND`n"
    $editorProposalPath = Join-Path $fixture 'AI/Plans/fixture-editor.astro-native-optimization-change'
    [IO.File]::WriteAllBytes($editorProposalPath, $utf8.GetBytes($editorProposal))
    $editorStatusBefore = (& git -C $fixture status --porcelain=v1 --untracked-files=all | Out-String)
    $editorSnapshotCountBefore = @(Get-ChildItem -LiteralPath $snapshots -Directory).Count
    & pwsh -NoLogo -NoProfile -File $SnapshotScript -RepositoryRoot $fixture -ProposalId 'fixture-editor' -SnapshotRoot $snapshots -Confirm:$false
    if ($LASTEXITCODE -ne 0) { throw 'Snapshot script rejected the bounded editor patch fixture.' }
    Assert (@(Get-ChildItem -LiteralPath $snapshots -Directory).Count -eq ($editorSnapshotCountBefore + 1)) 'v2 snapshot was created.'
    $editorSnapshot = Get-ChildItem -LiteralPath $snapshots -Directory | Where-Object { $_.Name -like 'fixture-editor-*' } | Select-Object -First 1
    Assert ($null -ne $editorSnapshot) 'v2 snapshot directory is discoverable.'
    $editorCandidateSource = [IO.File]::ReadAllText((Join-Path $editorSnapshot.FullName $editorRelative), $utf8)
    $expectedEditorSource = $editorBase.Replace($editorOld, $editorNew)
    Assert ($editorCandidateSource -ceq $expectedEditorSource) 'v2 exact patch was applied only to the copied candidate file.'
    Assert (([IO.File]::ReadAllText($editorSourcePath, $utf8)) -ceq $editorBase) 'v2 snapshot left the live editor source byte-identical.'
    Assert ((& git -C $fixture status --porcelain=v1 --untracked-files=all | Out-String) -ceq $editorStatusBefore) 'v2 snapshot left Git status unchanged.'
    $editorManifest = Get-Content -LiteralPath (Join-Path $editorSnapshot.FullName 'candidate-manifest.json') -Raw | ConvertFrom-Json
    Assert ($editorManifest.sourcePath -ceq $editorRelative -and $editorManifest.expectedBaseSourceSha256 -ceq (Hash $editorBaseBytes)) 'v2 manifest binds exact source path and base digest.'

    $editorDuplicateBase = $editorBase + $editorOld
    [IO.File]::WriteAllText($editorSourcePath, $editorDuplicateBase, $utf8)
    $duplicateEditorProposal = $editorProposal.Replace((Hash $editorBaseBytes), (Hash ($utf8.GetBytes($editorDuplicateBase))))
    [IO.File]::WriteAllText($editorProposalPath, $duplicateEditorProposal, $utf8)
    $beforeDuplicateCount = @(Get-ChildItem -LiteralPath $snapshots -Directory).Count
    & pwsh -NoLogo -NoProfile -File $SnapshotScript -RepositoryRoot $fixture -ProposalId 'fixture-editor' -SnapshotRoot $snapshots -Confirm:$false 2>$null
    Assert ($LASTEXITCODE -ne 0) 'v2 snapshot rejects an ambiguous repeated anchor.'
    Assert (@(Get-ChildItem -LiteralPath $snapshots -Directory).Count -eq $beforeDuplicateCount) 'duplicate anchor creates no candidate snapshot.'
    Assert (([IO.File]::ReadAllText($editorSourcePath, $utf8)) -ceq $editorDuplicateBase) 'duplicate-anchor rejection leaves the live source unchanged.'

    # This candidate has no .git of its own but is nested beneath a temporary parent repository.
    # The deliberately invalid Git executable proves the explicit-manifest branch never probes Git.
    $buildDir = Join-Path $fixture 'build/provenance-build'
    New-Item -ItemType Directory -Path (Join-Path $buildDir 'CMakeFiles/fixture') -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $buildDir 'CMakeCache.txt'), "CMAKE_BUILD_TYPE:STRING=Release`nCMAKE_CXX_COMPILER:FILEPATH=fake-cl.exe`nCMAKE_GENERATOR:INTERNAL=Ninja`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $buildDir 'CMakeFiles/fixture/CMakeCXXCompiler.cmake'), "set(CMAKE_CXX_COMPILER_ID `"MSVC`")`nset(CMAKE_CXX_COMPILER_VERSION `"19.44.0`")`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $buildDir 'build.ninja'), "# fixed fixture rules`n", $utf8)
    $executable = Join-Path $buildDir 'astro_editor.exe'
    [IO.File]::WriteAllBytes($executable, $utf8.GetBytes('fixture executable bytes'))
    & pwsh -NoLogo -NoProfile -File $ProvenanceScript -SourceRoot $snapshot.FullName -BuildDirectory $buildDir `
        -Executable $executable -GitExecutable 'git-must-not-be-resolved.exe' -Configuration Release `
        -CandidateSnapshotManifest $manifestPath
    if ($LASTEXITCODE -ne 0) { throw 'Manifest-backed candidate provenance rejected the valid snapshot.' }
    $provenancePath = $executable + '.provenance.json'
    $candidateProvenance = Get-Content -LiteralPath $provenancePath -Raw | ConvertFrom-Json
    Assert ($candidateProvenance.sourceKind -ceq 'native-candidate-snapshot') 'candidate provenance declares snapshot mode'
    Assert ($candidateProvenance.sourceInputs.kind -ceq 'candidate-snapshot-full-tree') 'candidate provenance declares full-tree digest semantics'
    Assert ($candidateProvenance.sourceInputs.sha256 -ceq $manifest.candidateTreeSha256) 'candidate provenance binds the verified candidate tree digest'
    Assert ($candidateProvenance.sourceInputs.candidateManifestSha256 -ceq (Hash ([IO.File]::ReadAllBytes($manifestPath))) ) 'candidate provenance binds exact manifest bytes'
    Assert ($candidateProvenance.git.head -ceq '' -and $candidateProvenance.git.snapshotHasNoGitMetadata -eq $true) 'candidate provenance makes absent snapshot Git metadata explicit'
    Assert ($candidateProvenance.sourceInputs.proposalId -ceq 'fixture-change') 'candidate provenance binds proposal identity'

    # Configure and build only this controlled fixture through the real candidate builder.
    # The produced executable is inspected and hashed but is never launched.
    $testBuildParent = Join-Path $RepositoryRoot ('build/nc-fixture/' + [Guid]::NewGuid().ToString('N'))
    & pwsh -NoLogo -NoProfile -File $BuildScript -SnapshotRoot $snapshot.FullName `
        -CandidateSnapshotManifest $manifestPath -ReferenceBuildDirectory $ReferenceBuildDirectory `
        -BuildParent $testBuildParent -WhatIf 2>$null
    Assert ($LASTEXITCODE -eq 0) 'builder WhatIf preview succeeds'
    Assert (-not (Test-Path -LiteralPath $testBuildParent)) 'builder WhatIf creates no build directory'
    & pwsh -NoLogo -NoProfile -File $BuildScript -SnapshotRoot $snapshot.FullName `
        -CandidateSnapshotManifest $manifestPath -ReferenceBuildDirectory $ReferenceBuildDirectory `
        -BuildParent $testBuildParent -ConfigureTimeoutSeconds 180 -BuildTimeoutSeconds 180 `
        -Parallelism 2 -Confirm:$false
    if ($LASTEXITCODE -ne 0) { throw 'Isolated candidate fixture build failed.' }
    $fixtureBuild = Get-ChildItem -LiteralPath $testBuildParent -Directory | Select-Object -First 1
    Assert ($null -ne $fixtureBuild) 'isolated builder created its unique output directory'
    $fixtureResultPath = Join-Path $fixtureBuild.FullName 'candidate-build-result.json'
    Assert (Test-Path -LiteralPath $fixtureResultPath -PathType Leaf) 'isolated builder wrote a build result'
    $fixtureResult = Get-Content -LiteralPath $fixtureResultPath -Raw | ConvertFrom-Json
    Assert ($fixtureResult.status -ceq 'built-not-executed' -and $fixtureResult.candidateWasExecuted -eq $false) 'fixture executable was not run'
    Assert ($fixtureResult.proposalId -ceq 'fixture-change') 'build result identifies the exact proposal'
    Assert ((Hash ([IO.File]::ReadAllBytes($fixtureResult.executablePath))) -ceq $fixtureResult.executableSha256) 'built fixture executable hash matches result'
    foreach ($entry in @(
        @{ Field = 'configureStdoutLogSha256'; File = 'configure.stdout.log' },
        @{ Field = 'configureStderrLogSha256'; File = 'configure.stderr.log' },
        @{ Field = 'buildStdoutLogSha256'; File = 'build.stdout.log' },
        @{ Field = 'buildStderrLogSha256'; File = 'build.stderr.log' })) {
        $actualLogHash = Hash ([IO.File]::ReadAllBytes((Join-Path $fixtureBuild.FullName $entry.File)))
        Assert ($fixtureResult.($entry.Field) -ceq $actualLogHash) "$($entry.Field) binds the exact log bytes"
    }

    [IO.File]::WriteAllText((Join-Path $snapshot.FullName 'README.md'), "tampered after snapshot`n", $utf8)
    & pwsh -NoLogo -NoProfile -File $ProvenanceScript -SourceRoot $snapshot.FullName -BuildDirectory $buildDir `
        -Executable $executable -GitExecutable 'git-must-not-be-resolved.exe' -Configuration Release `
        -CandidateSnapshotManifest $manifestPath 2>$null
    Assert ($LASTEXITCODE -ne 0) 'post-snapshot candidate source edits are rejected'

    $snapshotCountBefore = @(Get-ChildItem -LiteralPath $snapshots -Directory).Count
    & pwsh -NoLogo -NoProfile -File $SnapshotScript -RepositoryRoot $fixture -ProposalId 'fixture-change' -SnapshotRoot $snapshots -WhatIf 2>$null
    Assert ($LASTEXITCODE -eq 0) 'WhatIf preview is accepted'
    Assert (@(Get-ChildItem -LiteralPath $snapshots -Directory).Count -eq $snapshotCountBefore) 'WhatIf writes no candidate directory'
    Assert ((Hash ([IO.File]::ReadAllBytes($sourcePath))) -ceq $originalSourceHash) 'WhatIf leaves the live source unchanged'

    $staleProposal = $proposal.Replace((Hash $baseSource), ('0' * 64))
    [IO.File]::WriteAllBytes($proposalPath, $utf8.GetBytes($staleProposal) + $replacement + $utf8.GetBytes("`nEND`n"))
    $snapshotCountBefore = @(Get-ChildItem -LiteralPath $snapshots -Directory).Count
    & pwsh -NoLogo -NoProfile -File $SnapshotScript -RepositoryRoot $fixture -ProposalId 'fixture-change' -SnapshotRoot $snapshots -Confirm:$false 2>$null
    Assert ($LASTEXITCODE -ne 0) 'stale proposal is rejected'
    Assert (@(Get-ChildItem -LiteralPath $snapshots -Directory).Count -eq $snapshotCountBefore) 'stale proposal creates no candidate directory'
    Assert ((Hash ([IO.File]::ReadAllBytes($sourcePath))) -ceq $originalSourceHash) 'stale proposal leaves live source unchanged'
    Write-Output 'PASS: isolated native snapshot build and manifest-backed provenance, v1/v2 proposal application, parent-Git independence, tamper rejection, Unicode/dirty-state preservation and stale/ambiguous proposal rejection.'
} finally {
    if (Test-Path -LiteralPath $fixture) { Remove-Item -LiteralPath $fixture -Recurse -Force }
}
