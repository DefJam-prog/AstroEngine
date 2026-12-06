#include "astro/ai/PuzzleCampaignGameTestRunner.hpp"
#include "astro/runtime/PuzzleCampaign.hpp"
#include "astro/runtime/PuzzleLevel.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stop_token>
#include <iterator>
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
            / ("AstroEngine campaign AI Ω "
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

astro::runtime::PuzzleCampaignDefinition twoLevelCampaign(const std::string& id,
    const std::uint64_t scoreThreshold)
{
    return {id, "AI campaign runner fixture", "intro", {"intro", "finale"}, {
        {"intro", astro::runtime::PuzzleCampaignRuleKind::ScoreAtLeast, scoreThreshold, "finale"},
        {"intro", astro::runtime::PuzzleCampaignRuleKind::Default, 0, "finale"},
        {"finale", astro::runtime::PuzzleCampaignRuleKind::Default, 0, std::nullopt}}};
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

astro::ai::PuzzleCampaignGameTestScenario twoLevelScenario(std::string id)
{
    return {std::move(id), "campaign-threshold", {
        visit("intro", "finale"), visit("finale", std::nullopt)}};
}

std::string readBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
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
    const runtime::PuzzleLevelDefinition finale{"finale", "Финал", 3, 3, 3, 42, 10,
        {0, 1, 0, 2, 0, 1, 2, 1, 2}};
    auto introSaved = runtime::PuzzleLevelFile::write(project.root(), intro);
    auto finaleSaved = runtime::PuzzleLevelFile::write(project.root(), finale);
    check(introSaved && finaleSaved, "write both authored levels under the private fixture project");
    if (!introSaved || !finaleSaved) return EXIT_FAILURE;

    auto thresholdSaved = runtime::PuzzleCampaignFile::write(project.root(),
        twoLevelCampaign("campaign-threshold", 30));
    auto defaultSaved = runtime::PuzzleCampaignFile::write(project.root(),
        twoLevelCampaign("campaign-default", 200));
    runtime::PuzzleCampaignDefinition endCampaign{"campaign-end", "END fixture", "intro", {"intro"}, {
        {"intro", runtime::PuzzleCampaignRuleKind::Default, 0, std::nullopt}}};
    auto endSaved = runtime::PuzzleCampaignFile::write(project.root(), endCampaign);
    check(thresholdSaved && defaultSaved && endSaved, "write valid authored campaigns with threshold, DEFAULT and END rules");
    if (!thresholdSaved || !defaultSaved || !endSaved) return EXIT_FAILURE;
    const auto introBefore = readBytes(introSaved.value());
    const auto finaleBefore = readBytes(finaleSaved.value());
    const auto campaignBefore = readBytes(thresholdSaved.value());

    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    const auto cancelled = ai::runPuzzleCampaignGameTest(project.root(),
        twoLevelScenario("cancelled-replay"), cancelledSource.get_token());
    check(!cancelled && cancelled.error().code == core::ErrorCode::Cancelled,
        "cancel a campaign before loading authored project data");

    auto threshold = ai::runPuzzleCampaignGameTest(project.root(), twoLevelScenario("threshold-replay"));
    check(threshold && threshold.value().passed && threshold.value().deterministicReplayMatches
        && threshold.value().campaignEnded && threshold.value().visits.size() == 2
        && threshold.value().visits[0].nextLevelId == std::optional<std::string>{"finale"}
        && threshold.value().visits[0].finalSnapshot.has_value()
        && threshold.value().visits[0].finalSnapshot->score == 180
        && !threshold.value().visits[1].nextLevelId,
        "run a threshold transition through the runtime campaign session, retain visit snapshots, and reach END deterministically");

    auto defaultScenario = twoLevelScenario("default-replay");
    defaultScenario.campaignId = "campaign-default";
    auto defaultRun = ai::runPuzzleCampaignGameTest(project.root(), defaultScenario);
    check(defaultRun && defaultRun.value().passed && defaultRun.value().visits.size() == 2
        && defaultRun.value().visits[0].nextLevelId == std::optional<std::string>{"finale"},
        "run the authored DEFAULT rule when the score threshold is not met");

    ai::PuzzleCampaignGameTestScenario endScenario{"end-only", "campaign-end",
        {visit("intro", std::nullopt)}};
    auto directEnd = ai::runPuzzleCampaignGameTest(project.root(), endScenario);
    check(directEnd && directEnd.value().passed && directEnd.value().campaignEnded
        && directEnd.value().visits.size() == 1,
        "verify an authored single-level campaign terminates at END");

    auto incorrect = twoLevelScenario("incorrect-transition");
    incorrect.visits.front().expectedNextLevelId.reset();
    auto mismatch = ai::runPuzzleCampaignGameTest(project.root(), incorrect);
    check(mismatch && !mismatch.value().passed && mismatch.value().deterministicReplayMatches,
        "report a wrong expected campaign transition while confirming the failed result is reproducible");

    ai::PuzzleCampaignGameTestScenario tooManyVisits{"too-many", "campaign-threshold", {}};
    tooManyVisits.visits.resize(ai::maxPuzzleCampaignGameTestVisits + 1);
    check(!ai::runPuzzleCampaignGameTest(project.root(), tooManyVisits), "enforce a strict visit budget");
    check(readBytes(introSaved.value()) == introBefore && readBytes(finaleSaved.value()) == finaleBefore
        && readBytes(thresholdSaved.value()) == campaignBefore,
        "leave authored Puzzle levels and campaign byte-for-byte unchanged across repeated test runs");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Puzzle campaign Game Test Runner integration checks passed\n";
    return EXIT_SUCCESS;
}
