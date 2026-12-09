param(
    [Parameter(Mandatory = $true)][string]$RepositoryRoot,
    [Parameter(Mandatory = $true)][string]$DotnetRoot,
    [Parameter(Mandatory = $true)][string]$ValidatorProject,
    [Parameter(Mandatory = $true)][string]$WorkParent,
    [string]$NativeGameTestWorker,
    [string]$GameTestAssembly,
    [string]$GameTestManagedDependency,
    [string]$GameTestRuntimeConfig,
    [string]$GameTestScene,
    [string]$GraphicsProbeLibrary,
    [string]$NativeProcessProbe
)

$ErrorActionPreference = 'Stop'
$RepositoryRoot = [IO.Path]::GetFullPath($RepositoryRoot)
$DotnetRoot = [IO.Path]::GetFullPath($DotnetRoot)
$ValidatorProject = [IO.Path]::GetFullPath($ValidatorProject)
$WorkParent = [IO.Path]::GetFullPath($WorkParent)
$dotnet = Join-Path $DotnetRoot 'dotnet.exe'
$fixtureProject = Join-Path $RepositoryRoot 'tests/fixtures/csharp_metadata_validator/Fixture.csproj'
$fixtureConfig = Join-Path $RepositoryRoot 'tests/fixtures/csharp_metadata_validator/NuGet.Config'
$validatorConfig = Join-Path $RepositoryRoot 'tools/csharp/metadata-validator/NuGet.Config'
$testRoot = Join-Path $WorkParent ('metadata validator проверка ' + [guid]::NewGuid().ToString('N'))

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
}

function Invoke-JsonProcess([string]$FilePath, [string[]]$Arguments) {
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $FilePath
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
    $start.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
    foreach ($argument in $Arguments) { [void]$start.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $start
    if (-not $process.Start()) { throw "Could not start $FilePath" }
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(60000)) {
        $process.Kill($true)
        throw "Process exceeded 60 seconds: $FilePath"
    }
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    $result = $null
    if (-not [string]::IsNullOrWhiteSpace($stdout)) {
        try { $result = $stdout | ConvertFrom-Json -Depth 16 }
        catch { throw "Invalid JSON from $FilePath. stdout=$stdout stderr=$stderr" }
    }
    return @{ ExitCode = $process.ExitCode; Json = $result; Stdout = $stdout; Stderr = $stderr }
}

