#include "astro/ai/OptimizationReview.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace astro::ai
{
namespace
{
bool validFingerprint(const std::string& value) noexcept
{
    return !value.empty() && value.size() <= 128
        && std::all_of(value.begin(), value.end(), [](const unsigned char character) {
            return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
                || (character >= '0' && character <= '9') || character == '-' || character == '_' || character == '.';
        });
}

bool validSha256(const std::string& value) noexcept
{
    return value.size() == 64
        && std::all_of(value.begin(), value.end(), [](const unsigned char character) {
            return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f')
                || (character >= 'A' && character <= 'F');
        });
}

bool validMeasuredValue(const std::optional<double>& value) noexcept
{
    return !value || (std::isfinite(*value) && *value >= 0.0);
}

void consider(const std::optional<double>& before, const std::optional<double>& after,
    bool& comparable, bool& improved, bool& regressed) noexcept
{
    if (!before || !after) return;
    comparable = true;
    improved = improved || *after < *before;
    regressed = regressed || *after > *before;
}

void consider(const std::optional<std::uint64_t>& before, const std::optional<std::uint64_t>& after,
    bool& comparable, bool& improved, bool& regressed) noexcept
{
    if (!before || !after) return;
    comparable = true;
    improved = improved || *after < *before;
    regressed = regressed || *after > *before;
}
}

core::Result<OptimizationSuggestion> suggestOptimizationFocus(const OptimizationProfile& profile)
{
    if (profile.scenarioId.empty() || profile.scenarioId.size() > 128
        || profile.sampleCount > 1000000
        || (profile.meshPrepareP95Milliseconds
            && (!std::isfinite(*profile.meshPrepareP95Milliseconds) || *profile.meshPrepareP95Milliseconds < 0.0))
        || (profile.meshSubmitP95Milliseconds
            && (!std::isfinite(*profile.meshSubmitP95Milliseconds) || *profile.meshSubmitP95Milliseconds < 0.0)))
        return core::Result<OptimizationSuggestion>::failure({core::ErrorCode::ValidationError,
            "Optimization profile has invalid identity, sample count or timing values"});

    OptimizationSuggestion suggestion;
    if (profile.sampleCount == 0 || !profile.meshPrepareP95Milliseconds || !profile.meshSubmitP95Milliseconds)
    {
        suggestion.focus = OptimizationFocus::MeasureMore;
        suggestion.evidence = "The profile does not contain both preparation and submission p95 timings.";
        suggestion.nextMeasurement = "Run the same fixed scene in Release and collect both p95 timings.";
        return core::Result<OptimizationSuggestion>::success(std::move(suggestion));
    }

    const auto preparation = *profile.meshPrepareP95Milliseconds;
    const auto submission = *profile.meshSubmitP95Milliseconds;
    if (preparation > submission)
    {
        suggestion.focus = OptimizationFocus::MeshPreparation;
        suggestion.evidence = "Mesh preparation p95 is " + std::to_string(preparation)
            + " ms; submission p95 is " + std::to_string(submission) + " ms across "
            + std::to_string(profile.sampleCount) + " samples.";
        suggestion.nextMeasurement = "Profile preparation allocations and per-entity geometry work; compare a candidate on the identical scene.";
    }
    else if (submission > preparation)
    {
        suggestion.focus = OptimizationFocus::DrawSubmission;
        suggestion.evidence = "Mesh submission p95 is " + std::to_string(submission)
            + " ms; preparation p95 is " + std::to_string(preparation) + " ms across "
            + std::to_string(profile.sampleCount) + " samples.";
        suggestion.nextMeasurement = "Profile draw-call and driver submission cost; evaluate batching only with the same scene and visual/behavior checks.";
    }
    else
    {
        suggestion.focus = OptimizationFocus::Balanced;
        suggestion.evidence = "Mesh preparation and submission p95 timings are equal at "
            + std::to_string(preparation) + " ms across " + std::to_string(profile.sampleCount) + " samples.";
        suggestion.nextMeasurement = "Collect per-stage CPU and memory data before choosing a code or asset change.";
    }
    return core::Result<OptimizationSuggestion>::success(std::move(suggestion));
}

core::Result<OptimizationReviewResult> reviewOptimizationEvidence(const OptimizationReviewRequest& request)
{
    if (request.scenarioId.empty() || request.scenarioId.size() > 128
        || request.proposal.empty() || request.proposal.size() > 2048)
        return core::Result<OptimizationReviewResult>::failure({core::ErrorCode::ValidationError,
            "Optimization review requires a bounded scenario ID and proposal description"});
    if (!validSha256(request.baselineExecutableSha256) || !validSha256(request.candidateExecutableSha256)
        || request.baselineExecutableSha256 == request.candidateExecutableSha256)
        return core::Result<OptimizationReviewResult>::failure({core::ErrorCode::ValidationError,
            "Optimization review requires valid, distinct baseline and candidate executable SHA-256 values"});
    if (!std::isfinite(request.allowedVisualDifferencePixels) || request.allowedVisualDifferencePixels < 0.0
        || !validMeasuredValue(request.baseline.frameTimeMilliseconds)
        || !validMeasuredValue(request.candidate.frameTimeMilliseconds)
        || !validMeasuredValue(request.baseline.assetLoadMilliseconds)
        || !validMeasuredValue(request.candidate.assetLoadMilliseconds)
        || !validMeasuredValue(request.baseline.visualDifferencePixels)
        || !validMeasuredValue(request.candidate.visualDifferencePixels))
        return core::Result<OptimizationReviewResult>::failure({core::ErrorCode::ValidationError,
            "Optimization measurements must be finite and non-negative"});

    OptimizationReviewResult result;
    const bool contextsMatch = validFingerprint(request.baseline.sceneFingerprint)
        && validFingerprint(request.candidate.sceneFingerprint)
        && validFingerprint(request.baseline.environmentFingerprint)
        && validFingerprint(request.candidate.environmentFingerprint)
        && request.baseline.sceneFingerprint == request.candidate.sceneFingerprint
        && request.baseline.environmentFingerprint == request.candidate.environmentFingerprint
        && request.baseline.sampleCount != 0
        && request.baseline.sampleCount <= 1'000'000
        && request.baseline.sampleCount == request.candidate.sampleCount;
    result.measurementContextsMatch = contextsMatch;
    if (!contextsMatch)
    {
        result.diagnostic = "baseline and candidate require matching scene/environment fingerprints and equal non-zero sample counts";
        return core::Result<OptimizationReviewResult>::success(std::move(result));
    }

    bool comparable = false;
    bool improved = false;
    bool regressed = false;
    consider(request.baseline.frameTimeMilliseconds, request.candidate.frameTimeMilliseconds,
        comparable, improved, regressed);
    consider(request.baseline.memoryBytes, request.candidate.memoryBytes, comparable, improved, regressed);
    consider(request.baseline.assetLoadMilliseconds, request.candidate.assetLoadMilliseconds,
        comparable, improved, regressed);
    consider(request.baseline.buildBytes, request.candidate.buildBytes, comparable, improved, regressed);
    result.performanceImproved = comparable && improved && !regressed;

    if (!request.baselineScreenshotTga.empty() || !request.candidateScreenshotTga.empty())
    {
        auto visualComparison = compareGameViewScreenshotTga(request.candidateScreenshotTga,
            request.baselineScreenshotTga,
            {request.visualPerChannelTolerance, 1.0}, request.visualMasks);
        if (visualComparison)
        {
            result.visualDifferentPixels = visualComparison.value().differentPixels;
            result.visualComparedPixels = visualComparison.value().comparedPixels;
            result.visualExcludedPixels = visualComparison.value().excludedPixels;
            result.visualWithinTolerance = static_cast<double>(result.visualDifferentPixels)
                <= request.allowedVisualDifferencePixels;
        }
        else result.diagnostic = "visual image evidence is invalid: " + visualComparison.error().message;
    }
    result.behaviorPreserved = request.baseline.behaviorFingerprint.has_value()
        && request.candidate.behaviorFingerprint == request.baseline.behaviorFingerprint;
    result.accepted = result.performanceImproved && result.visualWithinTolerance && result.behaviorPreserved;

    if (result.diagnostic.empty())
    {
        if (!comparable) result.diagnostic = "no comparable performance measurements";
        else if (!result.performanceImproved) result.diagnostic = regressed
            ? "one or more measured performance metrics regressed or no metric improved"
            : "no measured performance metric improved";
        else if (!result.visualWithinTolerance) result.diagnostic = request.baselineScreenshotTga.empty()
            || request.candidateScreenshotTga.empty()
            ? "baseline and candidate screenshots are required for visual review"
            : "visual pixel differences exceed the explicit tolerance";
        else if (!result.behaviorPreserved) result.diagnostic = "behavior fingerprint is missing or changed";
        else result.diagnostic = "evidence accepted; proposal was not applied";
    }
    return core::Result<OptimizationReviewResult>::success(std::move(result));
}
}
