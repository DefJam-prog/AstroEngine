#include "CSharpCodeChangeReview.hpp"

#include "CSharpCodeWorkspace.hpp"
#include "astro/assets/AssetRegistry.hpp"

#include <algorithm>
#include <cstdint>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace astro::editor
{
namespace
{
std::string hashText(const std::string& text)
{
    const auto* begin = reinterpret_cast<const std::uint8_t*>(text.data());
    return assets::sha256Hex(std::span<const std::uint8_t>{begin, text.size()});
}

core::Result<std::filesystem::path> prepareReceiptPath(const std::filesystem::path& projectRoot,
    const std::string& proposalId)
{
    const auto aiDirectory = projectRoot / "AI";
    const auto plansDirectory = aiDirectory / "Plans";
    std::error_code error;
    auto status = std::filesystem::symlink_status(aiDirectory, error);
    if (error || std::filesystem::is_symlink(status) || !std::filesystem::is_directory(status))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
            "C# application receipt requires a real project AI directory"});
    status = std::filesystem::symlink_status(plansDirectory, error);
    if (error || std::filesystem::is_symlink(status) || !std::filesystem::is_directory(status))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
            "C# application receipt requires a real AI/Plans directory"});
    const auto receiptPath = plansDirectory / (proposalId + ".astro-csharp-applied");
    status = std::filesystem::symlink_status(receiptPath, error);
    if (!error && status.type() != std::filesystem::file_type::not_found)
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::InvalidState,
            "A C# application receipt already exists for this proposal ID"});
    if (error && error != std::errc::no_such_file_or_directory)
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
            "Could not inspect the C# application receipt path"});
    return core::Result<std::filesystem::path>::success(receiptPath);
}

core::Result<void> writeNewFileExclusive(const std::filesystem::path& path, const std::string& text)
{
#if defined(_WIN32)
    const auto handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return core::Result<void>::failure({core::ErrorCode::IoError,
            "Could not create the new C# application receipt without replacing another file"});
    bool success = true;
    std::size_t offset = 0;
    while (offset < text.size())
    {
        const auto remaining = text.size() - offset;
        const auto chunk = static_cast<DWORD>(std::min<std::size_t>(remaining, 64 * 1024));
        DWORD written = 0;
        if (!WriteFile(handle, text.data() + offset, chunk, &written, nullptr) || written != chunk)
        {
            success = false;
            break;
        }
        offset += written;
    }
    if (success) success = FlushFileBuffers(handle) != FALSE;
    const auto closeSucceeded = CloseHandle(handle) != FALSE;
    if (!success || !closeSucceeded)
        return core::Result<void>::failure({core::ErrorCode::IoError,
            "Could not fully write the new C# application receipt"});
#else
    const auto descriptor = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (descriptor < 0)
        return core::Result<void>::failure({core::ErrorCode::IoError,
            "Could not create the new C# application receipt without replacing another file"});
    std::size_t offset = 0;
    bool success = true;
    while (offset < text.size())
    {
        const auto written = ::write(descriptor, text.data() + offset, text.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) { success = false; break; }
        offset += static_cast<std::size_t>(written);
    }
    if (success && ::fsync(descriptor) != 0) success = false;
    const auto closeSucceeded = ::close(descriptor) == 0;
    if (!success || !closeSucceeded)
        return core::Result<void>::failure({core::ErrorCode::IoError,
            "Could not fully write the new C# application receipt"});
#endif
    return core::Result<void>::success();
}
}

core::Result<void> CSharpCodeChangeReview::prepare(const std::filesystem::path& projectRoot,
    const ai::CodexCodeChangeProposal& proposal)
{
    pending_.reset();
    projectIdentity_.clear();
    std::error_code error;
    const auto canonicalRoot = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(canonicalRoot))
        return core::Result<void>::failure({core::ErrorCode::NotFound,
            "C# code proposal requires an existing project directory"});
    CSharpCodeWorkspace workspace;
    auto opened = workspace.open(canonicalRoot, proposal.relativeScript);
    if (!opened) return opened;
    if (hashText(workspace.text()) != proposal.expectedSourceSha256)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "C# source changed since the proposal was prepared; create a fresh proposal"});
    auto canonicalProposal = ai::serializeCodexCodeChangeFile(proposal);
    if (!canonicalProposal) return core::Result<void>::failure(canonicalProposal.error());
    lastApplicationReceipt_.reset();
    lastApplicationReceiptPath_.clear();
    pending_ = CSharpCodeChangePreview{proposal.id, proposal.relativeScript,
        hashText(canonicalProposal.value()), proposal.expectedSourceSha256, hashText(proposal.replacementSource),
        workspace.text(), proposal.replacementSource};
    projectIdentity_ = canonicalRoot;
    return core::Result<void>::success();
}

core::Result<void> CSharpCodeChangeReview::confirm(const std::filesystem::path& projectRoot)
{
    if (!pending_)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "No C# code proposal is waiting for confirmation"});
    std::error_code error;
    const auto canonicalRoot = std::filesystem::canonical(projectRoot, error);
    if (error || canonicalRoot != projectIdentity_)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "C# code proposal belongs to a different project"});
    CSharpCodeWorkspace workspace;
    auto opened = workspace.open(canonicalRoot, pending_->relativeScript);
    if (!opened) return opened;
    if (workspace.text() != pending_->originalSource
        || hashText(workspace.text()) != pending_->originalSha256)
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "C# source changed after preview; the proposal was not applied"});
    auto receiptPath = prepareReceiptPath(canonicalRoot, pending_->id);
    if (!receiptPath) return core::Result<void>::failure(receiptPath.error());
    ai::CodexCodeApplicationReceipt receipt{pending_->id, pending_->relativeScript,
        pending_->proposalCanonicalSha256, pending_->originalSha256, pending_->replacementSha256};
    auto receiptText = ai::serializeCodexCodeApplicationReceipt(receipt);
    if (!receiptText) return core::Result<void>::failure(receiptText.error());
    workspace.setText(pending_->replacementSource);
    auto saved = workspace.saveIfUnchanged(pending_->originalSource);
    if (!saved) return saved;
    CSharpCodeWorkspace verifyWorkspace;
    auto verifiedOpen = verifyWorkspace.open(canonicalRoot, pending_->relativeScript);
    if (!verifiedOpen || hashText(verifyWorkspace.text()) != pending_->replacementSha256)
    {
        cancel();
        return core::Result<void>::failure({core::ErrorCode::InvalidState,
            "C# source was written but its applied bytes could not be verified; no application receipt was created"});
    }
    auto writtenReceipt = writeNewFileExclusive(receiptPath.value(), receiptText.value());
    if (!writtenReceipt)
    {
        cancel();
        return core::Result<void>::failure({core::ErrorCode::IoError,
            "C# source was applied, but its application receipt could not be created: "
                + writtenReceipt.error().message});
    }
    lastApplicationReceipt_ = receipt;
    lastApplicationReceiptPath_ = receiptPath.value();
    cancel();
    return core::Result<void>::success();
}
}
