#include "astro/ai/PuzzleTestScenarioFile.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stop_token>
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
            / ("AstroEngine AI scenario Ω "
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

bool addAcceptedMove(astro::ai::PuzzleGameTestScenario& scenario)
{
    auto initial = astro::runtime::PuzzleGame::create(scenario.level);
    if (!initial) return false;
    for (std::size_t row = 0; row < initial.value().height(); ++row)
        for (std::size_t column = 0; column < initial.value().width(); ++column)
            for (const astro::runtime::GridPosition offset : {astro::runtime::GridPosition{1, 0}, {0, 1}})
            {
                const astro::runtime::GridPosition next{column + offset.column, row + offset.row};
                if (next.column >= initial.value().width() || next.row >= initial.value().height()) continue;
                auto candidate = initial.value();
                auto move = candidate.swap({column, row}, next);
                if (!move || !move.value().accepted) continue;
                scenario.actions.push_back({{column, row}, next, true, candidate.score()});
                scenario.expectedFinalScore = candidate.score();
                return true;
            }
    return false;
}
}

int main()
{
    using namespace astro;
    TestProject project;
    check(project.valid(), "create exclusive temporary project root");
    if (!project.valid()) return EXIT_FAILURE;

    auto generated = runtime::PuzzleGame::create(8, 8, 9123, 5, 10);
    check(static_cast<bool>(generated), "generate stable Puzzle board fixture");
    if (!generated) return EXIT_FAILURE;
    runtime::PuzzleLevelDefinition level{"accepted-move", "Уровень Ω", 8, 8, 5, 9123, 10,
        generated.value().tiles()};
    auto levelFile = runtime::PuzzleLevelFile::write(project.root(), level);
    check(static_cast<bool>(levelFile), "write authored level only inside temporary project");
    if (!levelFile) return EXIT_FAILURE;

    ai::PuzzleGameTestScenario scenario;
    scenario.id = "move-smoke";
    scenario.level = level;
    check(addAcceptedMove(scenario), "find known accepted input for this deterministic fixture");
    auto baseline = ai::runPuzzleGameTest(scenario);
    check(baseline && baseline.value().passed, "derive expected deterministic fingerprint from a real baseline run");
    if (baseline) scenario.expectedFinalFingerprint = baseline.value().finalFingerprint;
    auto serialized = ai::serializePuzzleTestScenario(scenario);
    check(static_cast<bool>(serialized), "serialize canonical typed scenario format");
    if (!serialized) return EXIT_FAILURE;

    const auto testDirectory = project.root() / "Tests" / "AI";
    std::error_code error;
    std::filesystem::create_directories(testDirectory, error);
    check(!error, "create scenario directory under project root");
    if (error) return EXIT_FAILURE;
    const auto scenarioPath = testDirectory / "move-smoke.astro-puzzle-test";
    {
        std::ofstream output(scenarioPath, std::ios::binary);
        output.write(serialized.value().data(), static_cast<std::streamsize>(serialized.value().size()));
        check(static_cast<bool>(output), "write typed scenario fixture in its allowlisted project directory");
    }

    auto loaded = ai::readPuzzleTestScenario(project.root(), "move-smoke");
    check(loaded && !scenario.actions.empty() && loaded.value().level.id == level.id
        && loaded.value().actions.size() == scenario.actions.size()
        && loaded.value().actions[0].first == scenario.actions[0].first
        && loaded.value().actions[0].second == scenario.actions[0].second
        && loaded.value().actions[0].expectedAccepted == scenario.actions[0].expectedAccepted
        && loaded.value().actions[0].expectedScore == scenario.actions[0].expectedScore,
        "read scenario and its referenced level from the fixed project-relative directories");
    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    const auto cancelledRun = ai::runPuzzleTestScenarioFromProject(project.root(), "move-smoke",
        cancelledSource.get_token());
    check(!cancelledRun && cancelledRun.error().code == core::ErrorCode::Cancelled,
        "honor cancellation before parsing and executing a project-bound Puzzle scenario");
    if (loaded)
    {
        auto report = ai::runPuzzleGameTest(loaded.value());
        check(report && report.value().passed, "execute scenario loaded from the project through the Game Test API");
        auto projectRun = ai::runPuzzleTestScenarioFromProject(project.root(), "move-smoke");
        check(projectRun && projectRun.value().passed && projectRun.value().scenarioId == "move-smoke"
            && projectRun.value().finalFingerprint == report.value().finalFingerprint,
            "project-bound entry point loads an allowlisted scenario and returns the deterministic test report");
        auto canonicalAgain = ai::serializePuzzleTestScenario(loaded.value());
        check(canonicalAgain && canonicalAgain.value() == serialized.value(),
            "parse and serialize a scenario without changing its canonical representation");
    }

    check(!ai::readPuzzleTestScenario(project.root(), "../outside"),
        "reject path-like scenario IDs before filesystem access");
    check(!ai::runPuzzleTestScenarioFromProject(project.root(), "../outside"),
        "project-bound execution entry point propagates allowlist path rejection");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 2\n", "bad-version", level),
        "reject unsupported scenario format versions");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL other\nFINAL_SCORE any\nEND\n",
        "wrong-level", level), "reject a scenario that references a different authored level");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "MOVE 8 0 7 0 ACCEPTED any SCORE any\nFINAL_SCORE any\nEND\n", "out-of-bounds", level),
        "reject coordinates outside the board before execution");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "FINAL_SCORE any\nMOVE 0 0 1 0 ACCEPTED any SCORE any\nEND\n", "late-move", level),
        "reject gameplay actions after final assertions begin");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "FINAL_SCORE any\nFINAL_SCORE 1\nEND\n", "duplicate-final", level),
        "reject duplicate final assertions");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "FINAL_SCORE any\nEND extra\n", "extra-end", level),
        "reject extra fields on END");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "FINAL_SCORE any\nEND\nUNKNOWN value\n", "trailing-data", level),
        "reject data after END");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "MOVE 0 0 1 0 ACCEPTED maybe SCORE any\nFINAL_SCORE any\nEND\n", "bad-assertion", level),
        "reject unsupported boolean assertion values");
    check(!ai::parsePuzzleTestScenario("ASTRO_PUZZLE_TEST 1\nLEVEL accepted-move\n"
        "MOVE 0 0 1 0 ACCEPTED any SCORE -1\nFINAL_SCORE any\nEND\n", "negative-score", level),
        "reject negative integer assertions");
    const std::string oversized(ai::maxPuzzleTestScenarioFileBytes + 1, ' ');
    check(!ai::parsePuzzleTestScenario(oversized, "oversized", level), "enforce scenario file size limit");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Puzzle test scenario file integration checks passed\n";
    return EXIT_SUCCESS;
}
