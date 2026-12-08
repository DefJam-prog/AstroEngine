#pragma once

#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>

namespace astro::editor
{
// Resolves a registered build output below the project's Library/Scripts tree.
// A platform implementation must reject path traversal and platform reparse/link escapes.
[[nodiscard]] astro::core::Result<std::filesystem::path> resolveCSharpMetadataAssemblyPath(
    const std::filesystem::path& canonicalProjectRoot,
    const std::string& assemblyRelativePath);
}
