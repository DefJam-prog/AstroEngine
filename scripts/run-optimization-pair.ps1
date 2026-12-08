[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$BaselineExecutable,
    [Parameter(Mandatory = $true)][string]$CandidateExecutable,
    [Parameter(Mandatory = $true)][string]$DotnetRoot,
    [Parameter(Mandatory = $true)][string]$ValidatorDll,
    [Parameter(Mandatory = $true)][string]$Fixture,
    [string]$OutputDirectory = '',
    [string]$CandidateBuildResultPath = '',
    [switch]$VerifyIntegrityFailure
)

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'NativeCandidateBinding.ps1')
$buildRoot = [IO.Path]::GetFullPath((Join-Path $repoRoot 'build'))
$defaultOutputDirectory = Join-Path $repoRoot 'build/OptimizationReports'

function Test-ContainedPath([string]$Path, [string]$Parent) {
    $parentPrefix = [IO.Path]::GetFullPath($Parent).TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    $fullPath = [IO.Path]::GetFullPath($Path)
    return $fullPath.StartsWith($parentPrefix, [StringComparison]::OrdinalIgnoreCase)
}

function Get-ReleaseBuildRoot([string]$ExecutablePath) {
    $fullPath = [IO.Path]::GetFullPath($ExecutablePath)
    if (-not (Test-ContainedPath $fullPath $buildRoot)) { throw 'Both executables must be built inside this repository build directory.' }
    if ([IO.Path]::GetFileName($fullPath) -cne 'astro_editor.exe' -or -not (Test-Path -LiteralPath $fullPath -PathType Leaf)) {
        throw 'Executable must be an existing astro_editor.exe.'
    }
    $current = Split-Path -Parent $fullPath
    while (Test-ContainedPath $current $buildRoot) {
        $cache = Join-Path $current 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cache -PathType Leaf) {
            $cacheText = [IO.File]::ReadAllText($cache)
            $singleConfigRelease = $cacheText -match '(?m)^CMAKE_BUILD_TYPE:STRING=Release\s*$'
            $multiConfigHasRelease = $cacheText -match '(?m)^CMAKE_CONFIGURATION_TYPES:STRING=[^\r\n]*\bRelease\b'
            $isReleaseOutput = [IO.Path]::GetDirectoryName($fullPath).Split([IO.Path]::DirectorySeparatorChar) -contains 'Release'
            if (-not $singleConfigRelease -and -not ($multiConfigHasRelease -and $isReleaseOutput)) {
                throw 'The benchmark pair requires executables from CMAKE_BUILD_TYPE=Release builds.'
            }
            return $current
        }
        $parent = Split-Path -Parent $current
        if ($parent -eq $current -or $parent -eq $buildRoot) { break }
        $current = $parent
    }
    throw 'Could not find a Release CMakeCache.txt for the executable.'
}

function Assert-NoReparsePoints([string]$Path) {
    $fullPath = [IO.Path]::GetFullPath($Path)
    $current = [IO.Path]::GetPathRoot($fullPath)
    foreach ($component in [IO.Path]::GetRelativePath([IO.Path]::GetPathRoot($fullPath), $fullPath).Split(
        [IO.Path]::DirectorySeparatorChar, [StringSplitOptions]::RemoveEmptyEntries)) {
        $current = Join-Path $current $component
        if (Test-Path -LiteralPath $current) {
            $attributes = [IO.File]::GetAttributes($current)
            if (($attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw 'Benchmark evidence paths cannot contain links or junctions.' }
        }
    }
}

function Get-BuildProvenance([string]$ExecutablePath, [string]$BuildDirectory) {
    $manifestPath = $ExecutablePath + '.provenance.json'
    Assert-NoReparsePoints $manifestPath
    if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
        throw "The executable has no post-build provenance manifest: $([IO.Path]::GetFileName($ExecutablePath)). Rebuild it with the current CMake configuration."
    }
    $manifestInfo = [IO.FileInfo]::new($manifestPath)
    if ($manifestInfo.Length -lt 2 -or $manifestInfo.Length -gt 1MB) { throw 'Build provenance manifest size is outside the 2-byte..1-MiB limit.' }
    $manifestBytes = [IO.File]::ReadAllBytes($manifestPath)
    $manifestText = [Text.UTF8Encoding]::new($false, $true).GetString($manifestBytes)
    $manifest = ConvertFrom-Json -InputObject $manifestText -AsHashtable -Depth 8
    if ($manifest.format -cne 'ASTRO_EDITOR_BUILD_PROVENANCE' -or $manifest.version -ne 1 -or
        $manifest.configuration -cne 'Release' -or $manifest.executable.fileName -cne [IO.Path]::GetFileName($ExecutablePath) -or
        [string]::IsNullOrWhiteSpace($manifest.compiler.id) -or [string]::IsNullOrWhiteSpace($manifest.compiler.version) -or
        $manifest.compiler.metadataSha256 -notmatch '^[0-9a-f]{64}$' -or
        $manifest.sourceInputs.count -le 0 -or $manifest.sourceInputs.sha256 -notmatch '^[0-9a-f]{64}$' -or
        $manifest.executable.sha256 -notmatch '^[0-9a-f]{64}$' -or
        $manifest.build.cacheSha256 -notmatch '^[0-9a-f]{64}$' -or
        ($manifest.build.rulesSha256 -and $manifest.build.rulesSha256 -notmatch '^[0-9a-f]{64}$') -or
        ($manifest.git.head -and $manifest.git.head -notmatch '^[0-9a-f]{40,64}$')) {
        throw 'The post-build provenance manifest has an unsupported or incomplete format.'
    }
    $actualExecutableHash = (Get-FileHash -LiteralPath $ExecutablePath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualExecutableHash -cne $manifest.executable.sha256 -or
        ([IO.FileInfo]::new($ExecutablePath)).Length -ne $manifest.executable.bytes) {
        throw 'Executable bytes do not match the post-build provenance manifest.'
    }
    $cachePath = Join-Path $BuildDirectory 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf) -or
        (Get-FileHash -LiteralPath $cachePath -Algorithm SHA256).Hash.ToLowerInvariant() -cne $manifest.build.cacheSha256) {
        throw 'CMake configuration changed after the executable provenance snapshot; rebuild before measuring.'
    }
    $rulesPath = Join-Path $BuildDirectory 'build.ninja'
    if ($manifest.build.rulesSha256) {
        if (-not (Test-Path -LiteralPath $rulesPath -PathType Leaf) -or
            (Get-FileHash -LiteralPath $rulesPath -Algorithm SHA256).Hash.ToLowerInvariant() -cne $manifest.build.rulesSha256) {
            throw 'Build rules changed after the executable provenance snapshot; rebuild before measuring.'
        }
    }
    return [ordered]@{
        manifestSha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
            [Text.UTF8Encoding]::new($false).GetBytes((ConvertTo-Json -InputObject $manifest -Depth 8) + "`n"))).ToLowerInvariant()
        manifestFileSha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($manifestBytes)).ToLowerInvariant()
        manifest = $manifest
    }
}

