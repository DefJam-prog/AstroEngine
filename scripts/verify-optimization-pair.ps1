[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$ReportPath,
    [string]$ExpectedSha256 = ''
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'NativeCandidateBinding.ps1')

function Assert-NoReparsePoints([string]$Path) {
    $fullPath = [IO.Path]::GetFullPath($Path)
    $current = [IO.Path]::GetPathRoot($fullPath)
    foreach ($component in [IO.Path]::GetRelativePath([IO.Path]::GetPathRoot($fullPath), $fullPath).Split(
        [IO.Path]::DirectorySeparatorChar, [StringSplitOptions]::RemoveEmptyEntries)) {
        $current = Join-Path $current $component
        if (Test-Path -LiteralPath $current) {
            if (([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw 'Optimization report and captures cannot use links or junctions.'
            }
        }
    }
}

function Test-Within([string]$Path, [string]$Parent) {
    $parentRoot = [IO.Path]::GetFullPath($Parent).TrimEnd([IO.Path]::DirectorySeparatorChar,
        [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    return [IO.Path]::GetFullPath($Path).StartsWith($parentRoot, [StringComparison]::OrdinalIgnoreCase)
}

try {
    $repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    $fullReport = [IO.Path]::GetFullPath($ReportPath)
    $insideBuild = Test-Within $fullReport (Join-Path $repoRoot 'build')
    $insideAi = Test-Within $fullReport (Join-Path $repoRoot 'AI')
    if (-not $insideBuild -and -not $insideAi) {
        throw 'Optimization report must be inside repository build/ or AI/.'
    }
    Assert-NoReparsePoints $fullReport
    if (-not (Test-Path -LiteralPath $fullReport -PathType Leaf)) { throw 'Optimization report does not exist.' }
    if ([string]::IsNullOrWhiteSpace($ExpectedSha256)) {
        $digestPath = $fullReport + '.sha256'
        Assert-NoReparsePoints $digestPath
        if (-not (Test-Path -LiteralPath $digestPath -PathType Leaf)) { throw 'Optimization report digest sidecar is missing.' }
        $digestInfo = [IO.FileInfo]::new($digestPath)
        if ($digestInfo.Length -gt 512) { throw 'Optimization report digest sidecar is too large.' }
        $digestText = [Text.UTF8Encoding]::new($false, $true).GetString([IO.File]::ReadAllBytes($digestPath))
        $digestMatch = [regex]::Match($digestText, '^([0-9a-fA-F]{64})  ' + [regex]::Escape([IO.Path]::GetFileName($fullReport)) + '\r?\n?$')
        if (-not $digestMatch.Success) { throw 'Optimization report digest sidecar format or filename is invalid.' }
        $ExpectedSha256 = $digestMatch.Groups[1].Value
    }
    if ($ExpectedSha256 -notmatch '^[0-9a-fA-F]{64}$') { throw 'Expected SHA-256 must contain exactly 64 hexadecimal characters.' }
    $fileInfo = [IO.FileInfo]::new($fullReport)
    if ($fileInfo.Length -lt 2 -or $fileInfo.Length -gt 16MB) { throw 'Optimization report size is outside the 2-byte..16-MiB limit.' }
    $bytes = [IO.File]::ReadAllBytes($fullReport)
    $actualSha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
    if ($actualSha256 -cne $ExpectedSha256.ToLowerInvariant()) { throw 'Optimization report SHA-256 does not match the supplied digest.' }
    $jsonText = [Text.UTF8Encoding]::new($false, $true).GetString($bytes)
    $report = ConvertFrom-Json -InputObject $jsonText -AsHashtable -Depth 12
    if ($report.format -cne 'ASTRO_OPTIMIZATION_PAIR' -or $report.version -notin @(1, 2, 3) -or
        $report.automaticAcceptance -ne $false -or
        $report.gameplayBehaviorEvidence -cne 'NOT_CAPTURED' -or
        $report.environmentFingerprint -notmatch '^[0-9a-f]{64}$' -or
        $report.comparisons.Count -ne 4) {
        throw 'Optimization report header or required review limits are invalid.'
    }
    if ($report.baseline.renderer -cne $report.candidate.renderer) {
        throw 'Baseline and candidate renderer identities differ.'
    }
    $expectedSceneIds = @('mesh-grid-1', 'mesh-grid-100', 'mesh-grid-500', 'mesh-grid-1000')
    $binaryEntries = @(
        [PSCustomObject]@{ data = $report.baseline; expectedCaptureDirectory = 'baseline' }
        [PSCustomObject]@{ data = $report.candidate; expectedCaptureDirectory = 'candidate' }
    )
    foreach ($entry in $binaryEntries) {
        $binary = $entry.data
        if ($binary.executableSha256 -notmatch '^[0-9a-f]{64}$' -or $binary.scenes.Count -ne 4 -or
            $binary.captureDirectory -cne $entry.expectedCaptureDirectory) {
            throw 'Optimization report is missing a valid executable hash or the four fixed scenes.'
        }
        if ($report.version -ge 2) {
            $provenance = $binary.buildProvenance
            $manifest = $provenance.manifest
            if ($provenance.manifestSha256 -notmatch '^[0-9a-f]{64}$' -or
                $provenance.manifestFileSha256 -notmatch '^[0-9a-f]{64}$' -or
                $manifest.format -cne 'ASTRO_EDITOR_BUILD_PROVENANCE' -or $manifest.version -ne 1 -or
                $manifest.configuration -cne 'Release' -or $manifest.executable.fileName -cne 'astro_editor.exe' -or
                $manifest.executable.sha256 -cne $binary.executableSha256 -or
                $manifest.executable.bytes -le 0 -or $manifest.sourceInputs.count -le 0 -or
                [string]::IsNullOrWhiteSpace($manifest.compiler.id) -or [string]::IsNullOrWhiteSpace($manifest.compiler.version) -or
                $manifest.compiler.metadataSha256 -notmatch '^[0-9a-f]{64}$' -or
                $manifest.sourceInputs.sha256 -notmatch '^[0-9a-f]{64}$' -or
                $manifest.build.cacheSha256 -notmatch '^[0-9a-f]{64}$' -or
                ($manifest.build.rulesSha256 -and $manifest.build.rulesSha256 -notmatch '^[0-9a-f]{64}$') -or
                ($manifest.git.head -and $manifest.git.head -notmatch '^[0-9a-f]{40,64}$') -or
                $manifest.statement -cnotmatch '^Unsigned post-build snapshot') {
                throw 'Optimization report is missing a bounded Release build-source provenance snapshot.'
            }
            $canonicalManifestBytes = [Text.UTF8Encoding]::new($false).GetBytes((ConvertTo-Json -InputObject $manifest -Depth 8) + "`n")
            $canonicalManifestSha256 = [Convert]::ToHexString(
                [Security.Cryptography.SHA256]::HashData($canonicalManifestBytes)).ToLowerInvariant()
            if ($provenance.manifestSha256 -cne $canonicalManifestSha256) {
                throw 'Optimization build provenance does not match its canonical manifest digest.'
            }
            if ($report.version -ge 3 -and $entry.expectedCaptureDirectory -ceq 'candidate' -and
                -not (Test-NativeCandidateBinding $binary.candidateArtifactBinding $provenance $binary.executableSha256)) {
                throw 'Optimization candidate proposal/build-result binding is missing, inconsistent, or tampered.'
            }
            if ($report.version -ge 3 -and $entry.expectedCaptureDirectory -ceq 'baseline' -and
                $binary.Contains('candidateArtifactBinding')) {
                throw 'Candidate artifact binding must be attached only to the candidate executable.'
            }
        }
        $expectedCounts = @(1, 100, 500, 1000)
        for ($index = 0; $index -lt $expectedCounts.Count; ++$index) {
            $scene = $binary.scenes[$index]
            if ($scene.id -cne $expectedSceneIds[$index] -or $scene.meshCount -ne $expectedCounts[$index] -or
                $scene.sampleCount -ne 48 -or $scene.targetWidth -le 0 -or $scene.targetHeight -le 0 -or
                -not $scene.renderContractPassed -or $scene.metrics.mesh_draws_last_frame -ne $scene.meshCount) {
                throw 'Optimization report does not satisfy the fixed-scene measurement contract.'
            }
        }
        if ($binary.captures.Count -notin @(0, 4)) { throw 'Optimization report contains a partial screenshot set.' }
        foreach ($capture in $binary.captures) {
            if ($capture.fileName -notmatch '^[a-z0-9._-]+\.tga$' -or $capture.sha256 -notmatch '^[0-9a-f]{64}$') {
                throw 'Optimization screenshot metadata is invalid.'
            }
            $capturePath = Join-Path (Join-Path (Split-Path -Parent $fullReport) $binary.captureDirectory) $capture.fileName
            if (-not (Test-Within $capturePath (Split-Path -Parent $fullReport))) {
                throw 'Optimization screenshot path escapes its report directory.'
            }
            Assert-NoReparsePoints $capturePath
            if (-not (Test-Path -LiteralPath $capturePath -PathType Leaf) -or
                (Get-FileHash -LiteralPath $capturePath -Algorithm SHA256).Hash.ToLowerInvariant() -cne $capture.sha256) {
                throw 'Optimization screenshot is missing or its SHA-256 does not match the report.'
            }
            $captureBytes = [IO.File]::ReadAllBytes($capturePath)
            if ($captureBytes.Length -lt 18 -or $captureBytes.Length -gt 67108864 -or
                $captureBytes[0] -ne 0 -or $captureBytes[1] -ne 0 -or $captureBytes[2] -ne 2 -or
                $captureBytes[16] -notin @(24, 32) -or ($captureBytes[17] -band 0xc0) -ne 0) {
                throw 'Optimization screenshot is not a bounded uncompressed true-color TGA.'
            }
            $width = [BitConverter]::ToUInt16($captureBytes, 12)
            $height = [BitConverter]::ToUInt16($captureBytes, 14)
            $payloadLength = 18L + ([long]$width * [long]$height * [long]($captureBytes[16] / 8))
            if ($width -ne $capture.width -or $height -ne $capture.height -or
                $captureBytes.Length -ne $capture.bytes -or $payloadLength -ne $captureBytes.LongLength) {
                throw 'Optimization screenshot dimensions or byte count do not match report metadata.'
            }
        }
    }
    for ($index = 0; $index -lt $report.comparisons.Count; ++$index) {
        $comparison = $report.comparisons[$index]
        if ($comparison.id -cne $expectedSceneIds[$index] -or $comparison.sampleCount -ne 48 -or
            -not $comparison.renderContractPassed -or
            $comparison.sceneFingerprint -notmatch '^[0-9a-f]{64}$') {
            throw 'Optimization comparison context is invalid.'
        }
    }
    Write-Output 'Optimization report digest and structure verified; this does not authenticate the producer or measurements.'
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
