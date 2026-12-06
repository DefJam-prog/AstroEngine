#include "astro/ai/CodexProjectFiles.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <set>
#include <string_view>

namespace astro::ai
{
namespace
{
core::Result<std::vector<CodexProjectFile>> fail(const core::ErrorCode code, const char* message)
{
    return core::Result<std::vector<CodexProjectFile>>::failure({code, message});
}

bool isWithin(const std::filesystem::path& root, const std::filesystem::path& candidate)
{
    const auto relative = candidate.lexically_relative(root);
    if (relative.empty()) return candidate == root;
    if (relative.is_absolute()) return false;
    const auto first = *relative.begin();
    return first != "..";
}

std::string toUtf8(const std::filesystem::path& path)
{
    const auto encoded = path.generic_u8string();
    return {reinterpret_cast<const char*>(encoded.data()), encoded.size()};
}

std::string asciiLower(std::string value)
{
    for (auto& ch : value)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return value;
}

bool containsSensitiveOrGeneratedComponent(const std::filesystem::path& relative)
{
    static constexpr std::array<std::string_view, 22> deniedNames{
        ".git", ".astro", ".codex", "build", "out", "bin", "obj", "artifacts",
        "secret", "secrets", "credentials", "credential", "private", "certificates",
        "node_modules", ".vs", ".vscode", ".ssh", ".aws", ".azure", ".nuget", "usersecrets"
    };
    static constexpr std::array<std::string_view, 18> deniedFiles{
        ".env", ".env.local", ".env.production", "credentials", "credentials.json",
        "credentials.xml", "secrets.json", "appsettings.secrets.json", ".npmrc", ".pypirc",
        ".netrc", "id_rsa", "id_ed25519", "id_ecdsa", "id_dsa", "authorized_keys", "known_hosts", "token"
    };
    static constexpr std::array<std::string_view, 12> deniedExtensions{
        ".pem", ".key", ".p12", ".pfx", ".keystore", ".jks", ".pdb", ".exe", ".dll", ".lib", ".asc", ".gpg"
    };

    for (const auto& componentPath : relative)
    {
        const auto component = asciiLower(toUtf8(componentPath));
        if (std::find(deniedNames.begin(), deniedNames.end(), component) != deniedNames.end()) return true;
        if (component.starts_with(".env.")) return true;
        if (std::find(deniedFiles.begin(), deniedFiles.end(), component) != deniedFiles.end()) return true;
        const auto dot = component.rfind('.');
        const auto extension = dot == std::string::npos ? std::string{} : component.substr(dot);
        if (std::find(deniedExtensions.begin(), deniedExtensions.end(), extension) != deniedExtensions.end()) return true;
    }
    return false;
}

bool validRelativePath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute() || path.has_root_name() || path.has_root_directory()) return false;
    for (const auto& componentPath : path)
    {
        const auto component = toUtf8(componentPath);
        if (component.empty() || component == "." || component == ".."
            || component.find(':') != std::string::npos
            || component.back() == '.' || component.back() == ' ')
            return false;
    }
    return true;
}

