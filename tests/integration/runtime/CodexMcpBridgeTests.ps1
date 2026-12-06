param(
    [Parameter(Mandatory = $true)][string]$RepositoryRoot,
    [Parameter(Mandatory = $true)][string]$DotnetRoot,
    [Parameter(Mandatory = $true)][string]$BridgeProject,
    [Parameter(Mandatory = $true)][string]$PlanHandoffExecutable,
    [Parameter(Mandatory = $true)][string]$NativeProposalReaderExecutable,
    [Parameter(Mandatory = $true)][string]$WorkParent
)

$ErrorActionPreference = 'Stop'
$RepositoryRoot = [IO.Path]::GetFullPath($RepositoryRoot)
$DotnetRoot = [IO.Path]::GetFullPath($DotnetRoot)
$BridgeProject = [IO.Path]::GetFullPath($BridgeProject)
$PlanHandoffExecutable = [IO.Path]::GetFullPath($PlanHandoffExecutable)
$NativeProposalReaderExecutable = [IO.Path]::GetFullPath($NativeProposalReaderExecutable)
$WorkParent = [IO.Path]::GetFullPath($WorkParent)
$dotnet = Join-Path $DotnetRoot 'dotnet.exe'
$bridgeConfig = Join-Path $RepositoryRoot 'tools/csharp/NuGet.Config'
$testRoot = Join-Path $WorkParent ('Codex MCP проверка ' + [guid]::NewGuid().ToString('N'))
$process = $null

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
}

function Write-Utf8([string]$Path, [string]$Value) {
    [IO.File]::WriteAllText($Path, $Value, [Text.UTF8Encoding]::new($false))
}

function Invoke-Mcp([string]$Method, $Params) {
    $script:rpcId++
    $request = @{ jsonrpc = '2.0'; id = $script:rpcId; method = $Method; params = $Params } | ConvertTo-Json -Compress -Depth 20
    $script:process.StandardInput.WriteLine($request)
    $script:process.StandardInput.Flush()
    $read = $script:process.StandardOutput.ReadLineAsync()
    if (-not $read.Wait(10000)) { throw "MCP server did not answer $Method within 10 seconds." }
    $line = $read.GetAwaiter().GetResult()
    if ([string]::IsNullOrWhiteSpace($line)) {
        $detail = if ($script:process.HasExited) { "exit=$($script:process.ExitCode); stderr=$($script:process.StandardError.ReadToEnd())" } else { 'process is still running' }
        throw "MCP server returned no response for $Method ($detail)."
    }
    try { return $line | ConvertFrom-Json -Depth 30 }
    catch { throw "MCP server emitted invalid JSON: $line" }
}

