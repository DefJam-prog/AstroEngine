#pragma once

#include "astro/ai/GameTestRunner.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <stop_token>

namespace astro::ai
{
inline constexpr std::size_t maxPuzzleTestScenarioFileBytes = 64 * 1024;

// Parses the strict ASTRO_PUZZLE_TEST text format and binds a caller-provided level.
[[nodiscard]] core::Result<PuzzleGameTestScenario> parsePuzzleTestScenario(
    std::string_view text, std::string scenarioId, runtime::PuzzleLevelDefinition level);

// Reads only Tests/AI/<scenarioId>.astro-puzzle-test and its referenced project Puzzle level.
[[nodiscard]] core::Result<PuzzleGameTestScenario> readPuzzleTestScenario(
    const std::filesystem::path& projectRoot, std::string scenarioId);

// Reads an allowlisted project scenario and executes it through the deterministic Puzzle runner.
[[nodiscard]] core::Result<PuzzleGameTestReport> runPuzzleTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId, std::stop_token cancellation = {});

// Produces the canonical text format without writing project files.
[[nodiscard]] core::Result<std::string> serializePuzzleTestScenario(
    const PuzzleGameTestScenario& scenario);
}