function Get-BenchmarkCapture([string]$Path) {
    $bytes = [IO.File]::ReadAllBytes($Path)
    $invalidHeader = $bytes.Length -lt 18 -or $bytes.Length -gt 67108864 -or $bytes[0] -ne 0 -or $bytes[1] -ne 0 -or $bytes[2] -ne 2 -or (($bytes[17] -band 0xc0) -ne 0) -or ($bytes[16] -ne 24 -and $bytes[16] -ne 32)
    if ($invalidHeader) {
        throw 'Benchmark capture must be a bounded, uncompressed true-color TGA.'
    }
    $width = [BitConverter]::ToUInt16($bytes, 12)
    $height = [BitConverter]::ToUInt16($bytes, 14)
    $expectedBytes = 18L + ([long]$width * [long]$height * [long]($bytes[16] / 8))
    if ($width -eq 0 -or $height -eq 0 -or $width -gt 8192 -or $height -gt 8192 -or $expectedBytes -ne $bytes.LongLength) {
        throw 'Benchmark capture TGA dimensions or pixel payload are invalid.'
    }
    return [ordered]@{
        fileName = [IO.Path]::GetFileName($Path)
        width = $width
        height = $height
        bytes = $bytes.LongLength
        sha256 = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    }
}

function Assert-CaptureWithinRunDirectory([string]$Path, [string]$EvidenceRoot) {
    if (-not (Test-ContainedPath $Path $EvidenceRoot)) {
        throw 'Benchmark captures must stay inside the unique optimization run directory.'
    }
    Assert-NoReparsePoints $Path
}

function Compare-BenchmarkCaptures([string]$BaselinePath, [string]$CandidatePath, [string]$EvidenceRoot) {
    Assert-CaptureWithinRunDirectory $BaselinePath $EvidenceRoot
    Assert-CaptureWithinRunDirectory $CandidatePath $EvidenceRoot
    $baseline = [IO.File]::ReadAllBytes($BaselinePath)
    $candidate = [IO.File]::ReadAllBytes($CandidatePath)
    [void](Get-BenchmarkCapture $BaselinePath)
    [void](Get-BenchmarkCapture $CandidatePath)
    $width = [BitConverter]::ToUInt16($baseline, 12)
    $height = [BitConverter]::ToUInt16($baseline, 14)
    if ([BitConverter]::ToUInt16($candidate, 12) -ne $width -or [BitConverter]::ToUInt16($candidate, 14) -ne $height) {
        throw 'Baseline and candidate capture dimensions differ.'
    }
    $baselineBpp = [int]($baseline[16] / 8)
    $candidateBpp = [int]($candidate[16] / 8)
    $baselineTop = ($baseline[17] -band 0x20) -ne 0
    $candidateTop = ($candidate[17] -band 0x20) -ne 0
    $baselineRight = ($baseline[17] -band 0x10) -ne 0
    $candidateRight = ($candidate[17] -band 0x10) -ne 0
    $baselineAlpha = $baselineBpp -eq 4 -and ($baseline[17] -band 0x0f) -ne 0
    $candidateAlpha = $candidateBpp -eq 4 -and ($candidate[17] -band 0x0f) -ne 0
    $compareAlpha = $baselineAlpha -or $candidateAlpha
    $differentPixels = [long]0
    $maxChannelDifference = 0
    $comparedPixels = [long]$width * [long]$height
    for ($y = 0; $y -lt $height; ++$y) {
        $baselineFileY = if ($baselineTop) { $y } else { $height - 1 - $y }
        $candidateFileY = if ($candidateTop) { $y } else { $height - 1 - $y }
        for ($x = 0; $x -lt $width; ++$x) {
            $baselineFileX = if ($baselineRight) { $width - 1 - $x } else { $x }
            $candidateFileX = if ($candidateRight) { $width - 1 - $x } else { $x }
            $baselinePixel = 18 + ($baselineFileY * $width + $baselineFileX) * $baselineBpp
            $candidatePixel = 18 + ($candidateFileY * $width + $candidateFileX) * $candidateBpp
            $pixelDiffers = $false
            for ($channel = 0; $channel -lt 3; ++$channel) {
                $difference = [Math]::Abs([int]$baseline[$baselinePixel + $channel] - [int]$candidate[$candidatePixel + $channel])
                if ($difference -gt $maxChannelDifference) { $maxChannelDifference = $difference }
                if ($difference -gt 8) { $pixelDiffers = $true }
            }
            if ($compareAlpha) {
                $baselineValue = if ($baselineAlpha) { [int]$baseline[$baselinePixel + 3] } else { 255 }
                $candidateValue = if ($candidateAlpha) { [int]$candidate[$candidatePixel + 3] } else { 255 }
                $difference = [Math]::Abs($baselineValue - $candidateValue)
                if ($difference -gt $maxChannelDifference) { $maxChannelDifference = $difference }
                if ($difference -gt 8) { $pixelDiffers = $true }
            }
            if ($pixelDiffers) { ++$differentPixels }
        }
    }
    return [ordered]@{
        width = [int]$width
        height = [int]$height
        differentPixels = $differentPixels
        comparedPixels = $comparedPixels
        excludedPixels = [long]0
        maxChannelDifference = $maxChannelDifference
        perChannelTolerance = 8
    }
}

