#include "astro/ai/VisualImageComparison.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace astro::ai
{
namespace
{
constexpr std::size_t maxImageBytes = 64 * 1024 * 1024;

bool validScreenshotTga(const std::span<const std::uint8_t> bytes) noexcept
{
    constexpr std::size_t headerBytes = 18;
    constexpr std::uint16_t maxDimension = 8192;
    if (bytes.size() < headerBytes || bytes.size() > maxImageBytes
        || bytes[0] != 0 || bytes[1] != 0 || bytes[2] != 2 || (bytes[17] & 0xc0) != 0) return false;
    const auto width = static_cast<std::uint16_t>(bytes[12]
        | (static_cast<std::uint16_t>(bytes[13]) << 8));
    const auto height = static_cast<std::uint16_t>(bytes[14]
        | (static_cast<std::uint16_t>(bytes[15]) << 8));
    const auto bitsPerPixel = bytes[16];
    if (width == 0 || height == 0 || width > maxDimension || height > maxDimension
        || (bitsPerPixel != 24 && bitsPerPixel != 32)) return false;
    const std::size_t bytesPerPixel = bitsPerPixel / 8;
    const auto pixelBytes = static_cast<std::size_t>(width) * height * bytesPerPixel;
    return pixelBytes <= maxImageBytes - headerBytes
        && bytes.size() == headerBytes + pixelBytes;
}
}

core::Result<VisualBaselineComparison> compareGameViewScreenshotTga(
    const std::span<const std::uint8_t> actualTga,
    const std::span<const std::uint8_t> baselineTga,
    const VisualBaselineTolerance tolerance,
    const std::span<const VisualBaselineMaskRect> masks)
{
    if (!validScreenshotTga(actualTga) || !validScreenshotTga(baselineTga))
        return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
            "Visual comparison requires bounded, uncompressed 24/32-bit true-color TGA images"});
    if (!std::isfinite(tolerance.maxDifferentPixelFraction)
        || tolerance.maxDifferentPixelFraction < 0.0 || tolerance.maxDifferentPixelFraction > 1.0)
        return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
            "Visual comparison pixel-fraction tolerance must be between zero and one"});

    const auto width = static_cast<std::uint16_t>(actualTga[12]
        | (static_cast<std::uint16_t>(actualTga[13]) << 8));
    const auto height = static_cast<std::uint16_t>(actualTga[14]
        | (static_cast<std::uint16_t>(actualTga[15]) << 8));
    const auto baselineWidth = static_cast<std::uint16_t>(baselineTga[12]
        | (static_cast<std::uint16_t>(baselineTga[13]) << 8));
    const auto baselineHeight = static_cast<std::uint16_t>(baselineTga[14]
        | (static_cast<std::uint16_t>(baselineTga[15]) << 8));
    if (width != baselineWidth || height != baselineHeight)
        return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
            "Visual baseline dimensions do not match the Game View screenshot"});

    if (masks.size() > 64)
        return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
            "Visual comparison accepts at most 64 dynamic-region masks"});
    for (const auto& mask : masks)
    {
        const auto right = static_cast<std::uint32_t>(mask.x) + mask.width;
        const auto bottom = static_cast<std::uint32_t>(mask.y) + mask.height;
        if (mask.width == 0 || mask.height == 0 || right > width || bottom > height)
            return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
                "Visual mask rectangles must have non-zero size and fit within the screenshot"});
    }
    std::vector<std::uint8_t> includedPixels;
    if (!masks.empty()) includedPixels.assign(static_cast<std::size_t>(width) * height, 1);
    for (const auto& mask : masks)
    {
        const auto bottom = static_cast<std::uint32_t>(mask.y) + mask.height;
        for (std::uint32_t y = mask.y; y < bottom; ++y)
            std::fill_n(includedPixels.data() + static_cast<std::size_t>(y) * width + mask.x,
                mask.width, std::uint8_t{0});
    }

    VisualBaselineComparison result;
    result.width = width;
    result.height = height;
    result.comparedPixels = static_cast<std::uint64_t>(width) * height;
    if (!includedPixels.empty())
    {
        result.comparedPixels = static_cast<std::uint64_t>(
            std::count(includedPixels.begin(), includedPixels.end(), std::uint8_t{1}));
        result.excludedPixels = static_cast<std::uint64_t>(includedPixels.size()) - result.comparedPixels;
    }
    if (result.comparedPixels == 0)
        return core::Result<VisualBaselineComparison>::failure({core::ErrorCode::ValidationError,
            "Visual masks cannot exclude every pixel from comparison"});

    std::uint64_t totalChannelDifference = 0;
    constexpr std::size_t headerBytes = 18;
    const auto actualBytesPerPixel = static_cast<std::size_t>(actualTga[16] / 8);
    const auto baselineBytesPerPixel = static_cast<std::size_t>(baselineTga[16] / 8);
    const bool actualTopOrigin = (actualTga[17] & 0x20) != 0;
    const bool baselineTopOrigin = (baselineTga[17] & 0x20) != 0;
    const bool actualRightOrigin = (actualTga[17] & 0x10) != 0;
    const bool baselineRightOrigin = (baselineTga[17] & 0x10) != 0;
    const bool actualHasAlpha = actualBytesPerPixel == 4 && (actualTga[17] & 0x0f) != 0;
    const bool baselineHasAlpha = baselineBytesPerPixel == 4 && (baselineTga[17] & 0x0f) != 0;
    for (std::uint16_t y = 0; y < height; ++y)
    {
        const auto actualFileY = actualTopOrigin ? static_cast<std::size_t>(y)
            : static_cast<std::size_t>(height - 1 - y);
        const auto baselineFileY = baselineTopOrigin ? static_cast<std::size_t>(y)
            : static_cast<std::size_t>(height - 1 - y);
        const auto* actualRow = actualTga.data() + headerBytes + actualFileY * width * actualBytesPerPixel;
        const auto* baselineRow = baselineTga.data() + headerBytes + baselineFileY * width * baselineBytesPerPixel;
        for (std::uint16_t x = 0; x < width; ++x)
        {
            if (!includedPixels.empty()
                && includedPixels[static_cast<std::size_t>(y) * width + x] == 0) continue;
            const auto actualFileX = actualRightOrigin ? static_cast<std::size_t>(width - 1 - x) : x;
            const auto baselineFileX = baselineRightOrigin ? static_cast<std::size_t>(width - 1 - x) : x;
            const auto* actualPixel = actualRow + actualFileX * actualBytesPerPixel;
            const auto* baselinePixel = baselineRow + baselineFileX * baselineBytesPerPixel;
            bool pixelDiffers = false;
            for (std::size_t channel = 0; channel < 3; ++channel)
            {
                const int actual = actualPixel[channel];
                const int baseline = baselinePixel[channel];
                const auto difference = static_cast<std::uint8_t>(std::abs(actual - baseline));
                result.maxChannelDifference = std::max(result.maxChannelDifference, difference);
                totalChannelDifference += difference;
                pixelDiffers = pixelDiffers || difference > tolerance.perChannel;
            }
            if (actualHasAlpha || baselineHasAlpha)
            {
                const int actualAlpha = actualHasAlpha ? actualPixel[3] : 255;
                const int baselineAlpha = baselineHasAlpha ? baselinePixel[3] : 255;
                const auto difference = static_cast<std::uint8_t>(std::abs(actualAlpha - baselineAlpha));
                result.maxChannelDifference = std::max(result.maxChannelDifference, difference);
                totalChannelDifference += difference;
                pixelDiffers = pixelDiffers || difference > tolerance.perChannel;
            }
            if (pixelDiffers) ++result.differentPixels;
        }
    }
    const std::uint64_t comparedChannels = result.comparedPixels
        * static_cast<std::uint64_t>(3 + ((actualHasAlpha || baselineHasAlpha) ? 1 : 0));
    result.meanAbsoluteChannelDifference = static_cast<double>(totalChannelDifference)
        / static_cast<double>(comparedChannels);
    const auto differentFraction = static_cast<double>(result.differentPixels)
        / static_cast<double>(result.comparedPixels);
    result.passed = differentFraction <= tolerance.maxDifferentPixelFraction;
    return core::Result<VisualBaselineComparison>::success(result);
}

