#include "astro/ai/PuzzleTestScenarioFile.hpp"

#include "astro/runtime/PuzzleLevel.hpp"

#include <charconv>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

namespace astro::ai
{
namespace
{
core::Error scenarioError(const core::ErrorCode code, std::string message)
{
    return {code, std::move(message)};
}

bool validId(const std::string_view id)
{
    if (id.empty() || id.size() > maxPuzzleGameTestIdBytes) return false;
    for (const unsigned char value : id)
        if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
            || (value >= '0' && value <= '9') || value == '-' || value == '_')) return false;
    return true;
}

bool containedBy(const std::filesystem::path& path, const std::filesystem::path& root)
{
    const auto relative = path.lexically_relative(root);
    if (relative.empty() || relative.is_absolute()) return false;
    const auto first = relative.begin();
    return first != relative.end() && *first != std::filesystem::path("..")
        && relative != std::filesystem::path(".");
}

template <typename Integer>
bool parseUnsigned(const std::string_view text, Integer& value)
{
    static_assert(std::is_unsigned_v<Integer>);
    if (text.empty()) return false;
    std::uint64_t parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed, 10);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()
        || parsed > static_cast<std::uint64_t>(std::numeric_limits<Integer>::max())) return false;
    value = static_cast<Integer>(parsed);
    return true;
}

bool nextToken(std::istringstream& line, std::string& value)
{
    line >> std::ws;
    return static_cast<bool>(line >> value);
}

bool lineFinished(std::istringstream& line)
{
    line >> std::ws;
    return line.eof();
}

core::Result<std::string> readBoundedFile(const std::filesystem::path& path)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > maxPuzzleTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test scenario file is unavailable or exceeds 64 KiB"));
    std::ifstream input(path, std::ios::binary);
    if (!input) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not open Puzzle test scenario file"));
    std::string text;
    text.reserve(static_cast<std::size_t>(size));
    char byte = 0;
    while (input.get(byte))
    {
        if (text.size() >= maxPuzzleTestScenarioFileBytes)
            return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Puzzle test scenario file grew beyond 64 KiB while reading"));
        text.push_back(byte);
    }
    if (!input.eof()) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not read the complete Puzzle test scenario file"));
    return core::Result<std::string>::success(std::move(text));
}
}

