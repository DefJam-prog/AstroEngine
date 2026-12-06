#include "astro/ai/GameTestSuiteRunner.hpp"

#include "astro/ai/PhysicsTestScenarioFile.hpp"
#include "astro/ai/PuzzleCampaignTestScenarioFile.hpp"
#include "astro/ai/PuzzleTestScenarioFile.hpp"
#include "astro/ai/RuntimeInputTestScenarioFile.hpp"
#if defined(ASTRO_AI_HAS_SAVE_TESTER)
#include "astro/ai/PuzzleSaveTestRunner.hpp"
#include "astro/runtime/PuzzleLevel.hpp"
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <system_error>
#include <utility>

namespace astro::ai
{
namespace
{
core::Error suiteError(const core::ErrorCode code, std::string message)
{
    return {code, std::move(message)};
}

bool validId(const std::string_view id)
{
    return !id.empty() && id.size() <= 64
        && std::all_of(id.begin(), id.end(), [](const unsigned char value) {
            return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
                || (value >= '0' && value <= '9') || value == '-' || value == '_';
        });
}

bool containedBy(const std::filesystem::path& path, const std::filesystem::path& root)
{
    const auto relative = path.lexically_relative(root);
    if (relative.empty() || relative.is_absolute()) return false;
    const auto first = relative.begin();
    return first != relative.end() && *first != std::filesystem::path("..")
        && relative != std::filesystem::path(".");
}

const char* kindName(const GameTestSuiteCaseKind kind) noexcept
{
    switch (kind)
    {
    case GameTestSuiteCaseKind::Puzzle: return "PUZZLE";
    case GameTestSuiteCaseKind::Campaign: return "CAMPAIGN";
    case GameTestSuiteCaseKind::Physics: return "PHYSICS";
    case GameTestSuiteCaseKind::RuntimeInput: return "INPUT";
    case GameTestSuiteCaseKind::PuzzleSave:
#if defined(ASTRO_AI_HAS_SAVE_TESTER)
        return "SAVE";
#else
        return "";
#endif
    case GameTestSuiteCaseKind::CSharp: return "CSHARP";
    }
    return "";
}

bool parseKind(const std::string_view text, GameTestSuiteCaseKind& kind) noexcept
{
    if (text == "PUZZLE") kind = GameTestSuiteCaseKind::Puzzle;
    else if (text == "CAMPAIGN") kind = GameTestSuiteCaseKind::Campaign;
    else if (text == "PHYSICS") kind = GameTestSuiteCaseKind::Physics;
    else if (text == "INPUT") kind = GameTestSuiteCaseKind::RuntimeInput;
#if defined(ASTRO_AI_HAS_SAVE_TESTER)
    else if (text == "SAVE") kind = GameTestSuiteCaseKind::PuzzleSave;
#endif
    else if (text == "CSHARP") kind = GameTestSuiteCaseKind::CSharp;
    else return false;
    return true;
}

bool validDefinition(const GameTestSuiteDefinition& suite, std::string& diagnostic)
{
    if (!validId(suite.id)) diagnostic = "Game test suite ID must contain 1-64 ASCII letters, digits, '-' or '_'";
    else if (suite.cases.empty() || suite.cases.size() > maxGameTestSuiteCases)
        diagnostic = "Game test suite must contain 1-32 cases";
    else
    {
        std::set<std::pair<GameTestSuiteCaseKind, std::string>> unique;
        for (const auto& testCase : suite.cases)
        {
            if (!validId(testCase.scenarioId) || !*kindName(testCase.kind))
            {
                diagnostic = "Game test suite case kind or scenario ID is invalid";
                break;
            }
            if (!unique.emplace(testCase.kind, testCase.scenarioId).second)
            {
                diagnostic = "Game test suite contains a duplicate case";
                break;
            }
        }
    }
    return diagnostic.empty();
}

std::string boundedDiagnostic(const std::string_view value)
{
    if (value.size() <= maxGameTestSuiteDiagnosticBytes) return std::string(value);
    std::string result(value.substr(0, maxGameTestSuiteDiagnosticBytes - 16));
    result += " [truncated]";
    return result;
}

std::string collectProviderLog(const std::vector<std::string>& log)
{
    std::string collected;
    for (const auto& entry : log)
    {
        const auto separatorBytes = collected.empty() ? std::size_t{0} : std::size_t{1};
        const auto remainingBytes = maxGameTestSuiteDiagnosticBytes - collected.size();
        if (separatorBytes > remainingBytes || entry.size() > remainingBytes - separatorBytes)
        {
            constexpr std::string_view marker{"[provider log truncated]"};
            const auto markerWithSeparator = collected.empty()
                ? marker : std::string_view{"\n[provider log truncated]"};
            const auto contentLimit = maxGameTestSuiteDiagnosticBytes - markerWithSeparator.size();
            if (collected.size() > contentLimit) collected.resize(contentLimit);
            collected.append(markerWithSeparator);
            break;
        }
        if (separatorBytes != 0) collected.push_back('\n');
        collected += entry;
    }
    return collected;
}

std::string quoteReportText(const std::string_view value)
{
    std::string result{"\""};
    for (const unsigned char byte : value)
    {
        if (byte == '\\' || byte == '"') { result.push_back('\\'); result.push_back(static_cast<char>(byte)); }
        else if (byte == '\n') result += "\\n";
        else if (byte == '\r') result += "\\r";
        else if (byte == '\t') result += "\\t";
        else if (byte >= 0x20) result.push_back(static_cast<char>(byte));
    }
    result.push_back('"');
    return result;
}

void appendCaseResult(GameTestSuiteReport& suite, const GameTestSuiteCase& testCase,
    const bool passed, const bool replayMatches, std::string summary, std::string diagnostic = {},
    const bool replayChecked = true)
{
    suite.cases.push_back({testCase.kind, testCase.scenarioId, passed, replayChecked, replayMatches,
        boundedDiagnostic(summary), boundedDiagnostic(diagnostic), {}, false, false, 0, 0, 0, {}});
    suite.log.push_back(std::string{kindName(testCase.kind)} + " " + testCase.scenarioId
        + (passed ? " passed" : " failed"));
    if (passed) ++suite.passedCases;
    else ++suite.failedCases;
}

core::Result<std::string> readBoundedFile(const std::filesystem::path& path)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > maxGameTestSuiteFileBytes)
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
            "Game test suite file is empty, unavailable, or exceeds 16 KiB"));
    std::ifstream input(path, std::ios::binary);
    if (!input) return core::Result<std::string>::failure(suiteError(core::ErrorCode::IoError,
        "Could not open game test suite file"));
    std::string text(static_cast<std::size_t>(size), '\0');
    input.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (!input || input.peek() != std::char_traits<char>::eof())
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::IoError,
            "Game test suite changed or could not be read completely"));
    return core::Result<std::string>::success(std::move(text));
}
}

