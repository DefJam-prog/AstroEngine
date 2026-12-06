#include "astro/ai/CodexCodeChangeFile.hpp"

#include <charconv>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <system_error>

namespace astro::ai
{
namespace
{
core::Error invalid(std::string message)
{
    return {core::ErrorCode::ValidationError, std::move(message)};
}

bool validUtf8(const std::string_view text) noexcept
{
    for (std::size_t offset = 0; offset < text.size();)
    {
        const auto first = static_cast<unsigned char>(text[offset]);
        if (first <= 0x7f) { ++offset; continue; }
        std::size_t continuationCount = 0;
        std::uint32_t codePoint = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) { continuationCount = 1; codePoint = first & 0x1f; minimum = 0x80; }
        else if (first >= 0xe0 && first <= 0xef) { continuationCount = 2; codePoint = first & 0x0f; minimum = 0x800; }
        else if (first >= 0xf0 && first <= 0xf4) { continuationCount = 3; codePoint = first & 0x07; minimum = 0x10000; }
        else return false;
        if (continuationCount > text.size() - offset - 1) return false;
        for (std::size_t index = 1; index <= continuationCount; ++index)
        {
            const auto next = static_cast<unsigned char>(text[offset + index]);
            if ((next & 0xc0) != 0x80) return false;
            codePoint = (codePoint << 6) | (next & 0x3f);
        }
        if (codePoint < minimum || codePoint > 0x10ffff
            || (codePoint >= 0xd800 && codePoint <= 0xdfff)) return false;
        offset += continuationCount + 1;
    }
    return true;
}

bool validId(const std::string_view value) noexcept
{
    if (value.empty() || value.size() > 64) return false;
    for (const unsigned char character : value)
        if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
            || (character >= '0' && character <= '9') || character == '-' || character == '_')) return false;
    return true;
}

bool validHash(const std::string_view value) noexcept
{
    if (value.size() != 64) return false;
    for (const char character : value)
        if (!((character >= '0' && character <= '9') || (character >= 'a' && character <= 'f'))) return false;
    return true;
}

std::string pathUtf8(const std::filesystem::path& path)
{
    const auto value = path.generic_u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}

bool validScriptPath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute() || path.has_root_name() || path.has_root_directory()
        || path.extension() != ".cs") return false;
    for (const auto& part : path)
    {
        const auto text = pathUtf8(part);
        if (text.empty() || text == "." || text == ".." || text.find(':') != std::string::npos
            || text.find('\\') != std::string::npos || text.back() == '.' || text.back() == ' ') return false;
    }
    return true;
}

std::string stripCr(std::string value)
{
    if (!value.empty() && value.back() == '\r') value.pop_back();
    return value;
}

bool readLine(const std::string_view text, std::size_t& cursor, std::string& line)
{
    if (cursor >= text.size()) return false;
    const auto end = text.find('\n', cursor);
    if (end == std::string_view::npos) return false;
    line = stripCr(std::string{text.substr(cursor, end - cursor)});
    cursor = end + 1;
    return true;
}

bool parseQuotedLine(const std::string& line, const std::string_view key, std::string& value)
{
    std::istringstream input(line);
    std::string parsedKey;
    if (!(input >> parsedKey >> std::quoted(value)) || parsedKey != key) return false;
    input >> std::ws;
    return input.eof();
}

bool parseValueLine(const std::string& line, const std::string_view key, std::string& value)
{
    std::istringstream input(line);
    std::string parsedKey;
    if (!(input >> parsedKey >> value) || parsedKey != key) return false;
    input >> std::ws;
    return input.eof();
}
}

