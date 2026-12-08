#include "CSharpMetadataAssemblyFilePosix.hpp"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <iterator>
#include <limits>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace astro::editor
{
namespace
{
using astro::core::ErrorCode;
using astro::core::Result;

class ScopedFileDescriptor final
{
public:
    explicit ScopedFileDescriptor(const int value = -1) noexcept : value_(value) {}
    ~ScopedFileDescriptor() { if (value_ >= 0) ::close(value_); }
    ScopedFileDescriptor(const ScopedFileDescriptor&) = delete;
    ScopedFileDescriptor& operator=(const ScopedFileDescriptor&) = delete;
    ScopedFileDescriptor(ScopedFileDescriptor&& other) noexcept : value_(std::exchange(other.value_, -1)) {}
    ScopedFileDescriptor& operator=(ScopedFileDescriptor&& other) noexcept
    {
        if (this != &other)
        {
            if (value_ >= 0) ::close(value_);
            value_ = std::exchange(other.value_, -1);
        }
        return *this;
    }
    [[nodiscard]] int get() const noexcept { return value_; }
    [[nodiscard]] int release() noexcept { return std::exchange(value_, -1); }

private:
    int value_;
};

Result<PosixAssemblyFile> failure(const ErrorCode code, std::string message)
{
    return Result<PosixAssemblyFile>::failure({code, std::move(message)});
}

ErrorCode errorCodeForErrno(const int value)
{
    if (value == ENOENT || value == ENOTDIR) return ErrorCode::NotFound;
    if (value == EACCES || value == EPERM) return ErrorCode::PermissionDenied;
    if (value == ELOOP) return ErrorCode::ValidationError;
    return ErrorCode::IoError;
}

std::filesystem::path fromUtf8(const std::string& value)
{
    std::u8string encoded;
    encoded.reserve(value.size());
    for (const unsigned char byte : value) encoded.push_back(static_cast<char8_t>(byte));
    return std::filesystem::path(encoded);
}

bool hasPrefix(const std::filesystem::path& path, const std::filesystem::path& prefix)
{
    auto pathPart = path.begin();
    for (auto prefixPart = prefix.begin(); prefixPart != prefix.end(); ++prefixPart, ++pathPart)
        if (pathPart == path.end() || *pathPart != *prefixPart) return false;
    return true;
}

bool isValidAssemblyPath(const std::string& value, const std::filesystem::path& path)
{
    if (value.find('\0') != std::string::npos || value.find('\\') != std::string::npos
        || path.empty() || path.is_absolute() || path.has_root_name() || path.has_root_directory()
        || path != path.lexically_normal() || !hasPrefix(path, std::filesystem::path("Library") / "Scripts")
        || path.extension() != ".dll")
        return false;

    for (const auto& part : path)
        if (part.empty() || part == "." || part == ".." || part.native().find('\0') != std::string::npos)
            return false;
    return true;
}

Result<ScopedFileDescriptor> openDirectoryBelow(const int parent, const std::string& name)
{
    const int child = ::openat(parent, name.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_DIRECTORY);
    if (child < 0)
        return Result<ScopedFileDescriptor>::failure({errorCodeForErrno(errno),
            "Cannot open a project directory without following symbolic links"});
    return Result<ScopedFileDescriptor>::success(ScopedFileDescriptor(child));
}

Result<ScopedFileDescriptor> openCanonicalRootWithoutLinks(const std::filesystem::path& root)
{
    if (!root.is_absolute() || root.empty() || root != root.lexically_normal()
        || root.native().find('\0') != std::string::npos)
        return Result<ScopedFileDescriptor>::failure({ErrorCode::ValidationError,
            "Project root must be a normalized absolute path"});

    const int rootHandle = ::open("/", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_DIRECTORY);
    if (rootHandle < 0)
        return Result<ScopedFileDescriptor>::failure({ErrorCode::IoError,
            "Cannot open the POSIX filesystem root"});
    ScopedFileDescriptor current(rootHandle);

    for (const auto& part : root)
    {
        if (part == root.root_path()) continue;
        auto opened = openDirectoryBelow(current.get(), part.native());
        if (!opened)
            return Result<ScopedFileDescriptor>::failure(opened.error());
        current = std::move(opened).value();
    }
    return Result<ScopedFileDescriptor>::success(std::move(current));
}
}

PosixAssemblyFile::PosixAssemblyFile(const int nativeHandle) noexcept : nativeHandle_(nativeHandle) {}
PosixAssemblyFile::~PosixAssemblyFile() { if (nativeHandle_ >= 0) ::close(nativeHandle_); }
PosixAssemblyFile::PosixAssemblyFile(PosixAssemblyFile&& other) noexcept
    : nativeHandle_(std::exchange(other.nativeHandle_, -1))
{
}
PosixAssemblyFile& PosixAssemblyFile::operator=(PosixAssemblyFile&& other) noexcept
{
    if (this != &other)
    {
        if (nativeHandle_ >= 0) ::close(nativeHandle_);
        nativeHandle_ = std::exchange(other.nativeHandle_, -1);
    }
    return *this;
}
int PosixAssemblyFile::nativeHandle() const noexcept { return nativeHandle_; }
Result<std::size_t> PosixAssemblyFile::readAt(
    const std::uint64_t offset, const std::span<std::byte> destination) const
{
    if (nativeHandle_ < 0)
        return Result<std::size_t>::failure({ErrorCode::InvalidState,
            "Managed assembly descriptor is not open"});

    const auto maximumOffset = static_cast<std::uint64_t>(std::numeric_limits<off_t>::max());
    if (offset > maximumOffset || destination.size() > maximumOffset - offset)
        return Result<std::size_t>::failure({ErrorCode::ValidationError,
            "Managed assembly read range exceeds POSIX file offsets"});

    std::size_t totalRead = 0;
    const auto maximumRequest = static_cast<std::size_t>(std::numeric_limits<ssize_t>::max());
    while (totalRead < destination.size())
    {
        const auto request = std::min(destination.size() - totalRead, maximumRequest);
        const auto currentOffset = static_cast<off_t>(offset + totalRead);
        const auto count = ::pread(nativeHandle_, destination.data() + totalRead, request, currentOffset);
        if (count < 0)
        {
            if (errno == EINTR) continue;
            return Result<std::size_t>::failure({ErrorCode::IoError,
                "Cannot read the opened managed assembly descriptor"});
        }
        if (count == 0) break;
        totalRead += static_cast<std::size_t>(count);
    }
    return Result<std::size_t>::success(totalRead);
}

Result<PosixAssemblyFile> openCSharpMetadataAssemblyPosix(
    const std::filesystem::path& canonicalProjectRoot, const std::string& assemblyRelativePath)
{
    const auto relativeAssembly = fromUtf8(assemblyRelativePath);
    if (!isValidAssemblyPath(assemblyRelativePath, relativeAssembly))
        return failure(ErrorCode::ValidationError,
            "Managed assembly path must be a normalized relative Library/Scripts DLL path");

    auto root = openCanonicalRootWithoutLinks(canonicalProjectRoot);
    if (!root) return failure(root.error().code, root.error().message);
    auto current = std::move(root).value();

    for (auto component = relativeAssembly.begin(); component != relativeAssembly.end(); ++component)
    {
        const bool finalComponent = std::next(component) == relativeAssembly.end();
        if (finalComponent)
        {
            const int assemblyHandle = ::openat(current.get(), component->c_str(),
                O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
            if (assemblyHandle < 0)
                return failure(errorCodeForErrno(errno),
                    "Cannot open the managed assembly without following symbolic links");
            ScopedFileDescriptor assembly(assemblyHandle);
            struct stat status{};
            if (::fstat(assembly.get(), &status) != 0)
                return failure(ErrorCode::IoError, "Cannot inspect the opened managed assembly");
            if (!S_ISREG(status.st_mode))
                return failure(ErrorCode::ValidationError, "Managed assembly must be a regular file");
            return Result<PosixAssemblyFile>::success(PosixAssemblyFile(assembly.release()));
        }

        auto opened = openDirectoryBelow(current.get(), component->native());
        if (!opened) return failure(opened.error().code, opened.error().message);
        current = std::move(opened).value();
    }

    return failure(ErrorCode::ValidationError, "Managed assembly path does not name a file");
}
}