try {
    New-Item -ItemType Directory -Path $testRoot -Force | Out-Null
    $projectRoot = Join-Path $testRoot 'проект'
    $docs = Join-Path $projectRoot 'docs'
    $scenes = Join-Path $projectRoot 'Scenes'
    $scripts = Join-Path $projectRoot 'Scripts'
    $engine = Join-Path $projectRoot 'engine/runtime'
    $editor = Join-Path $projectRoot 'editor'
    $plans = Join-Path $projectRoot 'AI/Plans'
    $outsideRoot = Join-Path $testRoot 'outside-grant'
    foreach ($directory in @($docs, $scenes, $scripts, $engine, $editor, $outsideRoot)) { New-Item -ItemType Directory -Path $directory -Force | Out-Null }
    Write-Utf8 (Join-Path $docs 'README.md') "Документация проекта.`n"
    $syntheticProviderToken = 'ghp_' + ('1' * 40)
    Write-Utf8 (Join-Path $docs 'credential.txt') ("api_key = '{0}'`n" -f $syntheticProviderToken)
    Write-Utf8 (Join-Path $projectRoot 'outside.txt') "outside root`n"
    Write-Utf8 (Join-Path $scenes 'уровень.scene') "ASTRO_SCENE 1`n"
    Write-Utf8 (Join-Path $scripts 'Player.cs') "class Player {} `n"
    [IO.File]::WriteAllBytes((Join-Path $docs 'image.bin'), [byte[]](0, 1, 2, 255))
    Write-Utf8 (Join-Path $outsideRoot 'normal.md') "outside the granted tree`n"
    $junction = Join-Path $docs 'linked'
    $mklink = 'mklink /J "' + $junction + '" "' + $outsideRoot + '"'
    & cmd.exe /d /c $mklink | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Could not create the local junction fixture (exit $LASTEXITCODE)." }

    & $dotnet restore $BridgeProject --configfile $bridgeConfig
    if ($LASTEXITCODE -ne 0) { throw "Offline MCP bridge restore failed with code $LASTEXITCODE" }
    $output = Join-Path $testRoot 'output'
    & $dotnet build $BridgeProject --no-restore --configuration Release --output $output
    if ($LASTEXITCODE -ne 0) { throw "MCP bridge build failed with code $LASTEXITCODE" }
    $bridge = Join-Path $output 'AstroEngine.CodexMcp.dll'
    Assert-True (Test-Path -LiteralPath $bridge) 'MCP bridge assembly was not produced.'

    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $dotnet
    $start.UseShellExecute = $false
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
    $start.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
    $start.StandardInputEncoding = [Text.UTF8Encoding]::new($false)
    foreach ($argument in @($bridge, '--project-root', $projectRoot, '--allow-root', 'docs', '--allow-root', 'Scenes', '--allow-root', 'Scripts', '--allow-root', 'engine', '--allow-root', 'editor')) {
        [void]$start.ArgumentList.Add($argument)
    }
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $start
    if (-not $process.Start()) { throw 'Could not start the local MCP bridge.' }
    $script:process = $process
    $script:rpcId = 0

    $initialize = Invoke-Mcp 'initialize' @{ protocolVersion = '2025-11-25'; capabilities = @{}; clientInfo = @{ name = 'AstroEngineIntegrationTest'; version = '1' } }
    Assert-True ($initialize.result.protocolVersion -eq '2025-11-25' -and $initialize.result.capabilities.tools) 'MCP initialization did not negotiate the supported protocol and tools capability.'
    $process.StandardInput.WriteLine('{"jsonrpc":"2.0","method":"notifications/initialized"}')
    $process.StandardInput.Flush()

    $toolList = Invoke-Mcp 'tools/list' @{}
    Assert-True ($toolList.result.tools.Count -eq 5) 'MCP tool discovery did not expose exactly the bounded project operations.'
    Assert-True (@($toolList.result.tools.name) -contains 'create_change_plan') 'Change-plan tool is missing.'
    Assert-True (@($toolList.result.tools.name) -contains 'create_csharp_change_proposal') 'C# proposal tool is missing.'
    Assert-True (@($toolList.result.tools.name) -contains 'create_native_optimization_proposal') 'Native optimization proposal tool is missing.'

    $listing = Invoke-Mcp 'tools/call' @{ name = 'list_project_files'; arguments = @{} }
    $listedPaths = $listing.result.content[0].text | ConvertFrom-Json
    Assert-True ($listedPaths -contains 'docs/README.md' -and $listedPaths -contains 'Scenes/уровень.scene') 'Granted text files or Unicode paths were omitted.'
    Assert-True (($listedPaths -contains 'Scripts/Player.cs') -and -not ($listedPaths -contains 'docs/image.bin')) 'Listing omitted a granted script or included binary files.'
    Assert-True (-not ($listedPaths -contains 'docs/linked/normal.md')) 'Project listing followed a junction outside its granted root.'

    $read = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = @('docs/README.md', 'Scenes/уровень.scene') } }
    $readFiles = $read.result.content[0].text | ConvertFrom-Json
    Assert-True (-not $read.result.isError -and $readFiles.Count -eq 2 -and $readFiles[0].contents.Contains('Документация')) 'Explicit UTF-8 project read failed.'
    $secret = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = @('docs/credential.txt') } }
    Assert-True ($secret.result.isError -and $secret.result.content[0].text -notmatch 'ghp_123') 'Credential heuristic returned the secret or leaked its contents in the diagnostic.'
    $outside = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = @('../outside.txt') } }
    Assert-True $outside.result.isError 'Path traversal was not rejected.'
    $ungranted = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = @('outside.txt') } }
    Assert-True $ungranted.result.isError 'A file outside the startup-granted roots was read.'
    $linked = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = @('docs/linked/normal.md') } }
    Assert-True ($linked.result.isError -and $linked.result.content[0].text -notmatch 'outside the granted tree') 'A junction target outside the project root was read.'
    $largePaths = [Collections.Generic.List[string]]::new()
    $largeText = 'x' * (120 * 1024)
    for ($index = 0; $index -lt 5; $index++) {
        $relative = "docs/large$index.md"
        Write-Utf8 (Join-Path $docs "large$index.md") $largeText
        $largePaths.Add($relative)
    }
    $overBudget = Invoke-Mcp 'tools/call' @{ name = 'read_project_files'; arguments = @{ paths = $largePaths.ToArray() } }
    Assert-True $overBudget.result.isError 'Aggregate project read exceeded its 512 KiB budget without rejection.'

    $plan = "ASTRO_CODEX_PLAN 1`nSUMMARY `"Rename the entity`"`nSTEP `"rename`" `"entity.set_property`" 1 `"Rename entity`" 1 `"name`" string `"Probe`"`nEND`n"
    $created = Invoke-Mcp 'tools/call' @{ name = 'create_change_plan'; arguments = @{ planId = 'mcp-smoke'; contents = $plan } }
    $planPath = Join-Path $plans 'mcp-smoke.astro-codex-plan'
    Assert-True (-not $created.result.isError -and (Test-Path -LiteralPath $planPath)) 'MCP bridge did not create an allowed new plan draft.'
    Assert-True (([IO.File]::ReadAllText($planPath, [Text.UTF8Encoding]::new($false))) -ceq $plan) 'Created plan contents did not round-trip as UTF-8.'
    Assert-True (Test-Path -LiteralPath $PlanHandoffExecutable -PathType Leaf) 'Production plan-handoff integration executable is missing.'
    & $PlanHandoffExecutable $projectRoot
    if ($LASTEXITCODE -ne 0) { throw "MCP-created plan failed the production Editor plan reader/dry-run path with code $LASTEXITCODE." }
    $duplicate = Invoke-Mcp 'tools/call' @{ name = 'create_change_plan'; arguments = @{ planId = 'mcp-smoke'; contents = $plan.Replace('Probe', 'Changed') } }
    Assert-True ($duplicate.result.isError -and ([IO.File]::ReadAllText($planPath, [Text.UTF8Encoding]::new($false))) -ceq $plan) 'An existing plan was overwritten.'
    $badPlan = Invoke-Mcp 'tools/call' @{ name = 'create_change_plan'; arguments = @{ planId = '../outside'; contents = $plan } }
    Assert-True $badPlan.result.isError 'Plan ID traversal was not rejected.'

    $proposalId = 'mcp-code-smoke'
    $originalSource = "class Player {} `n"
    $replacementSource = "class Player { int Value => 1; }`n"
    $expectedHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.UTF8Encoding]::new($false).GetBytes($originalSource))).ToLowerInvariant()
    $proposal = Invoke-Mcp 'tools/call' @{ name = 'create_csharp_change_proposal'; arguments = @{
        proposalId = $proposalId; scriptPath = 'Player.cs'; replacementSource = $replacementSource
    } }
    $proposalPath = Join-Path $plans ($proposalId + '.astro-csharp-change')
    Assert-True (-not $proposal.result.isError -and (Test-Path -LiteralPath $proposalPath)) 'Bridge did not create an inert C# change proposal.'
    $proposalText = [IO.File]::ReadAllText($proposalPath, [Text.UTF8Encoding]::new($false))
    $sourceByteCount = [Text.UTF8Encoding]::new($false).GetByteCount($replacementSource)
    $expectedHeader = "ASTRO_CSHARP_CHANGE 1`nID `"$proposalId`"`nFILE `"Player.cs`"`nEXPECTED_SHA256 $expectedHash`nSOURCE_BYTES $sourceByteCount`n"
    $validProposalHeader = $proposalText.StartsWith($expectedHeader, [StringComparison]::Ordinal)
    $validProposalEnd = $proposalText.EndsWith("`nEND`n", [StringComparison]::Ordinal)
    $containsReplacement = $proposalText.Contains($replacementSource, [StringComparison]::Ordinal)
    Assert-True ($validProposalHeader -and $validProposalEnd -and $containsReplacement) 'Proposal version, exact base hash, source byte count or terminator was invalid.'
    Assert-True (([IO.File]::ReadAllText((Join-Path $scripts 'Player.cs'), [Text.UTF8Encoding]::new($false))) -ceq $originalSource) 'Proposal creation modified its source script.'
    $duplicateProposal = Invoke-Mcp 'tools/call' @{ name = 'create_csharp_change_proposal'; arguments = @{
        proposalId = $proposalId; scriptPath = 'Player.cs'; replacementSource = 'class Player { }'
    } }
    Assert-True ($duplicateProposal.result.isError -and ([IO.File]::ReadAllText($proposalPath, [Text.UTF8Encoding]::new($false))) -ceq $proposalText) 'An existing C# proposal was overwritten.'
    $outsideScript = Invoke-Mcp 'tools/call' @{ name = 'create_csharp_change_proposal'; arguments = @{
        proposalId = 'mcp-ungranted'; scriptPath = '../outside.cs'; replacementSource = 'class Outside {}'
    } }
    Assert-True $outsideScript.result.isError 'A code proposal escaped Scripts or its granted root.'
    $missingScript = Invoke-Mcp 'tools/call' @{ name = 'create_csharp_change_proposal'; arguments = @{
        proposalId = 'mcp-missing'; scriptPath = 'Missing.cs'; replacementSource = 'class Missing {}'
    } }
    Assert-True $missingScript.result.isError 'A code proposal was created for a missing base script.'

    $nativeProposalId = 'mcp-native-smoke'
    $nativeSourcePath = Join-Path $engine 'ScenePacket.cpp'
    $nativeOriginalSource = "// база Ω`nint prepareScenePacket() { return 12; }`n"
    $nativeReplacementSource = "// вариант Ω`nint prepareScenePacket() { return 6 + 6; }`n"
    Write-Utf8 $nativeSourcePath $nativeOriginalSource
    $nativeExpectedHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
        [Text.UTF8Encoding]::new($false).GetBytes($nativeOriginalSource))).ToLowerInvariant()
    $nativeProposal = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = $nativeProposalId
        sourcePath = 'engine/runtime/ScenePacket.cpp'
        summary = 'Оптимизация Ω'
        replacementSource = $nativeReplacementSource
        expectedBaseSha256 = $nativeExpectedHash
    } }
    $nativeProposalPath = Join-Path $plans ($nativeProposalId + '.astro-native-optimization-change')
    Assert-True (-not $nativeProposal.result.isError -and (Test-Path -LiteralPath $nativeProposalPath)) 'Bridge did not create an inert native proposal.'
    $nativeProposalText = [IO.File]::ReadAllText($nativeProposalPath, [Text.UTF8Encoding]::new($false))
    $nativeSourceBytes = [Text.UTF8Encoding]::new($false).GetByteCount($nativeReplacementSource)
    $nativeHeader = "ASTRO_NATIVE_OPTIMIZATION_CHANGE 1`nID `"$nativeProposalId`"`nSUMMARY `"Оптимизация Ω`"`nFILE `"engine/runtime/ScenePacket.cpp`"`nEXPECTED_SHA256 $nativeExpectedHash`nSOURCE_BYTES $nativeSourceBytes`n"
    $nativeProposalShapeValid = $nativeProposalText.StartsWith($nativeHeader, [StringComparison]::Ordinal) -and $nativeProposalText.EndsWith("`nEND`n", [StringComparison]::Ordinal) -and $nativeProposalText.Contains($nativeReplacementSource, [StringComparison]::Ordinal)
    Assert-True $nativeProposalShapeValid 'Native proposal header, UTF-8 byte count, payload or terminator was invalid.'
    Assert-True (([IO.File]::ReadAllText($nativeSourcePath, [Text.UTF8Encoding]::new($false))) -ceq $nativeOriginalSource) 'Native proposal creation modified its base source.'
    Assert-True (Test-Path -LiteralPath $NativeProposalReaderExecutable -PathType Leaf) 'Production native proposal reader executable is missing.'
    & $NativeProposalReaderExecutable --read-project-proposal $projectRoot $nativeProposalId
    if ($LASTEXITCODE -ne 0) { throw "MCP-created native proposal failed the production C++ reader with code $LASTEXITCODE." }
    $editorBase = ('// large source Ω' + "`n" + ('// stable filler`n' * 9000) + "void prepareSceneViews() { int drawCount = 1000; }`n")
    $editorSourcePath = Join-Path $editor 'main.cpp'
    Write-Utf8 $editorSourcePath $editorBase
    $editorBaseBytes = [Text.UTF8Encoding]::new($false).GetBytes($editorBase)
    $editorBaseHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($editorBaseBytes)).ToLowerInvariant()
    $editorOld = 'int drawCount = 1000;'
    $editorNew = 'int drawCount = 1000; // patched Ω'
    $editorProposalId = 'mcp-editor-fragment'
    $editorProposal = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = $editorProposalId; sourcePath = 'editor/main.cpp'; summary = 'Large editor source patch Ω'
        replacementSource = ''; patchOldText = $editorOld; patchNewText = $editorNew; expectedBaseSha256 = $editorBaseHash
    } }
    $editorProposalPath = Join-Path $plans ($editorProposalId + '.astro-native-optimization-change')
    Assert-True (-not $editorProposal.result.isError -and (Test-Path -LiteralPath $editorProposalPath)) 'Bounded editor/main.cpp patch proposal was not created.'
    $editorProposalText = [IO.File]::ReadAllText($editorProposalPath, [Text.UTF8Encoding]::new($false))
    $editorOldByteCount = [Text.UTF8Encoding]::new($false).GetByteCount($editorOld)
    $editorPatchHeaderValid = $editorProposalText.StartsWith("ASTRO_NATIVE_OPTIMIZATION_CHANGE 2`n", [StringComparison]::Ordinal) `
        -and $editorProposalText.Contains("EDIT_OLD_BYTES $editorOldByteCount`n$editorOld`nEDIT_NEW_BYTES", [StringComparison]::Ordinal) `
        -and $editorProposalText.Contains($editorNew, [StringComparison]::Ordinal)
    Assert-True $editorPatchHeaderValid 'Version-2 editor patch framing or UTF-8 byte lengths are invalid.'
    Assert-True ([IO.File]::ReadAllText($editorSourcePath, [Text.UTF8Encoding]::new($false)) -ceq $editorBase) 'Creating a v2 proposal changed the editor source.'
    & $NativeProposalReaderExecutable --read-project-proposal $projectRoot $editorProposalId
    if ($LASTEXITCODE -ne 0) { throw "MCP-created editor patch failed the production C++ reader with code $LASTEXITCODE." }
    $duplicateAnchor = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-editor-duplicate'; sourcePath = 'editor/main.cpp'; summary = 'Duplicate anchor'
        replacementSource = ''; patchOldText = '// stable filler'; patchNewText = '// changed'
    } }
    Assert-True $duplicateAnchor.result.isError 'A repeated editor patch anchor was accepted.'
    $otherEditorFile = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-editor-other'; sourcePath = 'editor/other.cpp'; summary = 'Other editor source'
        replacementSource = 'int changed() { return 1; }'
    } }
    Assert-True $otherEditorFile.result.isError 'Native proposal accepted an editor path other than editor/main.cpp.'
    $duplicateNativeProposal = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = $nativeProposalId; sourcePath = 'engine/runtime/ScenePacket.cpp'
        summary = 'Changed'; replacementSource = 'int changed() { return 1; }'
    } }
    $nativeProposalWasPreserved = $duplicateNativeProposal.result.isError -and ([IO.File]::ReadAllText($nativeProposalPath, [Text.UTF8Encoding]::new($false))) -ceq $nativeProposalText
    Assert-True $nativeProposalWasPreserved 'An existing native proposal was overwritten.'
    $staleNativeProposal = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-native-stale'; sourcePath = 'engine/runtime/ScenePacket.cpp'
        summary = 'Stale hash'; replacementSource = 'int stale() { return 1; }'; expectedBaseSha256 = ('0' * 64)
    } }
    Assert-True ($staleNativeProposal.result.isError -and -not (Test-Path -LiteralPath (Join-Path $plans 'mcp-native-stale.astro-native-optimization-change'))) 'A stale base hash created a native proposal.'
    $invalidNativePath = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-native-invalid-path'; sourcePath = 'engine/assets/AssetRegistry.cpp'
        summary = 'Invalid path'; replacementSource = 'int invalidPath() { return 1; }'
    } }
    Assert-True $invalidNativePath.result.isError 'Native proposal escaped the runtime/scene source allowlist.'
    $traversingNativePath = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-native-traversal'; sourcePath = 'engine/runtime/../scene/Scene.cpp'
        summary = 'Traversal'; replacementSource = 'int traversal() { return 1; }'
    } }
    Assert-True $traversingNativePath.result.isError 'Native proposal accepted path traversal.'
    $noOpNativeProposal = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-native-noop'; sourcePath = 'engine/runtime/ScenePacket.cpp'
        summary = 'No-op'; replacementSource = $nativeOriginalSource
    } }
    Assert-True $noOpNativeProposal.result.isError 'Native proposal accepted a no-op replacement.'
    $missingNativeSource = Invoke-Mcp 'tools/call' @{ name = 'create_native_optimization_proposal'; arguments = @{
        proposalId = 'mcp-native-missing'; sourcePath = 'engine/runtime/Missing.cpp'
        summary = 'Missing source'; replacementSource = 'int missing() { return 1; }'
    } }
    Assert-True $missingNativeSource.result.isError 'Native proposal was created without an existing base source.'
    $unknown = Invoke-Mcp 'unknown/method' @{}
    Assert-True ($unknown.error.code -eq -32601) 'Unknown JSON-RPC method did not return method-not-found.'

    $process.StandardInput.Close()
    if (-not $process.WaitForExit(10000)) { $process.Kill($true); throw 'MCP bridge did not exit after stdin closed.' }
    Assert-True ($process.ExitCode -eq 0) "MCP bridge exited with code $($process.ExitCode): $($process.StandardError.ReadToEnd())"
    Write-Output 'PASS: offline MCP initialize/list/read/secret-deny/path-deny/Scene-plan-to-Editor-dry-run/non-overwrite/C# and native proposals/hash-binding/UTF-8/JSON-RPC integration.'
}
finally {
    if ($process -and -not $process.HasExited) { $process.Kill($true); $process.WaitForExit() }
    if ($junction -and (Test-Path -LiteralPath $junction)) {
        & cmd.exe /d /c ('rmdir "' + $junction + '"') | Out-Null
    }
    if (Test-Path -LiteralPath $testRoot) { Remove-Item -LiteralPath $testRoot -Recurse -Force }
}
