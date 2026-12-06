#include "astro/ai/GameTestEvidence.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace
{
int failures = 0;

void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

bool contains(const std::string_view text, const std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

class TemporaryProject final
{
public:
    TemporaryProject()
    {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path()
            / (std::filesystem::path{L"AstroEngine-АИ-evidence-" + std::to_wstring(ticks)});
        std::filesystem::create_directories(path / "Assets");
    }
    ~TemporaryProject()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    std::filesystem::path path;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}

const astro::ai::GameTestEvidenceField* findEvidenceField(
    const astro::ai::GameTestEvidenceDocument& document, const std::string_view key)
{
    const auto found = std::find_if(document.fields.begin(), document.fields.end(),
        [key](const auto& field) { return field.key == key; });
    return found == document.fields.end() ? nullptr : &*found;
}
}

int main()
{
    using namespace astro;
    ai::PuzzleGameTestReport puzzle;
    puzzle.scenarioId = "smoke-intro";
    puzzle.passed = true;
    puzzle.deterministicReplayMatches = true;
    puzzle.actionsCompleted = 1;
    puzzle.initialFingerprint = 17;
    puzzle.finalFingerprint = 23;
    puzzle.finalScore = 42;
    puzzle.steps.push_back({0, {1, 2}, {3, 4}, true, 42, true, "ход Ω\tпринят"});
    puzzle.log = {"Проверка пройдена", "line one\nline two"};
    auto puzzleText = ai::serializeGameTestEvidence(puzzle);
    check(puzzleText && contains(puzzleText.value(), "provider puzzle\n"),
        "serialize Puzzle provider identity");
    check(puzzleText && contains(puzzleText.value(), "deterministic_replay_matches true\n"),
        "include deterministic replay result when provider ran replay");
    check(puzzleText && contains(puzzleText.value(), "\u03a9")
            && contains(puzzleText.value(), "\u043f\u0440\u043e\u0439\u0434\u0435\u043d\u0430"),
        "preserve UTF-8 Unicode diagnostics");
    check(puzzleText && contains(puzzleText.value(), "log line one\\nline two\n"),
        "escape line breaks so report remains line-oriented");
    check(puzzleText && contains(puzzleText.value(), "step_diagnostic \u0445\u043e\u0434 \u03a9\\t\u043f\u0440\u0438\u043d\u044f\u0442"),
        "escape tabs in diagnostic values");
    const auto parsedPuzzle = puzzleText ? ai::parseGameTestEvidence(puzzleText.value())
        : core::Result<ai::GameTestEvidenceDocument>::failure({core::ErrorCode::InternalError,
            "Puzzle evidence serialization failed"});
    const auto* parsedPuzzleProvider = parsedPuzzle ? findEvidenceField(parsedPuzzle.value(), "provider") : nullptr;
    const auto* parsedPuzzleStep = parsedPuzzle ? findEvidenceField(parsedPuzzle.value(), "step_diagnostic") : nullptr;
    std::size_t parsedPuzzleLogCount = 0;
    if (parsedPuzzle)
        parsedPuzzleLogCount = static_cast<std::size_t>(std::count_if(parsedPuzzle.value().fields.begin(),
            parsedPuzzle.value().fields.end(), [](const auto& field) { return field.key == "log"; }));
    std::vector<std::string> parsedPuzzleLogs;
    if (parsedPuzzle)
        for (const auto& field : parsedPuzzle.value().fields)
            if (field.key == "log") parsedPuzzleLogs.push_back(field.value);
    check(parsedPuzzle && parsedPuzzle.value().version == 1 && parsedPuzzleProvider
            && parsedPuzzleProvider->value == "puzzle"
            && parsedPuzzleStep && parsedPuzzleStep->value == "\u0445\u043e\u0434 \u03a9\t\u043f\u0440\u0438\u043d\u044f\u0442"
            && parsedPuzzleLogCount == 2 && parsedPuzzleLogs.size() == 2
            && parsedPuzzleLogs[1] == "line one\nline two",
        "parse v1 evidence, decode UTF-8/control escapes, and preserve duplicate field order");

    ai::PuzzleCampaignGameTestReport campaign;
    campaign.scenarioId = "campaign-flow";
    campaign.passed = true;
    campaign.deterministicReplayMatches = true;
    campaign.campaignEnded = true;
    campaign.visits.push_back({"level-1", {}, 7, 99, std::nullopt, true, "END reached", {}});
    auto campaignText = ai::serializeGameTestEvidence(campaign);
    check(campaignText && contains(campaignText.value(), "provider puzzle_campaign\n")
            && contains(campaignText.value(), "visit_next END\n"),
        "serialize campaign traversal and END");
    check(campaignText && ai::parseGameTestEvidence(campaignText.value()),
        "parse Campaign provider evidence output");
    check(campaignText && ai::parseGameTestEvidence(campaignText.value()),
        "parse Campaign provider evidence output");

    ai::PhysicsGameTestReport physics;
    physics.scenarioId = "physics-boxes";
    physics.passed = true;
    physics.deterministicReplayMatches = true;
    physics.events.push_back({2, runtime::CollisionEventKind::Enter, 10, 11, false});
    physics.finalPositions.emplace(10, scene::Vec3{1.25, 2.5, 0.0});
    auto physicsText = ai::serializeGameTestEvidence(physics);
    check(physicsText && contains(physicsText.value(), "event_kind enter\n")
            && contains(physicsText.value(), "position_x 1.25\n"),
        "serialize readable Physics events and round-trip precision positions");
    check(physicsText && ai::parseGameTestEvidence(physicsText.value()),
        "parse Physics provider evidence output");
    check(physicsText && ai::parseGameTestEvidence(physicsText.value()),
        "parse Physics provider evidence output");
    physics.finalPositions[10].x = std::nextafter(1.25, 2.0);
    physicsText = ai::serializeGameTestEvidence(physics);
    check(physicsText && contains(physicsText.value(), "position_x 1.2500000000000002\n"),
        "retain double precision in Physics position evidence");
    physics.finalPositions[10].x = std::numeric_limits<double>::infinity();
    check(!ai::serializeGameTestEvidence(physics), "reject non-finite Physics measurements");

    ai::PuzzleSaveLoadTestReport save;
    save.scenarioId = "save-roundtrip";
    save.passed = true;
    save.mutationWasDistinct = true;
    save.savedStateFingerprint = 5;
    save.loadedStateFingerprint = 5;
    auto saveText = ai::serializeGameTestEvidence(save);
    check(saveText && contains(saveText.value(), "deterministic_replay_checked false\n")
            && !contains(saveText.value(), "deterministic_replay_matches "),
        "do not claim a deterministic replay for a Save/Load provider that does not run one");
    check(saveText && ai::parseGameTestEvidence(saveText.value()),
        "parse Save/Load provider evidence output");
    check(saveText && ai::parseGameTestEvidence(saveText.value()),
        "parse Save/Load provider evidence output");

    ai::RuntimeFrameTestReport runtimeReport;
    runtimeReport.scenarioId = "runtime-loop";
    runtimeReport.passed = true;
    runtimeReport.fixedStepCount = 5;
    runtimeReport.simulationTimeSeconds = 0.5;
    runtimeReport.droppedTimeSeconds = 0.3;
    runtimeReport.log.emplace_back("[info] Сценарий обновил игрока");
    runtimeReport.frames.push_back({0.5, {0.2, 0.1, 2, 0.0, 0.2, 0.3}});
    auto runtimeText = ai::serializeGameTestEvidence(runtimeReport);
    check(runtimeText && contains(runtimeText.value(), "provider runtime_fixed_step\n")
            && contains(runtimeText.value(), "deterministic_replay_checked false\n")
            && contains(runtimeText.value(), "log [info] Сценарий обновил игрока\n")
            && contains(runtimeText.value(), "frame_dropped_time 0.29999999999999999\n")
            && contains(runtimeText.value(), "frame_clamped_delta 0.20000000000000001\n"),
        "serialize fixed-step runtime frame evidence without claiming a replay");
    check(runtimeText && ai::parseGameTestEvidence(runtimeText.value()),
        "parse fixed-step Runtime provider evidence output");
    check(runtimeText && ai::parseGameTestEvidence(runtimeText.value()),
        "parse fixed-step Runtime provider evidence output");

    ai::RuntimeInputTestReport inputReport;
    inputReport.scenarioId = "input-map";
    inputReport.passed = true;
    inputReport.fixedStepCount = 1;
    inputReport.simulationTimeSeconds = 1.0 / 60.0;
    ai::RuntimeInputTestFrameResult inputFrame;
    inputFrame.timing = {1.0 / 60.0, 1.0 / 60.0, 1, 0.0, 1.0 / 60.0, 0.0};
    inputFrame.actions.push_back({"move.forward", {1.0f, true, true, false}});
    inputReport.frames.push_back(std::move(inputFrame));
    inputReport.log.emplace_back("Frame 0 action move.forward value=1.000000 state=pressed");
    auto inputText = ai::serializeGameTestEvidence(inputReport);
    check(inputText && contains(inputText.value(), "provider runtime_input_map\n")
            && contains(inputText.value(), "action_pressed true\n")
            && contains(inputText.value(), "log Frame 0 action move.forward value=1.000000 state=pressed\n")
            && contains(inputText.value(), "deterministic_replay_checked false\n"),
        "serialize action edge logs without overstating input-map determinism");
    check(inputText && ai::parseGameTestEvidence(inputText.value()),
        "parse Runtime input-map provider evidence output");
    check(inputText && ai::parseGameTestEvidence(inputText.value()),
        "parse Runtime input-map provider evidence output");

    ai::GameTestSuiteReport suite;
    suite.suiteId = "visual-suite";
    suite.passed = true;
    suite.passedCases = 1;
    suite.cases.push_back({ai::GameTestSuiteCaseKind::Puzzle, "editor-smoke", true, false,
        false, "Puzzle case passed", "", {}, false, false, 0, 0, 0, ""});
    auto legacySuiteText = ai::serializeGameTestEvidence(suite);
    check(legacySuiteText && legacySuiteText.value().starts_with("ASTRO_AI_GAME_TEST_REPORT 1\n")
        && !contains(legacySuiteText.value(), "case_visual "),
        "keep regression-suite evidence at version 1 when no case visual metrics are present");
    check(legacySuiteText && ai::parseGameTestEvidence(legacySuiteText.value()),
        "parse a version-1 regression suite envelope");
    check(legacySuiteText && ai::parseGameTestEvidence(legacySuiteText.value()),
        "parse a version-1 regression suite envelope");
    auto& visualCase = suite.cases.front();
    visualCase.visualCompared = true;
    visualCase.visualPassed = true;
    visualCase.visualDifferentPixels = 3;
    visualCase.visualComparedPixels = 120;
    visualCase.visualMaxChannelDifference = 6;
    visualCase.visualDiagnostic = "baseline passed";
    auto visualSuiteText = ai::serializeGameTestSuiteReport(suite);
    auto visualEvidenceText = ai::serializeGameTestEvidence(suite);
    check(visualSuiteText && visualSuiteText.value().starts_with("ASTRO_GAME_TEST_SUITE_REPORT 2\n")
        && contains(visualSuiteText.value(), "CASE_VISUAL editor-smoke PASS 3 120 6\n"),
        "version the suite report and serialize metrics for the exact visual Puzzle case");
    check(visualEvidenceText && visualEvidenceText.value().starts_with("ASTRO_AI_GAME_TEST_REPORT 2\n")
        && contains(visualEvidenceText.value(), "case_visual editor-smoke true 3 120 6\n")
        && contains(visualEvidenceText.value(), "case_visual_diagnostic baseline passed\n"),
        "persist case identity, comparison result, pixel metrics, and visual diagnostic in evidence v2");
    auto campaignVisualSuite = suite;
    campaignVisualSuite.cases.front().kind = ai::GameTestSuiteCaseKind::Campaign;
    const auto campaignVisualText = ai::serializeGameTestSuiteReport(campaignVisualSuite);
    const auto campaignVisualEvidence = ai::serializeGameTestEvidence(campaignVisualSuite);
    check(campaignVisualText && contains(campaignVisualText.value(),
            "CASE_VISUAL editor-smoke PASS 3 120 6\n")
        && campaignVisualEvidence && campaignVisualEvidence.value().starts_with("ASTRO_AI_GAME_TEST_REPORT 2\n")
        && contains(campaignVisualEvidence.value(), "case_kind CAMPAIGN\n")
        && contains(campaignVisualEvidence.value(), "case_visual editor-smoke true 3 120 6\n"),
        "persist Campaign visual metrics with their provider identity in evidence v2");
    auto saveVisualSuite = suite;
    saveVisualSuite.cases.front().kind = ai::GameTestSuiteCaseKind::PuzzleSave;
    const auto saveVisualText = ai::serializeGameTestSuiteReport(saveVisualSuite);
    const auto saveVisualEvidence = ai::serializeGameTestEvidence(saveVisualSuite);
    check(saveVisualText && contains(saveVisualText.value(),
            "CASE_VISUAL editor-smoke PASS 3 120 6\n")
        && saveVisualEvidence && saveVisualEvidence.value().starts_with("ASTRO_AI_GAME_TEST_REPORT 2\n")
        && contains(saveVisualEvidence.value(), "case_kind SAVE\n")
        && contains(saveVisualEvidence.value(), "case_visual editor-smoke true 3 120 6\n"),
        "persist Save/Load visual metrics with their provider identity in evidence v2");
    const auto parsedVisualEvidence = visualEvidenceText
        ? ai::parseGameTestEvidence(visualEvidenceText.value())
        : core::Result<ai::GameTestEvidenceDocument>::failure({core::ErrorCode::InternalError,
            "Visual evidence serialization failed"});
    const auto* parsedVisualMetric = parsedVisualEvidence
        ? findEvidenceField(parsedVisualEvidence.value(), "case_visual") : nullptr;
    const auto* parsedVisualDiagnostic = parsedVisualEvidence
        ? findEvidenceField(parsedVisualEvidence.value(), "case_visual_diagnostic") : nullptr;
    check(parsedVisualEvidence && parsedVisualEvidence.value().version == 2
            && parsedVisualMetric && parsedVisualMetric->value == "editor-smoke true 3 120 6"
            && parsedVisualDiagnostic && parsedVisualDiagnostic->value == "baseline passed",
        "parse v2 per-case visual metrics without dropping unknown or repeated fields");
    const auto parsedFutureField = ai::parseGameTestEvidence(
        "ASTRO_AI_GAME_TEST_REPORT 1\nfuture_extension retained\n");
    check(parsedFutureField && parsedFutureField.value().fields.size() == 1
            && parsedFutureField.value().fields.front().key == "future_extension"
            && parsedFutureField.value().fields.front().value == "retained",
        "preserve unknown fields for forward-compatible inspection");
    auto failedVisualSuite = suite;
    failedVisualSuite.cases.front().visualPassed = false;
    failedVisualSuite.cases.front().visualDifferentPixels = 12;
    failedVisualSuite.passed = false;
    failedVisualSuite.passedCases = 0;
    failedVisualSuite.failedCases = 1;
    const auto failedVisualText = ai::serializeGameTestEvidence(failedVisualSuite);
    check(failedVisualText && contains(failedVisualText.value(), "case_visual editor-smoke false 12 120 6\n"),
        "persist a failed visual comparison and keep the aggregate suite failed");
    auto invalidVisualSuite = suite;
    invalidVisualSuite.cases.front().visualDifferentPixels = 121;
    check(!ai::serializeGameTestEvidence(invalidVisualSuite),
        "reject visual metrics where different pixels exceed the compared-pixel count");
    auto invalidVisualKindSuite = suite;
    invalidVisualKindSuite.cases.front().kind = ai::GameTestSuiteCaseKind::Physics;
    check(!ai::serializeGameTestEvidence(invalidVisualKindSuite),
        "reject Puzzle visual metrics attached to a non-Puzzle provider case");

    puzzle.scenarioId = "../outside";
    check(!ai::serializeGameTestEvidence(puzzle), "reject path-like scenario identifiers");
    puzzle.scenarioId = "bad-utf8";
    puzzle.log = {std::string{"invalid\xc0\xaf", 9}};
    check(!ai::serializeGameTestEvidence(puzzle), "reject malformed UTF-8 in report values");
    check(!ai::writeGameTestEvidence({}, ""), "reject empty evidence and invalid project roots");

    TemporaryProject project;
    const auto authoredFile = project.path / "Assets" / "keep.txt";
    {
        std::ofstream output(authoredFile, std::ios::binary);
        output << "authored bytes stay intact\n";
    }
    const auto authoredBefore = readFile(authoredFile);
    auto first = ai::writeGameTestEvidence(project.path, puzzleText ? puzzleText.value() : std::string_view{});
    auto second = ai::writeGameTestEvidence(project.path, campaignText ? campaignText.value() : std::string_view{});
    auto visualSaved = visualEvidenceText
        ? ai::writeGameTestEvidence(project.path, visualEvidenceText.value())
        : core::Result<std::filesystem::path>::failure({core::ErrorCode::InternalError,
            "visual evidence serialization failed"});
    check(first && second && first.value() != second.value(),
        "create separate unique report directories without replacing previous evidence");
    check(first && first.value().parent_path().parent_path() == project.path / ".astro" / "AIReports",
        "confine output to the project AIReports directory");
    check(first && readFile(first.value()) == puzzleText.value(), "persist exact UTF-8 evidence bytes");
    check(second && readFile(second.value()) == campaignText.value(), "persist the second report independently");
    check(visualSaved && readFile(visualSaved.value()) == visualEvidenceText.value(),
        "round-trip version-2 per-case visual metrics through project-local evidence persistence");
    const auto readFirstEvidence = first ? ai::readGameTestEvidence(project.path, first.value())
        : core::Result<ai::GameTestEvidenceDocument>::failure({core::ErrorCode::InternalError,
            "version-1 report was not written"});
    const auto* readFirstProvider = readFirstEvidence
        ? findEvidenceField(readFirstEvidence.value(), "provider") : nullptr;
    const auto relativeFirstPath = first ? first.value().lexically_relative(project.path)
        : std::filesystem::path{};
    const auto readRelativeEvidence = first && !relativeFirstPath.empty()
        ? ai::readGameTestEvidence(project.path, relativeFirstPath)
        : core::Result<ai::GameTestEvidenceDocument>::failure({core::ErrorCode::InternalError,
            "version-1 report has no project-relative path"});
    const auto readVisualEvidence = visualSaved
        ? ai::readGameTestEvidence(project.path, visualSaved.value())
        : core::Result<ai::GameTestEvidenceDocument>::failure({core::ErrorCode::InternalError,
            "version-2 report was not written"});
    const auto* readVisualMetric = readVisualEvidence
        ? findEvidenceField(readVisualEvidence.value(), "case_visual") : nullptr;
    check(readFirstEvidence && readFirstEvidence.value().version == 1 && readFirstProvider
            && readFirstProvider->value == "puzzle"
            && readRelativeEvidence && readRelativeEvidence.value().version == 1,
        "read an existing project-local v1 report by absolute and relative path");
    check(readVisualEvidence && readVisualEvidence.value().version == 2 && readVisualMetric
            && readVisualMetric->value == "editor-smoke true 3 120 6",
        "read a project-local v2 report with its visual metrics");
    check(first && readFile(first.value()) == puzzleText.value()
            && readFile(authoredFile) == authoredBefore,
        "evidence reads leave reports and authored files byte-identical");
    check(readFile(authoredFile) == authoredBefore, "leave existing authored project asset unchanged");

    const auto malformedEvidencePath = project.path / ".astro" / "AIReports" / "report-1-0"
        / "report.astro-ai-report";
    std::filesystem::create_directories(malformedEvidencePath.parent_path());
    {
        std::ofstream output(malformedEvidencePath, std::ios::binary);
        output << "ASTRO_AI_GAME_TEST_REPORT 1\nlog bad\\qescape\n";
    }
    check(!ai::readGameTestEvidence(project.path, malformedEvidencePath),
        "project reader rejects a malformed saved envelope");
    check(!ai::readGameTestEvidence(project.path, authoredFile),
        "project reader rejects regular files outside the AIReports layout");

    std::vector<std::uint8_t> onePixelTga(18 + 4, 0);
    onePixelTga[2] = 2;
    onePixelTga[12] = 1;
    onePixelTga[14] = 1;
    onePixelTga[16] = 32;
    onePixelTga[17] = 8;
    onePixelTga[18] = 0x33;
    onePixelTga[19] = 0x66;
    onePixelTga[20] = 0x99;
    onePixelTga[21] = 0xff;
    auto attachedEvidence = ai::writeGameTestEvidence(project.path,
        inputText ? inputText.value() : std::string_view{}, onePixelTga);
    check(attachedEvidence && contains(readFile(attachedEvidence.value()),
            "attachment screenshot editor-window.tga\n"),
        "reference optional screenshot attachment in the report");
    check(attachedEvidence && readFile(attachedEvidence.value().parent_path() / "editor-window.tga")
            == std::string(reinterpret_cast<const char*>(onePixelTga.data()), onePixelTga.size()),
        "write screenshot bytes beside the report without re-encoding them");
    auto gameViewEvidence = ai::writeGameTestEvidence(project.path,
        inputText ? inputText.value() : std::string_view{}, onePixelTga, ai::GameTestScreenshotKind::GameView);
    check(gameViewEvidence && contains(readFile(gameViewEvidence.value()),
            "attachment screenshot game-view.tga\n")
        && readFile(gameViewEvidence.value().parent_path() / "game-view.tga")
            == std::string(reinterpret_cast<const char*>(onePixelTga.data()), onePixelTga.size()),
        "label a Game View capture separately from a full Editor window image");
    const std::vector<std::uint8_t> topLeftPixels{
        0, 0, 255, 255, 0, 255, 0, 255,
        255, 0, 0, 255, 255, 255, 255, 255};
    const auto topLeftTga = ai::encodeGameTestScreenshotTga(2, 2, topLeftPixels, true);
    const std::vector<std::uint8_t> bottomLeftPixels{
        255, 0, 0, 255, 255, 255, 255, 255,
        0, 0, 255, 255, 0, 255, 0, 255};
    const auto bottomLeftTga = ai::encodeGameTestScreenshotTga(2, 2, bottomLeftPixels, false);
    check(topLeftTga && bottomLeftTga && topLeftTga.value() == bottomLeftTga.value()
        && topLeftTga.value()[17] == 0x28
        && std::equal(topLeftPixels.begin(), topLeftPixels.end(), topLeftTga.value().begin() + 18),
        "encode BGRA8 readback in a deterministic top-left-origin TGA for either source orientation");
    const auto croppedBoard = topLeftTga
        ? ai::cropScreenshotTga(topLeftTga.value(), {0.5, 0.0, 0.5, 1.0})
        : core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::InternalError,
            "crop fixture was not created"});
    check(croppedBoard && croppedBoard.value()[12] == 1 && croppedBoard.value()[14] == 2
            && croppedBoard.value()[17] == 0x28
            && std::equal(topLeftPixels.begin() + 4, topLeftPixels.begin() + 8,
                croppedBoard.value().begin() + 18)
            && std::equal(topLeftPixels.begin() + 12, topLeftPixels.begin() + 16,
                croppedBoard.value().begin() + 22),
        "crop a normalized right-half board into a bounded top-left TGA");
    check(!ai::cropScreenshotTga(topLeftTga.value(), {-0.1, 0.0, 0.5, 1.0})
            && !ai::cropScreenshotTga(topLeftTga.value(), {0.0, 0.0,
                std::numeric_limits<double>::quiet_NaN(), 1.0}),
        "reject out-of-bounds and non-finite normalized TGA crops");
    const auto baselineDirectory = project.path / "Tests" / "AI" / "VisualBaselines";
    std::filesystem::create_directories(baselineDirectory);
    const auto baselinePath = baselineDirectory / "game-view.tga";
    {
        std::ofstream output(baselinePath, std::ios::binary);
        output.write(reinterpret_cast<const char*>(topLeftTga.value().data()),
            static_cast<std::streamsize>(topLeftTga.value().size()));
    }
    const auto baselineBytesBefore = readFile(baselinePath);
    const auto loadedBaseline = ai::readGameViewVisualBaseline(project.path, "game-view");
    auto slightlyDifferentPixels = topLeftPixels;
    slightlyDifferentPixels[0] = 5;
    slightlyDifferentPixels[8] = 235;
    const auto slightlyDifferent = ai::encodeGameTestScreenshotTga(2, 2, slightlyDifferentPixels, true);
    const auto visualMatch = slightlyDifferent && loadedBaseline
        ? ai::compareGameViewScreenshotTga(slightlyDifferent.value(), loadedBaseline.value(), {8, 0.25})
        : core::Result<ai::VisualBaselineComparison>::failure({core::ErrorCode::InternalError,
            "visual comparison fixture was not created"});
    check(loadedBaseline && loadedBaseline.value() == topLeftTga.value()
            && visualMatch && visualMatch.value().passed && visualMatch.value().differentPixels == 1
            && visualMatch.value().comparedPixels == 4 && visualMatch.value().maxChannelDifference == 20,
        "read an existing project-local baseline and compare channel/pixel tolerances");
    auto bottomOriginBaseline = topLeftTga.value();
    bottomOriginBaseline[17] = 0x08;
    std::copy_n(topLeftTga.value().data() + 18 + 8, 8, bottomOriginBaseline.data() + 18);
    std::copy_n(topLeftTga.value().data() + 18, 8, bottomOriginBaseline.data() + 18 + 8);
    const auto originNormalized = ai::compareGameViewScreenshotTga(topLeftTga.value(), bottomOriginBaseline);
    check(originNormalized && originNormalized.value().passed && originNormalized.value().differentPixels == 0,
        "normalize a bottom-origin TGA baseline against a top-origin Game View capture");
    const auto visualMismatch = slightlyDifferent && loadedBaseline
        ? ai::compareGameViewScreenshotTga(slightlyDifferent.value(), loadedBaseline.value(), {8, 0.249})
        : core::Result<ai::VisualBaselineComparison>::failure({core::ErrorCode::InternalError,
            "visual comparison fixture was not created"});
    const auto onePixelImage = ai::encodeGameTestScreenshotTga(1, 1,
        std::span<const std::uint8_t>{topLeftPixels}.first(4), true);
    check(visualMismatch && !visualMismatch.value().passed && onePixelImage && loadedBaseline
            && !ai::compareGameViewScreenshotTga(onePixelImage.value(), loadedBaseline.value()),
        "fail above the pixel-fraction threshold and reject different baseline dimensions");
    const std::array<ai::VisualBaselineMaskRect, 1> dynamicRegions{{{0, 1, 1, 1}}};
    const auto maskedComparison = slightlyDifferent && loadedBaseline
        ? ai::compareGameViewScreenshotTga(slightlyDifferent.value(), loadedBaseline.value(),
            {8, 0.0}, dynamicRegions)
        : core::Result<ai::VisualBaselineComparison>::failure({core::ErrorCode::InternalError,
            "visual comparison fixture was not created"});
    const std::array<ai::VisualBaselineMaskRect, 1> outOfBoundsMask{{{1, 1, 2, 1}}};
    const std::array<ai::VisualBaselineMaskRect, 1> allPixelsMasked{{{0, 0, 2, 2}}};
    check(maskedComparison && maskedComparison.value().passed
            && maskedComparison.value().differentPixels == 0
            && maskedComparison.value().comparedPixels == 3
            && maskedComparison.value().excludedPixels == 1
            && !ai::compareGameViewScreenshotTga(slightlyDifferent.value(), loadedBaseline.value(),
                {}, outOfBoundsMask)
            && !ai::compareGameViewScreenshotTga(slightlyDifferent.value(), loadedBaseline.value(),
                {}, allPixelsMasked),
        "ignore a declared dynamic region, report excluded pixels, and reject unsafe masks");
    check(!ai::readGameViewVisualBaseline(project.path, "../outside")
            && !ai::readGameViewVisualBaseline(project.path, "missing")
            && readFile(baselinePath) == baselineBytesBefore,
        "reject unsafe or missing baseline IDs and never modify the authored reference image");
    check(!ai::encodeGameTestScreenshotTga(0, 2, topLeftPixels, true)
        && !ai::encodeGameTestScreenshotTga(2, 2, std::span<const std::uint8_t>{topLeftPixels}.first(15), true),
        "reject invalid Game View readback dimensions and incomplete pixel buffers");
    auto invalidTga = onePixelTga;
    invalidTga[2] = 10;
    check(!ai::writeGameTestEvidence(project.path, inputText.value(), invalidTga),
        "reject non-true-color or compressed TGA attachment");
    invalidTga = onePixelTga;
    invalidTga[12] = 1;
    invalidTga[13] = 0x20;
    check(!ai::writeGameTestEvidence(project.path, inputText.value(), invalidTga),
        "reject TGA dimensions above the image budget");
    check(readFile(authoredFile) == authoredBefore,
        "screenshot evidence export leaves authored assets unchanged");

    std::string oversized(ai::maxGameTestEvidenceBytes + 1, 'x');
    oversized.replace(0, std::string{"ASTRO_AI_GAME_TEST_REPORT 1\n"}.size(),
        "ASTRO_AI_GAME_TEST_REPORT 1\n");
    check(!ai::writeGameTestEvidence(project.path, oversized), "reject reports over 1 MiB");
    check(!ai::parseGameTestEvidence(oversized), "reader rejects reports over the 1 MiB limit");
    const auto oversizedEvidencePath = project.path / ".astro" / "AIReports" / "report-1-1"
        / "report.astro-ai-report";
    std::filesystem::create_directories(oversizedEvidencePath.parent_path());
    {
        std::ofstream output(oversizedEvidencePath, std::ios::binary);
        output.write(oversized.data(), static_cast<std::streamsize>(oversized.size()));
    }
    check(!ai::readGameTestEvidence(project.path, oversizedEvidencePath),
        "project reader rejects an oversized saved envelope before loading it");
    check(!ai::writeGameTestEvidence(project.path, "ASTRO_AI_GAME_TEST_REPORT 99\n"),
        "reject unknown report format versions");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 99\nprovider puzzle\n"),
        "reader rejects unknown report format versions");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\nlog unterminated"),
        "reader rejects a truncated final field");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\n\n"),
        "reader rejects empty fields between records");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\nlog bad\\qescape\n"),
        "reader rejects unknown escape sequences");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\nlog noncanonical\\x41\n"),
        "reader rejects noncanonical hexadecimal escapes");
    check(!ai::writeGameTestEvidence(project.path,
            "ASTRO_AI_GAME_TEST_REPORT 1\nlog noncanonical\\x41\n"),
        "writer rejects noncanonical hexadecimal escapes before persisting a report");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\nlog invalid\tcontrol\n"),
        "reader rejects unescaped control characters");
    check(!ai::parseGameTestEvidence("ASTRO_AI_GAME_TEST_REPORT 1\nlog \xc0\xaf\n"),
        "reader rejects malformed UTF-8");
    check(!ai::writeGameTestEvidence(project.path, "ASTRO_AI_GAME_TEST_REPORT 1\nlog invalid\tcontrol\n"),
        "reject unescaped control characters in direct writer input");
    check(!ai::writeGameTestEvidence(project.path, "ASTRO_AI_GAME_TEST_REPORT 1\nlog bad\\qescape\n"),
        "reject malformed escape sequences in direct writer input");

    const auto escapeProject = project.path / "escape-project";
    const auto outsideMetadata = project.path / "outside-metadata";
    std::filesystem::create_directories(escapeProject);
    std::filesystem::create_directories(outsideMetadata);
    check(first && !ai::readGameTestEvidence(escapeProject, first.value()),
        "project reader rejects a valid evidence file outside the requested project root");
    std::error_code symlinkError;
    std::filesystem::create_directory_symlink(outsideMetadata, escapeProject / ".astro", symlinkError);
    if (!symlinkError)
    {
        check(!ai::writeGameTestEvidence(escapeProject, campaignText.value()),
            "reject a project metadata symlink that resolves outside its root");
        check(!std::filesystem::exists(outsideMetadata / "AIReports"),
            "do not create report directories through an outside-pointing metadata symlink");
    }
    else std::cout << "SYMLINK CHECK SKIPPED: " << symlinkError.message() << '\n';

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Game-test evidence serialization and project isolation checks passed\n";
    return EXIT_SUCCESS;
}