core::Result<GameTestSuiteDefinition> parseGameTestSuite(const std::string_view text, std::string suiteId)
{
    auto failure = [](const core::ErrorCode code, std::string message) {
        return core::Result<GameTestSuiteDefinition>::failure(suiteError(code, std::move(message)));
    };
    if (!validId(suiteId)) return failure(core::ErrorCode::ValidationError,
        "Game test suite ID must contain 1-64 ASCII letters, digits, '-' or '_'");
    if (text.empty() || text.size() > maxGameTestSuiteFileBytes)
        return failure(core::ErrorCode::ValidationError, "Game test suite text is empty or exceeds 16 KiB");
    for (const unsigned char byte : text)
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return failure(core::ErrorCode::ParseError, "Game test suite format accepts ASCII text and line whitespace only");

    std::istringstream input{std::string(text)};
    std::string line;
    if (!std::getline(input, line) || (line != "ASTRO_GAME_TEST_SUITE 1" && line != "ASTRO_GAME_TEST_SUITE 1\r"))
        return failure(core::ErrorCode::ParseError, "Game test suite header or version is invalid");

    GameTestSuiteDefinition suite;
    suite.id = std::move(suiteId);
    bool sawId = false;
    bool sawEnd = false;
    while (std::getline(input, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::istringstream record(line);
        std::string directive;
        record >> directive;
        if (directive == "ID")
        {
            std::string value;
            if (sawId || !(record >> value) || value != suite.id || (record >> directive))
                return failure(core::ErrorCode::ParseError, "Game test suite ID record is missing, duplicated, or mismatched");
            sawId = true;
        }
        else if (directive == "CASE")
        {
            std::string kindText, scenarioId;
            GameTestSuiteCaseKind kind{};
            if (!sawId || sawEnd || !(record >> kindText >> scenarioId) || (record >> directive)
                || !parseKind(kindText, kind) || !validId(scenarioId)
                || suite.cases.size() >= maxGameTestSuiteCases)
                return failure(core::ErrorCode::ParseError, "Game test suite CASE record is invalid or exceeds 32 cases");
            suite.cases.push_back({kind, std::move(scenarioId)});
        }
        else if (directive == "END")
        {
            if (!sawId || sawEnd || (record >> directive))
                return failure(core::ErrorCode::ParseError, "Game test suite END record is invalid");
            sawEnd = true;
            while (std::getline(input, line))
                if (!line.empty() && line != "\r")
                    return failure(core::ErrorCode::ParseError, "Game test suite contains data after END");
            break;
        }
        else return failure(core::ErrorCode::ParseError, "Game test suite contains an unknown directive");
    }
    std::string diagnostic;
    if (!sawEnd || !validDefinition(suite, diagnostic))
        return failure(core::ErrorCode::ValidationError,
            diagnostic.empty() ? "Game test suite is missing END" : std::move(diagnostic));
    return core::Result<GameTestSuiteDefinition>::success(std::move(suite));
}

core::Result<std::string> serializeGameTestSuite(const GameTestSuiteDefinition& suite)
{
    std::string diagnostic;
    if (!validDefinition(suite, diagnostic))
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError, std::move(diagnostic)));
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "ASTRO_GAME_TEST_SUITE 1\nID " << suite.id << '\n';
    for (const auto& testCase : suite.cases)
        output << "CASE " << kindName(testCase.kind) << ' ' << testCase.scenarioId << '\n';
    output << "END\n";
    auto result = output.str();
    if (result.size() > maxGameTestSuiteFileBytes)
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
            "Serialized game test suite exceeds 16 KiB"));
    return core::Result<std::string>::success(std::move(result));
}

