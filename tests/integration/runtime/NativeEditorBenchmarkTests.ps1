param(
    [Parameter(Mandatory = $true)][string]$RepositoryRoot,
    [Parameter(Mandatory = $true)][string]$DotnetRoot,
    [Parameter(Mandatory = $true)][string]$ValidatorProject,
    [Parameter(Mandatory = $true)][string]$WorkParent,
    [Parameter(Mandatory = $true)][string]$EditorExecutable,
    [Parameter(Mandatory = $true)][string]$Fixture
)

$ErrorActionPreference = 'Stop'
$RepositoryRoot = [IO.Path]::GetFullPath($RepositoryRoot)
$DotnetRoot = [IO.Path]::GetFullPath($DotnetRoot)
$ValidatorProject = [IO.Path]::GetFullPath($ValidatorProject)
$WorkParent = [IO.Path]::GetFullPath($WorkParent)
$EditorExecutable = [IO.Path]::GetFullPath($EditorExecutable)
$Fixture = [IO.Path]::GetFullPath($Fixture)
$dotnet = Join-Path $DotnetRoot 'dotnet.exe'
$nugetConfig = Join-Path $RepositoryRoot 'tools/csharp/metadata-validator/NuGet.Config'
$testRoot = Join-Path $WorkParent ('run-' + [guid]::NewGuid().ToString('N'))
$validatorOutput = Join-Path $testRoot 'validator-out'
$validatorObjects = Join-Path $testRoot 'validator-obj'
$validator = Join-Path $validatorOutput 'AstroEngine.CSharpMetadataValidator.dll'

function Invoke-BoundedProcess([string]$FilePath, [string[]]$Arguments, [int]$TimeoutSeconds) {
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $FilePath
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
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
    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        $process.Kill($true)
        $process.WaitForExit(5000)
        throw "Process exceeded its $TimeoutSeconds-second limit: $FilePath"
    }
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    if ($stdout.Length -gt 1024 * 1024 -or $stderr.Length -gt 1024 * 1024)
        { throw "Process output exceeded 1 MiB: $FilePath" }
    if ($process.ExitCode -ne 0) { throw "Process exited $($process.ExitCode): $FilePath`n$stderr`n$stdout" }
    return @{ Stdout = $stdout; Stderr = $stderr }
}

