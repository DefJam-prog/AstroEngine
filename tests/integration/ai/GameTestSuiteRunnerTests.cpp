#include "astro/ai/GameTestSuiteRunner.hpp"
#include "astro/ai/GameTestEvidence.hpp"
#include "astro/ai/RuntimeInputTestScenarioFile.hpp"

#include "astro/ai/PhysicsTestScenarioFile.hpp"
#include "astro/ai/PuzzleCampaignTestScenarioFile.hpp"
#include "astro/ai/PuzzleTestScenarioFile.hpp"
#include "astro/runtime/PuzzleCampaign.hpp"
#include "astro/runtime/PuzzleLevel.hpp"

#include <chrono>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stop_token>
#include <string>
#include <system_error>
#include <vector>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

class TestProject final
{
public:
    TestProject()
    {
        root_ = std::filesystem::temp_directory_path()
            / ("AstroEngine AI suite Ω "
                + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::error_code error;
        owned_ = std::filesystem::create_directory(root_, error) && !error;
    }
    ~TestProject()
    {
        if (owned_)
        {
            std::error_code ignored;
            std::filesystem::remove_all(root_, ignored);
        }
    }
    [[nodiscard]] bool valid() const noexcept { return owned_; }
    [[nodiscard]] const std::filesystem::path& root() const noexcept { return root_; }
private:
    std::filesystem::path root_;
    bool owned_ = false;
};

bool writeBytes(const std::filesystem::path& path, const std::string& bytes)
{
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(output);
}

std::string readBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

astro::ai::PuzzleCampaignTestVisit campaignVisit(std::string levelId,
    std::optional<std::string> expectedNext)
{
    astro::ai::PuzzleCampaignTestVisit visit;
    visit.levelId = std::move(levelId);
    visit.actions.push_back({{1, 0}, {1, 1}, true, 180});
    visit.expectedFinalScore = 180;
    visit.expectedNextLevelId = std::move(expectedNext);
    return visit;
}
}

