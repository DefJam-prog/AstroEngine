#include "CSharpMetadataPathPolicy.hpp"

#define NOMINMAX
#include <windows.h>

#include <cwchar>
#include <system_error>

namespace astro::editor
{
namespace
{
using astro::core::ErrorCode;
using astro::core::Result;

std::filesystem::path fromUtf8(const std::string& value)
{
    const auto* begin = reinterpret_cast<const char8_t*>(value.data());
    return std::filesystem::path(std::u8string(begin, begin + value.size()));
}

bool samePathPart(const std::filesystem::path& lhs, const std::filesystem::path& rhs)
{
    return _wcsicmp(lhs.c_str(), rhs.c_str()) == 0;
}

bool isWithin(const std::filesystem::path& candidate, const std::filesystem::path& root)
{
    auto candidatePart = candidate.begin();
    auto rootPart = root.begin();
    for (; rootPart != root.end(); ++rootPart, ++candidatePart)
        if (candidatePart == candidate.end() || !samePathPart(*candidatePart, *rootPart)) return false;
    return candidatePart != candidate.end();
}

bool hasPrefix(const std::filesystem::path& path, const std::filesystem::path& prefix)
{
    auto pathPart = path.begin();
    for (auto prefixPart = prefix.begin(); prefixPart != prefix.end(); ++prefixPart, ++pathPart)
        if (pathPart == path.end() || !samePathPart(*pathPart, *prefixPart)) return false;
    return true;
}

bool hasReparsePoint(const std::filesystem::path& root, const std::filesystem::path& relative)
{
    auto current = root;
    for (const auto& part : relative)
    {
        current /= part;
        const auto attributes = GetFileAttributesW(current.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return true;
    }
    return false;
}

Result<std::filesystem::path> failure(const ErrorCode code, std::string message)
{
    return Result<std::filesystem::path>::failure({code, std::move(message)});
}
}

Result<std::filesystem::path> resolveCSharpMetadataAssemblyPath(
    const std::filesystem::path& canonicalProjectRoot, const std::string& assemblyRelativePath)
{
    const auto relativeAssembly = fromUtf8(assemblyRelativePath);
    const auto requiredRelativeRoot = std::filesystem::path(L"Library") / L"Scripts";
    if (relativeAssembly.empty() || relativeAssembly.is_absolute() || relativeAssembly.has_root_name()
        || relativeAssembly.has_root_directory() || relativeAssembly != relativeAssembly.lexically_normal()
        || !hasPrefix(relativeAssembly, requiredRelativeRoot)
        || relativeAssembly.extension() != L".dll")
        return failure(ErrorCode::ValidationError,
            "Managed assembly path must be a normalized Library/Scripts DLL path");

    std::error_code error;
    const auto assemblyRoot = std::filesystem::canonical(canonicalProjectRoot / requiredRelativeRoot, error);
    if (error || !std::filesystem::is_directory(assemblyRoot, error) || error)
        return failure(ErrorCode::NotFound, "Project Library/Scripts output directory is unavailable");
    if (hasReparsePoint(canonicalProjectRoot, relativeAssembly))
        return failure(ErrorCode::ValidationError,
            "Managed assembly path cannot traverse a Windows reparse point");
    const auto assemblyPath = std::filesystem::canonical(canonicalProjectRoot / relativeAssembly, error);
    if (error || !std::filesystem::is_regular_file(assemblyPath, error) || error
        || !isWithin(assemblyPath, assemblyRoot))
        return failure(ErrorCode::ValidationError,
            "Managed assembly resolves outside the project Library/Scripts directory");
    return Result<std::filesystem::path>::success(assemblyPath);
}
}
