#include "astro/ai/PuzzleCampaignTestScenarioFile.hpp"

#include "astro/runtime/PuzzleCampaign.hpp"
#include "astro/runtime/PuzzleLevel.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stop_token>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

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
            / ("AstroEngine campaign scenario Ω "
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

std::string readBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

bool writeBytes(const std::filesystem::path& path, const std::string& bytes)
{
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(output);
}

astro::ai::PuzzleCampaignTestVisit visit(std::string levelId,
    std::optional<std::string> expectedNext)
{
    astro::ai::PuzzleCampaignTestVisit result;
    result.levelId = std::move(levelId);
    result.actions.push_back({{1, 0}, {1, 1}, true, 180});
    result.expectedFinalScore = 180;
    result.expectedNextLevelId = std::move(expectedNext);
    return result;
}
}

int main()
{
    using namespace astro;
    TestProject project;
    check(project.valid(), "create exclusive Unicode temporary project");
    if (!project.valid()) return EXIT_FAILURE;

    const runtime::PuzzleLevelDefinition intro{"intro", "Начало", 3, 3, 3, 42, 30,
        {0, 1, 0, 2, 0, 1, 2, 1, 2}};
    const runtime::PuzzleLevelDefinition finale{"finale", "Финал", 3, 3, 3, 42, 30,
        {0, 1, 0, 2, 0, 1, 2, 1, 2}};
    const auto introPath = runtime::PuzzleLevelFile::write(project.root(), intro);
    const auto finalePath = runtime::PuzzleLevelFile::write(project.root(), finale);
    check(introPath && finalePath, "write campaign test levels under the private fixture project");
    if (!introPath || !finalePath) return EXIT_FAILURE;

    const runtime::PuzzleCampaignDefinition campaign{"campaign-smoke", "Campaign test Ω", "intro",
        {"intro", "finale"}, {
            {"intro", runtime::PuzzleCampaignRuleKind::ScoreAtLeast, 100, "finale"},
            {"intro", runtime::PuzzleCampaignRuleKind::Default, 0, "finale"},
            {"finale", runtime::PuzzleCampaignRuleKind::Default, 0, std::nullopt}}};
    const auto campaignPath = runtime::PuzzleCampaignFile::write(project.root(), campaign);
    check(static_cast<bool>(campaignPath), "write authored threshold, DEFAULT and END campaign rules");
    if (!campaignPath) return EXIT_FAILURE;

    ai::PuzzleCampaignGameTestScenario scenario{"campaign-smoke-test", "campaign-smoke",
        {visit("intro", "finale"), visit("finale", std::nullopt)}};
    const auto serialized = ai::serializePuzzleCampaignTestScenario(scenario);
    check(static_cast<bool>(serialized), "serialize canonical typed campaign scenario");
    if (!serialized) return EXIT_FAILURE;

    const auto testDirectory = project.root() / "Tests" / "AI";
    std::error_code error;
    std::filesystem::create_directories(testDirectory, error);
    check(!error, "create Tests/AI in isolated project");
    if (error) return EXIT_FAILURE;
    const auto scenarioFile = testDirectory / "campaign-smoke-test.astro-puzzle-campaign-test";
    check(writeBytes(scenarioFile, serialized.value()), "write scenario into its allowlisted project folder");
    const auto introBefore = readBytes(introPath.value());
    const auto finaleBefore = readBytes(finalePath.value());
    const auto campaignBefore = readBytes(campaignPath.value());

    auto parsed = ai::parsePuzzleCampaignTestScenario(serialized.value(), "campaign-smoke-test");
    check(parsed && parsed.value().campaignId == campaign.id && parsed.value().visits.size() == 2
        && parsed.value().visits[0].expectedNextLevelId == std::optional<std::string>{"finale"}
        && !parsed.value().visits[1].expectedNextLevelId,
        "parse visit actions, deterministic assertions, next-level transition and END");
    auto reread = ai::readPuzzleCampaignTestScenario(project.root(), "campaign-smoke-test");
    check(reread && reread.value().id == scenario.id && reread.value().campaignId == scenario.campaignId
        && reread.value().visits.size() == scenario.visits.size()
        && reread.value().visits.front().actions.size() == scenario.visits.front().actions.size(),
        "read an authored scenario and verify canonical typed round-trip");
    const auto canonicalAgain = reread ? ai::serializePuzzleCampaignTestScenario(reread.value())
        : core::Result<std::string>::failure({core::ErrorCode::NotFound, "scenario not readable"});
    check(canonicalAgain && canonicalAgain.value() == serialized.value(),
        "parse and serialize preserves canonical campaign scenario bytes");

    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    const auto cancelledRun = ai::runPuzzleCampaignTestScenarioFromProject(project.root(),
        "campaign-smoke-test", cancelledSource.get_token());
    check(!cancelledRun && cancelledRun.error().code == core::ErrorCode::Cancelled,
        "honor cancellation before loading the project campaign for execution");

    const auto report = ai::runPuzzleCampaignTestScenarioFromProject(project.root(), "campaign-smoke-test");
    check(report && report.value().passed && report.value().deterministicReplayMatches
        && report.value().campaignEnded && report.value().visits.size() == 2
        && report.value().visits.front().nextLevelId == std::optional<std::string>{"finale"}
        && !report.value().visits.back().nextLevelId,
        "execute the project scenario twice through the real campaign session and reach END");

    check(!ai::readPuzzleCampaignTestScenario(project.root(), "../campaign-smoke-test"),
        "reject path-like IDs before scenario filesystem access");
    check(!ai::parsePuzzleCampaignTestScenario("ASTRO_PUZZLE_CAMPAIGN_TEST 2\n", "bad-version"),
        "reject unsupported scenario format versions");
    check(!ai::parsePuzzleCampaignTestScenario("ASTRO_PUZZLE_CAMPAIGN_TEST 1\nCAMPAIGN campaign-smoke\n"
        "VISIT intro\nNEXT finale\nEND\n", "missing-visit-result"),
        "reject visits missing their required final-score assertion");
    auto visitAfterEnd = scenario;
    visitAfterEnd.visits.front().expectedNextLevelId.reset();
    const auto visitAfterEndText = ai::serializePuzzleCampaignTestScenario(visitAfterEnd);
    check(visitAfterEndText && writeBytes(scenarioFile, visitAfterEndText.value())
        && !ai::readPuzzleCampaignTestScenario(project.root(), "campaign-smoke-test"),
        "reject an authored visit after a terminal END expectation");

    auto wrongStart = scenario;
    wrongStart.visits.front().levelId = "finale";
    auto wrongStartText = ai::serializePuzzleCampaignTestScenario(wrongStart);
    check(wrongStartText && writeBytes(scenarioFile, wrongStartText.value())
        && !ai::readPuzzleCampaignTestScenario(project.root(), "campaign-smoke-test"),
        "validate that the scenario begins at the authored campaign start level");
    auto wrongTransition = scenario;
    wrongTransition.visits.front().expectedNextLevelId = "intro";
    const auto wrongTransitionText = ai::serializePuzzleCampaignTestScenario(wrongTransition);
    check(wrongTransitionText && writeBytes(scenarioFile, wrongTransitionText.value())
        && !ai::readPuzzleCampaignTestScenario(project.root(), "campaign-smoke-test"),
        "reject a NEXT assertion inconsistent with the next VISIT");

    const std::string oversized(ai::maxPuzzleCampaignTestScenarioFileBytes + 1, ' ');
    check(!ai::parsePuzzleCampaignTestScenario(oversized, "oversized"),
        "enforce the campaign scenario size limit");
    check(readBytes(introPath.value()) == introBefore && readBytes(finalePath.value()) == finaleBefore
        && readBytes(campaignPath.value()) == campaignBefore,
        "preserve authored levels and campaign byte-for-byte during test execution");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Puzzle campaign scenario file integration checks passed\n";
    return EXIT_SUCCESS;
}
