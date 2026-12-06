[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = 'High')]
param(
    [Parameter(Mandatory = $true)][string]$SnapshotRoot,
    [Parameter(Mandatory = $true)][string]$CandidateSnapshotManifest,
    [Parameter(Mandatory = $true)][string]$ReferenceBuildDirectory,
    [string]$BuildParent,
    [ValidateRange(60, 3600)][int]$ConfigureTimeoutSeconds = 600,
    [ValidateRange(60, 3600)][int]$BuildTimeoutSeconds = 1800,
    [ValidateRange(1, 16)][int]$Parallelism = 8
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Get-CacheValue([string]$CacheText, [string]$Name) {
    $match = [regex]::Match($CacheText, '(?m)^' + [regex]::Escape($Name) + ':[^=]*=(.*)$')
    if ($match.Success) { return $match.Groups[1].Value.Trim() }
    return ''
}

function Get-Hash([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    try { return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)).ToLowerInvariant() }
    finally { $stream.Dispose() }
}

function Test-SamePath([string]$Left, [string]$Right) {
    if (-not $Left -or -not $Right) { return $false }
    return [string]::Equals([IO.Path]::GetFullPath($Left), [IO.Path]::GetFullPath($Right),
        [StringComparison]::OrdinalIgnoreCase)
}