core::Result<PuzzleGameTestScenario> parsePuzzleTestScenario(std::string_view text,
    std::string scenarioId, runtime::PuzzleLevelDefinition level)
{
    if (!validId(scenarioId))
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    if (text.empty() || text.size() > maxPuzzleTestScenarioFileBytes)
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test scenario text is empty or exceeds 64 KiB"));
    for (const unsigned char byte : text)
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Puzzle test scenario format accepts ASCII text and line whitespace only"));

    PuzzleGameTestScenario scenario;
    scenario.id = std::move(scenarioId);
    scenario.level = std::move(level);
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string lineText;
    std::size_t lineNumber = 0;
    bool headerSeen = false;
    bool levelSeen = false;
    bool finalScoreSeen = false;
    bool finalFingerprintSeen = false;
    bool endSeen = false;
    bool finalSectionStarted = false;
    bool scenarioLevelMatches = false;

    while (std::getline(input, lineText))
    {
        ++lineNumber;
        std::istringstream line(lineText);
        line.imbue(std::locale::classic());
        std::string token;
        if (!nextToken(line, token)) continue;
        if (!headerSeen)
        {
            std::uint32_t version = 0;
            std::string versionToken;
            if (token != "ASTRO_PUZZLE_TEST" || !nextToken(line, versionToken)
                || !parseUnsigned(versionToken, version) || version != 1 || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Puzzle test scenario must start with 'ASTRO_PUZZLE_TEST 1'"));
            headerSeen = true;
            continue;
        }
        if (endSeen)
            return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Unexpected data follows Puzzle test scenario END"));

        if (token == "LEVEL")
        {
            std::string levelId;
            if (levelSeen || finalSectionStarted || !nextToken(line, levelId) || !validId(levelId)
                || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Invalid or duplicate Puzzle test LEVEL at line " + std::to_string(lineNumber)));
            levelSeen = true;
            scenarioLevelMatches = levelId == scenario.level.id;
            if (!scenarioLevelMatches)
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::VersionMismatch,
                    "Puzzle test scenario references a different authored level"));
        }
        else if (token == "MOVE")
        {
            if (!levelSeen || finalSectionStarted || scenario.actions.size() >= maxPuzzleGameTestActions)
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                    "Puzzle test MOVE is misplaced or exceeds the action limit"));
            std::uint64_t firstColumn = 0, firstRow = 0, secondColumn = 0, secondRow = 0;
            std::string columnA, rowA, columnB, rowB, acceptedToken, scoreToken, value;
            if (!nextToken(line, columnA) || !parseUnsigned(columnA, firstColumn)
                || !nextToken(line, rowA) || !parseUnsigned(rowA, firstRow)
                || !nextToken(line, columnB) || !parseUnsigned(columnB, secondColumn)
                || !nextToken(line, rowB) || !parseUnsigned(rowB, secondRow)
                || !nextToken(line, value) || value != "ACCEPTED"
                || !nextToken(line, acceptedToken)
                || !nextToken(line, value) || value != "SCORE"
                || !nextToken(line, scoreToken) || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Malformed Puzzle test MOVE at line " + std::to_string(lineNumber)));
            if (firstColumn >= scenario.level.width || firstRow >= scenario.level.height
                || secondColumn >= scenario.level.width || secondRow >= scenario.level.height)
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                    "Puzzle test MOVE coordinates are outside the authored board"));
            PuzzleTestAction action;
            action.first = {static_cast<std::size_t>(firstColumn), static_cast<std::size_t>(firstRow)};
            action.second = {static_cast<std::size_t>(secondColumn), static_cast<std::size_t>(secondRow)};
            if (acceptedToken == "true") action.expectedAccepted = true;
            else if (acceptedToken == "false") action.expectedAccepted = false;
            else if (acceptedToken != "any")
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Puzzle test MOVE ACCEPTED value must be true, false or any"));
            if (scoreToken != "any")
            {
                std::uint64_t expectedScore = 0;
                if (!parseUnsigned(scoreToken, expectedScore))
                    return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "Puzzle test MOVE SCORE must be an unsigned integer or any"));
                action.expectedScore = expectedScore;
            }
            scenario.actions.push_back(action);
        }
        else if (token == "FINAL_SCORE")
        {
            std::string expectedToken;
            if (!levelSeen || finalScoreSeen || !nextToken(line, expectedToken) || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Malformed or duplicate Puzzle test FINAL_SCORE"));
            finalScoreSeen = true;
            finalSectionStarted = true;
            if (expectedToken != "any")
            {
                std::uint64_t expectedScore = 0;
                if (!parseUnsigned(expectedToken, expectedScore))
                    return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "Puzzle test FINAL_SCORE must be an unsigned integer or any"));
                scenario.expectedFinalScore = expectedScore;
            }
        }
        else if (token == "FINAL_FINGERPRINT")
        {
            std::string expectedToken;
            if (!levelSeen || finalFingerprintSeen || !nextToken(line, expectedToken) || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Malformed or duplicate Puzzle test FINAL_FINGERPRINT"));
            finalFingerprintSeen = true;
            finalSectionStarted = true;
            if (expectedToken != "any")
            {
                std::uint64_t expectedFingerprint = 0;
                if (!parseUnsigned(expectedToken, expectedFingerprint))
                    return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "Puzzle test FINAL_FINGERPRINT must be an unsigned integer or any"));
                scenario.expectedFinalFingerprint = expectedFingerprint;
            }
        }
        else if (token == "END")
        {
            if (!levelSeen || !finalScoreSeen || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Puzzle test END requires LEVEL and FINAL_SCORE and cannot have extra fields"));
            endSeen = true;
        }
        else
        {
            return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Unknown Puzzle test directive at line " + std::to_string(lineNumber)));
        }
    }
    if (!headerSeen || !scenarioLevelMatches || !endSeen)
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
            "Puzzle test scenario is missing its header, matching level or END"));
    return core::Result<PuzzleGameTestScenario>::success(std::move(scenario));
}