core::Result<GameTestSuiteDefinition> readGameTestSuite(const std::filesystem::path& projectRoot,
    std::string suiteId)
{
    if (!validId(suiteId)) return core::Result<GameTestSuiteDefinition>::failure(suiteError(
        core::ErrorCode::ValidationError, "Game test suite ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root, error) || error)
        return core::Result<GameTestSuiteDefinition>::failure(suiteError(core::ErrorCode::NotFound,
            "Game test suite project root is missing or is not a directory"));
    const auto relative = std::filesystem::path{"Tests"} / "AI" / (suiteId + ".astro-game-test-suite");
    const auto path = std::filesystem::canonical(root / relative, error);
    if (error || !containedBy(path, root) || path != root / relative)
        return core::Result<GameTestSuiteDefinition>::failure(suiteError(core::ErrorCode::PermissionDenied,
            "Game test suite path is missing or escapes the project"));
    if (!std::filesystem::is_regular_file(path, error) || error)
        return core::Result<GameTestSuiteDefinition>::failure(suiteError(core::ErrorCode::PermissionDenied,
            "Game test suite must be a regular project file"));
    auto text = readBoundedFile(path);
    if (!text) return core::Result<GameTestSuiteDefinition>::failure(text.error());
    return parseGameTestSuite(text.value(), std::move(suiteId));
}

core::Result<CSharpGameTestScenario> readCSharpGameTestScenario(
    const std::filesystem::path& projectRoot, const std::string_view scenarioId)
{
    auto failure = [](const core::ErrorCode code, std::string message) {
        return core::Result<CSharpGameTestScenario>::failure(suiteError(code, std::move(message)));
    };
    if (!validId(scenarioId)) return failure(core::ErrorCode::ValidationError,
        "C# game test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'");
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root, error) || error)
        return failure(core::ErrorCode::NotFound, "C# game test project root is missing or is not a directory");
    const auto relative = std::filesystem::path{"Tests"} / "AI"
        / (std::string(scenarioId) + ".astro-csharp-game-test");
    const auto path = std::filesystem::canonical(root / relative, error);
    if (error || !containedBy(path, root) || path != root / relative
        || !std::filesystem::is_regular_file(path, error) || error)
        return failure(core::ErrorCode::PermissionDenied,
            "C# game test must be a regular file at its fixed Tests/AI project path");
    auto contents = readBoundedFile(path);
    if (!contents) return failure(contents.error().code, contents.error().message);
    for (const unsigned char byte : contents.value())
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return failure(core::ErrorCode::ParseError, "C# game test format accepts ASCII text and line whitespace only");

    std::istringstream input(contents.value());
    std::string line;
    if (!std::getline(input, line) || (line != "ASTRO_CSHARP_GAME_TEST 1" && line != "ASTRO_CSHARP_GAME_TEST 1\r"))
        return failure(core::ErrorCode::ParseError, "C# game test header or version is invalid");
    CSharpGameTestScenario scenario;
    scenario.id = std::string(scenarioId);
    bool sawId = false, sawScript = false, sawEntity = false, sawSteps = false, sawExpected = false, sawEnd = false;
    const auto parseUnsigned = [](const std::string& value, std::uint64_t& destination) {
        if (value.empty()) return false;
        const auto [end, status] = std::from_chars(value.data(), value.data() + value.size(), destination);
        return status == std::errc{} && end == value.data() + value.size();
    };
    const auto parseDouble = [](const std::string& value, double& destination) {
        if (value.empty()) return false;
        const auto [end, status] = std::from_chars(value.data(), value.data() + value.size(), destination,
            std::chars_format::general);
        return status == std::errc{} && end == value.data() + value.size() && std::isfinite(destination);
    };
    while (std::getline(input, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::istringstream record(line);
        std::string directive;
        record >> directive;
        if (directive == "ID")
        {
            std::string value;
            if (sawId || !(record >> value) || value != scenario.id || (record >> directive))
                return failure(core::ErrorCode::ParseError, "C# game test ID record is missing, duplicated, or mismatched");
            sawId = true;
        }
        else if (directive == "SCRIPT")
        {
            std::string value; std::uint64_t parsed{};
            if (!sawId || sawScript || !(record >> value) || (record >> directive) || !parseUnsigned(value, parsed) || parsed == 0)
                return failure(core::ErrorCode::ParseError, "C# game test SCRIPT record must contain one non-zero AssetId");
            scenario.scriptAssetId = parsed; sawScript = true;
        }
        else if (directive == "ENTITY")
        {
            std::string value; std::uint64_t parsed{};
            if (!sawId || sawEntity || !(record >> value) || (record >> directive) || !parseUnsigned(value, parsed) || parsed == 0)
                return failure(core::ErrorCode::ParseError, "C# game test ENTITY record must contain one non-zero entity ID");
            scenario.entityId = parsed; sawEntity = true;
        }
        else if (directive == "STEPS")
        {
            std::string value; std::uint64_t parsed{};
            if (!sawId || sawSteps || !(record >> value) || (record >> directive)
                || !parseUnsigned(value, parsed) || parsed == 0 || parsed > 10000)
                return failure(core::ErrorCode::ParseError, "C# game test STEPS must be between 1 and 10000");
            scenario.fixedSteps = static_cast<std::uint32_t>(parsed); sawSteps = true;
        }
        else if (directive == "EXPECT_POSITION")
        {
            std::array<std::string, 4> values;
            if (!sawId || sawExpected || !(record >> values[0] >> values[1] >> values[2] >> values[3])
                || (record >> directive)
                || !parseDouble(values[0], scenario.expectedPosition[0])
                || !parseDouble(values[1], scenario.expectedPosition[1])
                || !parseDouble(values[2], scenario.expectedPosition[2])
                || !parseDouble(values[3], scenario.tolerance)
                || scenario.tolerance <= 0.0 || scenario.tolerance > 1000.0)
                return failure(core::ErrorCode::ParseError,
                    "C# game test EXPECT_POSITION needs three finite values and tolerance in (0,1000]");
            sawExpected = true;
        }
        else if (directive == "END")
        {
            if (!sawId || sawEnd || (record >> directive))
                return failure(core::ErrorCode::ParseError, "C# game test END record is invalid");
            sawEnd = true;
            while (std::getline(input, line))
                if (!line.empty() && line != "\r")
                    return failure(core::ErrorCode::ParseError, "C# game test contains data after END");
            break;
        }
        else return failure(core::ErrorCode::ParseError, "C# game test contains an unknown directive");
    }
    if (!sawId || !sawScript || !sawEntity || !sawSteps || !sawExpected || !sawEnd)
        return failure(core::ErrorCode::ValidationError, "C# game test is missing a required record");
    return core::Result<CSharpGameTestScenario>::success(std::move(scenario));
}

core::Result<GameTestSuiteReport> runGameTestSuiteFromProject(const std::filesystem::path& projectRoot,
    std::string suiteId, const scene::Scene& activeScene, const std::stop_token cancellation,
    CSharpGameTestExecutor csharpExecutor)
{
    auto definition = readGameTestSuite(projectRoot, std::move(suiteId));
    if (!definition) return core::Result<GameTestSuiteReport>::failure(definition.error());

    GameTestSuiteReport report;
    report.suiteId = definition.value().id;
    report.cases.reserve(definition.value().cases.size());
    for (const auto& testCase : definition.value().cases)
    {
        if (cancellation.stop_requested()) return core::Result<GameTestSuiteReport>::failure(suiteError(
            core::ErrorCode::Cancelled, "Game test suite run was cancelled"));
        if (testCase.kind == GameTestSuiteCaseKind::Puzzle)
        {
            auto result = runPuzzleTestScenarioFromProject(projectRoot, testCase.scenarioId, cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false, "Puzzle scenario could not run", result.error().message);
            }
            else
            {
                appendCaseResult(report, testCase, result.value().passed, result.value().deterministicReplayMatches,
                    "actions=" + std::to_string(result.value().actionsCompleted) + ", score="
                        + std::to_string(result.value().finalScore), collectProviderLog(result.value().log));
                report.cases.back().puzzleVisualState = result.value().finalSnapshot;
            }
        }
        else if (testCase.kind == GameTestSuiteCaseKind::Campaign)
        {
            auto result = runPuzzleCampaignTestScenarioFromProject(projectRoot, testCase.scenarioId, cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false, "Campaign scenario could not run", result.error().message);
            }
            else
            {
                appendCaseResult(report, testCase, result.value().passed, result.value().deterministicReplayMatches,
                    "visits=" + std::to_string(result.value().visits.size()) + ", ended="
                        + (result.value().campaignEnded ? "yes" : "no"), collectProviderLog(result.value().log));
                if (!result.value().visits.empty())
                    report.cases.back().puzzleVisualState = result.value().visits.back().finalSnapshot;
            }
        }
        else if (testCase.kind == GameTestSuiteCaseKind::Physics)
        {
            auto result = runPhysicsGameTestScenarioFromProject(projectRoot, testCase.scenarioId,
                activeScene, cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false, "Physics scenario could not run", result.error().message);
            }
            else
            {
                appendCaseResult(report, testCase, result.value().passed, result.value().deterministicReplayMatches,
                    "events=" + std::to_string(result.value().events.size()), collectProviderLog(result.value().log));
                report.cases.back().physicsVisualBodies = result.value().visualBodies;
            }
        }
        else if (testCase.kind == GameTestSuiteCaseKind::RuntimeInput)
        {
            auto result = runRuntimeInputTestFromProject(projectRoot, testCase.scenarioId, activeScene, cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false,
                    "Runtime input scenario could not run", result.error().message, false);
            }
            else appendCaseResult(report, testCase, result.value().passed, false,
                "frames=" + std::to_string(result.value().frames.size()) + ", fixedSteps="
                    + std::to_string(result.value().fixedStepCount),
                collectProviderLog(result.value().log), false);
            if (result && result.value().frames.size() <= maxGameTestVisualInputFrames
                && !result.value().frames.empty()
                && std::all_of(result.value().frames.begin(), result.value().frames.end(), [](const auto& frame) {
                    return !frame.actions.empty() && frame.actions.size() <= maxGameTestVisualInputActions;
                }))
                report.cases.back().inputVisualFrames = result.value().frames;
        }
        else if (testCase.kind == GameTestSuiteCaseKind::CSharp)
        {
            auto scenario = readCSharpGameTestScenario(projectRoot, testCase.scenarioId);
            if (!scenario)
            {
                appendCaseResult(report, testCase, false, false, "C# gameplay scenario could not be read",
                    scenario.error().message, false);
                continue;
            }
            if (!csharpExecutor)
            {
                appendCaseResult(report, testCase, false, false, "C# sandbox executor is not configured",
                    "This build has no configured isolated C# gameplay worker", false);
                continue;
            }
            auto result = csharpExecutor(scenario.value(), activeScene, cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false, "C# sandbox gameplay test failed",
                    result.error().message, false);
                continue;
            }
            bool matches = result.value().appContainer && result.value().jobObject;
            for (std::size_t axis = 0; axis < result.value().position.size(); ++axis)
                matches = matches && std::isfinite(result.value().position[axis])
                    && std::abs(result.value().position[axis] - scenario.value().expectedPosition[axis])
                        <= scenario.value().tolerance;
            std::ostringstream summary;
            summary.imbue(std::locale::classic());
            summary.precision(8);
            summary << "steps=" << scenario.value().fixedSteps << ", position=["
                << result.value().position[0] << ',' << result.value().position[1] << ','
                << result.value().position[2] << "], AppContainer="
                << (result.value().appContainer ? "yes" : "no") << ", Job="
                << (result.value().jobObject ? "yes" : "no");
            appendCaseResult(report, testCase, matches, false, summary.str(),
                (matches ? "C# lifecycle ran in the isolated worker; expected position matched"
                    : "C# result failed isolation or expected-position assertions")
                    + (result.value().log.empty() ? std::string{} : "\n" + collectProviderLog(result.value().log)), false);
            const auto* start = activeScene.transform(scenario.value().entityId);
            if (start && result.value().appContainer && result.value().jobObject
                && std::all_of(result.value().position.begin(), result.value().position.end(),
                    [](const double component) { return std::isfinite(component); }))
                report.cases.back().csharpVisualState = CSharpGameTestVisualState{
                    scenario.value().entityId, start->value.position,
                    {result.value().position[0], result.value().position[1], result.value().position[2]}};
        }
