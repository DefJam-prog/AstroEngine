#include "astro/ai/PuzzleSaveTestRunner.hpp"

#include "astro/runtime/PuzzleSaveAdapter.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <string>
#include <utility>

namespace astro::ai
{
namespace
{
bool validId(const std::string& id)
{
    if (id.empty() || id.size() > 64) return false;
    for (const unsigned char value : id)
        if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
            || (value >= '0' && value <= '9') || value == '-' || value == '_')) return false;
    return true;
}

bool sameSnapshot(const runtime::PuzzleSnapshot& left, const runtime::PuzzleSnapshot& right)
{
    return left.width == right.width && left.height == right.height && left.tileKinds == right.tileKinds
        && left.levelTarget == right.levelTarget && left.score == right.score && left.level == right.level
        && left.tiles == right.tiles && left.randomState == right.randomState;
}

std::uint64_t stateFingerprint(const runtime::PuzzleSnapshot& snapshot) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    const auto mix = [&hash](const std::uint8_t byte) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    };
    const auto mixInteger = [&mix](std::uint64_t value) {
        for (unsigned int index = 0; index < 8; ++index)
        {
            mix(static_cast<std::uint8_t>(value & 0xffU));
            value >>= 8U;
        }
    };
    mixInteger(snapshot.width);
    mixInteger(snapshot.height);
    mixInteger(snapshot.tileKinds);
    mixInteger(snapshot.levelTarget);
    mixInteger(snapshot.score);
    mixInteger(snapshot.level);
    for (const auto tile : snapshot.tiles) mix(tile);
    for (const auto byte : snapshot.randomState) mix(static_cast<std::uint8_t>(static_cast<unsigned char>(byte)));
    return hash;
}

class TemporaryDirectory final
{
public:
    explicit TemporaryDirectory(std::filesystem::path path) : path_(std::move(path)) {}
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
    TemporaryDirectory(TemporaryDirectory&& other) noexcept
        : path_(std::move(other.path_)), owned_(std::exchange(other.owned_, false)) {}
    TemporaryDirectory& operator=(TemporaryDirectory&&) = delete;
    ~TemporaryDirectory()
    {
        if (!owned_) return;
        try { (void)cleanup(); }
        catch (...) { /* Destruction retries cleanup best-effort without escaping. */ }
    }

    core::Result<void> create()
    {
        std::error_code error;
        owned_ = std::filesystem::create_directory(path_, error);
        if (error || !owned_)
            return core::Result<void>::failure({core::ErrorCode::IoError,
                "Could not exclusively create the temporary Puzzle save-test directory"});
        return core::Result<void>::success();
    }

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

    core::Result<void> cleanup()
    {
        if (!owned_) return core::Result<void>::success();
        std::error_code error;
        std::filesystem::remove_all(path_, error);
        if (error)
            return core::Result<void>::failure({core::ErrorCode::IoError,
                "Could not remove the exclusively owned temporary Puzzle save-test directory"});
        owned_ = false;
        return core::Result<void>::success();
    }

private:
    std::filesystem::path path_;
    bool owned_ = false;
};

core::Result<TemporaryDirectory> makeTemporaryDirectory()
{
    std::error_code error;
    auto root = std::filesystem::temp_directory_path(error);
    if (error) return core::Result<TemporaryDirectory>::failure({core::ErrorCode::IoError,
        "Could not resolve the operating-system temporary directory"});
    static std::atomic<std::uint64_t> sequence{1};
    const auto time = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    for (unsigned int attempt = 0; attempt < 16; ++attempt)
    {
        const auto token = time ^ sequence.fetch_add(1, std::memory_order_relaxed);
        TemporaryDirectory directory(root / ("AstroEngine-AI-Save-Test-" + std::to_string(token)));
        auto created = directory.create();
        if (created) return core::Result<TemporaryDirectory>::success(std::move(directory));
    }
    return core::Result<TemporaryDirectory>::failure({core::ErrorCode::IoError,
        "Could not allocate a unique temporary Puzzle save-test directory"});
}

