#pragma once

#include "astro/runtime/PuzzleGame.hpp"
#include "astro/core/Result.hpp"
#include "astro/runtime/Physics2D.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace astro::ai
{
struct PuzzleTestAction final
{
    runtime::GridPosition first{};
    runtime::GridPosition second{};
    std::optional<bool> expectedAccepted;
    std::optional<std::uint64_t> expectedScore;
};

// Typed, bounded scenario data. No scripts, shell commands, or file paths are executed.
struct PuzzleGameTestScenario final
{
    std::string id;
    runtime::PuzzleLevelDefinition level;
    std::vector<PuzzleTestAction> actions;
    std::optional<std::uint64_t> expectedFinalScore;
    std::optional<std::uint64_t> expectedFinalFingerprint;
};

struct PuzzleGameTestStepResult final
{
    std::size_t index = 0;
    runtime::GridPosition first{};
    runtime::GridPosition second{};
    bool accepted = false;
    std::uint64_t score = 0;
    bool passed = true;
    std::string diagnostic;
};

struct PuzzleGameTestReport final
{
    std::string scenarioId;
    bool passed = false;
    bool deterministicReplayMatches = false;
    std::size_t actionsCompleted = 0;
    std::uint64_t initialFingerprint = 0;
    std::uint64_t finalFingerprint = 0;
    std::uint64_t finalScore = 0;
    // Transient deterministic game state for case-specific Editor visualization.
    // Evidence serialization intentionally stores fingerprints/metrics, not this snapshot.
    std::optional<runtime::PuzzleSnapshot> finalSnapshot;
    std::vector<PuzzleGameTestStepResult> steps;
    std::vector<std::string> log;
};

inline constexpr std::size_t maxPuzzleGameTestActions = 4096;
inline constexpr std::size_t maxPuzzleGameTestIdBytes = 64;

// Runs a scenario twice with fresh game instances and compares deterministic state.
// The runner only invokes the existing Puzzle rules and never edits project files.
[[nodiscard]] core::Result<PuzzleGameTestReport> runPuzzleGameTest(
    const PuzzleGameTestScenario& scenario, std::stop_token cancellation = {});

struct PhysicsBodyTestSetup final
{
    scene::EntityId entity = 0;
    runtime::Body2D body{};
    runtime::BoxCollider2D collider{};
};

struct PhysicsGameTestEvent final
{
    std::size_t step = 0;
    runtime::CollisionEventKind kind = runtime::CollisionEventKind::Enter;
    scene::EntityId first = 0;
    scene::EntityId second = 0;
    bool trigger = false;
    friend bool operator==(const PhysicsGameTestEvent&, const PhysicsGameTestEvent&) = default;
};

struct PhysicsPositionExpectation final
{
    scene::EntityId entity = 0;
    double x = 0.0;
    double y = 0.0;
    double tolerance = 1.0e-6;
};

struct PhysicsGameTestVisualBody final
{
    scene::EntityId entity = 0;
    scene::Vec3 startPosition{};
    scene::Vec3 finalPosition{};
    runtime::Vec2 colliderHalfExtents{0.5, 0.5};
    runtime::BodyType2D bodyType = runtime::BodyType2D::Static;
    bool trigger = false;
};

struct PhysicsGameTestScenario final
{
    std::string id;
    runtime::Vec2 gravity{0.0, -9.81};
    std::vector<PhysicsBodyTestSetup> bodies;
    std::uint32_t fixedSteps = 1;
    double fixedDeltaSeconds = 1.0 / 60.0;
    std::vector<PhysicsGameTestEvent> expectedEvents;
    std::vector<PhysicsPositionExpectation> expectedPositions;
};

struct PhysicsGameTestReport final
{
    std::string scenarioId;
    bool passed = false;
    bool deterministicReplayMatches = false;
    std::vector<PhysicsGameTestEvent> events;
    std::map<scene::EntityId, scene::Vec3> finalPositions;
    std::uint64_t stateFingerprint = 0;
    std::vector<std::string> log;
    // Transient renderer input, populated only when the deterministic replay matches.
    // It describes the bounded test bodies and never mutates the authored Scene.
    std::vector<PhysicsGameTestVisualBody> visualBodies;
};

inline constexpr std::size_t maxPhysicsGameTestBodies = 32;
inline constexpr std::uint32_t maxPhysicsGameTestSteps = 120;

// Replays a bounded Physics2D scenario against a disposable copy of an authored Scene.
[[nodiscard]] core::Result<PhysicsGameTestReport> runPhysicsGameTest(
    const PhysicsGameTestScenario& scenario, const scene::Scene& authoringScene,
    std::stop_token cancellation = {});
}