#if defined(ASTRO_AI_HAS_SAVE_TESTER)
        else
        {
            auto level = runtime::PuzzleLevelFile::read(projectRoot, testCase.scenarioId);
            if (!level)
            {
                appendCaseResult(report, testCase, false, false,
                    "Puzzle Save/Load source level could not be read", level.error().message, false);
                continue;
            }
            auto game = runtime::PuzzleGame::create(level.value());
            if (!game)
            {
                appendCaseResult(report, testCase, false, false,
                    "Puzzle Save/Load source game could not be created", game.error().message, false);
                continue;
            }
            auto result = runPuzzleSaveLoadTest(testCase.scenarioId, game.value(), cancellation);
            if (!result)
            {
                if (result.error().code == core::ErrorCode::Cancelled)
                    return core::Result<GameTestSuiteReport>::failure(result.error());
                appendCaseResult(report, testCase, false, false,
                    "Puzzle Save/Load scenario could not run", result.error().message, false);
            }
            else
            {
                appendCaseResult(report, testCase, result.value().passed, false,
                    "mutationDistinct=" + std::string{result.value().mutationWasDistinct ? "yes" : "no"}
                        + ", fingerprintMatch="
                        + (result.value().savedStateFingerprint == result.value().loadedStateFingerprint ? "yes" : "no"),
                    collectProviderLog(result.value().log), false);
                report.cases.back().puzzleVisualState = result.value().loadedPuzzleSnapshot;
            }
        }
