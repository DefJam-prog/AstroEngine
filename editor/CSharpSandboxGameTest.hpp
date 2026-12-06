#pragma once

#include "astro/ai/GameTestSuiteRunner.hpp"
#include "astro/assets/AssetRegistry.hpp"

#include <filesystem>
#include <stop_token>

namespace astro::editor
{
// Runs exactly one registered script binding in a copied Scene through the
// metadata-validator's AppContainer supervisor. It never writes to the project.
[[nodiscard]] core::Result<ai::CSharpGameTestExecution> runCSharpGameTestInSandbox(
    const std::filesystem::path& dotnetRoot,
    const std::filesystem::path& validatorAssembly,
    const std::filesystem::path& nativeWorker,
    const assets::AssetRegistry& registry,
    const scene::Scene& scene,
    const ai::CSharpGameTestScenario& scenario,
    std::stop_token cancellation = {});
}