core::Result<PuzzleGameTestScenario> readPuzzleTestScenario(const std::filesystem::path& projectRoot,
    std::string scenarioId)
{
    if (!validId(scenarioId))
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root))
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Puzzle test project root does not exist"));
    const auto testsDirectory = std::filesystem::canonical(root / "Tests" / "AI", error);
    if (error || !containedBy(testsDirectory, root))
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test directory must resolve beneath the project root"));
    const auto file = std::filesystem::canonical(testsDirectory / (scenarioId + ".astro-puzzle-test"), error);
    if (error || !containedBy(file, testsDirectory) || !std::filesystem::is_regular_file(file))
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Puzzle test scenario was not found inside Tests/AI"));
    auto contents = readBoundedFile(file);
    if (!contents) return core::Result<PuzzleGameTestScenario>::failure(contents.error());

    std::string levelId;
    std::istringstream scan(contents.value());
    std::string lineText;
    while (std::getline(scan, lineText))
    {
        std::istringstream line(lineText);
        line.imbue(std::locale::classic());
        std::string directive;
        if (nextToken(line, directive) && directive == "LEVEL")
        {
            if (!nextToken(line, levelId) || !validId(levelId) || !lineFinished(line))
                return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "Puzzle test scenario has an invalid LEVEL reference"));
            break;
        }
    }
    if (levelId.empty())
        return core::Result<PuzzleGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
            "Puzzle test scenario has no LEVEL directive"));
    auto level = runtime::PuzzleLevelFile::read(root, levelId);
    if (!level) return core::Result<PuzzleGameTestScenario>::failure(level.error());
    return parsePuzzleTestScenario(contents.value(), std::move(scenarioId), std::move(level).value());
}

core::Result<PuzzleGameTestReport> runPuzzleTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId, const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<PuzzleGameTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle test run was cancelled"});
    auto scenario = readPuzzleTestScenario(projectRoot, std::move(scenarioId));
    if (!scenario) return core::Result<PuzzleGameTestReport>::failure(scenario.error());
    return runPuzzleGameTest(scenario.value(), cancellation);
}

core::Result<std::string> serializePuzzleTestScenario(const PuzzleGameTestScenario& scenario)
{
    if (!validId(scenario.id) || !validId(scenario.level.id)
        || scenario.actions.size() > maxPuzzleGameTestActions
        || !runtime::validatePuzzleLevel(scenario.level))
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle test scenario fields are invalid or exceed supported limits"));
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "ASTRO_PUZZLE_TEST 1\nLEVEL " << scenario.level.id << '\n';
    for (const auto& action : scenario.actions)
    {
        if (action.first.column >= scenario.level.width || action.first.row >= scenario.level.height
            || action.second.column >= scenario.level.width || action.second.row >= scenario.level.height)
            return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Puzzle test action is outside the authored board"));
        output << "MOVE " << action.first.column << ' ' << action.first.row << ' '
               << action.second.column << ' ' << action.second.row << " ACCEPTED ";
        if (action.expectedAccepted) output << (*action.expectedAccepted ? "true" : "false");
        else output << "any";
        output << " SCORE ";
        if (action.expectedScore) output << *action.expectedScore;
        else output << "any";
        output << '\n';
    }
    output << "FINAL_SCORE ";
    if (scenario.expectedFinalScore) output << *scenario.expectedFinalScore;
    else output << "any";
    output << '\n' << "FINAL_FINGERPRINT ";
    if (scenario.expectedFinalFingerprint) output << *scenario.expectedFinalFingerprint;
    else output << "any";
    output << "\nEND\n";
    auto text = output.str();
    if (text.size() > maxPuzzleTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Serialized Puzzle test scenario exceeds 64 KiB"));
    return core::Result<std::string>::success(std::move(text));
}
}