#endif
    }
    report.passed = report.failedCases == 0 && report.passedCases == report.cases.size();
    return core::Result<GameTestSuiteReport>::success(std::move(report));
}

core::Result<void> recordGameTestSuiteCaseVisualResult(GameTestSuiteReport& report,
    const std::size_t caseIndex, const std::optional<VisualBaselineComparison>& comparison,
    const std::string_view diagnostic)
{
    if (caseIndex >= report.cases.size())
        return core::Result<void>::failure(suiteError(core::ErrorCode::NotFound,
            "Game test case index is outside the report"));
    auto& testCase = report.cases[caseIndex];
    const bool renderableProvider = testCase.kind == GameTestSuiteCaseKind::Puzzle
        || testCase.kind == GameTestSuiteCaseKind::Campaign
        || testCase.kind == GameTestSuiteCaseKind::PuzzleSave;
    const bool renderablePhysics = testCase.kind == GameTestSuiteCaseKind::Physics
        && !testCase.physicsVisualBodies.empty();
    const bool renderableInput = testCase.kind == GameTestSuiteCaseKind::RuntimeInput
        && !testCase.inputVisualFrames.empty();
    const bool renderableCSharp = testCase.kind == GameTestSuiteCaseKind::CSharp
        && testCase.csharpVisualState.has_value();
    if ((!renderableProvider || !testCase.puzzleVisualState)
        && !renderablePhysics && !renderableInput && !renderableCSharp)
        return core::Result<void>::failure(suiteError(core::ErrorCode::InvalidState,
            "Game test case has no renderer-backed visual snapshot"));
    if (diagnostic.size() > maxGameTestSuiteDiagnosticBytes
        || (comparison && (comparison->differentPixels > comparison->comparedPixels
            || (comparison->comparedPixels == 0
                && (comparison->passed || comparison->differentPixels != 0
                    || comparison->maxChannelDifference != 0)))))
        return core::Result<void>::failure(suiteError(core::ErrorCode::ValidationError,
            "Game test case visual result is invalid"));

    testCase.visualCompared = true;
    testCase.visualPassed = comparison && comparison->passed;
    testCase.visualDifferentPixels = comparison ? comparison->differentPixels : 0;
    testCase.visualComparedPixels = comparison ? comparison->comparedPixels : 0;
    testCase.visualMaxChannelDifference = comparison ? comparison->maxChannelDifference : 0;
    testCase.visualDiagnostic.assign(diagnostic);

    report.passedCases = 0;
    report.failedCases = 0;
    for (const auto& item : report.cases)
    {
        if (item.passed && (!item.visualCompared || item.visualPassed)) ++report.passedCases;
        else ++report.failedCases;
    }
    report.passed = report.failedCases == 0;
    return core::Result<void>::success();
}

