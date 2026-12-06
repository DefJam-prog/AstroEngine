#include "astro/ai/CodexPlanReviewModel.hpp"

#include <utility>

namespace astro::ai
{
core::Result<void> CodexPlanReviewModel::prepare(const CodexProjectAdapter& adapter,
    const scene::Scene& activeScene, CodexChangePlan plan,
    std::filesystem::path projectIdentity, std::filesystem::path sceneIdentity)
{
    cancel();
    auto preview = adapter.dryRunPlan(activeScene, plan);
    if (!preview) return core::Result<void>::failure(preview.error());

    projectIdentity_ = std::move(projectIdentity);
    sceneIdentity_ = std::move(sceneIdentity);
    pending_.emplace(std::move(preview).value());
    return core::Result<void>::success();
}

core::Result<void> CodexPlanReviewModel::confirmAndApply(const CodexProjectAdapter& adapter,
    scene::Scene& activeScene, const std::filesystem::path& projectIdentity,
    const std::filesystem::path& sceneIdentity)
{
    if (!pending_)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "There is no pending Codex plan preview to confirm"});
    if (projectIdentity != projectIdentity_ || sceneIdentity != sceneIdentity_
        || activeScene.id() != pending_->sceneId)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "Project or Scene changed after Codex plan review; prepare a new preview"});

    auto result = adapter.confirmAndApplyPlan(activeScene, *pending_);
    if (!result) return result;
    cancel();
    projectIdentity_.clear();
    sceneIdentity_.clear();
    return core::Result<void>::success();
}
}
