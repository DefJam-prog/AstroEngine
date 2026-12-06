#pragma once

#include "astro/ai/CodexProjectAdapter.hpp"

#include <filesystem>
#include <optional>

namespace astro::ai
{
// Editor-side lifetime and identity guard for a typed multi-step plan preview.
// A caller must display the pending preview and obtain explicit user consent
// before invoking confirmAndApply.
class CodexPlanReviewModel final
{
public:
    [[nodiscard]] core::Result<void> prepare(const CodexProjectAdapter& adapter,
        const scene::Scene& activeScene, CodexChangePlan plan,
        std::filesystem::path projectIdentity, std::filesystem::path sceneIdentity);

    [[nodiscard]] core::Result<void> confirmAndApply(const CodexProjectAdapter& adapter,
        scene::Scene& activeScene, const std::filesystem::path& projectIdentity,
        const std::filesystem::path& sceneIdentity);

    void cancel() noexcept { pending_.reset(); }
    [[nodiscard]] const std::optional<CodexChangePlanPreview>& pending() const noexcept { return pending_; }
    [[nodiscard]] bool hasPending() const noexcept { return pending_.has_value(); }

private:
    std::optional<CodexChangePlanPreview> pending_;
    std::filesystem::path projectIdentity_;
    std::filesystem::path sceneIdentity_;
};
}