core::Result<std::string> serializeGameTestSuiteReport(const GameTestSuiteReport& report)
{
    const auto passedCases = static_cast<std::size_t>(std::count_if(report.cases.begin(), report.cases.end(),
        [](const auto& testCase) { return testCase.passed && (!testCase.visualCompared || testCase.visualPassed); }));
    const auto expectedPassed = report.failedCases == 0 && report.passedCases == report.cases.size();
    const bool hasVisualResults = std::any_of(report.cases.begin(), report.cases.end(),
        [](const auto& testCase) { return testCase.visualCompared; });
    if (!validId(report.suiteId) || report.cases.empty() || report.cases.size() > maxGameTestSuiteCases
        || report.log.size() > maxGameTestSuiteCases
        || report.passedCases != passedCases || report.failedCases != report.cases.size() - passedCases
        || report.passed != expectedPassed)
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
            "Game test suite report counts or identity are invalid"));
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "ASTRO_GAME_TEST_SUITE_REPORT " << (hasVisualResults ? 2 : 1)
        << "\nSUITE " << report.suiteId << "\nRESULT "
        << (report.passed ? "PASS" : "FAIL") << "\nCOUNTS " << report.passedCases << ' '
        << report.failedCases << '\n';
    for (const auto& testCase : report.cases)
    {
        const bool hasVisualPayload = testCase.visualPassed || testCase.visualDifferentPixels != 0
            || testCase.visualComparedPixels != 0 || testCase.visualMaxChannelDifference != 0
            || !testCase.visualDiagnostic.empty();
        const bool visualProvider = testCase.kind == GameTestSuiteCaseKind::Puzzle
            || testCase.kind == GameTestSuiteCaseKind::Campaign
            || testCase.kind == GameTestSuiteCaseKind::PuzzleSave
            || (testCase.kind == GameTestSuiteCaseKind::Physics
                && !testCase.physicsVisualBodies.empty())
            || (testCase.kind == GameTestSuiteCaseKind::RuntimeInput
                && !testCase.inputVisualFrames.empty())
            || (testCase.kind == GameTestSuiteCaseKind::CSharp
                && testCase.csharpVisualState.has_value());
        const bool invalidVisual = testCase.visualCompared
            ? (!visualProvider
                || testCase.visualDifferentPixels > testCase.visualComparedPixels
                || (testCase.visualComparedPixels == 0
                    && (testCase.visualPassed || testCase.visualDifferentPixels != 0
                        || testCase.visualMaxChannelDifference != 0))
                || testCase.visualDiagnostic.size() > maxGameTestSuiteDiagnosticBytes)
            : hasVisualPayload;
        if (!validId(testCase.scenarioId) || !*kindName(testCase.kind)
            || testCase.summary.size() > maxGameTestSuiteDiagnosticBytes
            || testCase.diagnostic.size() > maxGameTestSuiteDiagnosticBytes || invalidVisual)
            return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
                "Game test suite report contains an invalid case"));
        output << "CASE " << kindName(testCase.kind) << ' ' << testCase.scenarioId << ' '
            << (testCase.passed ? "PASS" : "FAIL") << ' '
            << (!testCase.deterministicReplayChecked ? "REPLAY_NOT_CHECKED"
                : testCase.deterministicReplayMatches ? "REPLAY_MATCH" : "REPLAY_DIFFERENT") << '\n'
            << "SUMMARY " << quoteReportText(testCase.summary) << '\n'
            << "DIAGNOSTIC " << quoteReportText(testCase.diagnostic) << '\n';
        if (testCase.visualCompared)
            output << "CASE_VISUAL " << testCase.scenarioId << ' '
                << (testCase.visualPassed ? "PASS" : "FAIL") << ' '
                << testCase.visualDifferentPixels << ' ' << testCase.visualComparedPixels << ' '
                << static_cast<unsigned>(testCase.visualMaxChannelDifference) << '\n'
                << "CASE_VISUAL_DIAGNOSTIC " << quoteReportText(testCase.visualDiagnostic) << '\n';
    }
    output << "LOG_COUNT " << report.log.size() << '\n';
    for (const auto& entry : report.log)
    {
        if (entry.size() > maxGameTestSuiteDiagnosticBytes)
            return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
                "Game test suite report log entry exceeds its limit"));
        output << "LOG " << quoteReportText(entry) << '\n';
    }
    output << "END\n";
    auto result = output.str();
    if (result.size() > 256 * 1024)
        return core::Result<std::string>::failure(suiteError(core::ErrorCode::ValidationError,
            "Game test suite report exceeds 256 KiB"));
    return core::Result<std::string>::success(std::move(result));
}
}
