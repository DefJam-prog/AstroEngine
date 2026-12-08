#include "CSharpMetadataPathPolicy.hpp"

#include <system_error>

namespace astro::editor
{
namespace
{
using astro::core::ErrorCode;
using astro::core::Result;

std::filesystem::path fromUtf8(const std::string& value)
{
    std::u8string encoded;
    encoded.reserve(value.size());
    for (const unsigned char byte : value) encoded.push_back(static_cast<char8_t>(byte));
    return std::filesystem::path(encoded);
}

Result<std::filesystem::path> failure(const ErrorCode code, std::string message)
{
    return Result<std::filesystem::path>::failure({code, std::move(message)});
}

bool hasPrefix(const std::filesystem::path& path, const std::filesystem::path& prefix)
{
    auto pathPart = path.begin();
    for (auto prefixPart = prefix.begin(); prefixPart != prefix.end(); ++prefixPart, ++pathPart)
        if (pathPart == path.end() || *pathPart != *prefixPart) return false;
    return true;
}

bool isWithin(const std::filesystem::path& candidate, const std::filesystem::path& root)
{
    auto candidatePart = candidate.begin();
    auto rootPart = root.begin();
    for (; rootPart != root.end(); ++rootPart, ++candidatePart)
        if (candidatePart == candidate.end() || *candidatePart != *rootPart) return false;
    return candidatePart != candidate.end();
}

bool hasSymlinkOrMissingComponent(const std::filesystem::path& root,
    const std::filesystem::path& relative, std::error_code& error)
{
    auto current = root;
    for (const auto& part : relative)
    {
        current /= part;
        const auto status = std::filesystem::symlink_status(current, error);
        if (error || status.type() == std::filesystem::file_type::not_found
            || std::filesystem::is_symlink(status))
            return true;
    }
    return false;
}
}

Result<std::filesystem::path> resolveCSharpMetadataAssemblyPath(
    const std::filesystem::path& canonicalProjectRoot, const std::string& assemblyRelativePath)
{
    const auto relativeAssembly = fromUtf8(assemblyRelativePath);
    const auto requiredRelativeRoot = std::filesystem::path("Library") / "Scripts";
    if (relativeAssembly.empty() || relativeAssembly.is_absolute() || relativeAssembly.has_root_name()
        || relativeAssembly.has_root_directory() || relativeAssembly != relativeAssembly.lexically_normal()
        || !hasPrefix(relativeAssembly, requiredRelativeRoot) || relativeAssembly.extension() != ".dll")
        return failure(ErrorCode::ValidationError,
            "Managed assembly path must be a normalized Library/Scripts DLL path");

    std::error_code error;
    const auto assemblyRoot = std::filesystem::canonical(canonicalProjectRoot / requiredRelativeRoot, error);
    if (error || !std::filesystem::is_directory(assemblyRoot, error) || error)
        return failure(ErrorCode::NotFound, "Project Library/Scripts output directory is unavailable");

    if (hasSymlinkOrMissingComponent(canonicalProjectRoot, relativeAssembly, error))
    {
        if (error || error == std::errc::no_such_file_or_directory)
            return failure(ErrorCode::NotFound, "Managed assembly path contains an unavailable component");
        return failure(ErrorCode::ValidationError,
            "Managed assembly path cannot traverse a POSIX symbolic link");
    }

    const auto assemblyPath = std::filesystem::canonical(canonicalProjectRoot / relativeAssembly, error);
    if (error || !std::filesystem::is_regular_file(assemblyPath, error) || error
        || !isWithin(assemblyPath, assemblyRoot))
        return failure(ErrorCode::ValidationError,
            "Managed assembly resolves outside the project Library/Scripts directory");
    return Result<std::filesystem::path>::success(assemblyPath);
}
}