function Assert-NoReparsePath([string]$Path) {
    $full = [IO.Path]::GetFullPath($Path)
    $current = [IO.Path]::GetPathRoot($full)
    foreach ($part in ($full.Substring($current.Length) -split '[\\/]')) {
        if ([string]::IsNullOrEmpty($part)) { continue }
        $current = Join-Path $current $part
        if (Test-Path -LiteralPath $current) {
            if (([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Candidate build path contains a reparse point: $current"
            }
        }
    }
}

function Invoke-LoggedProcess([string]$FileName, [string[]]$Arguments, [string]$WorkingDirectory,
    [string]$StdoutPath, [string]$StderrPath, [int]$TimeoutSeconds, [string]$Label) {
    $streamLimit = 4194304L
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $FileName
    $info.WorkingDirectory = $WorkingDirectory
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
    $info.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
    foreach ($argument in $Arguments) { [void]$info.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $info
    $stdoutStream = $null
    $stderrStream = $null
    try {
        $stdoutStream = [IO.File]::Open($StdoutPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::Read)
        $stderrStream = [IO.File]::Open($StderrPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::Read)
        if (-not $process.Start()) { throw "Unable to start $Label." }
        $stdoutTask = $process.StandardOutput.BaseStream.CopyToAsync($stdoutStream)
        $stderrTask = $process.StandardError.BaseStream.CopyToAsync($stderrStream)
        $timer = [Diagnostics.Stopwatch]::StartNew()
        $limitExceeded = $false
        while (-not $process.WaitForExit(200)) {
            if ($timer.Elapsed.TotalSeconds -ge $TimeoutSeconds -or
                $stdoutStream.Length -gt $streamLimit -or $stderrStream.Length -gt $streamLimit) {
                $limitExceeded = $stdoutStream.Length -gt $streamLimit -or $stderrStream.Length -gt $streamLimit
                $process.Kill($true)
                $process.WaitForExit()
                $stdoutTask.GetAwaiter().GetResult()
                $stderrTask.GetAwaiter().GetResult()
                if ($limitExceeded) { throw "$Label exceeded the 4-MiB per-stream output limit; its process tree was terminated." }
                throw "$Label exceeded its $TimeoutSeconds-second timeout; its process tree was terminated."
            }
        }
        $process.WaitForExit()
        $exitCode = $process.ExitCode
        $stdoutTask.GetAwaiter().GetResult()
        $stderrTask.GetAwaiter().GetResult()
        $stdoutStream.Flush()
        $stderrStream.Flush()
        if ($stdoutStream.Length -gt $streamLimit -or $stderrStream.Length -gt $streamLimit) {
            throw "$Label exceeded the 4-MiB per-stream output limit."
        }
    } finally {
        if ($null -ne $stdoutStream) { $stdoutStream.Dispose() }
        if ($null -ne $stderrStream) { $stderrStream.Dispose() }
        $process.Dispose()
    }
    if ($exitCode -ne 0) {
        $stdout = [IO.File]::ReadAllText($StdoutPath)
        $stderr = [IO.File]::ReadAllText($StderrPath)
        $tail = ($stderr + "`n" + $stdout)
        if ($tail.Length -gt 4000) { $tail = $tail.Substring($tail.Length - 4000) }
        throw "$Label exited with code $exitCode`:`n$tail"
    }
    return [pscustomobject]@{ ExitCode = $exitCode }
}

function Import-VisualStudioEnvironment([string]$CompilerPath, [string]$WorkingDirectory) {
    if ($env:VCToolsInstallDir -and $env:WindowsSdkDir -and $env:LIB) { return }
    $cursor = Split-Path -Parent $CompilerPath
    $developerCommand = $null
    while ($cursor) {
        $candidate = Join-Path $cursor 'Common7/Tools/VsDevCmd.bat'
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { $developerCommand = $candidate; break }
        $parent = Split-Path -Parent $cursor
        if (-not $parent -or $parent -ceq $cursor) { break }
        $cursor = $parent
    }
    if (-not $developerCommand) { throw 'Could not locate VsDevCmd.bat beside the reference MSVC compiler.' }
    $batchPath = Join-Path ([IO.Path]::GetTempPath()) ('astro-candidate-env-' + [Guid]::NewGuid().ToString('N') + '.cmd')
    $utf8 = [Text.UTF8Encoding]::new($false)
    $batch = "@echo off`r`ncall `"$developerCommand`" -arch=x64 -host_arch=x64 >nul`r`nif errorlevel 1 exit /b 1`r`nchcp 65001 >nul`r`nset`r`n"
    $stream = [IO.File]::Open($batchPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try { $bytes = $utf8.GetBytes($batch); $stream.Write($bytes, 0, $bytes.Length) } finally { $stream.Dispose() }
    try {
        $info = [Diagnostics.ProcessStartInfo]::new()
        $info.FileName = $env:ComSpec
        $info.Arguments = "/d /s /c `"`"$batchPath`"`""
        $info.WorkingDirectory = $WorkingDirectory
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        $info.RedirectStandardOutput = $true
        $info.RedirectStandardError = $true
        $info.StandardOutputEncoding = $utf8
        $info.StandardErrorEncoding = $utf8
        $process = [Diagnostics.Process]::new()
        $process.StartInfo = $info
        if (-not $process.Start()) { throw 'Unable to start Visual Studio environment initialization.' }
        $outTask = $process.StandardOutput.ReadToEndAsync()
        $errTask = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(30000)) { $process.Kill($true); $process.WaitForExit(); throw 'Visual Studio environment initialization timed out.' }
        $stdout = $outTask.GetAwaiter().GetResult()
        $stderr = $errTask.GetAwaiter().GetResult()
        if ($process.ExitCode -ne 0) { throw "VsDevCmd failed: $stderr" }
        foreach ($line in ($stdout -split "`r?`n")) {
            if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') }
        }
    } finally { if (Test-Path -LiteralPath $batchPath) { Remove-Item -LiteralPath $batchPath -Force } }
    if (-not $env:VCToolsInstallDir -or -not $env:WindowsSdkDir -or -not $env:LIB) {
        throw 'VsDevCmd did not provide the x64 MSVC and Windows SDK environment.'
    }
}

function Invoke-SnapshotValidation([string]$PwshPath, [string]$WriterPath, [string]$Root, [string]$ManifestPath) {
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $PwshPath
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    foreach ($argument in @('-NoLogo','-NoProfile','-File',$WriterPath,'-SourceRoot',$Root,
            '-CandidateSnapshotManifest',$ManifestPath,'-ValidateSnapshotOnly')) { [void]$info.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $info
    if (-not $process.Start()) { throw 'Unable to start candidate snapshot validation.' }
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(60000)) { $process.Kill($true); $process.WaitForExit(); throw 'Candidate snapshot validation exceeded 60 seconds.' }
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    if ($process.ExitCode -ne 0) { throw "Candidate snapshot validation failed: $stderr" }
    try { return $stdout | ConvertFrom-Json -ErrorAction Stop }
    catch { throw "Candidate snapshot validator returned invalid JSON: $stdout`n$stderr" }
}

$repositoryRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$snapshot = [IO.Path]::GetFullPath($SnapshotRoot)
$manifestPath = [IO.Path]::GetFullPath($CandidateSnapshotManifest)
$referenceBuild = [IO.Path]::GetFullPath($ReferenceBuildDirectory)
$referenceCachePath = Join-Path $referenceBuild 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $referenceCachePath -PathType Leaf)) { throw 'Reference build directory has no CMakeCache.txt.' }
if (-not (Test-Path -LiteralPath $snapshot -PathType Container)) { throw 'Candidate snapshot directory does not exist.' }
$pwshPath = (Get-Command pwsh -ErrorAction Stop).Source
$cmakePath = (Get-Command cmake -ErrorAction Stop).Source
$writerPath = Join-Path $PSScriptRoot 'write-optimization-build-provenance.ps1'
$referenceCache = [IO.File]::ReadAllText($referenceCachePath)
$referenceCompiler = Get-CacheValue $referenceCache 'CMAKE_CXX_COMPILER'
$referenceMakeProgram = Get-CacheValue $referenceCache 'CMAKE_MAKE_PROGRAM'
$referenceGenerator = Get-CacheValue $referenceCache 'CMAKE_GENERATOR'
$referenceConfiguration = Get-CacheValue $referenceCache 'CMAKE_BUILD_TYPE'
if ($referenceGenerator -cne 'Ninja' -or $referenceConfiguration -cne 'Release' -or
    -not (Test-Path -LiteralPath $referenceCompiler -PathType Leaf) -or
    -not (Test-Path -LiteralPath $referenceMakeProgram -PathType Leaf)) {
    throw 'Reference must be an existing Ninja/MSVC Release configuration with compiler and Ninja paths recorded.'
}
$cmakeVersionText = & $cmakePath --version 2>$null
if ($LASTEXITCODE -ne 0 -or $cmakeVersionText.Count -eq 0 -or $cmakeVersionText[0] -notmatch '^cmake version (3\.(2[4-9]|[3-9][0-9])|[4-9])\.') {
    throw 'Candidate configure requires CMake 3.24 or newer.'
}
$dependencyRoot = Get-CacheValue $referenceCache 'ASTRO_SPIKE_DEPS'
$gltfDependencyRoot = Get-CacheValue $referenceCache 'ASTRO_GLTF_DEPS_ROOT'
$dotnetRoot = Get-CacheValue $referenceCache 'ASTRO_DOTNET_ROOT'
foreach ($required in @(
    (Join-Path $dependencyRoot 'SDL/CMakeLists.txt'),
    (Join-Path $dependencyRoot 'bgfx/.build/win64_vs2022/bin/bgfxRelease.lib'),
    (Join-Path $dependencyRoot 'imgui/imgui.cpp'),
    (Join-Path $gltfDependencyRoot 'fastgltf-v1.0.1/CMakeLists.txt'),
    (Join-Path $dotnetRoot 'dotnet.exe'))) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Required local offline build dependency is missing: $required" }
}

