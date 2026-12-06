#include "astro/ai/PuzzleCampaignTestScenarioFile.hpp"

#include "astro/runtime/PuzzleCampaign.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <limits>
#include <locale>
#include <optional>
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
    if (error || size > maxPuzzleCampaignTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle campaign test file is unavailable or exceeds 64 KiB"));
    std::ifstream input(path, std::ios::binary);
    if (!input) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not open Puzzle campaign test scenario file"));
    std::string text;
    text.reserve(static_cast<std::size_t>(size));
    char byte = 0;
    while (input.get(byte))
    {
        if (text.size() >= maxPuzzleCampaignTestScenarioFileBytes)
            return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Puzzle campaign test file grew beyond 64 KiB while reading"));
        text.push_back(byte);
    }
    if (!input.eof()) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not read the complete Puzzle campaign test scenario"));
    return core::Result<std::string>::success(std::move(text));
}
}

core::Result<PuzzleCampaignGameTestScenario> parsePuzzleCampaignTestScenario(
    const std::string_view text, std::string scenarioId)
{
    if (!validId(scenarioId))
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Campaign test ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    if (text.empty() || text.size() > maxPuzzleCampaignTestScenarioFileBytes)
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle campaign test text is empty or exceeds 64 KiB"));
    for (const unsigned char byte : text)
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Puzzle campaign test format accepts ASCII text and line whitespace only"));

    PuzzleCampaignGameTestScenario scenario;
    scenario.id = std::move(scenarioId);
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string lineText;
    std::size_t actionCount = 0;
    std::size_t lineNumber = 0;
    bool headerSeen = false;
    bool campaignSeen = false;
    bool endSeen = false;
    bool finalScoreSeen = false;
    bool finalFingerprintSeen = false;
    bool nextSeen = false;
    bool finalAssertionsStarted = false;
    std::optional<PuzzleCampaignTestVisit> currentVisit;

    while (std::getline(input, lineText))
    {
        ++lineNumber;
        std::istringstream line(lineText);
        line.imbue(std::locale::classic());
        std::string directive;
        if (!nextToken(line, directive)) continue;
        if (endSeen)
            return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Data appears after END at line " + std::to_string(lineNumber)));
        if (!headerSeen)
        {
            std::string version;
            if (directive != "ASTRO_PUZZLE_CAMPAIGN_TEST" || !nextToken(line, version)
                || version != "1" || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::VersionMismatch,
                    "Expected ASTRO_PUZZLE_CAMPAIGN_TEST 1 header"));
            headerSeen = true;
            continue;
        }
        if (directive == "CAMPAIGN")
        {
            if (campaignSeen || currentVisit || !scenario.visits.empty())
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "CAMPAIGN must appear exactly once before VISIT directives"));
            if (!nextToken(line, scenario.campaignId) || !validId(scenario.campaignId) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "CAMPAIGN requires one safe campaign ID"));
            campaignSeen = true;
        }
        else if (directive == "VISIT")
        {
            if (!campaignSeen || currentVisit || actionCount > maxPuzzleGameTestActions)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "VISIT must follow CAMPAIGN and the preceding visit must be complete"));
            std::string levelId;
            if (!nextToken(line, levelId) || !validId(levelId) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "VISIT requires one safe level ID"));
            if (scenario.visits.size() >= maxPuzzleCampaignGameTestVisits)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                    "Puzzle campaign test exceeds 256 visits"));
            currentVisit = PuzzleCampaignTestVisit{};
            currentVisit->levelId = std::move(levelId);
            finalScoreSeen = finalFingerprintSeen = nextSeen = finalAssertionsStarted = false;
        }
        else if (directive == "MOVE")
        {
            if (!currentVisit || finalAssertionsStarted || actionCount >= maxPuzzleGameTestActions)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                    "MOVE must be inside a visit before final assertions and total moves are bounded"));
            std::array<std::string, 4> coordinates;
            for (auto& coordinate : coordinates)
                if (!nextToken(line, coordinate))
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "MOVE requires four coordinates"));
            std::size_t firstColumn = 0, firstRow = 0, secondColumn = 0, secondRow = 0;
            if (!parseUnsigned(coordinates[0], firstColumn) || !parseUnsigned(coordinates[1], firstRow)
                || !parseUnsigned(coordinates[2], secondColumn) || !parseUnsigned(coordinates[3], secondRow))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "MOVE coordinates must be unsigned integers"));
            std::string acceptedLabel, acceptedValue, scoreLabel, scoreValue;
            if (!nextToken(line, acceptedLabel) || acceptedLabel != "ACCEPTED"
                || !nextToken(line, acceptedValue) || !nextToken(line, scoreLabel) || scoreLabel != "SCORE"
                || !nextToken(line, scoreValue) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "MOVE format is MOVE x y x y ACCEPTED true|false|any SCORE number|any"));
            PuzzleTestAction action;
            action.first = {firstColumn, firstRow};
            action.second = {secondColumn, secondRow};
            if (acceptedValue != "any")
            {
                if (acceptedValue != "true" && acceptedValue != "false")
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "ACCEPTED assertion must be true, false or any"));
                action.expectedAccepted = acceptedValue == "true";
            }
            if (scoreValue != "any")
            {
                std::uint64_t expectedScore = 0;
                if (!parseUnsigned(scoreValue, expectedScore))
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "SCORE assertion must be an unsigned integer or any"));
                action.expectedScore = expectedScore;
            }
            currentVisit->actions.push_back(std::move(action));
            ++actionCount;
        }
        else if (directive == "FINAL_SCORE")
        {
            if (!currentVisit || finalScoreSeen || nextSeen)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "FINAL_SCORE must appear once inside a visit before NEXT"));
            std::string value;
            if (!nextToken(line, value) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "FINAL_SCORE requires an unsigned integer or any"));
            if (value != "any")
            {
                std::uint64_t score = 0;
                if (!parseUnsigned(value, score))
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "FINAL_SCORE must be an unsigned integer or any"));
                currentVisit->expectedFinalScore = score;
            }
            finalScoreSeen = true;
            finalAssertionsStarted = true;
        }
        else if (directive == "FINAL_FINGERPRINT")
        {
            if (!currentVisit || finalFingerprintSeen || nextSeen || !finalScoreSeen)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "FINAL_FINGERPRINT must appear at most once after FINAL_SCORE and before NEXT"));
            std::string value;
            if (!nextToken(line, value) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "FINAL_FINGERPRINT requires an unsigned integer or any"));
            if (value != "any")
            {
                std::uint64_t fingerprint = 0;
                if (!parseUnsigned(value, fingerprint))
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "FINAL_FINGERPRINT must be an unsigned integer or any"));
                currentVisit->expectedFinalFingerprint = fingerprint;
            }
            finalFingerprintSeen = true;
        }
        else if (directive == "NEXT")
        {
            if (!currentVisit || !finalScoreSeen || nextSeen)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "NEXT must appear once after FINAL_SCORE"));
            std::string levelId;
            if (!nextToken(line, levelId) || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "NEXT requires a safe level ID or END"));
            if (levelId != "END")
            {
                if (!validId(levelId))
                    return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                        "NEXT target must be a safe level ID or END"));
                currentVisit->expectedNextLevelId = std::move(levelId);
            }
            nextSeen = true;
            scenario.visits.push_back(std::move(*currentVisit));
            currentVisit.reset();
        }
        else if (directive == "END")
        {
            if (!campaignSeen || currentVisit || scenario.visits.empty() || !lineFinished(line))
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                    "END requires a campaign with at least one complete visit and no extra fields"));
            endSeen = true;
        }
        else
            return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
                "Unknown Puzzle campaign test directive at line " + std::to_string(lineNumber)));
    }

    if (!headerSeen || !campaignSeen || !endSeen || currentVisit)
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ParseError,
            "Puzzle campaign test must contain its header, CAMPAIGN, complete visits and END"));
    return core::Result<PuzzleCampaignGameTestScenario>::success(std::move(scenario));
}

