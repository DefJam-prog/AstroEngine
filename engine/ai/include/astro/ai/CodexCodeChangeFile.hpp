#pragma once

#include "astro/ai/CodexProjectFiles.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace astro::ai
{
inline constexpr std::size_t maxCodexCodeChangeFileBytes = maxCodexProjectReadFileBytes;
inline constexpr std::size_t maxCodexCodeChangeSourceBytes = 240 * 1024;
inline constexpr std::size_t maxCodexCodeApplicationReceiptBytes = 4096;

// Inert proposal for replacing one existing C# source file. The path is
// relative to Scripts; the expected hash binds the proposal to its previewed base.
struct CodexCodeChangeProposal final
{
    std::string id;
    std::filesystem::path relativeScript;
    std::string expectedSourceSha256;
    std::string replacementSource;
};

// Records the exact source hashes associated with an Editor-confirmed C# proposal.
// It is unsigned provenance metadata and does not authenticate the reviewer.
struct CodexCodeApplicationReceipt final
{
    std::string id;
    std::filesystem::path relativeScript;
    std::string proposalCanonicalSha256;
    std::string baseSourceSha256;
    std::string appliedSourceSha256;
};

[[nodiscard]] core::Result<CodexCodeChangeProposal> parseCodexCodeChangeFile(std::string_view text);
[[nodiscard]] core::Result<std::string> serializeCodexCodeChangeFile(const CodexCodeChangeProposal& proposal);
[[nodiscard]] core::Result<CodexCodeChangeProposal> readCodexCodeChangeFile(
    const std::filesystem::path& projectRoot, std::string id);
[[nodiscard]] core::Result<CodexCodeApplicationReceipt> parseCodexCodeApplicationReceipt(
    std::string_view text);
[[nodiscard]] core::Result<std::string> serializeCodexCodeApplicationReceipt(
    const CodexCodeApplicationReceipt& receipt);
[[nodiscard]] core::Result<CodexCodeApplicationReceipt> readCodexCodeApplicationReceipt(
    const std::filesystem::path& projectRoot, std::string id);
}
