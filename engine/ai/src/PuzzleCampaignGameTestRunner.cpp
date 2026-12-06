#include "astro/ai/PuzzleCampaignGameTestRunner.hpp"

#include "astro/runtime/PuzzleCampaignSession.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace astro::ai
{
namespace
{
constexpr std::uint64_t fnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t fnvPrime = 1099511628211ULL;

bool validId(const std::string_view id) noexcept
{
    return !id.empty() && id.size() <= maxPuzzleGameTestIdBytes
        && std::all_of(id.begin(), id.end(), [](const unsigned char value) {
            return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
                || (value >= '0' && value <= '9') || value == '-' || value == '_';
        });
}

void hashByte(std::uint64_t& hash, const std::uint8_t value) noexcept
{
    hash ^= value;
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

struct CampaignExecution final
{
    std::vector<PuzzleCampaignTestVisitReport> visits;
    bool passed = false;
    bool ended = false;
    std::string diagnostic;
};

core::Result<CampaignExecution> executeCampaign(const std::filesystem::path& projectRoot,
    const PuzzleCampaignGameTestScenario& scenario, const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<CampaignExecution>::failure(
        {core::ErrorCode::Cancelled, "Campaign test run was cancelled"});
    auto started = runtime::PuzzleCampaignSession::start(projectRoot, scenario.campaignId);
    if (!started) return core::Result<CampaignExecution>::failure(started.error());
    auto session = std::move(started).value();
    CampaignExecution execution;
    execution.visits.reserve(scenario.visits.size());

    for (std::size_t visitIndex = 0; visitIndex < scenario.visits.size(); ++visitIndex)
    {
        if (cancellation.stop_requested()) return core::Result<CampaignExecution>::failure(
            {core::ErrorCode::Cancelled, "Campaign test run was cancelled"});
        const auto& expected = scenario.visits[visitIndex];
        PuzzleCampaignTestVisitReport visit;
        visit.levelId = session.currentLevel().id;
        if (session.state() != runtime::PuzzleCampaignSessionState::Running
            || visit.levelId != expected.levelId)
        {
            execution.diagnostic = "campaign visited an unexpected level at visit " + std::to_string(visitIndex);
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }

        bool assertionsPassed = true;
        for (std::size_t actionIndex = 0; actionIndex < expected.actions.size(); ++actionIndex)
        {
            if (cancellation.stop_requested()) return core::Result<CampaignExecution>::failure(
                {core::ErrorCode::Cancelled, "Campaign test run was cancelled"});
            const auto& action = expected.actions[actionIndex];
            auto moved = session.swap(action.first, action.second);
            if (!moved)
            {
                execution.diagnostic = "Puzzle action failed at campaign visit "
                    + std::to_string(visitIndex) + ": " + moved.error().message;
                visit.steps.push_back({actionIndex, action.first, action.second, false,
                    session.game().score(), false, moved.error().message});
                assertionsPassed = false;
                break;
            }
            const auto score = session.game().score();
            const bool acceptedMatches = !action.expectedAccepted || *action.expectedAccepted == moved.value().accepted;
            const bool scoreMatches = !action.expectedScore || *action.expectedScore == score;
            const bool passed = acceptedMatches && scoreMatches;
            std::string diagnostic;
            if (!acceptedMatches) diagnostic = "move acceptance differs from expectation";
            if (!scoreMatches) diagnostic += (diagnostic.empty() ? "" : "; ") + std::string("score differs from expectation");
            visit.steps.push_back({actionIndex, action.first, action.second, moved.value().accepted,
                score, passed, std::move(diagnostic)});
            if (!passed)
            {
                execution.diagnostic = "Puzzle action assertion failed at campaign visit "
                    + std::to_string(visitIndex) + ", action " + std::to_string(actionIndex);
                assertionsPassed = false;
                break;
            }
        }
        if (!assertionsPassed)
        {
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }

        visit.finalScore = session.game().score();
        visit.finalSnapshot = session.game().snapshot();
        visit.finalFingerprint = fingerprint(session.game().snapshot());
        if (!session.completionPending())
        {
            execution.diagnostic = "campaign visit ended before the authored level target was reached";
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }
        if (expected.expectedFinalScore && *expected.expectedFinalScore != visit.finalScore)
        {
            execution.diagnostic = "campaign level final score differs from expectation";
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }
        if (expected.expectedFinalFingerprint && *expected.expectedFinalFingerprint != visit.finalFingerprint)
        {
            execution.diagnostic = "campaign level fingerprint differs from expectation";
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }

        auto next = session.completeCurrentLevel();
        if (!next) return core::Result<CampaignExecution>::failure(next.error());
        visit.nextLevelId = next.value();
        if (visit.nextLevelId != expected.expectedNextLevelId)
        {
            execution.diagnostic = "campaign transition differs from the expected next level or END";
            visit.diagnostic = execution.diagnostic;
            execution.visits.push_back(std::move(visit));
            return core::Result<CampaignExecution>::success(std::move(execution));
        }
        visit.passed = true;
        execution.visits.push_back(std::move(visit));

        if (!next.value())
        {
            execution.ended = session.state() == runtime::PuzzleCampaignSessionState::Ended;
            if (visitIndex + 1 != scenario.visits.size())
            {
                execution.diagnostic = "campaign scenario contains visits after authored END";
                return core::Result<CampaignExecution>::success(std::move(execution));
            }
            execution.passed = execution.ended;
            return core::Result<CampaignExecution>::success(std::move(execution));
        }
        if (visitIndex + 1 == scenario.visits.size())
        {
            execution.diagnostic = "campaign scenario stopped before reaching its expected END";
            return core::Result<CampaignExecution>::success(std::move(execution));
        }
    }

    execution.diagnostic = "campaign scenario did not reach END";
    return core::Result<CampaignExecution>::success(std::move(execution));
}

bool matches(const CampaignExecution& first, const CampaignExecution& second)
{
    if (first.passed != second.passed || first.ended != second.ended
        || first.visits.size() != second.visits.size()) return false;
    for (std::size_t index = 0; index < first.visits.size(); ++index)
    {
        const auto& left = first.visits[index];
        const auto& right = second.visits[index];
        if (left.levelId != right.levelId || left.finalScore != right.finalScore
            || left.finalFingerprint != right.finalFingerprint || left.nextLevelId != right.nextLevelId
            || left.steps.size() != right.steps.size()) return false;
        for (std::size_t step = 0; step < left.steps.size(); ++step)
            if (left.steps[step].accepted != right.steps[step].accepted
                || left.steps[step].score != right.steps[step].score
                || left.steps[step].passed != right.steps[step].passed) return false;
    }
    return true;
}
}

core::Result<PuzzleCampaignGameTestReport> runPuzzleCampaignGameTest(
    const std::filesystem::path& projectRoot, const PuzzleCampaignGameTestScenario& scenario,
    const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<PuzzleCampaignGameTestReport>::failure(
        {core::ErrorCode::Cancelled, "Campaign test run was cancelled"});
    if (!validId(scenario.id) || !validId(scenario.campaignId)
        || scenario.visits.empty() || scenario.visits.size() > maxPuzzleCampaignGameTestVisits)
        return core::Result<PuzzleCampaignGameTestReport>::failure({core::ErrorCode::ValidationError,
            "Campaign test ID or visit count is invalid or exceeds 256 visits"});
    std::size_t actionCount = 0;
    for (const auto& visit : scenario.visits)
    {
        if (!validId(visit.levelId) || visit.actions.size() > maxPuzzleGameTestActions - actionCount
            || (visit.expectedNextLevelId && !validId(*visit.expectedNextLevelId)))
            return core::Result<PuzzleCampaignGameTestReport>::failure({core::ErrorCode::ValidationError,
                "Campaign test visit contains an invalid level/transition ID or exceeds the action limit"});
        actionCount += visit.actions.size();
    }

    auto first = executeCampaign(projectRoot, scenario, cancellation);
    if (!first) return core::Result<PuzzleCampaignGameTestReport>::failure(first.error());
    if (cancellation.stop_requested()) return core::Result<PuzzleCampaignGameTestReport>::failure(
        {core::ErrorCode::Cancelled, "Campaign test run was cancelled before deterministic replay"});
    auto replay = executeCampaign(projectRoot, scenario, cancellation);
    if (!replay) return core::Result<PuzzleCampaignGameTestReport>::failure(replay.error());

    const bool replayMatches = matches(first.value(), replay.value());
    PuzzleCampaignGameTestReport report;
    report.scenarioId = scenario.id;
    report.visits = std::move(first.value().visits);
    report.campaignEnded = first.value().ended;
    report.deterministicReplayMatches = replayMatches;
    report.passed = first.value().passed && replay.value().passed && report.deterministicReplayMatches;
    if (!first.value().diagnostic.empty()) report.log.push_back(first.value().diagnostic);
    if (!report.deterministicReplayMatches) report.log.push_back("campaign deterministic replay mismatch");
    else report.log.push_back("campaign deterministic replay matched");
    report.log.push_back("campaign visited " + std::to_string(report.visits.size()) + " levels"
        + (report.campaignEnded ? " and reached END" : " without reaching END"));
    return core::Result<PuzzleCampaignGameTestReport>::success(std::move(report));
}
}