core::Result<PuzzleCampaignGameTestScenario> readPuzzleCampaignTestScenario(
    const std::filesystem::path& projectRoot, std::string scenarioId)
{
    if (!validId(scenarioId))
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Campaign test ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root))
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Puzzle campaign test project root does not exist"));
    const auto testsDirectory = std::filesystem::canonical(root / "Tests" / "AI", error);
    if (error || !containedBy(testsDirectory, root))
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle campaign test directory must resolve beneath the project root"));
    const auto file = std::filesystem::canonical(
        testsDirectory / (scenarioId + ".astro-puzzle-campaign-test"), error);
    if (error || !containedBy(file, testsDirectory) || !std::filesystem::is_regular_file(file))
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Puzzle campaign test scenario was not found inside Tests/AI"));
    auto text = readBoundedFile(file);
    if (!text) return core::Result<PuzzleCampaignGameTestScenario>::failure(text.error());
    auto scenario = parsePuzzleCampaignTestScenario(text.value(), std::move(scenarioId));
    if (!scenario) return scenario;

    auto campaign = runtime::PuzzleCampaignFile::read(root, scenario.value().campaignId);
    if (!campaign) return core::Result<PuzzleCampaignGameTestScenario>::failure(campaign.error());
    const auto& authored = campaign.value();
    if (scenario.value().visits.front().levelId != authored.startLevelId)
        return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Campaign test must start at the authored campaign start level"));
    for (std::size_t index = 0; index < scenario.value().visits.size(); ++index)
    {
        const auto& visit = scenario.value().visits[index];
        if (std::find(authored.orderedLevelIds.begin(), authored.orderedLevelIds.end(), visit.levelId)
            == authored.orderedLevelIds.end())
            return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Campaign test references a level absent from the authored campaign"));
        if (visit.expectedNextLevelId)
        {
            if (index + 1 >= scenario.value().visits.size()
                || scenario.value().visits[index + 1].levelId != *visit.expectedNextLevelId)
                return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                    "Campaign test NEXT target must match the next VISIT"));
        }
        else if (index + 1 != scenario.value().visits.size())
            return core::Result<PuzzleCampaignGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
                "No VISIT may follow an expected END"));
    }
    return scenario;
}