try {
    New-Item -ItemType Directory -Path $testRoot -Force | Out-Null
    $fixtureOut = Join-Path $testRoot 'fixture-out'
    $fixtureObj = Join-Path $testRoot 'fixture-obj'
    $validatorOut = Join-Path $testRoot 'validator-out'
    $validatorObj = Join-Path $testRoot 'validator-obj'

    & $dotnet restore $fixtureProject --configfile $fixtureConfig "-p:BaseIntermediateOutputPath=$fixtureObj/"
    if ($LASTEXITCODE -ne 0) { throw "Fixture offline restore failed with code $LASTEXITCODE" }
    & $dotnet build $fixtureProject --no-restore --configuration Release --output $fixtureOut "-p:BaseIntermediateOutputPath=$fixtureObj/"
    if ($LASTEXITCODE -ne 0) { throw "Fixture build failed with code $LASTEXITCODE" }
    & $dotnet restore $ValidatorProject --configfile $validatorConfig "-p:BaseIntermediateOutputPath=$validatorObj/"
    if ($LASTEXITCODE -ne 0) { throw "Validator offline restore failed with code $LASTEXITCODE" }
    & $dotnet build $ValidatorProject --no-restore --configuration Release --output $validatorOut "-p:BaseIntermediateOutputPath=$validatorObj/"
    if ($LASTEXITCODE -ne 0) { throw "Validator build failed with code $LASTEXITCODE" }

    $validator = Join-Path $validatorOut 'AstroEngine.CSharpMetadataValidator.dll'
    $fixtureDll = Join-Path $fixtureOut 'ValidatorFixture.dll'
    Assert-True (Test-Path $validator) 'Validator apphost was not produced.'
    Assert-True (Test-Path $fixtureDll) 'Fixture assembly was not produced.'

    $jobPolicy = Invoke-JsonProcess $dotnet (@($validator) + @('--test-job-limit-policy'))
    Assert-True ($jobPolicy.ExitCode -eq 0 -and $jobPolicy.Json.status -eq 'ok' -and
        $jobPolicy.Json.validPolicyAccepted -eq $true -and
        $jobPolicy.Json.rejectedInvalidPolicies -eq 10 -and
        $jobPolicy.Json.expectedInvalidPolicies -eq 10 -and
        $jobPolicy.Json.invalidPoliciesBlocked -eq 10 -and
        $jobPolicy.Json.expectedInvalidPoliciesBlocked -eq 10 -and
        $jobPolicy.Json.validCallbacksInOrder -eq $true -and
        $jobPolicy.Json.cleanupScenariosPassed -eq 14 -and
        $jobPolicy.Json.expectedCleanupScenarios -eq 14) 'Job Object gate accepted a mismatched policy, called worker launch callbacks in the wrong order, or failed partial-launch cleanup scenarios.'

    $valid = Invoke-JsonProcess $dotnet (@($validator) + @('inspect', '--dotnet-root', $DotnetRoot, '--assembly', $fixtureDll, '--type', 'AstroEngine.Tests.Инспектор.ValidBinding'))
    Assert-True ($valid.ExitCode -eq 0 -and $valid.Json.status -eq 'ok') "Valid managed binding failed: $($valid.Stdout) $($valid.Stderr)"
    Assert-True ($valid.Json.methods.Count -eq 3) 'Valid binding response omitted required methods.'

    $invalid = Invoke-JsonProcess $dotnet (@($validator) + @('inspect', '--dotnet-root', $DotnetRoot, '--assembly', $fixtureDll, '--type', 'AstroEngine.Tests.Инспектор.InvalidBinding'))
    Assert-True ($invalid.Json.status -eq 'invalid-binding') 'Wrong method signatures were not diagnosed.'
    Assert-True (($invalid.Json.diagnostics -join ' ') -match 'signature') 'Signature diagnostic is missing.'

    $missing = Invoke-JsonProcess $dotnet (@($validator) + @('inspect', '--dotnet-root', $DotnetRoot, '--assembly', $fixtureDll, '--type', 'AstroEngine.Tests.Инспектор.DoesNotExist'))
    Assert-True ($missing.Json.status -eq 'missing-type') 'Unknown managed type was not diagnosed.'

    $batch = Invoke-JsonProcess $dotnet (@($validator) + @('inspect-many', '--dotnet-root', $DotnetRoot,
        '--assembly', $fixtureDll, '--type', 'AstroEngine.Tests.Инспектор.ValidBinding',
        '--type', 'AstroEngine.Tests.Инспектор.InvalidBinding', '--type', 'AstroEngine.Tests.Инспектор.DoesNotExist'))
    Assert-True ($batch.ExitCode -ne 0 -and $batch.Json.status -eq 'invalid' -and $batch.Json.bindings.Count -eq 3) 'Batch inspection did not return all selected type results.'
    $batchStatusesValid = $batch.Json.bindings[0].status -eq 'ok' -and $batch.Json.bindings[1].status -eq 'invalid-binding' -and $batch.Json.bindings[2].status -eq 'missing-type'
    Assert-True $batchStatusesValid 'Batch inspection statuses were not preserved.'

    $manyTypesRoot = Join-Path $testRoot 'sixty-four registered types'
    New-Item -ItemType Directory -Path $manyTypesRoot | Out-Null
    $manyProject = Join-Path $manyTypesRoot 'ManyBindings.csproj'
    $manySource = Join-Path $manyTypesRoot 'Bindings.cs'
    $manyOutput = Join-Path $manyTypesRoot 'out'
    $manyObj = Join-Path $manyTypesRoot 'obj'
    Set-Content -LiteralPath $manyProject -Encoding utf8 -Value '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><AssemblyName>ManyBindings</AssemblyName><ImplicitUsings>enable</ImplicitUsings></PropertyGroup></Project>'
    $bindingLines = [Collections.Generic.List[string]]::new()
    $bindingLines.Add('using System.Runtime.InteropServices;')
    $bindingLines.Add('namespace AstroEngine.Тесты.Batch;')
    for ($index = 1; $index -le 64; $index++) {
        $type = 'Binding{0:D2}' -f $index
        $bindingLines.Add("public static class $type { [UnmanagedCallersOnly] public static int OnCreate(IntPtr p, int n) => 0; [UnmanagedCallersOnly] public static int FixedUpdate(IntPtr p, int n) => 0; [UnmanagedCallersOnly] public static int OnDestroy(IntPtr p, int n) => 0; }")
    }
    Set-Content -LiteralPath $manySource -Encoding utf8 -Value $bindingLines
    & $dotnet restore $manyProject --configfile $fixtureConfig "-p:BaseIntermediateOutputPath=$manyObj/"
    if ($LASTEXITCODE -ne 0) { throw "64-type fixture offline restore failed with code $LASTEXITCODE" }
    & $dotnet build $manyProject --no-restore --configuration Release --output $manyOutput "-p:BaseIntermediateOutputPath=$manyObj/"
    if ($LASTEXITCODE -ne 0) { throw "64-type fixture build failed with code $LASTEXITCODE" }
    $manyAssembly = Join-Path $manyOutput 'ManyBindings.dll'
    $manyArguments = [Collections.Generic.List[string]]::new()
    $manyArguments.Add('inspect-many'); $manyArguments.Add('--dotnet-root'); $manyArguments.Add($DotnetRoot)
    $manyArguments.Add('--assembly'); $manyArguments.Add($manyAssembly)
    for ($index = 1; $index -le 64; $index++) {
        $manyArguments.Add('--type')
        $manyArguments.Add(('AstroEngine.Тесты.Batch.Binding{0:D2}' -f $index))
    }
    $manyTypes = Invoke-JsonProcess $dotnet (@($validator) + $manyArguments.ToArray())
    Assert-True ($manyTypes.ExitCode -eq 0 -and $manyTypes.Json.status -eq 'ok' -and $manyTypes.Json.bindings.Count -eq 64) 'Maximum 64-type isolated batch did not return all bindings.'
    Assert-True (@($manyTypes.Json.bindings | Where-Object status -ne 'ok').Count -eq 0) 'One or more generated 64-type bindings failed metadata validation.'
    Assert-True ($manyTypes.Stdout.Length -lt 32768) '64-type worker response exceeded its 32 KiB output bound.'

    $tooManyArguments = [Collections.Generic.List[string]]::new()
    $tooManyArguments.Add('inspect-many'); $tooManyArguments.Add('--dotnet-root'); $tooManyArguments.Add($DotnetRoot)
    $tooManyArguments.Add('--assembly'); $tooManyArguments.Add($manyAssembly)
    for ($index = 1; $index -le 65; $index++) {
        $tooManyArguments.Add('--type')
        $tooManyArguments.Add(('AstroEngine.Тесты.Batch.Binding{0:D2}' -f $index))
    }
    $tooMany = Invoke-JsonProcess $dotnet (@($validator) + $tooManyArguments.ToArray())
    Assert-True ($tooMany.ExitCode -eq 2 -and $null -eq $tooMany.Json) 'Validator did not reject a 65-type worker request before staging.'

    $malformedPath = Join-Path $testRoot 'not a managed image.bin'
    [IO.File]::WriteAllBytes($malformedPath, [byte[]](0x4d, 0x5a, 0x00, 0x01, 0x02))
    $malformed = Invoke-JsonProcess $dotnet (@($validator) + @('inspect', '--dotnet-root', $DotnetRoot, '--assembly', $malformedPath, '--type', 'x'))
    Assert-True ($malformed.ExitCode -ne 0 -and $malformed.Json.status -eq 'error') 'Malformed PE did not yield a bounded diagnostic.'
    Assert-True ($malformed.Stdout.Length -lt 32768) 'Malformed PE diagnostic exceeded the response bound.'

    $oversizedPath = Join-Path $testRoot 'oversized assembly.bin'
    $oversizedStream = [IO.File]::Create($oversizedPath)
    try { $oversizedStream.SetLength(64MB + 1) } finally { $oversizedStream.Dispose() }
    $oversized = Invoke-JsonProcess $dotnet (@($validator) + @('inspect', '--dotnet-root', $DotnetRoot, '--assembly', $oversizedPath, '--type', 'x'))
    Assert-True ($oversized.ExitCode -ne 0 -and $oversized.Json.status -eq 'error') 'Assembly larger than 64 MiB was not rejected.'

    $outsidePath = Join-Path $testRoot 'секретный sentinel.txt'
    [IO.File]::WriteAllText($outsidePath, 'must remain inaccessible', [Text.UTF8Encoding]::new($false))
    $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
    $listener.Start()
    try {
        $port = ([Net.IPEndPoint]$listener.LocalEndpoint).Port
        $probeArgs = @($validator) + @('--probe', '--dotnet-root', $DotnetRoot, '--outside-file', $outsidePath, '--port', "$port")
        if (-not [string]::IsNullOrWhiteSpace($GraphicsProbeLibrary)) {
            $probeArgs += @('--graphics-library', [IO.Path]::GetFullPath($GraphicsProbeLibrary))
        }
        $probe = Invoke-JsonProcess $dotnet $probeArgs
        Assert-True ($probe.ExitCode -eq 0 -and $probe.Json.outsideFileDenied -and $probe.Json.networkDenied -and $probe.Json.temporaryProfileEnvironment) "AppContainer did not deny file/network access or profile variables were not redirected: $($probe.Stdout) $($probe.Stderr)"
        if (-not [string]::IsNullOrWhiteSpace($NativeProcessProbe)) {
            $nativeChild = Invoke-JsonProcess $dotnet (@($validator) + @('--native-process-probe',
                '--dotnet-root', $DotnetRoot, '--native-executable', [IO.Path]::GetFullPath($NativeProcessProbe),
                '--outside-file', $outsidePath, '--port', "$port"))
            $childResult = $nativeChild.Json.nativeProcessProbe
            Assert-True ($nativeChild.ExitCode -eq 0 -and $nativeChild.Json.status -eq 'ok' -and $null -ne $childResult) "AppContainer native child probe failed: $($nativeChild.Stdout) $($nativeChild.Stderr)"
            Assert-True ($childResult.appContainer -and $childResult.job -and $childResult.outsideFileDenied -and $childResult.networkDenied) 'Native child did not prove inherited AppContainer/Job restrictions and denied file/network access.'
            Assert-True ($childResult.memoryLimitEnforced -and $childResult.committedBeforeDenialBytes -ge 384MB -and $childResult.committedBeforeDenialBytes -lt 512MB) 'Native child did not observe the configured 512 MiB per-process commit limit.'
            Assert-True ($childResult.activeProcessLimitEnforced -and $childResult.childrenStartedBeforeDenial -gt 0 -and $childResult.childrenStartedBeforeDenial -lt 12) 'Native child did not observe the configured active-process limit.'
            Assert-True ($childResult.aggregateMemoryLimitEnforced -and $childResult.aggregateParentCommittedBytes -ge 400MB -and $childResult.aggregateParentCommittedBytes -lt 512MB -and $childResult.aggregateChildCommittedBytes -ge 128MB -and $childResult.aggregateChildCommittedBytes -lt 512MB -and ($childResult.aggregateDenialError -eq 1816 -or $childResult.aggregateDenialError -eq 1455)) 'Native child chain did not observe the configured aggregate Job commit limit below each process limit.'
            Assert-True ($childResult.requiredJobLimitsVerified -and $childResult.configuredProcessMemoryLimitBytes -eq 512MB -and $childResult.configuredActiveProcessLimit -eq 8 -and $childResult.configuredJobMemoryLimitBytes -eq 768MB) 'Supervisor did not read back the complete required Job limit set before worker launch.'
            Assert-True ($childResult.peakJobCommitBytes -ge $childResult.committedBeforeDenialBytes) 'Job Object peak committed memory did not include the native child allocation probe.'
            Assert-True ($childResult.peakJobCommitBytes -ge 736MB -and $childResult.peakJobCommitBytes -le 772MB) "Aggregate Job commit probe did not stop within one 4 MiB request step of the configured 768 MiB Job limit (parent=$($childResult.aggregateParentCommittedBytes), child=$($childResult.aggregateChildCommittedBytes), peak=$($childResult.peakJobCommitBytes))."
            Assert-True ($childResult.hangMarkerObserved -and $childResult.timedOut -and $childResult.childTerminated) 'Native hanging child timeout and termination were not verified.'
            Assert-True ($nativeChild.Json.temporaryArtifactsRemoved -eq $true) 'Native child probe temporary worker artifacts were not removed.'
            Assert-True (-not $listener.Pending()) 'Native AppContainer child reached the local TCP listener.'
            Write-Output "AppContainer native child: AppContainer/Job inherited, outside file and loopback denied, per-process commit stopped at $($childResult.committedBeforeDenialBytes) bytes, aggregate Job commit denied the child after $($childResult.aggregateParentCommittedBytes + $childResult.aggregateChildCommittedBytes) explicit bytes (error $($childResult.aggregateDenialError)), configured Job limit $($childResult.configuredJobMemoryLimitBytes) bytes, memory-limit completion event observed=$($childResult.jobMemoryLimitNotificationObserved) (best effort), peak Job commit was $($childResult.peakJobCommitBytes) bytes, process creation stopped after $($childResult.childrenStartedBeforeDenial) children, controlled hang terminated, temporary artifacts removed."
        }
        Assert-True ($probe.Json.graphicsProbe.attempted -and $probe.Json.graphicsProbe.hResult) "AppContainer D3D11 probe did not return a bounded device-creation result: $($probe.Stdout) $($probe.Stderr)"
        Write-Output "AppContainer D3D11 probe: created=$($probe.Json.graphicsProbe.deviceCreated), HRESULT=$($probe.Json.graphicsProbe.hResult), featureLevel=$($probe.Json.graphicsProbe.featureLevel)"
        if (-not [string]::IsNullOrWhiteSpace($GraphicsProbeLibrary)) {
            Assert-True ($probe.Json.graphicsProbe.deviceCreated -and $probe.Json.graphicsProbe.hResult -eq '0x00000000') "D3D11 device creation did not succeed inside AppContainer: $($probe.Stdout) $($probe.Stderr)"
            Assert-True ($probe.Json.graphicsProbe.nativeStatus -eq 'ok' -and $probe.Json.graphicsProbe.nativeStage -eq 'complete' -and $probe.Json.graphicsProbe.nativeRenderer) "SDL/BGFX sandbox smoke did not complete successfully: $($probe.Stdout) $($probe.Stderr)"
            Assert-True ($probe.Json.graphicsProbe.readbackVerified -eq $true) "D3D11 staging-texture readback did not match the known pixel pattern: $($probe.Stdout) $($probe.Stderr)"
            Assert-True ($probe.Json.graphicsProbe.bgfxReadbackVerified -eq $true) "BGFX framebuffer blit/readback did not match the known clear color: $($probe.Stdout) $($probe.Stderr)"
            Assert-True ($probe.Json.graphicsProbe.failureDiagnosticVerified -eq $true) "BGFX pixel-mismatch failure path did not return its explicit diagnostic: $($probe.Stdout) $($probe.Stderr)"
            Assert-True ($probe.Json.temporaryArtifactsRemoved -eq $true) "The supervisor did not confirm removal of temporary worker files: $($probe.Stdout) $($probe.Stderr)"
            Write-Output "AppContainer SDL/BGFX probe: stage=$($probe.Json.graphicsProbe.nativeStage), renderer=$($probe.Json.graphicsProbe.nativeRenderer), D3D11 readback=verified, BGFX framebuffer readback=verified, mismatch diagnostic=verified, worker temp cleanup=$($probe.Json.temporaryArtifactsRemoved)"
            $graphicsTimeout = Invoke-JsonProcess $dotnet (@($validator) + @('--graphics-timeout-probe',
                '--dotnet-root', $DotnetRoot, '--graphics-library', [IO.Path]::GetFullPath($GraphicsProbeLibrary)))
            Assert-True ($graphicsTimeout.ExitCode -eq 0 -and $graphicsTimeout.Json.status -eq 'terminated') "The hung AppContainer graphics worker was not terminated by its Job Object timeout: $($graphicsTimeout.Stdout) $($graphicsTimeout.Stderr)"
            Assert-True ($graphicsTimeout.Json.graphicsProbeHangEntered -eq $true) "The graphics worker timeout was accepted without a marker written after BGFX initialization: $($graphicsTimeout.Stdout) $($graphicsTimeout.Stderr)"
            Assert-True ($graphicsTimeout.Json.temporaryArtifactsRemoved -eq $true) "The supervisor left temporary graphics-worker artifacts after timeout: $($graphicsTimeout.Stdout) $($graphicsTimeout.Stderr)"
            Write-Output "AppContainer SDL/BGFX timeout: post-init marker verified, worker terminated by Job Object, temporary artifacts removed=$($graphicsTimeout.Json.temporaryArtifactsRemoved)"
        }
        Assert-True (-not $listener.Pending()) 'AppContainer reached the local TCP listener.'
    }
    finally { $listener.Stop() }

    $timeout = Invoke-JsonProcess $dotnet (@($validator) + @('--timeout-probe', '--dotnet-root', $DotnetRoot))
    Assert-True ($timeout.ExitCode -eq 0 -and $timeout.Json.status -eq 'terminated') "Timed worker was not terminated as expected: $($timeout.Stdout) $($timeout.Stderr)"

    $gameTestInputs = @($NativeGameTestWorker, $GameTestAssembly, $GameTestManagedDependency, $GameTestRuntimeConfig, $GameTestScene)
    if ($gameTestInputs.Where({ -not [string]::IsNullOrWhiteSpace($_) }).Count -gt 0) {
        Assert-True ($gameTestInputs.Where({ [string]::IsNullOrWhiteSpace($_) }).Count -eq 0) 'All sandbox game-test inputs must be supplied together.'
        $gameTest = Invoke-JsonProcess $dotnet (@($validator) + @('game-test', $DotnetRoot,
            $NativeGameTestWorker, $GameTestAssembly, $GameTestRuntimeConfig, $GameTestScene,
            'AstroEngine.CSharpSample.SceneMotion', '81001', '3', '1', $GameTestManagedDependency,
            (Get-FileHash -LiteralPath $GameTestManagedDependency -Algorithm SHA256).Hash.ToLowerInvariant()))
        $result = $gameTest.Json.gameTest
        Assert-True ($gameTest.ExitCode -eq 0 -and $gameTest.Json.status -eq 'ok' -and $null -ne $result) "Sandbox gameplay worker failed: $($gameTest.Stdout) $($gameTest.Stderr)"
        Assert-True ($result.appContainer -and $result.job -and $result.steps -eq 3) 'Gameplay child did not prove AppContainer and Job Object inheritance.'
        Assert-True ([Math]::Abs($result.position[0] - 4.3) -lt 1e-8 -and [Math]::Abs($result.position[1] - 2.0) -lt 1e-8 -and [Math]::Abs($result.position[2] - 3.0) -lt 1e-8) 'C# OnCreate, three fixed steps, and OnDestroy did not produce the expected Scene Transform.'
        $sceneHash = (Get-FileHash -LiteralPath $GameTestScene -Algorithm SHA256).Hash
        $missingEntity = Invoke-JsonProcess $dotnet (@($validator) + @('game-test', $DotnetRoot,
            $NativeGameTestWorker, $GameTestAssembly, $GameTestRuntimeConfig, $GameTestScene,
            'AstroEngine.CSharpSample.SceneMotion', '81002', '3', '1', $GameTestManagedDependency,
            (Get-FileHash -LiteralPath $GameTestManagedDependency -Algorithm SHA256).Hash.ToLowerInvariant()))
        Assert-True ($missingEntity.ExitCode -ne 0 -and $missingEntity.Json.status -eq 'error') 'Sandbox worker accepted an entity absent from the staged Scene.'
        Assert-True ((Get-FileHash -LiteralPath $GameTestScene -Algorithm SHA256).Hash -eq $sceneHash) 'Sandbox gameplay test modified its source Scene fixture.'
    }

    Write-Output 'PASS: single and batch binding inspection, Unicode type name, wrong signature, missing type, malformed/oversized PE, no initializer execution, AppContainer file/network denial, temporary worker profile redirection, metadata and graphics timeout termination with cleanup, and (when configured) native child inheritance and C# gameplay lifecycle.'
}
finally {
    if (Test-Path $testRoot) { Remove-Item -LiteralPath $testRoot -Recurse -Force }
}