int main()
{
    using namespace astro;
    TestProject project;
    check(project.valid(), "create exclusive Unicode project root for the regression suite");
    if (!project.valid()) return EXIT_FAILURE;

    const runtime::PuzzleLevelDefinition intro{"intro", "Начало", 3, 3, 3, 42, 30,
        {0, 1, 0, 2, 0, 1, 2, 1, 2}};
    const runtime::PuzzleLevelDefinition finale{"finale", "Финал", 3, 3, 3, 42, 30,
        {0, 1, 0, 2, 0, 1, 2, 1, 2}};
    const auto introPath = runtime::PuzzleLevelFile::write(project.root(), intro);
    const auto finalePath = runtime::PuzzleLevelFile::write(project.root(), finale);
    check(introPath && finalePath, "create real project Puzzle level fixtures");
    if (!introPath || !finalePath) return EXIT_FAILURE;

    const runtime::PuzzleCampaignDefinition campaign{"campaign-smoke", "Campaign test Ω", "intro",
        {"intro", "finale"}, {
            {"intro", runtime::PuzzleCampaignRuleKind::ScoreAtLeast, 100, "finale"},
            {"intro", runtime::PuzzleCampaignRuleKind::Default, 0, "finale"},
            {"finale", runtime::PuzzleCampaignRuleKind::Default, 0, std::nullopt}}};
    const auto campaignPath = runtime::PuzzleCampaignFile::write(project.root(), campaign);
    check(static_cast<bool>(campaignPath), "write authored campaign used by the suite");
    if (!campaignPath) return EXIT_FAILURE;

    ai::PuzzleGameTestScenario puzzle{"puzzle-smoke", intro,
        {{{1, 0}, {1, 1}, true, 180}}, 180, std::nullopt};
    const auto puzzleText = ai::serializePuzzleTestScenario(puzzle);
    check(puzzleText && writeBytes(project.root() / "Tests" / "AI" / "puzzle-smoke.astro-puzzle-test",
        puzzleText.value()), "write an authored Puzzle regression case");
    if (!puzzleText) return EXIT_FAILURE;

    ai::PuzzleCampaignGameTestScenario campaignTest{"campaign-smoke-test", "campaign-smoke",
        {campaignVisit("intro", "finale"), campaignVisit("finale", std::nullopt)}};
    const auto campaignText = ai::serializePuzzleCampaignTestScenario(campaignTest);
    check(campaignText && writeBytes(project.root() / "Tests" / "AI"
        / "campaign-smoke-test.astro-puzzle-campaign-test", campaignText.value()),
        "write an authored campaign regression case");
    if (!campaignText) return EXIT_FAILURE;

    scene::Scene scene{451, "Regression scene Ω"};
    const auto floor = scene.createEntity("Floor");
    const auto actor = scene.createEntity("Actor");
    check(floor && actor, "create Physics2D entities in the active authoring Scene");
    if (!floor || !actor) return EXIT_FAILURE;
    auto actorTransform = scene.transform(actor.value())->value;
    actorTransform.position.y = 1.1;
    check(static_cast<bool>(scene.setTransform(actor.value(), actorTransform)), "set actor start position");
    ai::PhysicsGameTestScenario physics;
    physics.id = "physics-smoke";
    physics.gravity = {0.0, -10.0};
    physics.fixedSteps = 3;
    physics.fixedDeltaSeconds = 0.1;
    physics.bodies = {
        {floor.value(), {runtime::BodyType2D::Static, {}, 0.0}, {{2.0, 0.5}, false, true}},
        {actor.value(), {runtime::BodyType2D::Dynamic, {}, 1.0}, {{0.5, 0.5}, false, true}}};
    physics.expectedEvents = {
        {1, runtime::CollisionEventKind::Enter, floor.value(), actor.value(), false},
        {2, runtime::CollisionEventKind::Stay, floor.value(), actor.value(), false}};
    physics.expectedPositions = {{actor.value(), 0.0, 1.0, 0.001}};
    const auto physicsText = ai::serializePhysicsGameTestScenario(physics, scene);
    check(physicsText && writeBytes(project.root() / "Tests" / "AI" / "physics-smoke.astro-physics-test",
        physicsText.value()), "write an authored Physics2D regression case");
    if (!physicsText) return EXIT_FAILURE;

    ai::RuntimeInputTestFile inputFile;
    inputFile.scenario.id = "input-smoke";
    inputFile.scenario.timing = {0.1, 0.1, 1};
    inputFile.scenario.expectedFixedStepCount = 2;
    inputFile.scenario.expectedSimulationTimeSeconds = 0.2;
    const runtime::InputControl key{runtime::InputDevice::KeyboardKey, 26};
    inputFile.bindings.push_back({"move.forward", {key, 1.0f, 0.0f}});
    inputFile.scenario.frames = {
        {{{key, ai::RuntimeInputSampleKind::Digital, 1.0f}},
            {{"move.forward", {1.0f, true, true, false}}}},
        {{{key, ai::RuntimeInputSampleKind::Digital, 0.0f}},
            {{"move.forward", {0.0f, false, false, true}}}}};
    const auto inputText = ai::serializeRuntimeInputTestFile(inputFile);
    check(inputText && writeBytes(project.root() / "Tests" / "AI" / "input-smoke.astro-runtime-input-test",
        inputText.value()), "write an authored Runtime input-map case");
    if (!inputText) return EXIT_FAILURE;

    const std::string csharpScenarioText =
        "ASTRO_CSHARP_GAME_TEST 1\nID csharp-smoke\nSCRIPT 42\nENTITY "
        + std::to_string(actor.value()) + "\nSTEPS 3\nEXPECT_POSITION 4.3 2 3 0.000001\nEND\n";
    check(writeBytes(project.root() / "Tests" / "AI" / "csharp-smoke.astro-csharp-game-test",
        csharpScenarioText), "write a bounded project-local C# gameplay test scenario");
    const auto parsedCSharpScenario = ai::readCSharpGameTestScenario(project.root(), "csharp-smoke");
    check(parsedCSharpScenario && parsedCSharpScenario.value().scriptAssetId == 42
        && parsedCSharpScenario.value().entityId == actor.value() && parsedCSharpScenario.value().fixedSteps == 3
        && parsedCSharpScenario.value().expectedPosition == std::array<double, 3>{4.3, 2.0, 3.0},
        "strictly parse registered-script reference, entity, bounded steps, and transform expectation");
    check(!ai::readCSharpGameTestScenario(project.root(), "../escape"),
        "reject traversal in C# scenario IDs");
    check(writeBytes(project.root() / "Tests" / "AI" / "malformed.astro-csharp-game-test",
        "ASTRO_CSHARP_GAME_TEST 1\nID malformed\nSCRIPT 42\nENTITY 7001\nSTEPS 10001\n"
        "EXPECT_POSITION 0 0 0 0.1\nEND\n"), "write a malformed C# scenario fixture");
    check(!ai::readCSharpGameTestScenario(project.root(), "malformed"),
        "reject out-of-range C# fixed-step counts");
    const auto authoredPosition = scene.transform(actor.value())->value.position;

    ai::GameTestSuiteDefinition suite{"smoke-regression", {
        {ai::GameTestSuiteCaseKind::Puzzle, "puzzle-smoke"},
        {ai::GameTestSuiteCaseKind::Campaign, "campaign-smoke-test"},
        {ai::GameTestSuiteCaseKind::Physics, "physics-smoke"},
        {ai::GameTestSuiteCaseKind::RuntimeInput, "input-smoke"},
        {ai::GameTestSuiteCaseKind::PuzzleSave, "intro"},
        {ai::GameTestSuiteCaseKind::CSharp, "csharp-smoke"}}};
    const auto serialized = ai::serializeGameTestSuite(suite);
    check(serialized && writeBytes(project.root() / "Tests" / "AI"
        / "smoke-regression.astro-game-test-suite", serialized.value()),
        "serialize and save the bounded project-local regression manifest");
    if (!serialized) return EXIT_FAILURE;

    const auto parsed = ai::parseGameTestSuite(serialized.value(), suite.id);
    check(parsed && parsed.value().cases.size() == 6
        && parsed.value().cases[1].kind == ai::GameTestSuiteCaseKind::Campaign
        && parsed.value().cases[5].kind == ai::GameTestSuiteCaseKind::CSharp,
        "parse strict suite manifest with gameplay, input-map and Save/Load providers");
    const auto loaded = ai::readGameTestSuite(project.root(), suite.id);
    check(loaded && loaded.value().cases.size() == 6, "read suite only from its fixed Tests/AI path");

    const auto introBefore = readBytes(introPath.value());
    const auto finaleBefore = readBytes(finalePath.value());
    const auto campaignBefore = readBytes(campaignPath.value());
    bool csharpExecutorCalled = false;
    const auto csharpExecutor = [&](const ai::CSharpGameTestScenario& scenario,
        const scene::Scene&, const std::stop_token) {
        csharpExecutorCalled = true;
        check(scenario.id == "csharp-smoke" && scenario.scriptAssetId == 42
            && scenario.entityId == actor.value() && scenario.fixedSteps == 3,
            "pass parsed project C# scenario to configured sandbox executor");
        return core::Result<ai::CSharpGameTestExecution>::success(
            ai::CSharpGameTestExecution{{4.3, 2.0, 3.0}, true, true, {}});
    };
    const auto report = ai::runGameTestSuiteFromProject(project.root(), suite.id, scene, {}, csharpExecutor);
    check(report && report.value().passed && report.value().passedCases == 6 && report.value().failedCases == 0
        && report.value().cases.size() == 6 && csharpExecutorCalled
        && !report.value().cases[5].deterministicReplayChecked && report.value().cases[5].passed
        && report.value().cases[5].summary.find("AppContainer=yes") != std::string::npos
        && report.value().cases[5].csharpVisualState.has_value()
        && report.value().cases[5].csharpVisualState->entity == actor.value()
        && report.value().cases[5].csharpVisualState->startPosition == scene.transform(actor.value())->value.position
        && report.value().cases[5].csharpVisualState->finalPosition == scene::Vec3{4.3, 2.0, 3.0}
        && report.value().cases[0].deterministicReplayMatches
        && report.value().cases[1].deterministicReplayMatches && report.value().cases[2].deterministicReplayMatches
        && !report.value().cases[3].deterministicReplayChecked && report.value().cases[3].passed
        && report.value().cases[3].inputVisualFrames.size() == 2
        && report.value().cases[3].inputVisualFrames[0].actions.size() == 1
        && report.value().cases[3].inputVisualFrames[0].actions[0].state.pressed
        && report.value().cases[3].inputVisualFrames[1].actions[0].state.released
        && !report.value().cases[4].deterministicReplayChecked && report.value().cases[4].passed
        && report.value().cases[0].puzzleVisualState.has_value()
        && report.value().cases[0].puzzleVisualState->width == intro.width
        && report.value().cases[0].puzzleVisualState->height == intro.height
        && report.value().cases[0].puzzleVisualState->tiles.size() == intro.width * intro.height
        && report.value().cases[0].puzzleVisualState->score == 180
        && report.value().cases[1].puzzleVisualState.has_value()
        && report.value().cases[1].puzzleVisualState->width == finale.width
        && report.value().cases[1].puzzleVisualState->height == finale.height
        && report.value().cases[1].puzzleVisualState->score == 180
        && !report.value().cases[2].puzzleVisualState.has_value()
        && report.value().cases[2].physicsVisualBodies.size() == 2
        && report.value().cases[2].physicsVisualBodies[0].entity == floor.value()
        && report.value().cases[2].physicsVisualBodies[0].startPosition == scene.transform(floor.value())->value.position
        && report.value().cases[2].physicsVisualBodies[1].startPosition == scene.transform(actor.value())->value.position
        && report.value().cases[2].physicsVisualBodies[1].finalPosition.y == 1.0
        && report.value().cases[2].physicsVisualBodies[1].colliderHalfExtents.y == 0.5
        && report.value().cases[4].puzzleVisualState.has_value()
        && report.value().cases[4].puzzleVisualState->width == intro.width
        && report.value().cases[4].puzzleVisualState->height == intro.height
        && report.value().cases[4].puzzleVisualState->score == 0
        && report.value().cases[0].diagnostic.find("step 0") != std::string::npos
        && report.value().cases[0].diagnostic.find("deterministic replay matched") != std::string::npos
        && report.value().cases[2].diagnostic.find("observed 2 collision events") != std::string::npos
        && report.value().cases[4].diagnostic.find("isolated temporary save directory removed") != std::string::npos,
        "run Puzzle, campaign, Physics2D, input-map and Save/Load regression providers");
    if (report)
    {
        const auto evidence = ai::serializeGameTestSuiteReport(report.value());
        check(evidence && evidence.value().find("COUNTS 6 0") != std::string::npos
            && evidence.value().find("REPLAY_MATCH") != std::string::npos,
            "serialize aggregate pass/fail and deterministic replay evidence");
        const auto editorEvidence = ai::serializeGameTestEvidence(report.value());
        check(editorEvidence && editorEvidence.value().starts_with("ASTRO_AI_GAME_TEST_REPORT 1\n")
            && editorEvidence.value().find("provider regression_suite\n") != std::string::npos
            && editorEvidence.value().find("case_scenario puzzle-smoke\n") != std::string::npos
            && editorEvidence.value().find("case_replay_checked false\n") != std::string::npos,
            "serialize suite results in the bounded evidence format used by the Editor");
        auto visualReport = report.value();
        const ai::VisualBaselineComparison visualPass{
            .passed = true, .width = 10, .height = 10, .differentPixels = 2,
            .comparedPixels = 100, .excludedPixels = 0, .maxChannelDifference = 3};
        const auto puzzleVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 0, visualPass, "Puzzle baseline passed");
        const auto campaignVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 1, visualPass, "Campaign final level baseline passed");
        const auto saveVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 4, visualPass, "Restored Save state baseline passed");
        const auto physicsVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 2, visualPass, "Physics2D body layout baseline passed");
        const auto inputVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 3, visualPass, "Runtime input action timeline baseline passed");
        const auto csharpVisual = ai::recordGameTestSuiteCaseVisualResult(
            visualReport, 5, visualPass, "C# sandbox Transform diagnostic baseline passed");
        check(puzzleVisual && campaignVisual && saveVisual && physicsVisual && inputVisual && csharpVisual
            && visualReport.passed
            && visualReport.passedCases == 6 && visualReport.cases[0].visualCompared
            && visualReport.cases[1].visualCompared && visualReport.cases[2].visualCompared
            && visualReport.cases[3].visualCompared && visualReport.cases[4].visualCompared
            && visualReport.cases[5].visualCompared,
            "record visual comparisons for Puzzle, Campaign, Physics2D, input, Save and C# cases");
        const auto visualEvidence = ai::serializeGameTestSuiteReport(visualReport);
        check(visualEvidence && visualEvidence.value().starts_with("ASTRO_GAME_TEST_SUITE_REPORT 2\n")
            && visualEvidence.value().find("CASE CAMPAIGN campaign-smoke-test PASS") != std::string::npos
            && visualEvidence.value().find("CASE_VISUAL campaign-smoke-test PASS 2 100 3") != std::string::npos
            && visualEvidence.value().find("CASE PHYSICS physics-smoke PASS") != std::string::npos
            && visualEvidence.value().find("CASE_VISUAL physics-smoke PASS 2 100 3") != std::string::npos
            && visualEvidence.value().find("CASE INPUT input-smoke PASS") != std::string::npos
            && visualEvidence.value().find("CASE_VISUAL input-smoke PASS 2 100 3") != std::string::npos
            && visualEvidence.value().find("CASE CSHARP csharp-smoke PASS") != std::string::npos
            && visualEvidence.value().find("CASE_VISUAL csharp-smoke PASS 2 100 3") != std::string::npos
            && visualEvidence.value().find("CASE SAVE intro PASS") != std::string::npos,
            "persist case-visual results with Campaign, Physics2D and Save provider identity");
        auto noPhysicsSnapshot = report.value();
        noPhysicsSnapshot.cases[2].physicsVisualBodies.clear();
        const auto unsupportedVisual = ai::recordGameTestSuiteCaseVisualResult(
            noPhysicsSnapshot, 2, visualPass, "must not attach");
        check(!unsupportedVisual && !noPhysicsSnapshot.cases[2].visualCompared,
            "reject visual metrics for Physics without a renderer-backed snapshot");
        auto inconsistentReport = report.value();
        --inconsistentReport.passedCases;
        check(!ai::serializeGameTestSuiteReport(inconsistentReport),
            "reject aggregate counts that disagree with per-case pass/fail values");
    }

    auto verbosePuzzle = puzzle;
    verbosePuzzle.id = "verbose-smoke";
    verbosePuzzle.actions.assign(240, ai::PuzzleTestAction{{1, 0}, {1, 1}, std::nullopt, std::nullopt});
    verbosePuzzle.expectedFinalScore.reset();
    const auto verbosePuzzleText = ai::serializePuzzleTestScenario(verbosePuzzle);
    check(verbosePuzzleText && writeBytes(project.root() / "Tests" / "AI"
        / "verbose-smoke.astro-puzzle-test", verbosePuzzleText.value()),
        "write a bounded high-volume provider-log scenario");
    if (verbosePuzzleText)
    {
        ai::GameTestSuiteDefinition verboseSuite{"verbose-suite", {
            {ai::GameTestSuiteCaseKind::Puzzle, "verbose-smoke"}}};
        const auto verboseSuiteText = ai::serializeGameTestSuite(verboseSuite);
        check(verboseSuiteText && writeBytes(project.root() / "Tests" / "AI"
            / "verbose-suite.astro-game-test-suite", verboseSuiteText.value()),
            "write an isolated suite for log-bound verification");
        if (verboseSuiteText)
        {
            const auto verboseReport = ai::runGameTestSuiteFromProject(project.root(), verboseSuite.id, scene);
            check(verboseReport && verboseReport.value().cases.size() == 1
                && verboseReport.value().cases.front().diagnostic.size() <= ai::maxGameTestSuiteDiagnosticBytes
                && verboseReport.value().cases.front().diagnostic.find("[provider log truncated]") != std::string::npos,
                "retain bounded provider logs and explicitly mark truncation");
        }
    }
    check(scene.transform(actor.value())->value.position == authoredPosition,
        "preserve the authoring Scene while physics cases run on copies");
    check(readBytes(introPath.value()) == introBefore && readBytes(finalePath.value()) == finaleBefore
        && readBytes(campaignPath.value()) == campaignBefore,
        "preserve authored Puzzle levels and campaign byte-for-byte");

    auto missingCase = suite;
    missingCase.cases[0].scenarioId = "missing-scenario";
    auto missingText = ai::serializeGameTestSuite(missingCase);
    check(missingText && writeBytes(project.root() / "Tests" / "AI"
        / "smoke-regression.astro-game-test-suite", missingText.value()), "replace only suite fixture for failed-case check");
    const auto partial = ai::runGameTestSuiteFromProject(project.root(), suite.id, scene, {}, csharpExecutor);
    check(partial && !partial.value().passed && partial.value().failedCases == 1
        && partial.value().passedCases == 5 && partial.value().cases.size() == 6,
        "report a missing scenario as failed and continue later regression cases");

    const auto missingExecutor = ai::runGameTestSuiteFromProject(project.root(), suite.id, scene);
    check(missingExecutor && !missingExecutor.value().passed && missingExecutor.value().failedCases == 2
        && missingExecutor.value().cases.back().summary.find("not configured") != std::string::npos,
        "fail a C# suite case clearly if the isolated executor is not configured");

    std::stop_source cancellation;
    cancellation.request_stop();
    const auto cancelled = ai::runGameTestSuiteFromProject(project.root(), suite.id, scene, cancellation.get_token());
    check(!cancelled && cancelled.error().code == core::ErrorCode::Cancelled,
        "honor cancellation before the suite begins running cases");

    check(!ai::parseGameTestSuite("ASTRO_GAME_TEST_SUITE 2\nID smoke-regression\nCASE PUZZLE puzzle-smoke\nEND\n",
        suite.id), "reject an unsupported suite version");
    check(!ai::parseGameTestSuite("ASTRO_GAME_TEST_SUITE 1\nID smoke-regression\nCASE PUZZLE ../escape\nEND\n",
        suite.id), "reject path-like scenario IDs before filesystem access");
    check(!ai::parseGameTestSuite("ASTRO_GAME_TEST_SUITE 1\nID smoke-regression\nCASE PUZZLE puzzle-smoke\n"
        "CASE PUZZLE puzzle-smoke\nEND\n", suite.id), "reject duplicate regression cases");
    check(!ai::readGameTestSuite(project.root(), "../smoke-regression"), "reject path traversal in suite IDs");
    check(!ai::serializeGameTestSuite(ai::GameTestSuiteDefinition{"empty", {}}),
        "reject empty regression suites");
    const std::string oversized(ai::maxGameTestSuiteFileBytes + 1, ' ');
    check(!ai::parseGameTestSuite(oversized, suite.id), "enforce the 16 KiB manifest bound");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Game test suite regression integration checks passed\n";
    return EXIT_SUCCESS;
}
