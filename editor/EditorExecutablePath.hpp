#pragma once

#include "astro/core/Result.hpp"

#include <filesystem>

namespace astro::editor
{
[[nodiscard]] core::Result<std::filesystem::path> resolveCurrentEditorExecutablePath();
}
