#pragma once

#include "astro/ai/GameTestRunner.hpp"
#include "astro/core/Result.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <stop_token>
#include <vector>

namespace astro::ai
{
struct PuzzleCampaignTestVisit final
{
    std::string levelId;
    std::vector<PuzzleTestAction> actions;
    std::optional<std::uint64_t> expectedFinalScore;
    std::optional<std::uint64_t> expectedFinalFingerprint;
    // Empty means that this visit must complete the campaign through the authored END rule.
    std::optional<std::string> expectedNextLevelId;
};

struct PuzzleCampaignGameTestScenario final
{
    std::string id;
    std::string campaignId;
    std::vector<PuzzleCampaignTestVisit> visits;
};

struct PuzzleCampaignTestVisitReport final
{
    std::string levelId;
    std::vector<PuzzleGameTestStepResult> steps;
    std::uint64_t finalScore = 0;
    std::uint64_t finalFingerprint = 0;
    std::optional<std::string> nextLevelId;
    bool passed = false;
    std::string diagnostic;
    // Exact deterministic board state after this visit's actions and before transition.
    // Appended to preserve the existing aggregate-initialization field order.
    std::optional<runtime::PuzzleSnapshot> finalSnapshot;
};

struct PuzzleCampaignGameTestReport final
{
    std::string scenarioId;
    bool passed = false;
    bool deterministicReplayMatches = false;
    bool campaignEnded = false;
    std::vector<PuzzleCampaignTestVisitReport> visits;
    std::vector<std::string> log;
};

inline constexpr std::size_t maxPuzzleCampaignGameTestVisits = 256;

// Replays a bounded authored campaign through PuzzleCampaignSession, twice, without writing project data.
[[nodiscard]] core::Result<PuzzleCampaignGameTestReport> runPuzzleCampaignGameTest(
    const std::filesystem::path& projectRoot, const PuzzleCampaignGameTestScenario& scenario,
    std::stop_token cancellation = {});
}