core::Result<CodexCodeChangeProposal> parseCodexCodeChangeFile(const std::string_view text)
{
    if (text.empty() || text.size() > maxCodexCodeChangeFileBytes || !validUtf8(text)
        || text.find('\0') != std::string_view::npos)
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal must be bounded UTF-8 text without NUL bytes"));
    std::size_t cursor = 0;
    std::string line;
    if (!readLine(text, cursor, line) || line != "ASTRO_CSHARP_CHANGE 1")
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal must start with ASTRO_CSHARP_CHANGE 1"));
    CodexCodeChangeProposal proposal;
    std::string relativePath;
    if (!readLine(text, cursor, line) || !parseQuotedLine(line, "ID", proposal.id)
        || !validId(proposal.id)
        || !readLine(text, cursor, line) || !parseQuotedLine(line, "FILE", relativePath)
        || !validUtf8(relativePath))
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal ID or relative source path is invalid"));
    proposal.relativeScript = std::filesystem::u8path(relativePath);
    if (!validScriptPath(proposal.relativeScript))
        return core::Result<CodexCodeChangeProposal>::failure({core::ErrorCode::PermissionDenied,
            "C# change proposal path must identify a relative .cs file under Scripts"});
    if (!readLine(text, cursor, line) || !parseValueLine(line, "EXPECTED_SHA256", proposal.expectedSourceSha256)
        || !validHash(proposal.expectedSourceSha256))
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal requires a lowercase SHA-256 for the preview base"));
    if (!readLine(text, cursor, line) || !line.starts_with("SOURCE_BYTES "))
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal requires a bounded SOURCE_BYTES record"));
    std::size_t sourceBytes = 0;
    const auto countText = std::string_view{line}.substr(std::string_view{"SOURCE_BYTES "}.size());
    const auto parsed = std::from_chars(countText.data(), countText.data() + countText.size(), sourceBytes);
    if (parsed.ec != std::errc{} || parsed.ptr != countText.data() + countText.size()
        || sourceBytes > maxCodexCodeChangeSourceBytes || sourceBytes > text.size() - cursor)
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# replacement source exceeds its byte limit or is truncated"));
    proposal.replacementSource.assign(text.data() + cursor, sourceBytes);
    if (!validUtf8(proposal.replacementSource)
        || proposal.replacementSource.find('\0') != std::string::npos)
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# replacement source must be valid UTF-8 without NUL bytes"));
    cursor += sourceBytes;
    if (text.substr(cursor) != "\nEND\n")
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# change proposal must end immediately after the source payload"));
    return core::Result<CodexCodeChangeProposal>::success(std::move(proposal));
}

core::Result<std::string> serializeCodexCodeChangeFile(const CodexCodeChangeProposal& proposal)
{
    if (!validId(proposal.id) || !validScriptPath(proposal.relativeScript)
        || !validHash(proposal.expectedSourceSha256)
        || proposal.replacementSource.size() > maxCodexCodeChangeSourceBytes
        || !validUtf8(proposal.replacementSource)
        || proposal.replacementSource.find('\0') != std::string::npos)
        return core::Result<std::string>::failure(invalid("C# change proposal fields are invalid or oversized"));
    std::ostringstream header;
    header << "ASTRO_CSHARP_CHANGE 1\nID " << std::quoted(proposal.id)
        << "\nFILE " << std::quoted(pathUtf8(proposal.relativeScript))
        << "\nEXPECTED_SHA256 " << proposal.expectedSourceSha256
        << "\nSOURCE_BYTES " << proposal.replacementSource.size() << '\n';
    auto output = header.str();
    output.append(proposal.replacementSource);
    output += "\nEND\n";
    if (output.size() > maxCodexCodeChangeFileBytes)
        return core::Result<std::string>::failure(invalid("Serialized C# change proposal exceeds 256 KiB"));
    auto validated = parseCodexCodeChangeFile(output);
    if (!validated) return core::Result<std::string>::failure(validated.error());
    return core::Result<std::string>::success(std::move(output));
}

core::Result<CodexCodeChangeProposal> readCodexCodeChangeFile(
    const std::filesystem::path& projectRoot, std::string id)
{
    if (!validId(id))
        return core::Result<CodexCodeChangeProposal>::failure(invalid("C# change proposal ID is invalid"));
    CodexProjectReadPolicy policy;
    policy.allowedRoots = {"AI/Plans"};
    policy.maxFiles = 1;
    policy.maxFileBytes = maxCodexCodeChangeFileBytes;
    policy.maxTotalBytes = maxCodexCodeChangeFileBytes;
    const auto relativePath = std::filesystem::path{"AI"} / "Plans" / (id + ".astro-csharp-change");
    auto files = readCodexProjectFiles(projectRoot, {relativePath}, policy);
    if (!files) return core::Result<CodexCodeChangeProposal>::failure(files.error());
    auto proposal = parseCodexCodeChangeFile(files.value().front().utf8Contents);
    if (!proposal) return proposal;
    if (proposal.value().id != id)
        return core::Result<CodexCodeChangeProposal>::failure(invalid(
            "C# proposal ID does not match its project filename"));
    return proposal;
}

