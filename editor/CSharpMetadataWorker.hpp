#pragma once

#include "CSharpMetadataDiagnostics.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace astro::editor
{
struct CSharpMetadataWorkerResult final
{
    bool started{};
    bool timedOut{};
    std::uint32_t exitCode{1};
    std::string output;
};

// Runs one already-validated metadata batch through the configured platform worker.
// The platform adapter owns its temporary output and native process handles.
[[nodiscard]] CSharpMetadataWorkerResult runCSharpMetadataWorker(
    const std::filesystem::path& dotnetRoot,
    const std::filesystem::path& validatorAssembly,
    const CSharpMetadataValidationPlan& plan);
}