$buildParentFull = if ($BuildParent) { [IO.Path]::GetFullPath($BuildParent) } else { Join-Path $repositoryRoot 'build/native-candidate-builds' }
$allowedBuildRoot = [IO.Path]::GetFullPath((Join-Path $repositoryRoot 'build')).TrimEnd('\') + '\'
if (-not $buildParentFull.StartsWith($allowedBuildRoot, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'BuildParent must remain inside this repository build/ directory.'
}
if ($snapshot.StartsWith($buildParentFull.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase) -or
    $buildParentFull.StartsWith($snapshot.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Candidate source and build directories must not be nested.'
}
Assert-NoReparsePath $snapshot
Assert-NoReparsePath $referenceBuild
Assert-NoReparsePath $buildParentFull
$initialValidation = Invoke-SnapshotValidation $pwshPath $writerPath $snapshot $manifestPath
if (-not $initialValidation.valid -or $initialValidation.sourceKind -cne 'native-candidate-snapshot') {
    throw 'Candidate snapshot validator did not affirm the expected source tree.'
}
$proposalId = [string]$initialValidation.proposalId
$buildId = $proposalId + '-' + [Guid]::NewGuid().ToString('N')
$candidateBuild = Join-Path $buildParentFull $buildId
if (Test-Path -LiteralPath $candidateBuild) { throw 'Unique candidate build directory unexpectedly already exists.' }
if (-not $PSCmdlet.ShouldProcess($candidateBuild, 'Configure and build the verified candidate target astro_editor; do not execute it')) {
    Write-Output 'Candidate build cancelled; no build directory or process was started.'
    return
}

New-Item -ItemType Directory -Path $buildParentFull -Force | Out-Null
New-Item -ItemType Directory -Path $candidateBuild | Out-Null
$completed = $false
try {
    Import-VisualStudioEnvironment $referenceCompiler $repositoryRoot
    $configureStdout = Join-Path $candidateBuild 'configure.stdout.log'
    $configureStderr = Join-Path $candidateBuild 'configure.stderr.log'
    $buildStdout = Join-Path $candidateBuild 'build.stdout.log'
    $buildStderr = Join-Path $candidateBuild 'build.stderr.log'
    $options = @(
        'ASTRO_BUILD_2D_PLAYGROUND','ASTRO_BUILD_AI_EDITOR_API','ASTRO_BUILD_AI_TESTER_CLI',
        'ASTRO_BUILD_ANIMATION_RUNTIME','ASTRO_BUILD_CHECKPOINT_RUNTIME','ASTRO_BUILD_CSHARP_RUNTIME',
        'ASTRO_BUILD_GAME_UI_DEMO','ASTRO_BUILD_GLTF_IMPORTER','ASTRO_BUILD_PUZZLE_RUNTIME',
        'ASTRO_BUILD_RENDER2D','ASTRO_BUILD_RENDER3D','ASTRO_BUILD_RENDER3D_BGFX_SMOKE',
        'ASTRO_BUILD_RUNTIME_BGFX_3D','ASTRO_BUILD_SAVE_RUNTIME','ASTRO_BUILD_STACK_SPIKE',
        'ASTRO_BUILD_VISUAL_LOGIC','ASTRO_BUILD_WINDOWS_RUNTIME_PACKAGE','ASTRO_ENABLE_CLANG_TIDY')
    $configureArgs = @('-S',$snapshot,'-B',$candidateBuild,'-G','Ninja',
        '-DCMAKE_BUILD_TYPE:STRING=Release',
        "-DCMAKE_CXX_COMPILER:FILEPATH=$referenceCompiler",
        "-DCMAKE_MAKE_PROGRAM:FILEPATH=$referenceMakeProgram",
        '-DBUILD_TESTING:BOOL=ON',
        "-DASTRO_SPIKE_DEPS:PATH=$dependencyRoot",
        "-DASTRO_GLTF_DEPS_ROOT:PATH=$gltfDependencyRoot",
        "-DASTRO_DOTNET_ROOT:PATH=$dotnetRoot",
        "-DASTRO_CANDIDATE_SNAPSHOT_MANIFEST:FILEPATH=$manifestPath",
        "-DASTRO_PWSH_EXECUTABLE:FILEPATH=$pwshPath",
        '-DFETCHCONTENT_FULLY_DISCONNECTED:BOOL=ON',
        '-DFETCHCONTENT_UPDATES_DISCONNECTED:BOOL=ON',
        '-DCMAKE_FIND_USE_PACKAGE_REGISTRY:BOOL=OFF',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY:BOOL=OFF',
        '-Wno-unused-cli')
    foreach ($name in $options) {
        $value = Get-CacheValue $referenceCache $name
        if ($value -notin @('ON','OFF')) { throw "Reference configuration has no bounded Boolean value for $name." }
        $configureArgs += "-D${name}:BOOL=$value"
    }
    $configureArgs += '-DASTRO_BUILD_EDITOR:BOOL=ON'
    $configureArgs += '-DASTRO_MSVC_SHOWINCLUDES_PREFIX:STRING=' + (Get-CacheValue $referenceCache 'ASTRO_MSVC_SHOWINCLUDES_PREFIX')
    if ((Get-CacheValue $referenceCache 'ASTRO_BUILD_STACK_SPIKE') -cne 'ON' -or
        (Get-CacheValue $referenceCache 'ASTRO_BUILD_RUNTIME_BGFX_3D') -cne 'ON' -or
        (Get-CacheValue $referenceCache 'ASTRO_BUILD_CSHARP_RUNTIME') -cne 'ON') {
        throw 'Reference configuration lacks a required Editor/BGFX/C# engine module for this candidate profile.'
    }
    $null = Invoke-LoggedProcess $cmakePath $configureArgs $repositoryRoot $configureStdout $configureStderr `
        $ConfigureTimeoutSeconds 'Candidate CMake configure'

    $candidateCachePath = Join-Path $candidateBuild 'CMakeCache.txt'
    $candidateCache = [IO.File]::ReadAllText($candidateCachePath)
    if ((Get-CacheValue $candidateCache 'CMAKE_CXX_COMPILER') -cne $referenceCompiler -or
        (Get-CacheValue $candidateCache 'CMAKE_MAKE_PROGRAM') -cne $referenceMakeProgram -or
        (Get-CacheValue $candidateCache 'CMAKE_GENERATOR') -cne 'Ninja' -or
        (Get-CacheValue $candidateCache 'CMAKE_BUILD_TYPE') -cne 'Release' -or
        (Get-CacheValue $candidateCache 'BUILD_TESTING') -cne 'ON' -or
        -not (Test-SamePath (Get-CacheValue $candidateCache 'ASTRO_CANDIDATE_SNAPSHOT_MANIFEST') $manifestPath)) {
        throw 'Candidate CMake cache does not match the fixed Release profile and verified snapshot manifest.'
    }
    $afterConfigure = Invoke-SnapshotValidation $pwshPath $writerPath $snapshot $manifestPath
    if ($afterConfigure.candidateManifestSha256 -cne $initialValidation.candidateManifestSha256 -or
        $afterConfigure.candidateTreeSha256 -cne $initialValidation.candidateTreeSha256) {
        throw 'Candidate snapshot changed during CMake configuration.'
    }

    $buildArgs = @('--build',$candidateBuild,'--target','astro_editor','--config','Release','--parallel',"$Parallelism")
    $null = Invoke-LoggedProcess $cmakePath $buildArgs $repositoryRoot $buildStdout $buildStderr `
        $BuildTimeoutSeconds 'Candidate Release build'
    $afterBuild = Invoke-SnapshotValidation $pwshPath $writerPath $snapshot $manifestPath
    if ($afterBuild.candidateManifestSha256 -cne $initialValidation.candidateManifestSha256 -or
        $afterBuild.candidateTreeSha256 -cne $initialValidation.candidateTreeSha256) {
        throw 'Candidate snapshot changed during compilation.'
    }

    $candidateExe = Join-Path $candidateBuild 'editor/astro_editor.exe'
    $provenancePath = $candidateExe + '.provenance.json'
    if (-not (Test-Path -LiteralPath $candidateExe -PathType Leaf) -or
        -not (Test-Path -LiteralPath $provenancePath -PathType Leaf)) {
        throw 'Candidate build did not produce both astro_editor.exe and its manifest-backed provenance.'
    }
    $provenanceBytes = [IO.File]::ReadAllBytes($provenancePath)
    $provenance = [Text.UTF8Encoding]::new($false, $true).GetString($provenanceBytes) | ConvertFrom-Json -ErrorAction Stop
    if ($provenance.sourceKind -cne 'native-candidate-snapshot' -or
        $provenance.sourceInputs.sha256 -cne $initialValidation.candidateTreeSha256 -or
        $provenance.sourceInputs.candidateManifestSha256 -cne $initialValidation.candidateManifestSha256 -or
        $provenance.sourceInputs.proposalId -cne $proposalId -or
        $provenance.executable.sha256 -cne (Get-Hash $candidateExe)) {
        throw 'Candidate executable provenance does not bind the validated snapshot and proposal.'
    }
    $result = [ordered]@{
        format = 'astro-native-candidate-build-result'
        version = 1
        status = 'built-not-executed'
        proposalId = $proposalId
        candidateSourceTreeSha256 = $initialValidation.candidateTreeSha256
        candidateSnapshotManifestSha256 = $initialValidation.candidateManifestSha256
        executablePath = $candidateExe
        executableSha256 = $provenance.executable.sha256
        provenancePath = $provenancePath
        provenanceFileSha256 = Get-Hash $provenancePath
        compiler = $provenance.compiler
        generator = 'Ninja'
        configuration = 'Release'
        networkMode = 'CMake FetchContent disconnected; OS network isolation not enforced'
        configureStdoutLogSha256 = Get-Hash $configureStdout
        configureStderrLogSha256 = Get-Hash $configureStderr
        buildStdoutLogSha256 = Get-Hash $buildStdout
        buildStderrLogSha256 = Get-Hash $buildStderr
        candidateWasExecuted = $false
        createdUtc = [DateTime]::UtcNow.ToString('O')
    }
    $resultPath = Join-Path $candidateBuild 'candidate-build-result.json'
    $resultBytes = [Text.UTF8Encoding]::new($false).GetBytes(($result | ConvertTo-Json -Depth 6) + "`n")
    $resultStream = [IO.File]::Open($resultPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $resultStream.Write($resultBytes,0,$resultBytes.Length) } finally { $resultStream.Dispose() }
    $completed = $true
    $result | ConvertTo-Json -Depth 6
} finally {
    if (-not $completed) {
        $marker = Join-Path $candidateBuild 'BUILD-INCOMPLETE.txt'
        if (-not (Test-Path -LiteralPath $marker)) {
            [IO.File]::WriteAllText($marker,"Candidate configure/build did not complete successfully. Do not execute this directory.`n",[Text.UTF8Encoding]::new($false))
        }
    }
}