core::Result<std::vector<std::uint8_t>> cropScreenshotTga(
    const std::span<const std::uint8_t> sourceTga, const NormalizedTgaRect rect)
{
    if (!validScreenshotTga(sourceTga)
        || !std::isfinite(rect.x) || !std::isfinite(rect.y)
        || !std::isfinite(rect.width) || !std::isfinite(rect.height)
        || rect.x < 0.0 || rect.y < 0.0 || rect.width <= 0.0 || rect.height <= 0.0
        || rect.x + rect.width > 1.0 || rect.y + rect.height > 1.0)
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "TGA crop requires a bounded image and a finite normalized rectangle within its bounds"});

    constexpr std::size_t headerBytes = 18;
    const auto sourceWidth = static_cast<std::uint16_t>(sourceTga[12]
        | (static_cast<std::uint16_t>(sourceTga[13]) << 8));
    const auto sourceHeight = static_cast<std::uint16_t>(sourceTga[14]
        | (static_cast<std::uint16_t>(sourceTga[15]) << 8));
    const auto bytesPerPixel = static_cast<std::size_t>(sourceTga[16] / 8);
    const auto left = static_cast<std::uint32_t>(std::floor(rect.x * sourceWidth));
    const auto top = static_cast<std::uint32_t>(std::floor(rect.y * sourceHeight));
    const auto right = static_cast<std::uint32_t>(std::ceil((rect.x + rect.width) * sourceWidth));
    const auto bottom = static_cast<std::uint32_t>(std::ceil((rect.y + rect.height) * sourceHeight));
    if (right <= left || bottom <= top || right > sourceWidth || bottom > sourceHeight)
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "TGA crop rectangle resolves to an empty or out-of-bounds pixel region"});

    const auto width = static_cast<std::uint16_t>(right - left);
    const auto height = static_cast<std::uint16_t>(bottom - top);
    const auto cropBytes = static_cast<std::size_t>(width) * height * bytesPerPixel;
    std::vector<std::uint8_t> output(headerBytes + cropBytes, 0);
    output[2] = 2;
    output[12] = static_cast<std::uint8_t>(width & 0xff);
    output[13] = static_cast<std::uint8_t>(width >> 8);
    output[14] = static_cast<std::uint8_t>(height & 0xff);
    output[15] = static_cast<std::uint8_t>(height >> 8);
    output[16] = sourceTga[16];
    output[17] = static_cast<std::uint8_t>(0x20 | (sourceTga[17] & 0x0f));

    const bool topOrigin = (sourceTga[17] & 0x20) != 0;
    const bool rightOrigin = (sourceTga[17] & 0x10) != 0;
    const auto sourceRowBytes = static_cast<std::size_t>(sourceWidth) * bytesPerPixel;
    const auto targetRowBytes = static_cast<std::size_t>(width) * bytesPerPixel;
    for (std::uint32_t y = 0; y < height; ++y)
    {
        const auto logicalY = top + y;
        const auto fileY = topOrigin ? logicalY : sourceHeight - 1 - logicalY;
        for (std::uint32_t x = 0; x < width; ++x)
        {
            const auto logicalX = left + x;
            const auto fileX = rightOrigin ? sourceWidth - 1 - logicalX : logicalX;
            const auto* source = sourceTga.data() + headerBytes
                + static_cast<std::size_t>(fileY) * sourceRowBytes
                + static_cast<std::size_t>(fileX) * bytesPerPixel;
            auto* target = output.data() + headerBytes
                + static_cast<std::size_t>(y) * targetRowBytes
                + static_cast<std::size_t>(x) * bytesPerPixel;
            std::copy_n(source, bytesPerPixel, target);
        }
    }
    return core::Result<std::vector<std::uint8_t>>::success(std::move(output));
}
}