try {
    if (-not [OperatingSystem]::IsWindows()) { throw 'This integration requires Windows x64.' }
    if ([IO.Path]::GetFileName($EditorExecutable) -cne 'astro_editor.exe') { throw 'Only the fixed astro_editor.exe benchmark target is accepted.' }
    if ([IO.Path]::GetFileName($Fixture) -cne 'triangle.gltf') { throw 'Only the fixed triangle.gltf benchmark fixture is accepted.' }
    $missingInput = -not (Test-Path -LiteralPath $dotnet -PathType Leaf) -or
        -not (Test-Path -LiteralPath $EditorExecutable -PathType Leaf) -or
        -not (Test-Path -LiteralPath $Fixture -PathType Leaf)
    if ($missingInput) { throw 'A required local benchmark input is missing.' }
    New-Item -ItemType Directory -Path $testRoot -Force | Out-Null

    $editorHashBefore = (Get-FileHash -LiteralPath $EditorExecutable -Algorithm SHA256).Hash
    $fixtureHashBefore = (Get-FileHash -LiteralPath $Fixture -Algorithm SHA256).Hash
    [void](Invoke-BoundedProcess $dotnet @('restore', $ValidatorProject, '--configfile', $nugetConfig,
        "-p:BaseIntermediateOutputPath=$validatorObjects/") 60)
    [void](Invoke-BoundedProcess $dotnet @('build', $ValidatorProject, '--no-restore', '--configuration', 'Release',
        '--output', $validatorOutput, "-p:BaseIntermediateOutputPath=$validatorObjects/") 60)
    if (-not (Test-Path -LiteralPath $validator -PathType Leaf)) { throw 'Validator DLL was not produced in the isolated test directory.' }

    $result = Invoke-BoundedProcess $dotnet @($validator, '--native-editor-benchmark', '--dotnet-root', $DotnetRoot,
        '--native-executable', $EditorExecutable, '--fixture', $Fixture) 90
    try { $json = $result.Stdout | ConvertFrom-Json -Depth 12 }
    catch { throw "AppContainer benchmark returned invalid JSON: $($result.Stdout) $($result.Stderr)" }
    $benchmark = $json.nativeEditorBenchmark
    if ($json.status -cne 'ok' -or $null -eq $benchmark -or -not $benchmark.appContainer -or -not $benchmark.job)
        { throw "Editor benchmark did not prove its sandbox contract: $($result.Stdout) $($result.Stderr)" }
    if ($benchmark.renderer -cne 'Direct3D 11') { throw "Expected the fixed Direct3D 11 renderer, got '$($benchmark.renderer)'" }
    $sceneNames = @('mesh-grid-1', 'mesh-grid-100', 'mesh-grid-500', 'mesh-grid-1000')
    if ($benchmark.sceneMetrics.Count -ne 4) { throw 'Benchmark did not return exactly four scene metrics.' }
    if ($benchmark.captures.Count -ne 4) { throw 'Benchmark did not return exactly four Scene View captures.' }
    $captureNames = @($benchmark.captures | ForEach-Object { $_.sceneId })
    if (($captureNames -join ',') -cne ($sceneNames -join ',')) { throw 'Benchmark captures are missing or out of order.' }
    foreach ($capture in $benchmark.captures) {
        if ($capture.width -le 0 -or $capture.height -le 0 -or $capture.pixelSha256 -notmatch '^[0-9a-f]{64}$') {
            throw "Benchmark capture metadata is invalid for $($capture.sceneId)."
        }
    }
    foreach ($scene in $sceneNames) {
        $sceneMetricMatches = @($benchmark.sceneMetrics | Where-Object { $_ -match "scene=$scene\s" })
        $validMetric = $sceneMetricMatches.Count -eq 1 -and $sceneMetricMatches[0] -match 'measured_frames=48' -and
            $sceneMetricMatches[0] -match 'mesh_prepare_p50_ms=[0-9.]+' -and $sceneMetricMatches[0] -match 'app_frame_wall_p50_ms=[0-9.]+'
        $validMetric = $validMetric -and $sceneMetricMatches[0] -match 'mesh_collect_p50_ms=[0-9.]+' -and
            $sceneMetricMatches[0] -match 'mesh_camera_setup_p50_ms=[0-9.]+' -and
            $sceneMetricMatches[0] -match 'mesh_sort_keys_p50_ms=[0-9.]+' -and
            $sceneMetricMatches[0] -match 'mesh_sort_p50_ms=[0-9.]+'
        foreach ($phase in @('mesh_cache_lookup', 'mesh_asset_resolve', 'mesh_geometry_convert', 'mesh_bounds', 'mesh_material_prepare', 'mesh_gpu_upload')) {
            $validMetric = $validMetric -and $sceneMetricMatches[0] -match "${phase}_p50_ms=[0-9.]+" -and
                $sceneMetricMatches[0] -match "${phase}_p95_ms=[0-9.]+"
        }
        foreach ($count in @('mesh_cache_hits', 'mesh_cache_misses', 'mesh_cache_refreshes', 'primitive_cache_hits', 'primitive_cache_misses', 'primitive_cache_refreshes')) {
            $validMetric = $validMetric -and $sceneMetricMatches[0] -match "${count}_p50=[0-9.]+" -and
                $sceneMetricMatches[0] -match "${count}_p95=[0-9.]+"
        }
        foreach ($field in @('cache_lookup_ms', 'asset_resolve_ms', 'geometry_convert_ms', 'bounds_ms', 'material_prepare_ms', 'gpu_upload_ms', 'mesh_cache_hits', 'mesh_cache_misses', 'mesh_cache_refreshes', 'primitive_cache_hits', 'primitive_cache_misses', 'primitive_cache_refreshes')) {
            $validMetric = $validMetric -and $sceneMetricMatches[0] -match "first_frame_${field}=[0-9.]+"
        }
        foreach ($field in @('mesh_model_context_hits', 'mesh_model_context_misses')) {
            $validMetric = $validMetric -and $sceneMetricMatches[0] -match "${field}_p50=[0-9.]+" -and
                $sceneMetricMatches[0] -match "${field}_p95=[0-9.]+"
        }
        foreach ($field in @('first_frame_model_context_hits', 'first_frame_model_context_misses')) {
            $validMetric = $validMetric -and $sceneMetricMatches[0] -match "${field}=[0-9.]+"
        }
        if ($sceneMetricMatches.Count -eq 1) {
            $meshCount = [double]($scene -replace '^mesh-grid-', '')
            foreach ($field in @('mesh_cache_hits_p50', 'mesh_cache_misses_p50', 'mesh_cache_refreshes_p50', 'primitive_cache_hits_p50', 'primitive_cache_misses_p50', 'primitive_cache_refreshes_p50')) {
                $countMatch = [regex]::Match($sceneMetricMatches[0], ($field + '=([0-9.]+)'))
                if (-not $countMatch.Success) { $validMetric = $false; continue }
                $expectedCount = if ($field -eq 'mesh_cache_hits_p50') { $meshCount } else { 0.0 }
                $validMetric = $validMetric -and ([double]$countMatch.Groups[1].Value -eq $expectedCount)
            }
        } else { $validMetric = $false }
        if ($scene -eq 'mesh-grid-1000' -and $sceneMetricMatches.Count -eq 1) {
            $firstModelCacheHits = [regex]::Match($sceneMetricMatches[0], 'first_frame_model_context_hits=([0-9.]+)')
            $firstModelCacheMisses = [regex]::Match($sceneMetricMatches[0], 'first_frame_model_context_misses=([0-9.]+)')
            $validMetric = $validMetric -and $firstModelCacheHits.Success -and $firstModelCacheMisses.Success -and
                [double]$firstModelCacheHits.Groups[1].Value -eq 499.0 -and
                [double]$firstModelCacheMisses.Groups[1].Value -eq 1.0
        }
        if (-not $validMetric) {
            throw "Missing or malformed 48-frame metric for $scene. Received: $($benchmark.sceneMetrics -join ' | ')"
        }
    }
    if ($json.temporaryArtifactsRemoved -ne $true) { throw 'AppContainer worker temporary files were not removed.' }
    if ((Get-FileHash -LiteralPath $EditorExecutable -Algorithm SHA256).Hash -cne $editorHashBefore)
        { throw 'Editor executable changed while the sandbox benchmark was running.' }
    if ((Get-FileHash -LiteralPath $Fixture -Algorithm SHA256).Hash -cne $fixtureHashBefore)
        { throw 'Source glTF fixture changed while the sandbox benchmark was running.' }

    Write-Output "PASS: fixed Editor benchmark ran with AppContainer=$($benchmark.appContainer), Job=$($benchmark.job), renderer=$($benchmark.renderer)."
    foreach ($line in $benchmark.sceneMetrics) { Write-Output $line }
    foreach ($capture in $benchmark.captures) {
        Write-Output "[editor-3d-frame-capture] scene=$($capture.sceneId) size=$($capture.width)x$($capture.height) pixels_sha256=$($capture.pixelSha256)"
    }
}
finally {
    $fullRoot = [IO.Path]::GetFullPath($testRoot).TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    $fullParent = [IO.Path]::GetFullPath($WorkParent).TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    if ($fullRoot.StartsWith($fullParent, [StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $fullRoot)) {
        Remove-Item -LiteralPath $fullRoot -Recurse -Force
    }
}
