#pragma once

#include "astro/ai/GameTestRunner.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <stop_token>

namespace astro::ai
{
inline constexpr std::size_t maxPhysicsTestScenarioFileBytes = 64 * 1024;
inline constexpr std::size_t maxPhysicsTestScenarioEvents = 4096;

[[nodiscard]] core::Result<PhysicsGameTestScenario> parsePhysicsGameTestScenario(
    std::string_view text, std::string scenarioId, const scene::Scene& authoringScene);
[[nodiscard]] core::Result<PhysicsGameTestScenario> readPhysicsGameTestScenario(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene);
[[nodiscard]] core::Result<std::string> serializePhysicsGameTestScenario(
    const PhysicsGameTestScenario& scenario, const scene::Scene& authoringScene);
[[nodiscard]] core::Result<PhysicsGameTestReport> runPhysicsGameTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene, std::stop_token cancellation = {});
}
