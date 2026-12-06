#include "astro/ai/NativeOptimizationProposal.hpp"

#include "astro/assets/AssetRegistry.hpp"

#include <charconv>
#include <iomanip>
#include <sstream>
#include <string_view>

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
        std::size_t count = 0;
        std::uint32_t codePoint = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) { count = 1; codePoint = first & 0x1f; minimum = 0x80; }
        else if (first >= 0xe0 && first <= 0xef) { count = 2; codePoint = first & 0x0f; minimum = 0x800; }
        else if (first >= 0xf0 && first <= 0xf4) { count = 3; codePoint = first & 0x07; minimum = 0x10000; }
        else return false;
        if (count > text.size() - offset - 1) return false;
        for (std::size_t i = 1; i <= count; ++i)
        {
            const auto next = static_cast<unsigned char>(text[offset + i]);
            if ((next & 0xc0) != 0x80) return false;
            codePoint = (codePoint << 6) | (next & 0x3f);
        }
        if (codePoint < minimum || codePoint > 0x10ffff
            || (codePoint >= 0xd800 && codePoint <= 0xdfff)) return false;
        offset += count + 1;
    }
    return true;
}

std::string pathUtf8(const std::filesystem::path& path)
{
    const auto value = path.generic_u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}

bool validId(const std::string_view value) noexcept
{
    if (value.empty() || value.size() > 64) return false;
    for (const unsigned char ch : value)
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
            || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')) return false;
    return true;
}

bool validHash(const std::string_view value) noexcept
{
    if (value.size() != 64) return false;
    for (const auto ch : value)
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false;
    return true;
}

bool validSourcePath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute() || path.has_root_name() || path.has_root_directory()) return false;
    auto part = path.begin();
    if (part == path.end() || pathUtf8(*part++) != "engine" || part == path.end()) return false;
    const auto subsystem = pathUtf8(*part++);
    if (subsystem != "runtime" && subsystem != "scene") return false;
    if (part == path.end()) return false;
    for (; part != path.end(); ++part)
    {
        const auto component = pathUtf8(*part);
        if (component.empty() || component == "." || component == ".."
            || component.find(':') != std::string::npos || component.find('\\') != std::string::npos
            || component.back() == '.' || component.back() == ' ') return false;
    }
    const auto extension = path.extension();
    return extension == ".cpp" || extension == ".hpp";
}

bool validEditorPatchPath(const std::filesystem::path& path)
{
    auto part = path.begin();
    return !path.empty() && !path.is_absolute() && !path.has_root_name() && !path.has_root_directory()
        && part != path.end() && pathUtf8(*part++) == "editor"
        && part != path.end() && pathUtf8(*part++) == "main.cpp" && part == path.end();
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

bool validProposal(const NativeOptimizationProposal& proposal)
{
    const bool versionedPathValid = proposal.formatVersion == 1
        ? validSourcePath(proposal.relativeSource)
        : proposal.formatVersion == 2 && validEditorPatchPath(proposal.relativeSource);
    if (!validId(proposal.id) || !versionedPathValid
        || !validUtf8(pathUtf8(proposal.relativeSource))
        || !validHash(proposal.expectedSourceSha256)
        || proposal.summary.empty() || proposal.summary.size() > maxNativeOptimizationSummaryBytes
        || !validUtf8(proposal.summary) || proposal.summary.find('\0') != std::string::npos)
        return false;
    if (proposal.formatVersion == 2)
        return proposal.replacementSource.empty() && !proposal.patchOldText.empty()
            && !proposal.patchNewText.empty()
            && proposal.patchOldText.size() <= maxNativeOptimizationPatchBytes
            && proposal.patchNewText.size() <= maxNativeOptimizationPatchBytes
            && proposal.patchOldText != proposal.patchNewText
            && validUtf8(proposal.patchOldText) && validUtf8(proposal.patchNewText)
            && proposal.patchOldText.find('\0') == std::string::npos
            && proposal.patchNewText.find('\0') == std::string::npos;
    if (!proposal.patchOldText.empty() || !proposal.patchNewText.empty()
        || proposal.replacementSource.size() > maxNativeOptimizationSourceBytes
        || !validUtf8(proposal.replacementSource) || proposal.replacementSource.find('\0') != std::string::npos)
        return false;
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(proposal.replacementSource.data());
    return assets::sha256Hex(std::span<const std::uint8_t>{bytes, proposal.replacementSource.size()})
        != proposal.expectedSourceSha256;
}
}

