#include "astro/ai/GameTestRunner.hpp"

#include <cstdlib>
#include <iostream>
#include <stop_token>
#include <utility>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

astro::ai::PuzzleGameTestScenario scenarioWithAcceptedMove()
{
    using namespace astro::runtime;
    using namespace astro::ai;
    PuzzleGameTestScenario scenario;
    scenario.id = "seeded-puzzle-smoke";
    scenario.level = {"smoke", "Smoke", 8, 8, 5, 9123, 10, {}};
    auto initial = PuzzleGame::create(scenario.level.width, scenario.level.height,
        scenario.level.seed, scenario.level.tileKinds, scenario.level.targetScore);
    if (!initial) return scenario;
    scenario.level.initialTiles = initial.value().tiles();
    for (std::size_t row = 0; row < initial.value().height(); ++row)
    {
        for (std::size_t column = 0; column < initial.value().width(); ++column)
        {
            for (const GridPosition offset : {GridPosition{1, 0}, GridPosition{0, 1}})
            {
                const GridPosition next{column + offset.column, row + offset.row};
                if (next.column >= initial.value().width() || next.row >= initial.value().height()) continue;
                auto candidate = initial.value();
                auto move = candidate.swap({column, row}, next);
                if (move && move.value().accepted)
                {
                    scenario.actions.push_back({{column, row}, next, true, candidate.score()});
                    scenario.expectedFinalScore = candidate.score();
                    return scenario;
                }
            }
        }
    }
    return scenario;
}
}

int main()
{
    using namespace astro::ai;
    auto scenario = scenarioWithAcceptedMove();
    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    auto cancelledPuzzle = runPuzzleGameTest(scenario, cancelledSource.get_token());
    check(!cancelledPuzzle && cancelledPuzzle.error().code == astro::core::ErrorCode::Cancelled,
        "return a distinct cancellation error before starting Puzzle replay");
    auto run = runPuzzleGameTest(scenario);
    check(run && run.value().passed, "run one deterministic gameplay action through Puzzle runtime");
    if (run)
    {
        check(run.value().deterministicReplayMatches, "repeat scenario on a fresh game and compare state");
        check(run.value().actionsCompleted == 1 && run.value().steps.size() == 1,
            "report executed action count and per-action results");
        check(run.value().steps.front().accepted && run.value().steps.front().passed,
            "assert expected move acceptance and score");
        const auto restoredFinalState = run.value().finalSnapshot
            ? astro::runtime::PuzzleGame::restore(*run.value().finalSnapshot)
            : astro::core::Result<astro::runtime::PuzzleGame>::failure({
                astro::core::ErrorCode::InvalidState, "Puzzle test did not return its final render state"});
        check(restoredFinalState && restoredFinalState.value().score() == run.value().finalScore
            && restoredFinalState.value().tiles().size() == scenario.level.width * scenario.level.height,
            "expose the exact bounded deterministic Puzzle state that the provider tested");
        check(!run.value().log.empty(), "include deterministic, step-oriented diagnostics");

        scenario.expectedFinalFingerprint = run.value().finalFingerprint;
        auto baselineRun = runPuzzleGameTest(scenario);
        check(baselineRun && baselineRun.value().passed
            && baselineRun.value().finalFingerprint == *scenario.expectedFinalFingerprint,
            "compare a later run to an explicitly recorded regression fingerprint");
    }

    scenario.expectedFinalScore = 999999;
    auto rejectedBaseline = runPuzzleGameTest(scenario);
    check(rejectedBaseline && !rejectedBaseline.value().passed
        && rejectedBaseline.value().deterministicReplayMatches,
        "report a stable but incorrect expected score as a failed test");

    PuzzleGameTestScenario invalid = scenarioWithAcceptedMove();
    invalid.id = "../outside";
    check(!runPuzzleGameTest(invalid), "reject path-like scenario identifiers before execution");
    invalid = scenarioWithAcceptedMove();
    invalid.actions.resize(maxPuzzleGameTestActions + 1);
    check(!runPuzzleGameTest(invalid), "bound scenario action count before execution");

    invalid = scenarioWithAcceptedMove();
    invalid.actions.front().second = {invalid.level.width, 0};
    auto invalidMove = runPuzzleGameTest(invalid);
    check(invalidMove && !invalidMove.value().passed && invalidMove.value().steps.size() == 1
        && !invalidMove.value().steps.front().passed,
        "capture rejected runtime inputs in the report without claiming a passing test");

    using namespace astro;
    scene::Scene authoringScene{451, "AI Physics Test Ω"};
    auto floorEntity = authoringScene.createEntity("Floor");
    auto actorEntity = authoringScene.createEntity("Actor");
    check(floorEntity && actorEntity, "create collision-test scene fixture");
    if (floorEntity && actorEntity)
    {
        auto actorTransform = authoringScene.transform(actorEntity.value())->value;
        actorTransform.position.y = 1.1;
        check(static_cast<bool>(authoringScene.setTransform(actorEntity.value(), actorTransform)),
            "place dynamic test actor above floor");

        PhysicsGameTestScenario physics;
        physics.id = "floor-contact-and-replay";
        physics.gravity = {0.0, -10.0};
        physics.fixedSteps = 3;
        physics.fixedDeltaSeconds = 0.1;
        physics.bodies = {
            {floorEntity.value(), {runtime::BodyType2D::Static, {}, 0.0}, {{2.0, 0.5}, false, true}},
            {actorEntity.value(), {runtime::BodyType2D::Dynamic, {}, 1.0}, {{0.5, 0.5}, false, true}}
        };
        physics.expectedEvents = {
            {1, runtime::CollisionEventKind::Enter, floorEntity.value(), actorEntity.value(), false},
            {2, runtime::CollisionEventKind::Stay, floorEntity.value(), actorEntity.value(), false}
        };
        physics.expectedPositions = {{actorEntity.value(), 0.0, 1.0, 0.001}};
        auto cancelledPhysics = runPhysicsGameTest(physics, authoringScene, cancelledSource.get_token());
        check(!cancelledPhysics && cancelledPhysics.error().code == core::ErrorCode::Cancelled,
            "return a distinct cancellation error before configuring Physics2D replay");
        auto physicsRun = runPhysicsGameTest(physics, authoringScene);
        check(physicsRun && physicsRun.value().passed && physicsRun.value().deterministicReplayMatches,
            "run fixed-step collision and compare a second isolated replay");
        if (physicsRun)
        {
            check(physicsRun.value().events == physics.expectedEvents,
                "report the expected deterministic Enter and Stay collision sequence");
            check(physicsRun.value().finalPositions.at(actorEntity.value()).y >= 1.0,
                "report resolved final actor position");
            check(authoringScene.transform(actorEntity.value())->value.position.y == 1.1,
                "leave the authored Scene unchanged after both test runs");
        }

        physics.expectedEvents.front().trigger = true;
        auto wrongCollision = runPhysicsGameTest(physics, authoringScene);
        check(wrongCollision && !wrongCollision.value().passed
            && wrongCollision.value().deterministicReplayMatches,
            "report stable collision behavior that differs from expected regression data");

        physics = {};
        physics.id = "too-many-physics-steps";
        physics.bodies = {{floorEntity.value(), {}, {}}};
        physics.fixedSteps = maxPhysicsGameTestSteps + 1;
        check(!runPhysicsGameTest(physics, authoringScene), "reject physics scenarios above the fixed-step limit");
    }

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Game test runner integration checks passed\n";
    return EXIT_SUCCESS;
}