core::Result<CodexCodeApplicationReceipt> parseCodexCodeApplicationReceipt(const std::string_view text)
{
    if (text.empty() || text.size() > maxCodexCodeApplicationReceiptBytes || !validUtf8(text)
        || text.find('\0') != std::string_view::npos)
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid(
            "C# application receipt must be bounded UTF-8 text without NUL bytes"));
    std::size_t cursor = 0;
    std::string line;
    if (!readLine(text, cursor, line) || line != "ASTRO_CSHARP_APPLICATION_RECEIPT 1")
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid(
            "C# application receipt must start with ASTRO_CSHARP_APPLICATION_RECEIPT 1"));
    CodexCodeApplicationReceipt receipt;
    std::string relativePath;
    if (!readLine(text, cursor, line) || !parseQuotedLine(line, "ID", receipt.id)
        || !validId(receipt.id)
        || !readLine(text, cursor, line) || !parseQuotedLine(line, "FILE", relativePath)
        || !validUtf8(relativePath))
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid(
            "C# application receipt ID or relative source path is invalid"));
    receipt.relativeScript = std::filesystem::u8path(relativePath);
    if (!validScriptPath(receipt.relativeScript))
        return core::Result<CodexCodeApplicationReceipt>::failure({core::ErrorCode::PermissionDenied,
            "C# application receipt path must identify a relative .cs file under Scripts"});
    if (!readLine(text, cursor, line) || !parseValueLine(line, "PROPOSAL_CANONICAL_SHA256", receipt.proposalCanonicalSha256)
        || !validHash(receipt.proposalCanonicalSha256)
        || !readLine(text, cursor, line) || !parseValueLine(line, "BASE_SOURCE_SHA256", receipt.baseSourceSha256)
        || !validHash(receipt.baseSourceSha256)
        || !readLine(text, cursor, line) || !parseValueLine(line, "APPLIED_SOURCE_SHA256", receipt.appliedSourceSha256)
        || !validHash(receipt.appliedSourceSha256)
        || receipt.baseSourceSha256 == receipt.appliedSourceSha256
        || !readLine(text, cursor, line) || line != "END"
        || cursor != text.size())
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid(
            "C# application receipt hashes or terminal record are invalid"));
    return core::Result<CodexCodeApplicationReceipt>::success(std::move(receipt));
}

core::Result<std::string> serializeCodexCodeApplicationReceipt(const CodexCodeApplicationReceipt& receipt)
{
    if (!validId(receipt.id) || !validScriptPath(receipt.relativeScript)
        || !validHash(receipt.proposalCanonicalSha256) || !validHash(receipt.baseSourceSha256)
        || !validHash(receipt.appliedSourceSha256) || receipt.baseSourceSha256 == receipt.appliedSourceSha256)
        return core::Result<std::string>::failure(invalid("C# application receipt fields are invalid"));
    std::ostringstream output;
    output << "ASTRO_CSHARP_APPLICATION_RECEIPT 1\nID " << std::quoted(receipt.id)
        << "\nFILE " << std::quoted(pathUtf8(receipt.relativeScript))
        << "\nPROPOSAL_CANONICAL_SHA256 " << receipt.proposalCanonicalSha256
        << "\nBASE_SOURCE_SHA256 " << receipt.baseSourceSha256
        << "\nAPPLIED_SOURCE_SHA256 " << receipt.appliedSourceSha256 << "\nEND\n";
    auto serialized = output.str();
    if (serialized.size() > maxCodexCodeApplicationReceiptBytes)
        return core::Result<std::string>::failure(invalid("Serialized C# application receipt is oversized"));
    auto validated = parseCodexCodeApplicationReceipt(serialized);
    if (!validated) return core::Result<std::string>::failure(validated.error());
    return core::Result<std::string>::success(std::move(serialized));
}

core::Result<CodexCodeApplicationReceipt> readCodexCodeApplicationReceipt(
    const std::filesystem::path& projectRoot, std::string id)
{
    if (!validId(id))
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid("C# application receipt ID is invalid"));
    CodexProjectReadPolicy policy;
    policy.allowedRoots = {"AI/Plans"};
    policy.maxFiles = 1;
    policy.maxFileBytes = maxCodexCodeApplicationReceiptBytes;
    policy.maxTotalBytes = maxCodexCodeApplicationReceiptBytes;
    const auto relativePath = std::filesystem::path{"AI"} / "Plans" / (id + ".astro-csharp-applied");
    auto files = readCodexProjectFiles(projectRoot, {relativePath}, policy);
    if (!files) return core::Result<CodexCodeApplicationReceipt>::failure(files.error());
    auto receipt = parseCodexCodeApplicationReceipt(files.value().front().utf8Contents);
    if (!receipt) return receipt;
    if (receipt.value().id != id)
        return core::Result<CodexCodeApplicationReceipt>::failure(invalid(
            "C# application receipt ID does not match its project filename"));
    return receipt;
}
}
