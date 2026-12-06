#pragma once

#include "astro/core/Result.hpp"
#include "astro/runtime/PuzzleGame.hpp"

#include <cstdint>
#include <string>
#include <stop_token>
#include <vector>

namespace astro::ai
{
struct PuzzleSaveLoadTestReport final
{
    std::string scenarioId;
    bool passed = false;
    bool mutationWasDistinct = false;
    std::uint64_t savedStateFingerprint = 0;
    std::uint64_t loadedStateFingerprint = 0;
    std::vector<std::string> log;
    // Transient exact state restored by the real SaveStore adapter; not persisted in evidence.
    std::optional<runtime::PuzzleSnapshot> loadedPuzzleSnapshot;
};

// Exercises the real SaveStore/Puzzle adapter in a newly-created OS temp folder.
// No project/user save directory or existing slot is accepted by this API.
[[nodiscard]] core::Result<PuzzleSaveLoadTestReport> runPuzzleSaveLoadTest(
    std::string scenarioId, const runtime::PuzzleGame& sourceGame, std::stop_token cancellation = {});
}