bool applyOneAcceptedMove(runtime::PuzzleGame& game, const std::stop_token cancellation)
{
    for (std::size_t row = 0; row < game.height(); ++row)
        for (std::size_t column = 0; column < game.width(); ++column)
        {
            if (cancellation.stop_requested()) return false;
            for (const runtime::GridPosition offset : {runtime::GridPosition{1, 0}, runtime::GridPosition{0, 1}})
            {
                const runtime::GridPosition next{column + offset.column, row + offset.row};
                if (next.column >= game.width() || next.row >= game.height()) continue;
                auto candidate = game;
                auto move = candidate.swap({column, row}, next);
                if (move && move.value().accepted)
                {
                    game = std::move(candidate);
                    return true;
                }
            }
        }
    return false;
}
}

core::Result<PuzzleSaveLoadTestReport> runPuzzleSaveLoadTest(std::string scenarioId,
    const runtime::PuzzleGame& sourceGame, const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled"});
    if (!validId(scenarioId))
        return core::Result<PuzzleSaveLoadTestReport>::failure({core::ErrorCode::ValidationError,
            "Save-test scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"});

    auto tempResult = makeTemporaryDirectory();
    if (!tempResult) return core::Result<PuzzleSaveLoadTestReport>::failure(tempResult.error());
    auto temp = std::move(tempResult).value();
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled"});

    auto storeResult = runtime::SaveStore::open(temp.path() / "player-data", 1);
    if (!storeResult) return core::Result<PuzzleSaveLoadTestReport>::failure(storeResult.error());
    auto profileResult = runtime::SaveProfile::create("ai-save-test", 1);
    if (!profileResult) return core::Result<PuzzleSaveLoadTestReport>::failure(profileResult.error());
    auto profile = std::move(profileResult).value();
    auto selected = runtime::selectPuzzleSnapshotField(profile);
    if (!selected) return core::Result<PuzzleSaveLoadTestReport>::failure(selected.error());
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled before save"});

    scene::Scene savedScene{1, "AI save/load test"};
    auto save = runtime::savePuzzleSnapshot(storeResult.value(), 0, savedScene, profile, "test", sourceGame);
    if (!save) return core::Result<PuzzleSaveLoadTestReport>::failure(save.error());
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled after save"});

    auto mutatedGame = sourceGame;
    const bool mutated = applyOneAcceptedMove(mutatedGame, cancellation);
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled while preparing the runtime copy"});
    const auto originalSnapshot = sourceGame.snapshot();
    const auto mutatedSnapshot = mutatedGame.snapshot();
    if (!mutated || sameSnapshot(originalSnapshot, mutatedSnapshot))
        return core::Result<PuzzleSaveLoadTestReport>::failure({core::ErrorCode::ValidationError,
            "Puzzle save/load test requires an available accepted move to establish a distinct pre-load state"});
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled before restore"});

    scene::Scene loadScene{1, "AI save/load test"};
    auto loaded = runtime::loadPuzzleSnapshot(storeResult.value(), 0, loadScene, profile, "test");
    if (!loaded) return core::Result<PuzzleSaveLoadTestReport>::failure(loaded.error());
    if (cancellation.stop_requested()) return core::Result<PuzzleSaveLoadTestReport>::failure(
        {core::ErrorCode::Cancelled, "Puzzle save/load test was cancelled after restore"});

    const auto loadedSnapshot = loaded.value().puzzle.snapshot();
    PuzzleSaveLoadTestReport report;
    report.scenarioId = std::move(scenarioId);
    report.mutationWasDistinct = !sameSnapshot(originalSnapshot, mutatedSnapshot);
    report.savedStateFingerprint = stateFingerprint(originalSnapshot);
    report.loadedStateFingerprint = stateFingerprint(loadedSnapshot);
    report.passed = report.mutationWasDistinct && sameSnapshot(originalSnapshot, loadedSnapshot);
    report.loadedPuzzleSnapshot = loadedSnapshot;
    report.log.push_back("SaveStore wrote Puzzle snapshot to an isolated temporary slot");
    report.log.push_back("pre-load mutation changed state: " + std::string(report.mutationWasDistinct ? "yes" : "no"));
    report.log.push_back("loaded snapshot " + std::string(report.passed ? "matches saved state" : "does not match saved state"));
    auto cleaned = temp.cleanup();
    if (!cleaned) return core::Result<PuzzleSaveLoadTestReport>::failure(cleaned.error());
    report.log.push_back("isolated temporary save directory removed");
    return core::Result<PuzzleSaveLoadTestReport>::success(std::move(report));
}
}
