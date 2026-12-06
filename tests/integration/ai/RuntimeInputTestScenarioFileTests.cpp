#include "astro/ai/RuntimeInputTestScenarioFile.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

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
    ai::RuntimeInputTestFile authored;
    authored.scenario.id = "move-replay";
    authored.scenario.timing = {0.1, 0.1, 1};
    authored.scenario.expectedFixedStepCount = 3;
    authored.scenario.expectedSimulationTimeSeconds = 0.3;
    const runtime::InputControl key{runtime::InputDevice::KeyboardKey, 26};
    authored.bindings.push_back({"move.forward", {key, 1.0f, 0.0f}});
    authored.scenario.frames = {
        {{{key, ai::RuntimeInputSampleKind::Digital, 1.0f}},
            {{"move.forward", {1.0f, true, true, false}}}},
        {{{key, ai::RuntimeInputSampleKind::Digital, 1.0f}},
            {{"move.forward", {1.0f, true, false, false}}}},
        {{{key, ai::RuntimeInputSampleKind::Digital, 0.0f}},
            {{"move.forward", {0.0f, false, false, true}}}}};

    auto encoded = ai::serializeRuntimeInputTestFile(authored);
    check(static_cast<bool>(encoded), "serialize canonical runtime input scenario");
    if (encoded)
    {
        auto decoded = ai::parseRuntimeInputTestFile(encoded.value(), "move-replay");
        check(decoded && decoded.value().scenario.frames.size() == 3
                && decoded.value().bindings.size() == 1,
            "parse serialized scenario and host-owned binding data");
        if (decoded)
        {
            runtime::InputMapping mapping;
            bool bindingsValid = true;
            for (const auto& binding : decoded.value().bindings)
                bindingsValid = bindingsValid && static_cast<bool>(mapping.bind(binding.action, binding.binding));
            scene::Scene authoringScene{731, "Runtime input test file"};
            auto result = ai::runRuntimeInputTest(authoringScene, decoded.value().scenario,
                std::move(mapping), [](scene::Scene&, double, const runtime::InputMapping&) {
                    return core::Result<void>::success();
                });
            check(bindingsValid && result && result.value().passed,
                "execute parsed action assertions through RuntimeSession");
        }

        auto badVersion = encoded.value();
        badVersion.replace(0, std::string("ASTRO_RUNTIME_INPUT_TEST 1").size(), "ASTRO_RUNTIME_INPUT_TEST 2");
        check(!ai::parseRuntimeInputTestFile(badVersion, "move-replay"), "reject unsupported scenario versions");
        check(!ai::parseRuntimeInputTestFile(encoded.value(), "../escape"), "reject unsafe scenario IDs");
        auto trailing = encoded.value() + "UNKNOWN\n";
        check(!ai::parseRuntimeInputTestFile(trailing, "move-replay"), "reject directives after END");
    }

    const auto unique = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::temp_directory_path() / ("astro-runtime-input-test-" + unique);
    std::error_code error;
    const bool createdRoot = std::filesystem::create_directory(root, error) && !error;
    check(createdRoot, "create isolated temporary project root");
    if (createdRoot && encoded)
    {
        const auto scenarioDirectory = root / "Tests" / "AI";
        std::filesystem::create_directories(scenarioDirectory, error);
        check(!error, "create allowlisted scenario directory inside the temporary project");
        if (!error)
        {
            std::ofstream output(scenarioDirectory / "move-replay.astro-runtime-input-test", std::ios::binary);
            output.write(encoded.value().data(), static_cast<std::streamsize>(encoded.value().size()));
            output.close();
            auto loaded = ai::readRuntimeInputTestFile(root, "move-replay");
            check(loaded && loaded.value().scenario.frames.size() == 3,
                "read only the fixed Tests/AI runtime scenario path");
            scene::Scene projectScene{732, "Runtime input project scenario"};
            const auto projectReport = ai::runRuntimeInputTestFromProject(root, "move-replay", projectScene);
            check(projectReport && projectReport.value().passed
                    && projectReport.value().fixedStepCount == 3,
                "execute a project-local action-map scenario with no script or gameplay callback from file");
        }
        auto invalid = ai::readRuntimeInputTestFile(root, "../escape");
        check(!invalid, "reject project scenario traversal");
    }
    if (createdRoot) std::filesystem::remove_all(root, error);
    check(!error, "remove only the test-created isolated temporary project");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Runtime input scenario file integration checks passed\n";
    return EXIT_SUCCESS;
}