bool validUtf8(const std::string_view text)
{
    std::size_t offset = 0;
    while (offset < text.size())
    {
        const auto first = static_cast<unsigned char>(text[offset]);
        if (first <= 0x7f) { ++offset; continue; }
        std::size_t count = 0;
        std::uint32_t codePoint = 0;
        std::uint32_t minimum = 0;
        if ((first & 0xe0) == 0xc0) { count = 1; codePoint = first & 0x1f; minimum = 0x80; }
        else if ((first & 0xf0) == 0xe0) { count = 2; codePoint = first & 0x0f; minimum = 0x800; }
        else if ((first & 0xf8) == 0xf0) { count = 3; codePoint = first & 0x07; minimum = 0x10000; }
        else return false;
        if (offset + count >= text.size()) return false;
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

bool isAsciiIdentifier(const char value) noexcept
{
    return (value >= 'a' && value <= 'z') || (value >= '0' && value <= '9') || value == '_';
}

bool hasCredentialAssignment(const std::string_view lowerContents)
{
    static constexpr std::array<std::string_view, 7> keys{
        "api_key", "api-key", "apikey", "access_token", "access-token", "client_secret", "client-secret"
    };
    static constexpr std::array<std::string_view, 3> passwordKeys{"password", "passwd", "pwd"};
    static constexpr std::array<std::string_view, 8> placeholders{
        "example", "changeme", "change_me", "placeholder", "your_", "replace", "dummy", "redacted"
    };

    const auto containsAssignment = [&](const std::string_view key)
    {
        std::size_t offset = 0;
        while ((offset = lowerContents.find(key, offset)) != std::string_view::npos)
        {
            const auto afterKey = offset + key.size();
            if ((offset != 0 && isAsciiIdentifier(lowerContents[offset - 1]))
                || (afterKey < lowerContents.size() && isAsciiIdentifier(lowerContents[afterKey])))
            {
                offset = afterKey;
                continue;
            }
            auto separator = afterKey;
            while (separator < lowerContents.size()
                && (lowerContents[separator] == ' ' || lowerContents[separator] == '\t')) ++separator;
            if (separator >= lowerContents.size() || (lowerContents[separator] != '=' && lowerContents[separator] != ':'))
            {
                offset = afterKey;
                continue;
            }
            auto value = separator + 1;
            while (value < lowerContents.size()
                && (lowerContents[value] == ' ' || lowerContents[value] == '\t' || lowerContents[value] == '\'' || lowerContents[value] == '"')) ++value;
            auto end = value;
            while (end < lowerContents.size() && lowerContents[end] != '\r' && lowerContents[end] != '\n'
                && lowerContents[end] != ',' && lowerContents[end] != ';' && lowerContents[end] != '#') ++end;
            while (end > value && (lowerContents[end - 1] == ' ' || lowerContents[end - 1] == '\t'
                || lowerContents[end - 1] == '\'' || lowerContents[end - 1] == '"')) --end;
            if (end - value >= 8)
            {
                const auto assigned = lowerContents.substr(value, end - value);
                const bool obviousPlaceholder = std::any_of(placeholders.begin(), placeholders.end(),
                    [&](const auto placeholder) { return assigned.find(placeholder) != std::string_view::npos; });
                if (!obviousPlaceholder) return true;
            }
            offset = afterKey;
        }
        return false;
    };

    return std::any_of(keys.begin(), keys.end(), containsAssignment)
        || std::any_of(passwordKeys.begin(), passwordKeys.end(), containsAssignment);
}

bool appearsToContainCredentialMaterial(const std::string_view contents)
{
    auto lower = std::string(contents);
    for (auto& ch : lower)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');

    if (lower.find("-----begin ") != std::string::npos
        && lower.find("private key-----") != std::string::npos)
        return true;
    if (hasCredentialAssignment(lower)) return true;

    // Detect common provider token prefixes without attempting unreliable entropy guesses.
    static constexpr std::array<std::string_view, 3> tokenPrefixes{"ghp_", "github_pat_", "akia"};
    for (const auto prefix : tokenPrefixes)
    {
        auto offset = lower.find(prefix);
        while (offset != std::string::npos)
        {
            auto end = offset + prefix.size();
            while (end < lower.size() && ((lower[end] >= 'a' && lower[end] <= 'z')
                || (lower[end] >= '0' && lower[end] <= '9') || lower[end] == '_')) ++end;
            if (end - offset >= (prefix == "github_pat_" ? 28u : prefix == "akia" ? 20u : 24u)) return true;
            offset = lower.find(prefix, end);
        }
    }
    return false;
}
}

core::Result<std::vector<CodexProjectFile>> readCodexProjectFiles(
    const std::filesystem::path& projectRoot,
    const std::vector<std::filesystem::path>& requestedRelativePaths,
    const CodexProjectReadPolicy& policy)
{
    if (policy.allowedRoots.empty()) return fail(core::ErrorCode::PermissionDenied,
        "Codex project file reads are denied because no project roots were granted");
    if (policy.allowedRoots.size() > 32 || policy.maxFiles == 0 || policy.maxFiles > maxCodexProjectReadFiles
        || policy.maxFileBytes == 0 || policy.maxFileBytes > maxCodexProjectReadFileBytes
        || policy.maxTotalBytes == 0 || policy.maxTotalBytes > maxCodexProjectReadTotalBytes
        || policy.maxTotalBytes < policy.maxFileBytes)
        return fail(core::ErrorCode::ValidationError, "Codex project read policy exceeds its hard limits");
    if (requestedRelativePaths.empty() || requestedRelativePaths.size() > policy.maxFiles)
        return fail(core::ErrorCode::ValidationError, "Codex read request has an invalid file count");

    std::error_code error;
    const auto canonicalRoot = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(canonicalRoot, error) || error)
        return fail(core::ErrorCode::NotFound, "Codex project root is missing or is not a directory");

    std::vector<std::filesystem::path> canonicalAllowedRoots;
    canonicalAllowedRoots.reserve(policy.allowedRoots.size());
    for (const auto& relativeAllowedRoot : policy.allowedRoots)
    {
        if (!validRelativePath(relativeAllowedRoot) || containsSensitiveOrGeneratedComponent(relativeAllowedRoot))
            return fail(core::ErrorCode::PermissionDenied, "Codex read policy contains a forbidden project root");
        const auto allowedRoot = std::filesystem::canonical(canonicalRoot / relativeAllowedRoot, error);
        if (error || !std::filesystem::is_directory(allowedRoot, error) || error
            || !isWithin(canonicalRoot, allowedRoot))
            return fail(core::ErrorCode::PermissionDenied, "Codex read policy root escapes the project or does not exist");
        canonicalAllowedRoots.push_back(allowedRoot);
    }

    std::set<std::string> seen;
    std::vector<CodexProjectFile> files;
    files.reserve(requestedRelativePaths.size());
    std::uint64_t totalBytes = 0;
    for (const auto& relativePath : requestedRelativePaths)
    {
        if (!validRelativePath(relativePath) || containsSensitiveOrGeneratedComponent(relativePath))
            return fail(core::ErrorCode::PermissionDenied, "Codex read request contains a forbidden path");
        const auto pathKey = asciiLower(toUtf8(relativePath.lexically_normal()));
        if (!seen.insert(pathKey).second)
            return fail(core::ErrorCode::ValidationError, "Codex read request contains a duplicate path");

        const auto candidate = std::filesystem::canonical(canonicalRoot / relativePath, error);
        if (error) return fail(core::ErrorCode::NotFound, "Requested Codex project file does not exist");
        if (!isWithin(canonicalRoot, candidate) || containsSensitiveOrGeneratedComponent(candidate.lexically_relative(canonicalRoot)))
            return fail(core::ErrorCode::PermissionDenied, "Requested Codex project file resolves to a forbidden path");
        const bool insideGrantedRoot = std::any_of(canonicalAllowedRoots.begin(), canonicalAllowedRoots.end(),
            [&](const auto& allowedRoot) { return isWithin(allowedRoot, candidate); });
        if (!insideGrantedRoot)
            return fail(core::ErrorCode::PermissionDenied, "Requested Codex project file is outside granted roots");
        if (!std::filesystem::is_regular_file(candidate, error) || error)
            return fail(core::ErrorCode::PermissionDenied, "Only regular project files may be read by Codex");
        const auto fileBytes = std::filesystem::file_size(candidate, error);
        if (error) return fail(core::ErrorCode::IoError, "Could not inspect requested Codex project file");
        if (fileBytes > policy.maxFileBytes || fileBytes > policy.maxTotalBytes - totalBytes)
            return fail(core::ErrorCode::ValidationError, "Codex project read exceeded its byte budget");

        std::ifstream input(candidate, std::ios::binary);
        if (!input) return fail(core::ErrorCode::IoError, "Could not open requested Codex project file");
        std::string contents(static_cast<std::size_t>(fileBytes), '\0');
        if (!contents.empty()) input.read(contents.data(), static_cast<std::streamsize>(contents.size()));
        if (!input || input.peek() != std::char_traits<char>::eof())
            return fail(core::ErrorCode::IoError, "Requested Codex project file changed while being read");
        if (contents.find('\0') != std::string::npos || !validUtf8(contents))
            return fail(core::ErrorCode::ValidationError, "Codex project file is not valid UTF-8 text");
        if (appearsToContainCredentialMaterial(contents))
            return fail(core::ErrorCode::PermissionDenied,
                "Codex project file appears to contain credentials and was not returned");
        totalBytes += fileBytes;
        files.push_back({toUtf8(relativePath.lexically_normal()), std::move(contents)});
    }
    return core::Result<std::vector<CodexProjectFile>>::success(std::move(files));
}
}