function Invoke-Benchmark([string]$ExecutablePath, [string]$Label, [string]$CaptureDirectory, [string]$RunDirectory) {
    $fullPath = [IO.Path]::GetFullPath($ExecutablePath)
    $buildRoot = Get-ReleaseBuildRoot $fullPath
    $provenanceBefore = Get-BuildProvenance $fullPath $buildRoot
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = Join-Path ([IO.Path]::GetFullPath($DotnetRoot)) 'dotnet.exe'
    $start.WorkingDirectory = Split-Path -Parent ([IO.Path]::GetFullPath($ValidatorDll))
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
    $start.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
    foreach ($argument in @([IO.Path]::GetFullPath($ValidatorDll), '--native-editor-benchmark', '--dotnet-root',
        [IO.Path]::GetFullPath($DotnetRoot), '--native-executable', $fullPath, '--fixture',
        [IO.Path]::GetFullPath($Fixture), '--capture-export-dir', [IO.Path]::GetFullPath($CaptureDirectory))) {
        [void]$start.ArgumentList.Add($argument)
    }
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $start
    if (-not $process.Start()) { throw "Could not start the $Label benchmark executable." }
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(90000)) {
        $process.Kill($true)
        $process.WaitForExit()
        throw "$Label AppContainer benchmark exceeded the 90-second limit and was terminated."
    }
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    if ($process.ExitCode -ne 0) { throw "$Label AppContainer benchmark exited with code $($process.ExitCode): $($stderr.Trim()) $($stdout.Trim())" }
    try { $json = $stdout | ConvertFrom-Json -Depth 12 }
    catch { throw "$Label AppContainer benchmark returned invalid JSON: $($stderr.Trim()) $($stdout.Trim())" }
    $benchmark = $json.nativeEditorBenchmark
    if ($json.status -cne 'ok' -or $null -eq $benchmark -or -not $benchmark.appContainer -or -not $benchmark.job -or
        $json.temporaryArtifactsRemoved -ne $true -or $benchmark.renderer -cne 'Direct3D 11') {
        throw "$Label run did not prove the fixed AppContainer/Job, D3D11 and cleanup contract."
    }
    $provenanceAfter = Get-BuildProvenance $fullPath $buildRoot
    if ($provenanceBefore.manifestSha256 -cne $provenanceAfter.manifestSha256 -or
        $provenanceBefore.manifestFileSha256 -cne $provenanceAfter.manifestFileSha256) {
        throw "$Label executable provenance changed while its benchmark was running."
    }

    $scenes = [Collections.Generic.List[object]]::new()
    $linePattern = '^\[editor-3d-frame-benchmark\] scene=(?<scene>mesh-grid-(?<count>1|100|500|1000)) meshes=(?<meshes>\d+) entities=(?<entities>\d+) scene_target=(?<width>\d+)x(?<height>\d+) measured_frames=(?<samples>\d+) (?<metrics>.*)$'
    $numberPattern = '(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?'
    foreach ($line in $benchmark.sceneMetrics) {
        $match = [regex]::Match($line, $linePattern)
        if (-not $match.Success) { continue }
        $meshCount = [int]::Parse($match.Groups['count'].Value, [Globalization.CultureInfo]::InvariantCulture)
        $sampleCount = [int]::Parse($match.Groups['samples'].Value, [Globalization.CultureInfo]::InvariantCulture)
        if ([int]::Parse($match.Groups['meshes'].Value) -ne $meshCount -or $sampleCount -ne 48) {
            throw "$Label benchmark scene $($match.Groups['scene'].Value) has an unexpected mesh count or sample count."
        }
        $metrics = @{}
        foreach ($metric in [regex]::Matches($match.Groups['metrics'].Value, '(?<key>[A-Za-z0-9_]+)=(?<value>\S+)')) {
            $metrics[$metric.Groups['key'].Value] = $metric.Groups['value'].Value
        }
        $required = @('mesh_prepare_p50_ms','mesh_prepare_p95_ms','mesh_submit_p50_ms','mesh_submit_p95_ms',
            'scene3d_cpu_p50_ms','scene3d_cpu_p95_ms','app_frame_wall_p50_ms','app_frame_wall_p95_ms',
            'process_working_set_mb','process_private_mb','editor_executable_bytes','draw_calls_p50','mesh_draws_last_frame')
        foreach ($key in $required) {
            if (-not $metrics.ContainsKey($key)) { throw "$Label benchmark omitted $key for $($match.Groups['scene'].Value)." }
        }
        $parsedMetrics = [ordered]@{}
        foreach ($key in $required) {
            $value = $metrics[$key]
            if ($value -eq 'unavailable') { $parsedMetrics[$key] = $null; continue }
            if ($value -notmatch "^$numberPattern$") { throw "$Label benchmark emitted an invalid $key value." }
            $parsedMetrics[$key] = [double]::Parse($value, [Globalization.CultureInfo]::InvariantCulture)
        }
        if ($parsedMetrics.mesh_draws_last_frame -ne $meshCount) {
            throw "$Label benchmark scene $($match.Groups['scene'].Value) did not submit every expected mesh in its final frame."
        }
        $scenes.Add([ordered]@{
            id = $match.Groups['scene'].Value
            meshCount = $meshCount
            entityCount = [int]::Parse($match.Groups['entities'].Value, [Globalization.CultureInfo]::InvariantCulture)
            targetWidth = [int]::Parse($match.Groups['width'].Value, [Globalization.CultureInfo]::InvariantCulture)
            targetHeight = [int]::Parse($match.Groups['height'].Value, [Globalization.CultureInfo]::InvariantCulture)
            sampleCount = $sampleCount
            renderContractPassed = $true
            metrics = $parsedMetrics
        })
    }
    $expectedCounts = @(1, 100, 500, 1000)
    if ($scenes.Count -ne $expectedCounts.Count) { throw "$Label benchmark must produce exactly four fixed 3D scenes." }
    for ($index = 0; $index -lt $expectedCounts.Count; ++$index) {
        if ($scenes[$index].meshCount -ne $expectedCounts[$index]) { throw "$Label benchmark scenes were missing or out of order." }
    }
    if ($scenes.Count -ne 4 -or $benchmark.captures.Count -ne 4) {
        throw "$Label AppContainer benchmark must return exactly four scene metrics and four captures."
    }
    $fileHash = (Get-FileHash -LiteralPath $fullPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $captures = [Collections.Generic.List[object]]::new()
    foreach ($scene in $scenes) {
        $capturePath = Join-Path $CaptureDirectory ($scene.id + '.tga')
        Assert-CaptureWithinRunDirectory $capturePath $RunDirectory
        $capture = Get-BenchmarkCapture $capturePath
        $supervisorCapture = @($benchmark.captures | Where-Object sceneId -ceq $scene.id)
        $captureBytes = [IO.File]::ReadAllBytes($capturePath)
        $pixelBytes = [byte[]]::new($captureBytes.Length - 18)
        [Array]::Copy($captureBytes, 18, $pixelBytes, 0, $pixelBytes.Length)
        $pixelHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($pixelBytes)).ToLowerInvariant()
        if ($supervisorCapture.Count -ne 1 -or $supervisorCapture[0].width -ne $capture.width -or
            $supervisorCapture[0].height -ne $capture.height -or
            $supervisorCapture[0].pixelSha256 -cne $pixelHash) {
            throw "$Label capture $($scene.id) does not match the AppContainer supervisor's verified pixels."
        }
        $capture['sceneId'] = $scene.id
        $captures.Add($capture)
    }
    if ($captures.Count -ne 0 -and $captures.Count -ne $scenes.Count) {
        throw "$Label benchmark produced only $($captures.Count) of $($scenes.Count) visual captures."
    }
    return [ordered]@{
        executableSha256 = $fileHash
        buildProvenance = $provenanceBefore
        renderer = $benchmark.renderer
        captureDirectory = Split-Path -Leaf $CaptureDirectory
        scenes = $scenes.ToArray()
        renderContractEvidence = 'ALL_EXPECTED_MESHES_SUBMITTED_IN_FINAL_MEASURED_FRAME'
        captures = $captures.ToArray()
    }
}

