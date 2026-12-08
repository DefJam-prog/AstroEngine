#include "EditorUiScalePolicy.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace astro::editor
{
float EditorUiScalePolicy::normalizeScale(const float displayScale) noexcept
{
    return std::isfinite(displayScale) && displayScale > 0.0f
        ? std::clamp(displayScale, 1.0f, 4.0f) : 1.0f;
}

bool EditorUiScalePolicy::parseTestScaleOverride(const std::string_view text, float& scale) noexcept
{
    if (text.empty()) return false;
    float parsed = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (error != std::errc{} || end != text.data() + text.size()
        || !std::isfinite(parsed) || parsed < 1.0f || parsed > 4.0f)
        return false;
    scale = parsed;
    return true;
}

EditorUiScalePolicy::EditorUiScalePolicy(const ImGuiStyle& baseStyle) noexcept
    : baseStyle_(baseStyle)
{
}

bool EditorUiScalePolicy::apply(const float displayScale, ImGuiStyle& style) noexcept
{
    const auto validScale = normalizeScale(displayScale);
    if (std::abs(validScale - appliedScale_) < 0.001f) return false;

    style = baseStyle_;
    style.ScaleAllSizes(validScale);
    style.FontScaleMain = validScale;
    appliedScale_ = validScale;
    return true;
}
}
