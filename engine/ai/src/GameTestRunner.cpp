#include "astro/ai/GameTestRunner.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <set>
#include <string_view>
#include <utility>

namespace astro::ai
{
namespace
{
constexpr std::uint64_t fnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t fnvPrime = 1099511628211ULL;

void hashByte(std::uint64_t& hash, const std::uint8_t byte) noexcept
{
    hash ^= byte;
    hash *= fnvPrime;
}

void hashInteger(std::uint64_t& hash, std::uint64_t value) noexcept
{
    for (unsigned int index = 0; index < 8; ++index)
    {
        hashByte(hash, static_cast<std::uint8_t>(value & 0xffU));
        value >>= 8U;
    }
}

std::uint64_t fingerprint(const runtime::PuzzleSnapshot& snapshot) noexcept
{
    auto hash = fnvOffset;
    hashInteger(hash, snapshot.width);
    hashInteger(hash, snapshot.height);
    hashInteger(hash, snapshot.tileKinds);
    hashInteger(hash, snapshot.levelTarget);
    hashInteger(hash, snapshot.score);
    hashInteger(hash, snapshot.level);
    for (const auto tile : snapshot.tiles) hashByte(hash, tile);
    for (const auto byte : snapshot.randomState)
        hashByte(hash, static_cast<std::uint8_t>(static_cast<unsigned char>(byte)));
    return hash;
}

bool validScenarioId(const std::string_view id) noexcept
{
    return !id.empty() && id.size() <= maxPuzzleGameTestIdBytes
        && std::all_of(id.begin(), id.end(), [](const unsigned char value) {
            return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
                || (value >= '0' && value <= '9') || value == '-' || value == '_';
        });
}

core::Result<void> runOnce(const PuzzleGameTestScenario& scenario,
    PuzzleGameTestReport& report, const std::stop_token cancellation)
{
    auto gameResult = runtime::PuzzleGame::create(scenario.level);
    if (!gameResult) return core::Result<void>::failure(gameResult.error());
    auto game = std::move(gameResult).value();
    report.initialFingerprint = fingerprint(game.snapshot());

    for (std::size_t index = 0; index < scenario.actions.size(); ++index)
    {
        if (cancellation.stop_requested())
            return core::Result<void>::failure({core::ErrorCode::Cancelled, "Puzzle test run was cancelled"});
        const auto& action = scenario.actions[index];
        auto move = game.swap(action.first, action.second);
        if (!move)
        {
            report.steps.push_back({index, action.first, action.second, false, game.score(), false,
                move.error().message});
            report.log.push_back("step " + std::to_string(index) + " rejected: " + move.error().message);
            return core::Result<void>::failure(move.error());
        }

        const bool accepted = move.value().accepted;
        const bool acceptedMatches = !action.expectedAccepted || *action.expectedAccepted == accepted;
        const bool scoreMatches = !action.expectedScore || *action.expectedScore == game.score();
        const bool passed = acceptedMatches && scoreMatches;
        std::string diagnostic;
        if (!acceptedMatches) diagnostic = "move acceptance differs from expectation";
        if (!scoreMatches)
        {
            if (!diagnostic.empty()) diagnostic += "; ";
            diagnostic += "score differs from expectation";
        }
        report.steps.push_back({index, action.first, action.second, accepted, game.score(), passed, diagnostic});
        report.log.push_back("step " + std::to_string(index) + (accepted ? " accepted" : " had no match")
            + "; score=" + std::to_string(game.score())
            + (passed ? std::string{} : "; assertion failed: " + diagnostic));
        ++report.actionsCompleted;
        if (!passed) return core::Result<void>::failure({core::ErrorCode::ValidationError,
            "Puzzle test assertion failed at action " + std::to_string(index)});
    }

    const auto snapshot = game.snapshot();
    report.finalScore = snapshot.score;
    report.finalFingerprint = fingerprint(snapshot);
    report.finalSnapshot = snapshot;
    if (scenario.expectedFinalScore && *scenario.expectedFinalScore != report.finalScore)
    {
        report.log.push_back("final score assertion failed: expected "
            + std::to_string(*scenario.expectedFinalScore) + ", got " + std::to_string(report.finalScore));
        return core::Result<void>::failure({core::ErrorCode::ValidationError,
            "Puzzle test final score differs from expectation"});
    }
    if (scenario.expectedFinalFingerprint && *scenario.expectedFinalFingerprint != report.finalFingerprint)
    {
        report.log.push_back("final state fingerprint assertion failed");
        return core::Result<void>::failure({core::ErrorCode::ValidationError,
            "Puzzle test final state differs from the recorded regression baseline"});
    }
    return core::Result<void>::success();
}
}

core::Result<PuzzleGameTestReport> runPuzzleGameTest(const PuzzleGameTestScenario& scenario,
    const std::stop_token cancellation)
{
    if (cancellation.stop_requested())
        return core::Result<PuzzleGameTestReport>::failure({core::ErrorCode::Cancelled,
            "Puzzle test run was cancelled"});
    if (!validScenarioId(scenario.id))
        return core::Result<PuzzleGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Puzzle test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"});
    if (scenario.actions.size() > maxPuzzleGameTestActions)
        return core::Result<PuzzleGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Puzzle test scenario exceeds the action limit"});

    PuzzleGameTestReport report;
    report.scenarioId = scenario.id;
    const auto firstRun = runOnce(scenario, report, cancellation);
    if (!firstRun && firstRun.error().code == core::ErrorCode::Cancelled)
        return core::Result<PuzzleGameTestReport>::failure(firstRun.error());

    PuzzleGameTestReport replay;
    replay.scenarioId = scenario.id;
    if (cancellation.stop_requested())
        return core::Result<PuzzleGameTestReport>::failure({core::ErrorCode::Cancelled,
            "Puzzle test run was cancelled before deterministic replay"});
    const auto replayResult = runOnce(scenario, replay, cancellation);
    if (!replayResult && replayResult.error().code == core::ErrorCode::Cancelled)
        return core::Result<PuzzleGameTestReport>::failure(replayResult.error());
    report.deterministicReplayMatches = firstRun.hasValue() == replayResult.hasValue()
        && report.initialFingerprint == replay.initialFingerprint
        && report.finalFingerprint == replay.finalFingerprint
        && report.finalSnapshot.has_value() == replay.finalSnapshot.has_value()
        && report.steps.size() == replay.steps.size();
    if (report.deterministicReplayMatches && report.finalSnapshot && replay.finalSnapshot)
    {
        const auto& first = *report.finalSnapshot;
        const auto& second = *replay.finalSnapshot;
        report.deterministicReplayMatches = first.width == second.width && first.height == second.height
            && first.tileKinds == second.tileKinds && first.levelTarget == second.levelTarget
            && first.score == second.score && first.level == second.level
            && first.tiles == second.tiles && first.randomState == second.randomState;
    }
    if (report.deterministicReplayMatches)
    {
        for (std::size_t index = 0; index < report.steps.size(); ++index)
        {
            const auto& first = report.steps[index];
            const auto& second = replay.steps[index];
            if (first.accepted != second.accepted || first.score != second.score || first.passed != second.passed)
            {
                report.deterministicReplayMatches = false;
                break;
            }
        }
    }

    report.passed = firstRun.hasValue() && replayResult.hasValue() && report.deterministicReplayMatches;
    if (!report.deterministicReplayMatches)
        report.log.push_back("deterministic replay mismatch");
    else
        report.log.push_back("deterministic replay matched");
    return core::Result<PuzzleGameTestReport>::success(std::move(report));
}
}

