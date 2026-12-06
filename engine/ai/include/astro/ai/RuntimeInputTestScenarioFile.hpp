#pragma once

#include "astro/ai/RuntimeFrameTestRunner.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <stop_token>
#include <vector>

namespace astro::ai
{
inline constexpr std::size_t maxRuntimeInputTestFileBytes = 64 * 1024;

struct RuntimeInputTestBinding final
{
    std::string action;
    runtime::InputBinding binding;
};

struct RuntimeInputTestFile final
{
    RuntimeInputTestScenario scenario;
    std::vector<RuntimeInputTestBinding> bindings;
};

[[nodiscard]] core::Result<RuntimeInputTestFile> parseRuntimeInputTestFile(
    std::string_view text, std::string scenarioId);
[[nodiscard]] core::Result<std::string> serializeRuntimeInputTestFile(
    const RuntimeInputTestFile& scenario);
[[nodiscard]] core::Result<RuntimeInputTestFile> readRuntimeInputTestFile(
    const std::filesystem::path& projectRoot, std::string scenarioId);
[[nodiscard]] core::Result<RuntimeInputTestReport> runRuntimeInputTestFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene, std::stop_token cancellation = {});
}