core::Result<NativeOptimizationProposal> parseNativeOptimizationProposal(const std::string_view text)
{
    if (text.empty() || text.size() > maxNativeOptimizationProposalBytes || !validUtf8(text)
        || text.find('\0') != std::string_view::npos)
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal must be bounded UTF-8 text without NUL bytes"));
    std::size_t cursor = 0;
    std::string line;
    if (!readLine(text, cursor, line)
        || (line != "ASTRO_NATIVE_OPTIMIZATION_CHANGE 1" && line != "ASTRO_NATIVE_OPTIMIZATION_CHANGE 2"))
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal must start with a supported versioned header"));
    NativeOptimizationProposal proposal;
    proposal.formatVersion = line.back() == '2' ? 2u : 1u;
    std::string relativePath;
    if (!readLine(text, cursor, line) || !parseQuotedLine(line, "ID", proposal.id)
        || !validId(proposal.id)
        || !readLine(text, cursor, line) || !parseQuotedLine(line, "SUMMARY", proposal.summary)
        || proposal.summary.empty() || proposal.summary.size() > maxNativeOptimizationSummaryBytes
        || !validUtf8(proposal.summary)
        || !readLine(text, cursor, line) || !parseQuotedLine(line, "FILE", relativePath)
        || !validUtf8(relativePath))
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal ID, summary, or source path is invalid"));
    std::u8string encodedPath;
    encodedPath.reserve(relativePath.size());
    for (const unsigned char byte : relativePath) encodedPath.push_back(static_cast<char8_t>(byte));
    proposal.relativeSource = std::filesystem::path{encodedPath};
    if (!(proposal.formatVersion == 1 ? validSourcePath(proposal.relativeSource)
            : validEditorPatchPath(proposal.relativeSource)))
        return core::Result<NativeOptimizationProposal>::failure({core::ErrorCode::PermissionDenied,
            proposal.formatVersion == 1
                ? "Native optimization source path must be a .cpp/.hpp file under engine/runtime or engine/scene"
                : "Version-2 native optimization patches may target only editor/main.cpp"});
    if (!readLine(text, cursor, line) || !parseValueLine(line, "EXPECTED_SHA256", proposal.expectedSourceSha256)
        || !validHash(proposal.expectedSourceSha256))
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal requires a lowercase base source SHA-256"));
    const auto parsePayload = [&](const std::string_view key, const std::size_t maxBytes, std::string& destination)
    {
        if (!readLine(text, cursor, line) || !line.starts_with(key)) return false;
        const auto countText = std::string_view{line}.substr(key.size());
        std::size_t byteCount = 0;
        const auto parsed = std::from_chars(countText.data(), countText.data() + countText.size(), byteCount);
        if (countText.empty() || parsed.ec != std::errc{} || parsed.ptr != countText.data() + countText.size()
            || byteCount > maxBytes || byteCount > text.size() - cursor) return false;
        destination.assign(text.data() + cursor, byteCount);
        cursor += byteCount;
        return cursor < text.size() && text[cursor++] == '\n';
    };
    if (proposal.formatVersion == 1)
    {
        if (!parsePayload("SOURCE_BYTES ", maxNativeOptimizationSourceBytes, proposal.replacementSource)
            || text.substr(cursor) != "END\n")
            return core::Result<NativeOptimizationProposal>::failure(invalid(
                "Native optimization replacement exceeds its byte limit, is truncated, or has trailing data"));
    }
    else if (!parsePayload("EDIT_OLD_BYTES ", maxNativeOptimizationPatchBytes, proposal.patchOldText)
        || !parsePayload("EDIT_NEW_BYTES ", maxNativeOptimizationPatchBytes, proposal.patchNewText)
        || text.substr(cursor) != "END\n")
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization patch is truncated, oversized, or has trailing data"));
    if (!validProposal(proposal))
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal fields are invalid, oversized, or do not change the source"));
    return core::Result<NativeOptimizationProposal>::success(std::move(proposal));
}

