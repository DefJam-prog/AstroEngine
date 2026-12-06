#pragma once

#include "astro/ai/CodexProjectFiles.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace astro::ai
{
inline constexpr std::size_t maxNativeOptimizationProposalBytes = 256 * 1024;
inline constexpr std::size_t maxNativeOptimizationSourceBytes = 220 * 1024;
inline constexpr std::size_t maxNativeOptimizationBaseBytes = 2 * 1024 * 1024;
inline constexpr std::size_t maxNativeOptimizationPatchBytes = 128 * 1024;
inline constexpr std::size_t maxNativeOptimizationSummaryBytes = 512;

// Inert proposal. Version 1 replaces one runtime/scene file; version 2 applies
// one exact UTF-8 patch to editor/main.cpp. Neither form writes or executes source.
struct NativeOptimizationProposal final
{
    std::string id;
    std::string summary;
    std::filesystem::path relativeSource;
    std::string expectedSourceSha256;
    std::string replacementSource;
    std::string patchOldText;
    std::string patchNewText;
    // Populated only by the project reader after the base hash is verified.
    // It is intentionally omitted from the serialized proposal envelope.
    std::string baseSource{};
    std::uint32_t formatVersion = 1;
};

[[nodiscard]] core::Result<NativeOptimizationProposal> parseNativeOptimizationProposal(
    std::string_view text);
[[nodiscard]] core::Result<std::string> serializeNativeOptimizationProposal(
    const NativeOptimizationProposal& proposal);
// Reads one proposal from AI/Plans and verifies the referenced current source
// still matches the expected SHA-256. No project files are modified.
[[nodiscard]] core::Result<NativeOptimizationProposal> readNativeOptimizationProposal(
    const std::filesystem::path& projectRoot, std::string id);
}
