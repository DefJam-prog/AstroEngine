#include "CSharpMetadataPathPolicy.hpp"
#include "CSharpMetadataAssemblyFilePosix.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "CHECK failed at line " << __LINE__ << ": " #condition << '\n'; return 1; \
} } while (false)

int main()
{
    namespace fs = std::filesystem;
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = fs::temp_directory_path() / ("astro-csharp-path-policy-" + std::to_string(unique));
    std::error_code error;
    CHECK(fs::create_directories(root / "Library" / "Scripts", error) && !error);
    struct Cleanup final
    {
        fs::path path;
        ~Cleanup() { std::error_code ignored; fs::remove_all(path, ignored); }
    } cleanup{root};
    const auto projectRoot = fs::canonical(root);

    {
        std::ofstream assembly(root / "Library" / "Scripts" / "Game.dll", std::ios::binary);
        CHECK(assembly.good());
        assembly << "fixture";
        CHECK(assembly.good());
    }
    {
        std::ofstream assembly(root / "Library" / "Scripts" / fs::path(std::u8string(u8"Уровень.dll")),
            std::ios::binary);
        CHECK(assembly.good());
        assembly << "unicode fixture";
        CHECK(assembly.good());
    }
    auto resolved = astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/Scripts/Game.dll");
    CHECK(resolved && resolved.value() == fs::canonical(root / "Library" / "Scripts" / "Game.dll"));
    resolved = astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/Scripts/\xD0\xA3\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBD\xD1\x8C.dll");
    CHECK(resolved && resolved.value() == fs::canonical(root / "Library" / "Scripts"
        / fs::path(std::u8string(u8"Уровень.dll"))));

    CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/Scripts/../Scripts/Game.dll"));
    CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        (root / "Library" / "Scripts" / "Game.dll").string()));
    CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/ScriptsBackup/Game.dll"));
    CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/Scripts/Game.DLL"));
    CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(projectRoot,
        "Library/Scripts/Missing.dll"));

    auto opened = astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/Game.dll");
    CHECK(opened && opened.value().nativeHandle() >= 0);
    const int descriptorFlags = ::fcntl(opened.value().nativeHandle(), F_GETFD);
    CHECK(descriptorFlags >= 0 && (descriptorFlags & FD_CLOEXEC) != 0);
    std::array<std::byte, 7> initialBytes{};
    auto bytesRead = opened.value().readAt(0, initialBytes);
    CHECK(bytesRead && bytesRead.value() == initialBytes.size());
    CHECK(std::string(reinterpret_cast<const char*>(initialBytes.data()), initialBytes.size()) == "fixture");
    std::array<std::byte, 3> boundedChunk{};
    bytesRead = opened.value().readAt(1, boundedChunk);
    CHECK(bytesRead && bytesRead.value() == boundedChunk.size());
    CHECK(std::string(reinterpret_cast<const char*>(boundedChunk.data()), boundedChunk.size()) == "ixt");
    bytesRead = opened.value().readAt(6, boundedChunk);
    CHECK(bytesRead && bytesRead.value() == 1
        && boundedChunk[0] == std::byte{static_cast<unsigned char>('e')});
    bytesRead = opened.value().readAt(7, boundedChunk);
    CHECK(bytesRead && bytesRead.value() == 0);
    CHECK(!opened.value().readAt(std::numeric_limits<std::uint64_t>::max(), boundedChunk));
    auto openedUnicode = astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/\xD0\xA3\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBD\xD1\x8C.dll");
    CHECK(openedUnicode);
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/../Scripts/Game.dll"));
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/Game.dll\\..\\Game.dll"));
    constexpr char nulSeparatedPath[] = "Library/Scripts/Game.dll\0/Other.dll";
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        std::string(nulSeparatedPath, sizeof(nulSeparatedPath) - 1)));
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(root / ".." / root.filename(),
        "Library/Scripts/Game.dll"));
    CHECK(fs::create_directory(root / "Library" / "Scripts" / "Folder.dll", error) && !error);
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/Folder.dll"));

    const auto fifoPath = root / "Library" / "Scripts" / "Pipe.dll";
    CHECK(::mkfifo(fifoPath.c_str(), S_IRUSR | S_IWUSR) == 0);
    const int fifoKeepAlive = ::open(fifoPath.c_str(), O_RDWR | O_CLOEXEC | O_NONBLOCK);
    CHECK(fifoKeepAlive >= 0);
    CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
        "Library/Scripts/Pipe.dll"));
    CHECK(::close(fifoKeepAlive) == 0);

    fs::create_directories(root / "outside", error);
    CHECK(!error);
    fs::create_directory_symlink(root, root / "outside" / "ProjectRoot", error);
    if (!error)
    {
        CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(
            root / "outside" / "ProjectRoot", "Library/Scripts/Game.dll"));
    }
    else
    {
        std::cout << "SYMLINK_ROOT_CHECK_SKIPPED: " << error.message() << '\n';
    }
    error.clear();
    {
        std::ofstream assembly(root / "outside" / "External.dll", std::ios::binary);
        CHECK(assembly.good());
        assembly << "external";
        CHECK(assembly.good());
    }
    fs::create_symlink(root / "outside" / "External.dll",
        root / "Library" / "Scripts" / "Linked.dll", error);
    if (!error)
    {
        CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(root,
            "Library/Scripts/Linked.dll"));
        CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
            "Library/Scripts/Linked.dll"));
        fs::create_directory_symlink(root / "outside",
            root / "Library" / "Scripts" / "LinkedDirectory", error);
        CHECK(!error);
        CHECK(!astro::editor::resolveCSharpMetadataAssemblyPath(root,
            "Library/Scripts/LinkedDirectory/External.dll"));
        CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
            "Library/Scripts/LinkedDirectory/External.dll"));

        fs::rename(root / "Library" / "Scripts" / "Game.dll",
            root / "Library" / "Scripts" / "Game-original.dll", error);
        CHECK(!error);
        fs::create_symlink(root / "outside" / "External.dll",
            root / "Library" / "Scripts" / "Game.dll", error);
        CHECK(!error);
        CHECK(!astro::editor::openCSharpMetadataAssemblyPosix(projectRoot,
            "Library/Scripts/Game.dll"));
        std::array<std::byte, 7> originalBytes{};
        bytesRead = opened.value().readAt(0, originalBytes);
        CHECK(bytesRead && bytesRead.value() == originalBytes.size());
        CHECK(std::string(reinterpret_cast<const char*>(originalBytes.data()), originalBytes.size()) == "fixture");
        {
            std::ofstream append(root / "Library" / "Scripts" / "Game-original.dll",
                std::ios::binary | std::ios::app);
            CHECK(append.good());
            append << "grow";
            CHECK(append.good());
        }
        std::array<std::byte, 4> grownBytes{};
        bytesRead = opened.value().readAt(7, grownBytes);
        CHECK(bytesRead && bytesRead.value() == grownBytes.size());
        CHECK(std::string(reinterpret_cast<const char*>(grownBytes.data()), grownBytes.size()) == "grow");
        fs::resize_file(root / "Library" / "Scripts" / "Game-original.dll", 3, error);
        CHECK(!error);
        bytesRead = opened.value().readAt(3, boundedChunk);
        CHECK(bytesRead && bytesRead.value() == 0);
    }
    else
    {
        std::cout << "SYMLINK_CHECK_SKIPPED: " << error.message() << '\n';
    }

    std::cout << "CSharpMetadataPathPolicyPosixTests passed\n";
    return 0;
}