core::Result<std::string> serializeNativeOptimizationProposal(const NativeOptimizationProposal& proposal)
{
    if (!validProposal(proposal))
        return core::Result<std::string>::failure(invalid("Native optimization proposal fields are invalid or oversized"));
    std::ostringstream header;
    header << "ASTRO_NATIVE_OPTIMIZATION_CHANGE " << proposal.formatVersion << "\nID " << std::quoted(proposal.id)
        << "\nSUMMARY " << std::quoted(proposal.summary)
        << "\nFILE " << std::quoted(pathUtf8(proposal.relativeSource))
        << "\nEXPECTED_SHA256 " << proposal.expectedSourceSha256 << '\n';
    auto output = header.str();
    if (proposal.formatVersion == 1)
    {
        output += "SOURCE_BYTES " + std::to_string(proposal.replacementSource.size()) + "\n";
        output.append(proposal.replacementSource);
    }
    else
    {
        output += "EDIT_OLD_BYTES " + std::to_string(proposal.patchOldText.size()) + "\n";
        output.append(proposal.patchOldText);
        output += "\nEDIT_NEW_BYTES " + std::to_string(proposal.patchNewText.size()) + "\n";
        output.append(proposal.patchNewText);
    }
    output += "\nEND\n";
    if (output.size() > maxNativeOptimizationProposalBytes)
        return core::Result<std::string>::failure(invalid("Serialized native optimization proposal exceeds 256 KiB"));
    auto validated = parseNativeOptimizationProposal(output);
    if (!validated) return core::Result<std::string>::failure(validated.error());
    return core::Result<std::string>::success(std::move(output));
}

core::Result<NativeOptimizationProposal> readNativeOptimizationProposal(
    const std::filesystem::path& projectRoot, std::string id)
{
    if (!validId(id))
        return core::Result<NativeOptimizationProposal>::failure(invalid("Native optimization proposal ID is invalid"));
    CodexProjectReadPolicy policy;
    policy.allowedRoots = {"AI/Plans"};
    policy.maxFiles = 2;
    policy.maxFileBytes = maxCodexProjectReadFileBytes;
    policy.maxTotalBytes = maxCodexProjectReadTotalBytes;
    const auto proposalPath = std::filesystem::path{"AI"} / "Plans" / (id + ".astro-native-optimization-change");
    auto files = readCodexProjectFiles(projectRoot, {proposalPath}, policy);
    if (!files) return core::Result<NativeOptimizationProposal>::failure(files.error());
    auto proposal = parseNativeOptimizationProposal(files.value().front().utf8Contents);
    if (!proposal) return proposal;
    if (proposal.value().id != id)
        return core::Result<NativeOptimizationProposal>::failure(invalid(
            "Native optimization proposal ID does not match its project filename"));
    auto sourcePolicy = policy;
    auto secondPart = proposal.value().relativeSource.begin();
    std::filesystem::path sourceRoot = *secondPart++;
    if (proposal.value().formatVersion == 1) sourceRoot /= *secondPart;
    sourcePolicy.allowedRoots = {sourceRoot};
    auto sourceFiles = readCodexProjectFiles(projectRoot, {proposal.value().relativeSource}, sourcePolicy);
    if (!sourceFiles) return core::Result<NativeOptimizationProposal>::failure(sourceFiles.error());
    const auto& source = sourceFiles.value().front().utf8Contents;
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(source.data());
    const auto actualHash = assets::sha256Hex(std::span<const std::uint8_t>{bytes, source.size()});
    if (actualHash != proposal.value().expectedSourceSha256)
        return core::Result<NativeOptimizationProposal>::failure({core::ErrorCode::InvalidState,
            "Native optimization proposal base source has changed; prepare a new proposal"});
    proposal.value().baseSource = source;
    if (proposal.value().formatVersion == 2)
    {
        const auto first = source.find(proposal.value().patchOldText);
        if (first == std::string::npos
            || source.find(proposal.value().patchOldText, first + proposal.value().patchOldText.size()) != std::string::npos)
            return core::Result<NativeOptimizationProposal>::failure(invalid(
                "Version-2 patch anchor must occur exactly once in the hash-verified base source"));
        proposal.value().replacementSource = source;
        proposal.value().replacementSource.replace(first, proposal.value().patchOldText.size(), proposal.value().patchNewText);
    }
    return proposal;
}
}
