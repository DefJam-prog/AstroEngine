#pragma once

#include "astro/ai/CodexProjectAdapter.hpp"

#include <string>
#include <string_view>

namespace astro::ai
{
// Bounded UTF-8 interchange format for typed Codex plans. Parsing is inert:
// it does not read files, execute commands, or grant command permissions.
[[nodiscard]] core::Result<CodexChangePlan> parseCodexChangePlan(std::string_view text);
[[nodiscard]] core::Result<std::string> serializeCodexChangePlan(const CodexChangePlan& plan);
}
