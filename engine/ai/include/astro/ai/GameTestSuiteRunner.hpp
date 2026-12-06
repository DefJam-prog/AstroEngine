#pragma once

#include "astro/core/Result.hpp"
#include "astro/runtime/PuzzleGame.hpp"
#include "astro/scene/Scene.hpp"
#include "astro/ai/VisualImageComparison.hpp"
#include "astro/ai/GameTestRunner.hpp"
#include "astro/ai/RuntimeFrameTestRunner.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <array>
#include <stop_token>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace astro::ai
{
inline constexpr std::size_t maxGameTestSuiteFileBytes = 16 * 1024;
inline constexpr std::size_t maxGameTestSuiteCases = 32;
inline constexpr std::size_t maxGameTestSuiteDiagnosticBytes = 4096;

enum class GameTestSuiteCaseKind : std::uint8_t { Puzzle, Campaign, Physics, RuntimeInput, PuzzleSave, CSharp };

struct CSharpGameTestScenario final
{
    std::string id;
    std::uint64_t scriptAssetId{};
    std::uint64_t entityId{};
    std::uint32_t fixedSteps{};
    std::array<double, 3> expectedPosition{};
    double tolerance{};
};

struct CSharpGameTestExecution final
{
    std::array<double, 3> position{};
    bool appContainer{};
    bool jobObject{};
    std::vector<std::string> log;
};

struct CSharpGameTestVisualState final
{
    scene::EntityId entity = 0;
    scene::Vec3 startPosition{};
    scene::Vec3 finalPosition{};
};

using CSharpGameTestExecutor = std::function<core::Result<CSharpGameTestExecution>(
    const CSharpGameTestScenario&, const scene::Scene&, std::stop_token)>;

struct GameTestSuiteCase final
{
    GameTestSuiteCaseKind kind = GameTestSuiteCaseKind::Puzzle;
    std::string scenarioId;
};

struct GameTestSuiteDefinition final
{
    std::string id;
    std::vector<GameTestSuiteCase> cases;
};

struct GameTestSuiteCaseReport final
{
    GameTestSuiteCaseKind kind = GameTestSuiteCaseKind::Puzzle;
    std::string scenarioId;
    bool passed = false;
    bool deterministicReplayChecked = true;
    bool deterministicReplayMatches = false;
    std::string summary;
    std::string diagnostic;
    // Present only for providers that can supply bounded, deterministic render state.
    // This transient snapshot is not part of the persisted report format.
    std::optional<runtime::PuzzleSnapshot> puzzleVisualState;
    // Per-case visual results are serialized in suite/evidence format version 2 when present.
    bool visualCompared = false;
    bool visualPassed = false;
    std::uint64_t visualDifferentPixels = 0;
    std::uint64_t visualComparedPixels = 0;
    std::uint8_t visualMaxChannelDifference = 0;
    std::string visualDiagnostic;
    std::vector<PhysicsGameTestVisualBody> physicsVisualBodies;
    std::vector<RuntimeInputTestFrameResult> inputVisualFrames;
    std::optional<CSharpGameTestVisualState> csharpVisualState;
};

inline constexpr std::size_t maxGameTestVisualInputFrames = 128;
inline constexpr std::size_t maxGameTestVisualInputActions = 32;

struct GameTestSuiteReport final
{
    std::string suiteId;
    bool passed = false;
    std::size_t passedCases = 0;
    std::size_t failedCases = 0;
    std::vector<GameTestSuiteCaseReport> cases;
    std::vector<std::string> log;
};

// Strict ASCII manifest. CASE records refer only to the existing bounded project-local
// registered bounded providers; they cannot contain code or arbitrary paths.
[[nodiscard]] core::Result<GameTestSuiteDefinition> parseGameTestSuite(
    std::string_view text, std::string suiteId);
[[nodiscard]] core::Result<std::string> serializeGameTestSuite(
    const GameTestSuiteDefinition& suite);
[[nodiscard]] core::Result<GameTestSuiteDefinition> readGameTestSuite(
    const std::filesystem::path& projectRoot, std::string suiteId);
[[nodiscard]] core::Result<CSharpGameTestScenario> readCSharpGameTestScenario(
    const std::filesystem::path& projectRoot, std::string_view scenarioId);

// Runs each listed scenario in order and continues after ordinary test failures so the
// report contains the complete regression summary. Cancellation stops between cases and
// is also forwarded to each existing bounded provider.
[[nodiscard]] core::Result<GameTestSuiteReport> runGameTestSuiteFromProject(
    const std::filesystem::path& projectRoot, std::string suiteId,
    const scene::Scene& activeScene, std::stop_token cancellation = {},
    CSharpGameTestExecutor csharpExecutor = {});
// Attach one real visual comparison to a renderable case and recompute suite totals.
// Only cases with an actual deterministic renderer input snapshot are eligible.
[[nodiscard]] core::Result<void> recordGameTestSuiteCaseVisualResult(
    GameTestSuiteReport& report, std::size_t caseIndex,
    const std::optional<VisualBaselineComparison>& comparison, std::string_view diagnostic);
[[nodiscard]] core::Result<std::string> serializeGameTestSuiteReport(
    const GameTestSuiteReport& report);
}