core::Result<std::string> serializePuzzleCampaignTestScenario(const PuzzleCampaignGameTestScenario& scenario)
{
    if (!validId(scenario.id) || !validId(scenario.campaignId) || scenario.visits.empty()
        || scenario.visits.size() > maxPuzzleCampaignGameTestVisits)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Puzzle campaign test ID or visit count is invalid"));
    std::size_t totalActions = 0;
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "ASTRO_PUZZLE_CAMPAIGN_TEST 1\nCAMPAIGN " << scenario.campaignId << '\n';
    for (const auto& visit : scenario.visits)
    {
        if (!validId(visit.levelId)
            || visit.actions.size() > maxPuzzleGameTestActions - totalActions
            || (visit.expectedNextLevelId && !validId(*visit.expectedNextLevelId)))
            return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Puzzle campaign test visit is invalid or exceeds the action limit"));
        totalActions += visit.actions.size();
        output << "VISIT " << visit.levelId << '\n';
        for (const auto& action : visit.actions)
        {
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
        if (visit.expectedFinalScore) output << *visit.expectedFinalScore;
        else output << "any";
        output << '\n';
        output << "FINAL_FINGERPRINT ";
        if (visit.expectedFinalFingerprint) output << *visit.expectedFinalFingerprint;
        else output << "any";
        output << '\n' << "NEXT "
               << (visit.expectedNextLevelId ? *visit.expectedNextLevelId : std::string{"END"}) << '\n';
    }
    output << "END\n";
    auto text = output.str();
    if (text.size() > maxPuzzleCampaignTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Serialized Puzzle campaign test exceeds 64 KiB"));
    return core::Result<std::string>::success(std::move(text));
}

core::Result<PuzzleCampaignGameTestReport> runPuzzleCampaignTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId, const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<PuzzleCampaignGameTestReport>::failure(
        {core::ErrorCode::Cancelled, "Campaign test run was cancelled"});
    auto scenario = readPuzzleCampaignTestScenario(projectRoot, std::move(scenarioId));
    if (!scenario) return core::Result<PuzzleCampaignGameTestReport>::failure(scenario.error());
    return runPuzzleCampaignGameTest(projectRoot, scenario.value(), cancellation);
}
}
