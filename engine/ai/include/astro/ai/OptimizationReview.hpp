#pragma once

#include "astro/ai/VisualImageComparison.hpp"
#include "astro/core/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace astro::ai
{
struct OptimizationMeasurements final
{
    std::optional<double> frameTimeMilliseconds;
    std::optional<std::uint64_t> memoryBytes;
    std::optional<double> assetLoadMilliseconds;
    std::optional<std::uint64_t> buildBytes;
    // Informational legacy scalar. Review acceptance is based on screenshot bytes below.
    std::optional<double> visualDifferencePixels;
    std::optional<std::uint64_t> behaviorFingerprint;
    // Caller-supplied run identity. Review requires matching scene/environment
    // contexts and equal non-zero sample counts before comparing measurements.
    // These labels prevent accidental cross-run comparison; they are not signed.
    std::string sceneFingerprint;
    std::string environmentFingerprint;
    std::size_t sampleCount = 0;
};

struct OptimizationReviewRequest final
{
    std::string scenarioId;
    std::string proposal;
    // SHA-256 identities supplied by the caller for the binaries used to
    // collect the respective measurements. These prevent accidental self-pairs
    // but do not authenticate the binaries or the measurements.
    std::string baselineExecutableSha256;
    std::string candidateExecutableSha256;
    OptimizationMeasurements baseline;
    OptimizationMeasurements candidate;
    // Maximum differing pixels after per-channel tolerance and declared masks.
    double allowedVisualDifferencePixels = 0.0;
    std::uint8_t visualPerChannelTolerance = 8;
    // Review acceptance requires both bounded TGA captures; the legacy scalar
    // visualDifferencePixels fields above are retained for reporting only.
    std::vector<std::uint8_t> baselineScreenshotTga;
    std::vector<std::uint8_t> candidateScreenshotTga;
    std::vector<VisualBaselineMaskRect> visualMasks;
};

struct OptimizationReviewResult final
{
    bool accepted = false;
    bool measurementContextsMatch = false;
    bool visualWithinTolerance = false;
    bool behaviorPreserved = false;
    bool performanceImproved = false;
    std::uint64_t visualDifferentPixels = 0;
    std::uint64_t visualComparedPixels = 0;
    std::uint64_t visualExcludedPixels = 0;
    std::string diagnostic;
};

struct OptimizationProfile final
{
    std::string scenarioId;
    std::size_t sampleCount = 0;
    std::optional<double> meshPrepareP95Milliseconds;
    std::optional<double> meshSubmitP95Milliseconds;
};

enum class OptimizationFocus : std::uint8_t
{
    MeasureMore,
    MeshPreparation,
    DrawSubmission,
    Balanced
};

struct OptimizationSuggestion final
{
    OptimizationFocus focus = OptimizationFocus::MeasureMore;
    std::string evidence;
    std::string nextMeasurement;
    bool appliesChanges = false;
};

// Produces a deterministic diagnostic hypothesis from actual benchmark samples.
// It does not infer a fix, modify assets/code, or establish a target budget.
[[nodiscard]] core::Result<OptimizationSuggestion> suggestOptimizationFocus(
    const OptimizationProfile& profile);

// Accepts only evidence-backed proposals with unchanged behavior/visuals and
// an improvement in at least one comparable measured performance metric.
[[nodiscard]] core::Result<OptimizationReviewResult> reviewOptimizationEvidence(
    const OptimizationReviewRequest& request);
}
