#pragma once

#include "astro/core/Result.hpp"

#include <filesystem>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace astro::editor
{
// Owns an already-open POSIX assembly file descriptor. The descriptor remains bound to that
// file even if its directory entry is later renamed or replaced.
class PosixAssemblyFile final
{
public:
    ~PosixAssemblyFile();

    PosixAssemblyFile(const PosixAssemblyFile&) = delete;
    PosixAssemblyFile& operator=(const PosixAssemblyFile&) = delete;
    PosixAssemblyFile(PosixAssemblyFile&& other) noexcept;
    PosixAssemblyFile& operator=(PosixAssemblyFile&& other) noexcept;

    // Borrowed descriptor; callers must not close it. Use pread/read while this owner lives.
    [[nodiscard]] int nativeHandle() const noexcept;
    // Reads only into caller-owned storage; this API performs no heap allocation.
    [[nodiscard]] astro::core::Result<std::size_t> readAt(
        std::uint64_t offset, std::span<std::byte> destination) const;

private:
    explicit PosixAssemblyFile(int nativeHandle) noexcept;
    friend astro::core::Result<PosixAssemblyFile> openCSharpMetadataAssemblyPosix(
        const std::filesystem::path&, const std::string&);
    int nativeHandle_{-1};
};

// Opens a normalized, relative Library/Scripts DLL without following symlinks in the project
// root or assembly path. No process is started; callers must retain this handle for later reads.
[[nodiscard]] astro::core::Result<PosixAssemblyFile> openCSharpMetadataAssemblyPosix(
    const std::filesystem::path& canonicalProjectRoot,
    const std::string& assemblyRelativePath);
}
