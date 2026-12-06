#include "astro/ai/OptimizationReview.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

std::vector<std::uint8_t> tga2x1(const std::array<std::uint8_t, 8>& pixels)
{
    std::vector<std::uint8_t> image(18 + pixels.size(), 0);
    image[2] = 2;
    image[12] = 2;
    image[14] = 1;
    image[16] = 32;
    image[17] = 0x28;
    std::copy(pixels.begin(), pixels.end(), image.begin() + 18);
    return image;
}
}

int main()
{
    using namespace astro::ai;
    const std::array<std::uint8_t, 8> matchingPixels{0, 0, 0, 255, 0, 0, 0, 255};
    const auto baselineImage = tga2x1(matchingPixels);
    const auto matchingCandidateImage = tga2x1(matchingPixels);
    OptimizationReviewRequest request;
    request.scenarioId = "dense-scene-release";
    request.proposal = "Reduce redundant scene packet preparation";
    request.baselineExecutableSha256 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    request.candidateExecutableSha256 = "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
    request.baseline.frameTimeMilliseconds = 16.0;
    request.candidate.frameTimeMilliseconds = 12.5;
    request.baseline.memoryBytes = 1024;
    request.candidate.memoryBytes = 1024;
    request.baseline.visualDifferencePixels = 0.0;
    request.candidate.visualDifferencePixels = 0.0;
    request.baseline.behaviorFingerprint = 0xabc;
    request.candidate.behaviorFingerprint = 0xabc;
    request.baseline.sceneFingerprint = "mesh-grid-500-v1";
    request.candidate.sceneFingerprint = "mesh-grid-500-v1";
    request.baseline.environmentFingerprint = "windows-x64-d3d11-2560x1440-vsync";
    request.candidate.environmentFingerprint = "windows-x64-d3d11-2560x1440-vsync";
    request.baseline.sampleCount = 48;
    request.candidate.sampleCount = 48;
    request.baselineScreenshotTga = baselineImage;
    request.candidateScreenshotTga = matchingCandidateImage;

    auto accepted = reviewOptimizationEvidence(request);
    check(accepted && accepted.value().accepted && accepted.value().measurementContextsMatch && accepted.value().performanceImproved
        && accepted.value().visualWithinTolerance && accepted.value().behaviorPreserved,
        "accept an evidence-backed improvement with a matching scene/environment, sample set, behavior and image");

    auto sameExecutable = request;
    sameExecutable.candidateExecutableSha256 = sameExecutable.baselineExecutableSha256;
    check(!reviewOptimizationEvidence(sameExecutable), "reject optimization evidence attributed to the same executable");
    auto missingExecutableHash = request;
    missingExecutableHash.baselineExecutableSha256.clear();
    check(!reviewOptimizationEvidence(missingExecutableHash), "reject optimization evidence without a baseline executable hash");
    auto malformedExecutableHash = request;
    malformedExecutableHash.candidateExecutableSha256[17] = 'g';
    check(!reviewOptimizationEvidence(malformedExecutableHash), "reject malformed executable SHA-256 values");

    auto mismatchedScene = request;
    mismatchedScene.candidate.sceneFingerprint = "mesh-grid-100-v1";
    const auto rejectedScenePair = reviewOptimizationEvidence(mismatchedScene);
    check(rejectedScenePair && !rejectedScenePair.value().accepted
            && !rejectedScenePair.value().measurementContextsMatch,
        "reject measurements from different benchmark scenes");
    auto mismatchedEnvironment = request;
    mismatchedEnvironment.candidate.environmentFingerprint = "windows-x64-vulkan-2560x1440-vsync";
    const auto rejectedEnvironmentPair = reviewOptimizationEvidence(mismatchedEnvironment);
    check(rejectedEnvironmentPair && !rejectedEnvironmentPair.value().accepted
            && !rejectedEnvironmentPair.value().measurementContextsMatch,
        "reject measurements from different renderer environments");
    auto mismatchedSamples = request;
    mismatchedSamples.candidate.sampleCount = 47;
    const auto rejectedSamplePair = reviewOptimizationEvidence(mismatchedSamples);
    check(rejectedSamplePair && !rejectedSamplePair.value().accepted
            && !rejectedSamplePair.value().measurementContextsMatch,
        "reject unequal baseline and candidate sample counts");
    auto missingContext = request;
    missingContext.candidate.environmentFingerprint.clear();
    const auto rejectedMissingContext = reviewOptimizationEvidence(missingContext);
    check(rejectedMissingContext && !rejectedMissingContext.value().accepted
            && !rejectedMissingContext.value().measurementContextsMatch,
        "reject measurements with missing run context");
    auto invalidFingerprint = request;
    invalidFingerprint.baseline.sceneFingerprint = "scene fingerprint with spaces";
    invalidFingerprint.candidate.sceneFingerprint = "scene fingerprint with spaces";
    const auto rejectedInvalidFingerprint = reviewOptimizationEvidence(invalidFingerprint);
    check(rejectedInvalidFingerprint && !rejectedInvalidFingerprint.value().accepted
            && !rejectedInvalidFingerprint.value().measurementContextsMatch,
        "reject fingerprints outside the bounded identifier format");
    auto zeroSamples = request;
    zeroSamples.baseline.sampleCount = 0;
    zeroSamples.candidate.sampleCount = 0;
    const auto rejectedZeroSamples = reviewOptimizationEvidence(zeroSamples);
    check(rejectedZeroSamples && !rejectedZeroSamples.value().accepted
            && !rejectedZeroSamples.value().measurementContextsMatch,
        "reject a measurement pair with no samples");
    auto excessiveSamples = request;
    excessiveSamples.baseline.sampleCount = 1'000'001;
    excessiveSamples.candidate.sampleCount = 1'000'001;
    const auto rejectedExcessiveSamples = reviewOptimizationEvidence(excessiveSamples);
    check(rejectedExcessiveSamples && !rejectedExcessiveSamples.value().accepted
            && !rejectedExcessiveSamples.value().measurementContextsMatch,
        "reject an out-of-range sample count");

    request.candidate.behaviorFingerprint = 0xdef;
    auto behaviorChanged = reviewOptimizationEvidence(request);
    check(behaviorChanged && !behaviorChanged.value().accepted && !behaviorChanged.value().behaviorPreserved,
        "reject a performance win that changes the behavior fingerprint");

    request.candidate.behaviorFingerprint = request.baseline.behaviorFingerprint;
    auto changedPixels = matchingPixels;
    changedPixels[0] = 255;
    request.candidateScreenshotTga = tga2x1(changedPixels);
    request.allowedVisualDifferencePixels = 0.0;
    auto visualChanged = reviewOptimizationEvidence(request);
    check(visualChanged && !visualChanged.value().accepted && !visualChanged.value().visualWithinTolerance
            && visualChanged.value().visualDifferentPixels == 1,
        "compare real candidate pixels and reject image differences above the explicit tolerance");

    request.allowedVisualDifferencePixels = 0.0;
    request.visualMasks = {{0, 0, 1, 1}};
    const auto maskedVisual = reviewOptimizationEvidence(request);
    check(maskedVisual && maskedVisual.value().visualWithinTolerance
            && maskedVisual.value().visualDifferentPixels == 0
            && maskedVisual.value().visualComparedPixels == 1
            && maskedVisual.value().visualExcludedPixels == 1,
        "apply a declared dynamic-region mask to baseline/candidate visual review");
    request.visualMasks.clear();

    request.candidate.memoryBytes = 2048;
    auto regressedMetric = reviewOptimizationEvidence(request);
    check(regressedMetric && !regressedMetric.value().accepted && !regressedMetric.value().performanceImproved,
        "reject a proposal when a measured performance metric regresses");

    request.candidate.memoryBytes = request.baseline.memoryBytes;
    request.baseline.frameTimeMilliseconds.reset();
    request.candidate.frameTimeMilliseconds.reset();
    auto noEvidence = reviewOptimizationEvidence(request);
    check(noEvidence && !noEvidence.value().accepted && !noEvidence.value().performanceImproved,
        "reject proposals without comparable performance measurements");

    request.baseline.frameTimeMilliseconds = -1.0;
    check(!reviewOptimizationEvidence(request), "reject negative performance measurements");
    request.baseline.frameTimeMilliseconds = 16.0;
    request.baselineScreenshotTga.clear();
    request.candidateScreenshotTga.clear();
    const auto missingVisualEvidence = reviewOptimizationEvidence(request);
    check(missingVisualEvidence && !missingVisualEvidence.value().accepted
            && !missingVisualEvidence.value().visualWithinTolerance,
        "do not accept optimization using only caller-supplied visual-difference numbers");

    OptimizationProfile profile{"mesh-grid-500", 48, 1.8, 0.9};
    const auto preparationFocus = suggestOptimizationFocus(profile);
    check(preparationFocus && preparationFocus.value().focus == OptimizationFocus::MeshPreparation
        && !preparationFocus.value().appliesChanges
        && preparationFocus.value().evidence.find("48 samples") != std::string::npos,
        "recommend profiling geometry preparation when its measured p95 dominates");
    profile.meshPrepareP95Milliseconds = 0.7;
    profile.meshSubmitP95Milliseconds = 1.4;
    const auto submissionFocus = suggestOptimizationFocus(profile);
    check(submissionFocus && submissionFocus.value().focus == OptimizationFocus::DrawSubmission
        && !submissionFocus.value().appliesChanges,
        "recommend draw submission profiling when its measured p95 dominates");
    profile.meshPrepareP95Milliseconds = 1.0;
    profile.meshSubmitP95Milliseconds = 1.0;
    const auto balancedFocus = suggestOptimizationFocus(profile);
    check(balancedFocus && balancedFocus.value().focus == OptimizationFocus::Balanced,
        "avoid picking a bottleneck when measured p95 values are equal");
    profile.meshSubmitP95Milliseconds.reset();
    const auto missingFocus = suggestOptimizationFocus(profile);
    check(missingFocus && missingFocus.value().focus == OptimizationFocus::MeasureMore,
        "request complete measurements when one stage timing is absent");
    profile.meshPrepareP95Milliseconds = std::numeric_limits<double>::quiet_NaN();
    check(!suggestOptimizationFocus(profile), "reject non-finite profile timing values");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Optimization review checks passed\n";
    return EXIT_SUCCESS;
}