if ([string]::IsNullOrWhiteSpace($OutputDirectory)) { $OutputDirectory = $defaultOutputDirectory }
$DotnetRoot = [IO.Path]::GetFullPath($DotnetRoot)
$ValidatorDll = [IO.Path]::GetFullPath($ValidatorDll)
$Fixture = [IO.Path]::GetFullPath($Fixture)
$dotnetExecutable = Join-Path $DotnetRoot 'dotnet.exe'
foreach ($requiredFile in @($dotnetExecutable, $ValidatorDll, $Fixture)) {
    Assert-NoReparsePoints $requiredFile
    if (-not (Test-Path -LiteralPath $requiredFile -PathType Leaf)) { throw "Required local benchmark input is missing: $requiredFile" }
}
if ([IO.Path]::GetFileName($Fixture) -cne 'triangle.gltf') { throw 'Only the fixed triangle.gltf benchmark fixture is accepted.' }
$baselinePath = [IO.Path]::GetFullPath($BaselineExecutable)
$candidatePath = [IO.Path]::GetFullPath($CandidateExecutable)
$baselineBuild = Get-ReleaseBuildRoot $baselinePath
$candidateBuild = Get-ReleaseBuildRoot $candidatePath
$candidateArtifactBinding = $null
if (-not [string]::IsNullOrWhiteSpace($CandidateBuildResultPath)) {
    $resultPath = [IO.Path]::GetFullPath($CandidateBuildResultPath)
    if (-not (Test-ContainedPath $resultPath $buildRoot)) { throw 'Candidate build result must be inside this repository build/ directory.' }
    Assert-NoReparsePoints $resultPath
    $candidateProvenance = Get-BuildProvenance $candidatePath $candidateBuild
    $candidateArtifactBinding = Get-NativeCandidateBinding $resultPath $candidateProvenance.manifest.executable.sha256 $candidateProvenance
}
$outputPath = [IO.Path]::GetFullPath($OutputDirectory)
if (-not (Test-ContainedPath $outputPath $buildRoot)) { throw 'Output must be inside this repository build/ directory.' }
Assert-NoReparsePoints $outputPath
$runId = 'optimization-pair-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffZ', [Globalization.CultureInfo]::InvariantCulture) + '-' + [guid]::NewGuid().ToString('N')
$runDirectory = Join-Path $outputPath $runId
if (Test-Path -LiteralPath $runDirectory) { throw 'Generated optimization run directory already exists; refusing overwrite.' }
New-Item -ItemType Directory -Path $runDirectory | Out-Null
Assert-NoReparsePoints $runDirectory
$baselineCaptureDirectory = Join-Path $runDirectory 'baseline'
$candidateCaptureDirectory = Join-Path $runDirectory 'candidate'
New-Item -ItemType Directory -Path $baselineCaptureDirectory | Out-Null
New-Item -ItemType Directory -Path $candidateCaptureDirectory | Out-Null

