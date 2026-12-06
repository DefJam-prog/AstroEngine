#pragma once

#include "astro/core/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace astro::ai
{
inline constexpr std::size_t maxCodexProjectReadFiles = 128;
inline constexpr std::uint64_t maxCodexProjectReadFileBytes = 2 * 1024 * 1024;
inline constexpr std::uint64_t maxCodexProjectReadTotalBytes = 2 * 1024 * 1024;

// Every root is explicitly granted by the trusted host and is relative to the
// project. Empty roots deny all reads. This is an in-process policy, not an OS
// sandbox or a guarantee that ordinary source text contains no embedded secrets.
struct CodexProjectReadPolicy final
{
    std::vector<std::filesystem::path> allowedRoots;
    std::size_t maxFiles = 32;
    std::uint64_t maxFileBytes = 128 * 1024;
    std::uint64_t maxTotalBytes = 512 * 1024;
};

struct CodexProjectFile final
{
    std::string relativePathUtf8;
    std::string utf8Contents;
};

// Reads only explicitly listed UTF-8 regular files inside explicitly granted
// project subdirectories. It never recurses, writes, executes, or accesses a network.
[[nodiscard]] core::Result<std::vector<CodexProjectFile>> readCodexProjectFiles(
    const std::filesystem::path& projectRoot,
    const std::vector<std::filesystem::path>& requestedRelativePaths,
    const CodexProjectReadPolicy& policy);
}
