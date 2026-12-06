#pragma once

#include "astro/core/Result.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace astro::ai
{
struct VisualBaselineTolerance final
{
    std::uint8_t perChannel = 8;
    double maxDifferentPixelFraction = 0.005;
};

// Rectangles use normalized top-left Game View pixel coordinates.
struct VisualBaselineMaskRect final
{
    std::uint16_t x = 0;
    std::uint16_t y = 0;
    std::uint16_t width = 0;
    std::uint16_t height = 0;
};

struct VisualBaselineComparison final
{
    bool passed = false;
    std::uint16_t width = 0;
    std::uint16_t height = 0;
    std::uint64_t differentPixels = 0;
    std::uint64_t comparedPixels = 0;
    std::uint64_t excludedPixels = 0;
    std::uint8_t maxChannelDifference = 0;
    double meanAbsoluteChannelDifference = 0.0;
};

// A normalized top-left crop rectangle. Coordinates must be finite and fit in [0,1].
struct NormalizedTgaRect final
{
    double x = 0.0;
    double y = 0.0;
    double width = 1.0;
    double height = 1.0;
};

// Compares bounded uncompressed true-color TGA images after normalizing origin.
[[nodiscard]] core::Result<VisualBaselineComparison> compareGameViewScreenshotTga(
    std::span<const std::uint8_t> actualTga, std::span<const std::uint8_t> baselineTga,
    VisualBaselineTolerance tolerance = {},
    std::span<const VisualBaselineMaskRect> masks = {});

// Extracts a normalized rectangle from a bounded TGA into a top-left-origin TGA.
[[nodiscard]] core::Result<std::vector<std::uint8_t>> cropScreenshotTga(
    std::span<const std::uint8_t> sourceTga, NormalizedTgaRect rect);
}
