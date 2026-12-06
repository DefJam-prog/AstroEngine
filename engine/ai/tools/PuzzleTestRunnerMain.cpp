#include "astro/ai/GameTestRunner.hpp"
#include "astro/ai/PuzzleTestScenarioFile.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

namespace
{
void printUsage()
{
    std::cout << "AstroEngine deterministic Puzzle test runner\n"
              << "Usage: astro_ai_test_runner --project <project-root> --scenario <safe-id>\n"
              << "Reads only Tests/AI/<safe-id>.astro-puzzle-test and its referenced Puzzle level.\n";
}

int run(const std::filesystem::path& projectRoot, const std::string_view scenarioId)
{
    auto scenario = astro::ai::readPuzzleTestScenario(projectRoot, std::string(scenarioId));
    if (!scenario)
    {
        std::cerr << "Scenario load failed: " << scenario.error().message << '\n';
        return 2;
    }
    auto report = astro::ai::runPuzzleGameTest(scenario.value());
    if (!report)
    {
        std::cerr << "Scenario execution failed: " << report.error().message << '\n';
        return 2;
    }
    for (const auto& line : report.value().log) std::cout << line << '\n';
    std::cout << "scenario=" << report.value().scenarioId
              << " result=" << (report.value().passed ? "passed" : "failed")
              << " score=" << report.value().finalScore
              << " fingerprint=" << report.value().finalFingerprint << '\n';
    for (const auto& step : report.value().steps)
        std::cout << "step=" << step.index << " accepted=" << (step.accepted ? "true" : "false")
                  << " score=" << step.score << " result=" << (step.passed ? "passed" : "failed")
                  << (step.diagnostic.empty() ? "" : " diagnostic=" + step.diagnostic) << '\n';
    return report.value().passed ? 0 : 1;
}
}

#ifdef _WIN32
bool narrowScenarioId(const wchar_t* value, std::string& output)
{
    if (!value) return false;
    for (const wchar_t character : std::wstring_view(value))
    {
        if (character < 0x20 || character > 0x7e) return false;
        output.push_back(static_cast<char>(character));
    }
    return !output.empty();
}

int wmain(const int argc, wchar_t** argv)
{
    std::filesystem::path projectRoot;
    std::string scenarioId;
    bool help = false;
    for (int index = 1; index < argc; ++index)
    {
        const std::wstring_view argument(argv[index]);
        if (argument == L"--help" || argument == L"-h") help = true;
        else if (argument == L"--project" && index + 1 < argc) projectRoot = argv[++index];
        else if (argument == L"--scenario" && index + 1 < argc)
        {
            if (!narrowScenarioId(argv[++index], scenarioId))
            {
                std::cerr << "Scenario ID must contain ASCII letters, digits, '-' or '_'.\n";
                return 2;
            }
        }
        else
        {
            printUsage();
            return 2;
        }
    }
    if (help) { printUsage(); return 0; }
    if (projectRoot.empty() || scenarioId.empty()) { printUsage(); return 2; }
    return run(projectRoot, scenarioId);
}
#else
int main(const int argc, char** argv)
{
    std::filesystem::path projectRoot;
    std::string scenarioId;
    bool help = false;
    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument(argv[index]);
        if (argument == "--help" || argument == "-h") help = true;
        else if (argument == "--project" && index + 1 < argc) projectRoot = argv[++index];
        else if (argument == "--scenario" && index + 1 < argc) scenarioId = argv[++index];
        else
        {
            printUsage();
            return 2;
        }
    }
    if (help) { printUsage(); return 0; }
    if (projectRoot.empty() || scenarioId.empty()) { printUsage(); return 2; }
    return run(projectRoot, scenarioId);
}
#endif