namespace astro::ai
{
namespace
{
struct PhysicsRun final
{
    std::vector<PhysicsGameTestEvent> events;
    std::map<scene::EntityId, scene::Vec3> positions;
    std::uint64_t fingerprint = fnvOffset;
};

void hashPhysicsInteger(std::uint64_t& hash, std::uint64_t value) noexcept
{
    for (unsigned int index = 0; index < 8; ++index)
    {
        hashByte(hash, static_cast<std::uint8_t>(value & 0xffU));
        value >>= 8U;
    }
}

void hashPhysicsDouble(std::uint64_t& hash, const double value) noexcept
{
    hashPhysicsInteger(hash, std::bit_cast<std::uint64_t>(value));
}

core::Result<PhysicsRun> executePhysicsScenario(const PhysicsGameTestScenario& scenario,
    const scene::Scene& authoringScene, const std::stop_token cancellation)
{
    scene::Scene runtimeScene = authoringScene;
    runtime::PhysicsWorld2D world;
    core::EventBus events;
    PhysicsRun run;
    std::size_t activeStep = 0;
    auto subscription = events.subscribe<runtime::CollisionEvent>([&](const runtime::CollisionEvent& event) {
        run.events.push_back({activeStep, event.kind, event.first, event.second, event.trigger});
    });
    if (!subscription) return core::Result<PhysicsRun>::failure(subscription.error());

    auto configured = world.setGravity(scenario.gravity);
    if (!configured) return core::Result<PhysicsRun>::failure(configured.error());
    for (const auto& setup : scenario.bodies)
    {
        auto added = world.addBody(runtimeScene, setup.entity, setup.body, setup.collider);
        if (!added) return core::Result<PhysicsRun>::failure(added.error());
    }
    for (activeStep = 0; activeStep < scenario.fixedSteps; ++activeStep)
    {
        if (cancellation.stop_requested())
            return core::Result<PhysicsRun>::failure({core::ErrorCode::Cancelled,
                "Physics test run was cancelled"});
        auto stepped = world.step(runtimeScene, events, scenario.fixedDeltaSeconds);
        if (!stepped) return core::Result<PhysicsRun>::failure(stepped.error());
    }

    auto hash = fnvOffset;
    for (const auto& body : scenario.bodies)
    {
        const auto* transform = runtimeScene.transform(body.entity);
        if (!transform)
            return core::Result<PhysicsRun>::failure({core::ErrorCode::NotFound,
                "Physics test body lost its Transform during simulation"});
        run.positions.emplace(body.entity, transform->value.position);
        hashPhysicsInteger(hash, body.entity);
        hashPhysicsDouble(hash, transform->value.position.x);
        hashPhysicsDouble(hash, transform->value.position.y);
        hashPhysicsDouble(hash, transform->value.position.z);
    }
    for (const auto& event : run.events)
    {
        hashPhysicsInteger(hash, event.step);
        hashPhysicsInteger(hash, static_cast<std::uint8_t>(event.kind));
        hashPhysicsInteger(hash, event.first);
        hashPhysicsInteger(hash, event.second);
        hashByte(hash, event.trigger ? 1U : 0U);
    }
    run.fingerprint = hash;
    return core::Result<PhysicsRun>::success(std::move(run));
}
}

core::Result<PhysicsGameTestReport> runPhysicsGameTest(const PhysicsGameTestScenario& scenario,
    const scene::Scene& authoringScene, const std::stop_token cancellation)
{
    if (cancellation.stop_requested())
        return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::Cancelled,
            "Physics test run was cancelled"});
    if (!validScenarioId(scenario.id))
        return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Physics test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"});
    if (scenario.bodies.empty() || scenario.bodies.size() > maxPhysicsGameTestBodies
        || scenario.fixedSteps == 0 || scenario.fixedSteps > maxPhysicsGameTestSteps
        || !std::isfinite(scenario.fixedDeltaSeconds) || scenario.fixedDeltaSeconds <= 0.0
        || scenario.fixedDeltaSeconds > 0.25)
        return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Physics test scenario exceeds body/step limits or has invalid fixed-step timing"});
    if (scenario.expectedEvents.size() > 32768 || scenario.expectedPositions.size() > scenario.bodies.size())
        return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Physics test expectations exceed their bounded limits"});

    std::set<scene::EntityId> bodyIds;
    for (const auto& setup : scenario.bodies)
    {
        if (!setup.entity || !bodyIds.insert(setup.entity).second || !authoringScene.transform(setup.entity))
            return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
                "Physics test bodies must reference distinct entities with Transform components"});
    }
    for (const auto& event : scenario.expectedEvents)
    {
        if (event.step >= scenario.fixedSteps || !bodyIds.contains(event.first) || !bodyIds.contains(event.second)
            || event.first == event.second)
            return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
                "Physics test event expectation references an invalid step or body"});
    }
    for (const auto& expected : scenario.expectedPositions)
    {
        if (!bodyIds.contains(expected.entity) || !std::isfinite(expected.x) || !std::isfinite(expected.y)
            || !std::isfinite(expected.tolerance) || expected.tolerance < 0.0 || expected.tolerance > 1.0e6)
            return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::ValidationError,
                "Physics test position expectation is invalid"});
    }

    PhysicsGameTestReport report;
    report.scenarioId = scenario.id;
    auto first = executePhysicsScenario(scenario, authoringScene, cancellation);
    if (!first) return core::Result<PhysicsGameTestReport>::failure(first.error());
    if (cancellation.stop_requested())
        return core::Result<PhysicsGameTestReport>::failure({core::ErrorCode::Cancelled,
            "Physics test run was cancelled before deterministic replay"});
    auto replay = executePhysicsScenario(scenario, authoringScene, cancellation);
    if (!replay) return core::Result<PhysicsGameTestReport>::failure(replay.error());

    report.events = first.value().events;
    report.finalPositions = first.value().positions;
    report.stateFingerprint = first.value().fingerprint;
    report.deterministicReplayMatches = first.value().events == replay.value().events
        && first.value().fingerprint == replay.value().fingerprint;
    if (report.deterministicReplayMatches)
    {
        report.visualBodies.reserve(scenario.bodies.size());
        for (const auto& setup : scenario.bodies)
        {
            const auto* start = authoringScene.transform(setup.entity);
            const auto finalPosition = report.finalPositions.find(setup.entity);
            if (!start || finalPosition == report.finalPositions.end())
            {
                report.visualBodies.clear();
                break;
            }
            report.visualBodies.push_back({setup.entity, start->value.position, finalPosition->second,
                setup.collider.halfExtents, setup.body.type, setup.collider.trigger});
        }
    }
    const bool eventsMatch = report.events == scenario.expectedEvents;
    bool positionsMatch = true;
    for (const auto& expected : scenario.expectedPositions)
    {
        const auto& actual = report.finalPositions.at(expected.entity);
        if (std::abs(actual.x - expected.x) > expected.tolerance
            || std::abs(actual.y - expected.y) > expected.tolerance)
        {
            positionsMatch = false;
            report.log.push_back("final position assertion failed for entity " + std::to_string(expected.entity));
        }
    }
    report.passed = report.deterministicReplayMatches && eventsMatch && positionsMatch;
    if (!eventsMatch) report.log.push_back("collision event sequence differs from expectation");
    if (!report.deterministicReplayMatches) report.log.push_back("deterministic physics replay mismatch");
    report.log.push_back("observed " + std::to_string(report.events.size()) + " collision events in "
        + std::to_string(scenario.fixedSteps) + " fixed steps");
    if (report.deterministicReplayMatches) report.log.push_back("deterministic physics replay matched");
    return core::Result<PhysicsGameTestReport>::success(std::move(report));
}
}
