#pragma once

#include "astro/ai/CodexCodeChangeFile.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace astro::editor
{
struct CSharpCodeChangePreview final
{
    std::string id;
    std::filesystem::path relativeScript;
    std::string proposalCanonicalSha256;
    std::string originalSha256;
    std::string replacementSha256;
    std::string originalSource;
    std::string replacementSource;
};

// Holds one project-bound source proposal. Preparing is read-only; confirming
// re-reads and revalidates the file, then saves only if the workspace snapshot
// still matches. It never builds or executes the proposed source.
class CSharpCodeChangeReview final
{
public:
    [[nodiscard]] core::Result<void> prepare(const std::filesystem::path& projectRoot,
        const ai::CodexCodeChangeProposal& proposal);
    [[nodiscard]] core::Result<void> confirm(const std::filesystem::path& projectRoot);
    void cancel() noexcept { pending_.reset(); projectIdentity_.clear(); }
    [[nodiscard]] const std::optional<CSharpCodeChangePreview>& pending() const noexcept { return pending_; }
    [[nodiscard]] const std::optional<ai::CodexCodeApplicationReceipt>& lastApplicationReceipt() const noexcept
    {
        return lastApplicationReceipt_;
    }
    [[nodiscard]] const std::filesystem::path& lastApplicationReceiptPath() const noexcept
    {
        return lastApplicationReceiptPath_;
    }

private:
    std::optional<CSharpCodeChangePreview> pending_;
    std::filesystem::path projectIdentity_;
    std::optional<ai::CodexCodeApplicationReceipt> lastApplicationReceipt_;
    std::filesystem::path lastApplicationReceiptPath_;
};
}
