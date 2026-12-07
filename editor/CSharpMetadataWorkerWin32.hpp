#pragma once

#include "CSharpMetadataDiagnostics.hpp"

namespace astro::editor
{
[[nodiscard]] bool launchCSharpMetadataWorkerWin32(
    const std::filesystem::path& dotnetRoot,
    const std::filesystem::path& validatorAssembly,
    const CSharpMetadataValidationPlan& plan,
    // Opaque Win32 HANDLE; owned and closed by the caller.
    void* outputFile,
    std::uint32_t& exitCode,
    bool& timedOut);
}
