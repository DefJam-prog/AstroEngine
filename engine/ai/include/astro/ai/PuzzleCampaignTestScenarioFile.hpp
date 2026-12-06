#pragma once

#include "astro/ai/PuzzleCampaignGameTestRunner.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <stop_token>

namespace astro::ai
{
inline constexpr std::size_t maxPuzzleCampaignTestScenarioFileBytes = 64 * 1024;

[[nodiscard]] core::Result<PuzzleCampaignGameTestScenario> parsePuzzleCampaignTestScenario(
    std::string_view text, std::string scenarioId);
[[nodiscard]] core::Result<PuzzleCampaignGameTestScenario> readPuzzleCampaignTestScenario(
    const std::filesystem::path& projectRoot, std::string scenarioId);
[[nodiscard]] core::Result<std::string> serializePuzzleCampaignTestScenario(
    const PuzzleCampaignGameTestScenario& scenario);
[[nodiscard]] core::Result<PuzzleCampaignGameTestReport> runPuzzleCampaignTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId, std::stop_token cancellation = {});
}