$baseline = Invoke-Benchmark $baselinePath 'Baseline' $baselineCaptureDirectory $runDirectory
$candidate = Invoke-Benchmark $candidatePath 'Candidate' $candidateCaptureDirectory $runDirectory
if ($null -ne $candidateArtifactBinding) { $candidate['candidateArtifactBinding'] = $candidateArtifactBinding }
if ($baseline.renderer -cne $candidate.renderer) { throw 'Baseline and candidate used different renderer backends.' }

$gpu = 'unavailable'
try {
    $gpuInfo = Get-CimInstance -ClassName Win32_VideoController -ErrorAction Stop |
        Where-Object { $_.Name -and $_.Name -notmatch 'Microsoft Basic' } | Select-Object -First 1
    if ($gpuInfo) { $gpu = $gpuInfo.Name + '|' + [string]$gpuInfo.DriverVersion }
} catch { }
$targetSizes = @($baseline.scenes | ForEach-Object { "$($_.targetWidth)x$($_.targetHeight)" } | Sort-Object -Unique)
$candidateTargetSizes = @($candidate.scenes | ForEach-Object { "$($_.targetWidth)x$($_.targetHeight)" } | Sort-Object -Unique)
if (($targetSizes -join ',') -cne ($candidateTargetSizes -join ',')) { throw 'Baseline and candidate framebuffer dimensions differ.' }
$environmentText = @([Environment]::OSVersion.VersionString, [Runtime.InteropServices.RuntimeInformation]::OSArchitecture,
    [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture, [Environment]::ProcessorCount,
    $baseline.renderer, $gpu, ($targetSizes -join ',')) -join "`n"
$environmentFingerprint = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.UTF8Encoding]::new($false).GetBytes($environmentText))).ToLowerInvariant()

$comparisons = [Collections.Generic.List[object]]::new()
for ($index = 0; $index -lt $baseline.scenes.Count; ++$index) {
    $before = $baseline.scenes[$index]
    $after = $candidate.scenes[$index]
    if ($before.id -cne $after.id -or $before.sampleCount -ne $after.sampleCount -or $before.targetWidth -ne $after.targetWidth -or $before.targetHeight -ne $after.targetHeight) {
        throw "Benchmark context mismatch for $($before.id)."
    }
    $sceneContext = "$($before.id)|meshes=$($before.meshCount)|entities=$($before.entityCount)|target=$($before.targetWidth)x$($before.targetHeight)|samples=$($before.sampleCount)|contract=1"
    $sceneFingerprint = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.UTF8Encoding]::new($false).GetBytes($sceneContext))).ToLowerInvariant()
    $metricDeltas = [ordered]@{}
    foreach ($key in $before.metrics.Keys) {
        $oldValue = $before.metrics[$key]
        $newValue = $after.metrics[$key]
        if ($null -eq $oldValue -or $null -eq $newValue) { $metricDeltas[$key] = $null; continue }
        $metricDeltas[$key] = [ordered]@{ baseline = $oldValue; candidate = $newValue; deltaPercent = if ($oldValue -eq 0) { $null } else { (($newValue - $oldValue) / $oldValue) * 100.0 } }
    }
    $baselineCapture = $baseline.captures | Where-Object sceneId -eq $before.id | Select-Object -First 1
    $candidateCapture = $candidate.captures | Where-Object sceneId -eq $before.id | Select-Object -First 1
    $captureComparable = $null -ne $baselineCapture -and $null -ne $candidateCapture -and $baselineCapture.width -eq $candidateCapture.width -and $baselineCapture.height -eq $candidateCapture.height
    $visualMetrics = if ($captureComparable) {
        Compare-BenchmarkCaptures `
            (Join-Path $baselineCaptureDirectory $baselineCapture.fileName) `
            (Join-Path $candidateCaptureDirectory $candidateCapture.fileName) $runDirectory
    } else { $null }
    $comparisons.Add([ordered]@{
        id = $before.id
        sceneFingerprint = $sceneFingerprint
        sampleCount = $before.sampleCount
        renderContractPassed = $before.renderContractPassed -and $after.renderContractPassed
        metricComparison = $metricDeltas
        visualComparison = [ordered]@{
            comparable = $captureComparable
            baselineSha256 = if ($baselineCapture) { $baselineCapture.sha256 } else { $null }
            candidateSha256 = if ($candidateCapture) { $candidateCapture.sha256 } else { $null }
            byteIdentical = if ($captureComparable) { $baselineCapture.sha256 -ceq $candidateCapture.sha256 } else { $false }
            metrics = $visualMetrics
        }
    })
}

