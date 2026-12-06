#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace astro::editor
{
struct CSharpBuildResult final
{
    std::uint32_t exitCode{1};
    std::string output;
};

[[nodiscard]] CSharpBuildResult buildCSharpProjectWin32(
    const std::filesystem::path& projectRoot,
    const std::filesystem::path& repositoryRoot,
    const std::filesystem::path& dotnetRoot);
}
