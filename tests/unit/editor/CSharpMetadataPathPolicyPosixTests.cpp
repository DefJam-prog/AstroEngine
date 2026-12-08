#include "CSharpMetadataPathPolicy.hpp"
#include "CSharpMetadataAssemblyFilePosix.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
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
    char initialBytes[7]{};
    CHECK(::pread(opened.value().nativeHandle(), initialBytes, sizeof(initialBytes), 0)
        == static_cast<ssize_t>(sizeof(initialBytes)));
    CHECK(std::string(initialBytes, sizeof(initialBytes)) == "fixture");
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
        char originalBytes[7]{};
        CHECK(::pread(opened.value().nativeHandle(), originalBytes, sizeof(originalBytes), 0)
            == static_cast<ssize_t>(sizeof(originalBytes)));
        CHECK(std::string(originalBytes, sizeof(originalBytes)) == "fixture");
    }
    else
    {
        std::cout << "SYMLINK_CHECK_SKIPPED: " << error.message() << '\n';
    }

    std::cout << "CSharpMetadataPathPolicyPosixTests passed\n";
    return 0;
}
