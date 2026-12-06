#include "astro/ai/PuzzleSaveTestRunner.hpp"

#include <cstdlib>
#include <iostream>
#include <stop_token>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
}

int main()
{
    using namespace astro;
    auto game = runtime::PuzzleGame::create(8, 8, 9123, 5, 10);
    check(static_cast<bool>(game), "create deterministic save/load fixture");
    if (!game) return EXIT_FAILURE;

    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    auto cancelled = ai::runPuzzleSaveLoadTest("cancelled-save-test", game.value(), cancelledSource.get_token());
    check(!cancelled && cancelled.error().code == core::ErrorCode::Cancelled,
        "cancel before allocating isolated save-test storage");

    auto result = ai::runPuzzleSaveLoadTest("save-load-roundtrip", game.value());
    check(result && result.value().passed && result.value().mutationWasDistinct,
        "save the selected Puzzle snapshot and reload it over a changed state");
    if (result)
    {
        check(result.value().savedStateFingerprint == result.value().loadedStateFingerprint,
            "report matching saved and restored state fingerprints");
        check(result.value().log.size() == 4, "report isolated save, mutation, load and cleanup outcomes");
    }

    check(!ai::runPuzzleSaveLoadTest("../user-save", game.value()),
        "reject path-like save scenario IDs before allocating scratch storage");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Puzzle save/load test runner integration checks passed\n";
    return EXIT_SUCCESS;
}