$allVisualComparable = @($comparisons | Where-Object { -not $_.visualComparison.comparable }).Count -eq 0
$allVisualUnchanged = $allVisualComparable -and @($comparisons | Where-Object { $_.visualComparison.metrics.differentPixels -ne 0 }).Count -eq 0
$visualEvidenceStatus = if ($allVisualUnchanged) { 'CAPTURED_AND_NO_PIXEL_DIFFERENCES' }
    elseif ($allVisualComparable) { 'CAPTURED_AND_PIXEL_COMPARED_DIFFERENCES_REQUIRE_REVIEW' }
    elseif ($baseline.captures.Count -eq 0 -and $candidate.captures.Count -eq 0) { 'NOT_CAPTURED' }
    else { 'PARTIAL_OR_DIMENSION_MISMATCH' }
$destination = Join-Path $runDirectory ($runId + '.json')
$report = [ordered]@{
    format = 'ASTRO_OPTIMIZATION_PAIR'
    version = if ($null -ne $candidateArtifactBinding) { 3 } else { 2 }
    runId = $runId
    createdUtc = [DateTime]::UtcNow.ToString('o', [Globalization.CultureInfo]::InvariantCulture)
    environmentFingerprint = $environmentFingerprint
    environment = [ordered]@{ os = [Environment]::OSVersion.VersionString; architecture = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString(); processArchitecture = [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture.ToString(); processorCount = [Environment]::ProcessorCount; renderer = $baseline.renderer; gpu = $gpu; targetSizes = $targetSizes }
    baseline = $baseline
    candidate = $candidate
    executablesIdentical = ($baseline.executableSha256 -ceq $candidate.executableSha256)
    comparisons = $comparisons.ToArray()
    visualEvidence = $visualEvidenceStatus
    renderContractEvidence = 'PASSED_FIXED_SCENE_DRAW_CONTRACT'
    gameplayBehaviorEvidence = 'NOT_CAPTURED'
    reviewStatus = if ($allVisualUnchanged) { 'REQUIRES_GAMEPLAY_BEHAVIOR_REVIEW' } else { 'REQUIRES_VISUAL_AND_GAMEPLAY_BEHAVIOR_EVIDENCE' }
    automaticAcceptance = $false
    provenance = 'Harness-collected local process output and executable SHA-256; report is not signed or tamper-proof.'
}
$json = ConvertTo-Json -InputObject $report -Depth 10
$validated = $json | ConvertFrom-Json -Depth 10
if ($validated.format -cne 'ASTRO_OPTIMIZATION_PAIR' -or $validated.version -notin @(2, 3) -or
    ($null -ne $candidateArtifactBinding -and $validated.version -ne 3) -or
    ($null -eq $candidateArtifactBinding -and $validated.version -ne 2) -or
    $validated.comparisons.Count -ne 4 -or $validated.automaticAcceptance -ne $false -or
    @($validated.baseline.scenes | Where-Object { $_.sampleCount -ne 48 -or -not $_.renderContractPassed }).Count -ne 0 -or
    @($validated.candidate.scenes | Where-Object { $_.sampleCount -ne 48 -or -not $_.renderContractPassed }).Count -ne 0) {
    throw 'Serialized optimization evidence failed its strict local consistency checks.'
}
$selfPairCaptureFailure = $validated.baseline.executableSha256 -ceq $validated.candidate.executableSha256 -and ($validated.baseline.captures.Count -ne 4 -or $validated.candidate.captures.Count -ne 4 -or @($validated.comparisons | Where-Object { -not $_.visualComparison.comparable -or $null -eq $_.visualComparison.metrics -or $_.visualComparison.metrics.comparedPixels -eq 0 -or $_.visualComparison.metrics.differentPixels -ne 0 }).Count -ne 0)
if ($selfPairCaptureFailure) {
    throw 'The self-pair visual-capture control did not produce identical Scene View images for every fixed scene.'
}
if ($validated.baseline.captures.Count -eq 4 -and $validated.candidate.captures.Count -eq 4) {
    $outsideCaptureRejected = $false
    try { Assert-CaptureWithinRunDirectory (Join-Path $repoRoot 'README.md') $runDirectory }
    catch { $outsideCaptureRejected = $_.Exception.Message -like '*unique optimization run directory*' }
    if (-not $outsideCaptureRejected) { throw 'The benchmark evidence path policy accepted a file outside its unique run directory.' }

    $comparisonTestDirectory = Join-Path $runDirectory 'comparison-policy-test'
    New-Item -ItemType Directory -Path $comparisonTestDirectory | Out-Null
    $comparisonSource = [IO.File]::ReadAllBytes((Join-Path $baselineCaptureDirectory 'mesh-grid-1.tga'))
    $withinTolerance = [byte[]]$comparisonSource.Clone()
    $aboveTolerance = [byte[]]$comparisonSource.Clone()
    $channelValue = [int]$comparisonSource[18]
    $withinTolerance[18] = [byte]($channelValue + $(if ($channelValue -le 247) { 8 } else { -8 }))
    $aboveTolerance[18] = [byte]($channelValue + $(if ($channelValue -le 246) { 9 } else { -9 }))
    $withinTolerancePath = Join-Path $comparisonTestDirectory 'within-tolerance.tga'
    $aboveTolerancePath = Join-Path $comparisonTestDirectory 'above-tolerance.tga'
    [IO.File]::WriteAllBytes($withinTolerancePath, $withinTolerance)
    [IO.File]::WriteAllBytes($aboveTolerancePath, $aboveTolerance)
    $withinToleranceMetrics = Compare-BenchmarkCaptures `
        (Join-Path $baselineCaptureDirectory 'mesh-grid-1.tga') $withinTolerancePath $runDirectory
    $aboveToleranceMetrics = Compare-BenchmarkCaptures `
        (Join-Path $baselineCaptureDirectory 'mesh-grid-1.tga') $aboveTolerancePath $runDirectory
    if ($withinToleranceMetrics.differentPixels -ne 0 -or
        $aboveToleranceMetrics.differentPixels -ne 1 -or $aboveToleranceMetrics.maxChannelDifference -ne 9) {
        throw 'Benchmark TGA comparison did not enforce the per-channel tolerance and one-pixel difference contract.'
    }
}
$bytes = [Text.UTF8Encoding]::new($false).GetBytes($json + "`n")
try {
    $stream = [IO.FileStream]::new($destination, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None,
        4096, [IO.FileOptions]::WriteThrough)
    try { $stream.Write($bytes); $stream.Flush($true) } finally { $stream.Dispose() }
} catch {
    throw "Could not write a unique optimization report: $($_.Exception.Message)"
}
$reportSha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
$digestPath = $destination + '.sha256'
$digestBytes = [Text.UTF8Encoding]::new($false).GetBytes($reportSha256 + "  " + [IO.Path]::GetFileName($destination) + "`n")
try {
    $stream = [IO.FileStream]::new($digestPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None,
        256, [IO.FileOptions]::WriteThrough)
    try { $stream.Write($digestBytes); $stream.Flush($true) } finally { $stream.Dispose() }
} catch {
    throw "Could not write the optimization report digest: $($_.Exception.Message)"
}
$verifierPath = Join-Path $PSScriptRoot 'verify-optimization-pair.ps1'
$pwshPath = (Get-Command pwsh -ErrorAction Stop).Source
$verify = [Diagnostics.ProcessStartInfo]::new()
$verify.FileName = $pwshPath
$verify.WorkingDirectory = $repoRoot
$verify.UseShellExecute = $false
$verify.CreateNoWindow = $true
$verify.RedirectStandardOutput = $true
$verify.RedirectStandardError = $true
foreach ($argument in @('-NoLogo', '-NoProfile', '-File', $verifierPath, '-ReportPath', $destination,
    '-ExpectedSha256', $reportSha256)) { [void]$verify.ArgumentList.Add($argument) }
$verifyProcess = [Diagnostics.Process]::new()
$verifyProcess.StartInfo = $verify
if (-not $verifyProcess.Start()) { throw 'Could not start the optimization report verifier.' }
$verifyOutputTask = $verifyProcess.StandardOutput.ReadToEndAsync()
$verifyErrorTask = $verifyProcess.StandardError.ReadToEndAsync()
if (-not $verifyProcess.WaitForExit(15000)) {
    $verifyProcess.Kill($true)
    $verifyProcess.WaitForExit()
    throw 'Optimization report verification exceeded 15 seconds.'
}
$verifyOutput = $verifyOutputTask.GetAwaiter().GetResult()
$verifyError = $verifyErrorTask.GetAwaiter().GetResult()
if ($verifyProcess.ExitCode -ne 0) { throw "Optimization report self-verification failed: $($verifyError.Trim())" }
if ($VerifyIntegrityFailure) {
    $missingManifestRejected = $false
    try { [void](Get-BuildProvenance (Join-Path $runDirectory 'missing-build/astro_editor.exe') $baselineBuild) }
    catch { $missingManifestRejected = $_.Exception.Message -like '*no post-build provenance manifest*' }
    if (-not $missingManifestRejected) { throw 'Optimization pair did not fail closed when build provenance was missing.' }

    $legacy = ConvertFrom-Json -InputObject $json -AsHashtable -Depth 10
    $legacy.version = 1
    [void]$legacy.baseline.Remove('buildProvenance')
    [void]$legacy.candidate.Remove('buildProvenance')
    $legacyPath = Join-Path $runDirectory 'legacy-v1-compatibility-test.json'
    $legacyText = ConvertTo-Json -InputObject $legacy -Depth 10
    $legacyBytes = [Text.UTF8Encoding]::new($false).GetBytes($legacyText + "`n")
    [IO.File]::WriteAllBytes($legacyPath, $legacyBytes)
    $legacySha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($legacyBytes)).ToLowerInvariant()
    [IO.File]::WriteAllText($legacyPath + '.sha256', $legacySha256 + '  ' + [IO.Path]::GetFileName($legacyPath) + "`n",
        [Text.UTF8Encoding]::new($false))
    $legacyVerify = [Diagnostics.ProcessStartInfo]::new()
    $legacyVerify.FileName = $pwshPath
    $legacyVerify.WorkingDirectory = $repoRoot
    $legacyVerify.UseShellExecute = $false
    $legacyVerify.CreateNoWindow = $true
    $legacyVerify.RedirectStandardOutput = $true
    $legacyVerify.RedirectStandardError = $true
    foreach ($argument in @('-NoLogo', '-NoProfile', '-File', $verifierPath, '-ReportPath', $legacyPath)) {
        [void]$legacyVerify.ArgumentList.Add($argument)
    }
    $legacyVerifyProcess = [Diagnostics.Process]::new()
    $legacyVerifyProcess.StartInfo = $legacyVerify
    if (-not $legacyVerifyProcess.Start()) { throw 'Could not start historical v1 optimization report verification.' }
    $legacyOutTask = $legacyVerifyProcess.StandardOutput.ReadToEndAsync()
    $legacyErrTask = $legacyVerifyProcess.StandardError.ReadToEndAsync()
    if (-not $legacyVerifyProcess.WaitForExit(15000)) {
        $legacyVerifyProcess.Kill($true)
        $legacyVerifyProcess.WaitForExit()
        throw 'Historical v1 optimization report verification exceeded 15 seconds.'
    }
    $legacyOut = $legacyOutTask.GetAwaiter().GetResult()
    $legacyErr = $legacyErrTask.GetAwaiter().GetResult()
    if ($legacyVerifyProcess.ExitCode -ne 0) {
        throw "Historical v1 optimization report compatibility failed: $($legacyErr.Trim()) $($legacyOut.Trim())"
    }

    $forgedSnapshot = ConvertFrom-Json -InputObject $json -AsHashtable -Depth 10
    $forgedSnapshot.baseline.buildProvenance.manifest.sourceInputs.sha256 = '0000000000000000000000000000000000000000000000000000000000000000'
    $forgedSnapshotPath = Join-Path $runDirectory 'forged-build-snapshot-test.json'
    $forgedSnapshotText = ConvertTo-Json -InputObject $forgedSnapshot -Depth 10
    $forgedSnapshotBytes = [Text.UTF8Encoding]::new($false).GetBytes($forgedSnapshotText + "`n")
    [IO.File]::WriteAllBytes($forgedSnapshotPath, $forgedSnapshotBytes)
    $forgedSnapshotDigest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($forgedSnapshotBytes)).ToLowerInvariant()
    [IO.File]::WriteAllText($forgedSnapshotPath + '.sha256', $forgedSnapshotDigest + '  ' +
        [IO.Path]::GetFileName($forgedSnapshotPath) + "`n", [Text.UTF8Encoding]::new($false))
    $forgedVerify = [Diagnostics.ProcessStartInfo]::new()
    $forgedVerify.FileName = $pwshPath
    $forgedVerify.WorkingDirectory = $repoRoot
    $forgedVerify.UseShellExecute = $false
    $forgedVerify.CreateNoWindow = $true
    $forgedVerify.RedirectStandardOutput = $true
    $forgedVerify.RedirectStandardError = $true
    foreach ($argument in @('-NoLogo', '-NoProfile', '-File', $verifierPath, '-ReportPath', $forgedSnapshotPath)) {
        [void]$forgedVerify.ArgumentList.Add($argument)
    }
    $forgedVerifyProcess = [Diagnostics.Process]::new()
    $forgedVerifyProcess.StartInfo = $forgedVerify
    if (-not $forgedVerifyProcess.Start()) { throw 'Could not start forged build-snapshot verification.' }
    $forgedOutTask = $forgedVerifyProcess.StandardOutput.ReadToEndAsync()
    $forgedErrTask = $forgedVerifyProcess.StandardError.ReadToEndAsync()
    if (-not $forgedVerifyProcess.WaitForExit(15000)) {
        $forgedVerifyProcess.Kill($true)
        $forgedVerifyProcess.WaitForExit()
        throw 'Forged build-snapshot verification exceeded 15 seconds.'
    }
    $forgedOut = $forgedOutTask.GetAwaiter().GetResult()
    $forgedErr = $forgedErrTask.GetAwaiter().GetResult()
    if ($forgedVerifyProcess.ExitCode -eq 0 -or ($forgedErr + $forgedOut) -notmatch 'canonical manifest digest') {
        throw 'Optimization verifier did not reject a modified embedded build snapshot with a recomputed report digest.'
    }

    $tamperedPath = Join-Path $runDirectory 'tampered-integrity-test.json'
    $tamperedText = $json.Replace('"gameplayBehaviorEvidence": "NOT_CAPTURED"',
        '"gameplayBehaviorEvidence": "NOT_CAPTUREX"')
    if ($tamperedText -ceq $json) { throw 'Could not prepare the isolated integrity-tampering fixture.' }
    [IO.File]::WriteAllText($tamperedPath, $tamperedText + "`n", [Text.UTF8Encoding]::new($false))
    $tampered = [Diagnostics.ProcessStartInfo]::new()
    $tampered.FileName = $pwshPath
    $tampered.WorkingDirectory = $repoRoot
    $tampered.UseShellExecute = $false
    $tampered.CreateNoWindow = $true
    $tampered.RedirectStandardOutput = $true
    $tampered.RedirectStandardError = $true
    foreach ($argument in @('-NoLogo', '-NoProfile', '-File', $verifierPath, '-ReportPath', $tamperedPath,
        '-ExpectedSha256', $reportSha256)) { [void]$tampered.ArgumentList.Add($argument) }
    $tamperedProcess = [Diagnostics.Process]::new()
    $tamperedProcess.StartInfo = $tampered
    if (-not $tamperedProcess.Start()) { throw 'Could not start the tampered-report verification check.' }
    $tamperedOutputTask = $tamperedProcess.StandardOutput.ReadToEndAsync()
    $tamperedErrorTask = $tamperedProcess.StandardError.ReadToEndAsync()
    if (-not $tamperedProcess.WaitForExit(15000)) {
        $tamperedProcess.Kill($true)
        $tamperedProcess.WaitForExit()
        throw 'Tampered-report verification exceeded 15 seconds.'
    }
    $tamperedOutput = $tamperedOutputTask.GetAwaiter().GetResult()
    $tamperedError = $tamperedErrorTask.GetAwaiter().GetResult()
    if ($tamperedProcess.ExitCode -eq 0 -or $tamperedError -notmatch 'SHA-256 does not match') {
        throw 'Optimization report verifier did not reject changed report bytes.'
    }
}
Write-Output "Created measured optimization pair report: $destination"
Write-Output "Renderer: $($baseline.renderer); scenes: $($comparisons.Count); visual evidence: $visualEvidenceStatus; automatic acceptance: false."
Write-Output "Report digest: $reportSha256; build source snapshots recorded; producer authentication: not provided."
