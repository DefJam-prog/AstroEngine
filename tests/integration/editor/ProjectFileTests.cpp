#include "ProjectFile.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#if !defined(_WIN32)
#include <sys/stat.h>
#endif

namespace
{
int failures = 0;

void check(const bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}
}

int main()
{
    using namespace astro::editor;
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path()
        / std::filesystem::path(u8"AstroEngine 09.111 тесты-")
        / std::filesystem::path(std::to_string(unique));
    std::error_code fsError;
    std::filesystem::create_directories(root, fsError);
    check(!fsError, "create Unicode temporary parent directory");
    if (fsError) return EXIT_FAILURE;

    const auto project = root / std::filesystem::path(u8"Проект Ω");
    const auto created = createProject(project, "Игра Ω");
    check(created && created.value().name == "Игра Ω", "create project under a Unicode POSIX path");
    const auto projectFile = project / "project.astro";
    const auto read = readProject(projectFile);
    check(read && read.value().name == "Игра Ω", "read the atomically published project file");

#if !defined(_WIN32)
    struct stat status {};
    check(::stat(projectFile.c_str(), &status) == 0 && (status.st_mode & 0777) == 0600,
        "new project file uses owner-only permissions on POSIX");
#endif

    const auto duplicate = createProject(project, "Must not replace");
    check(!duplicate && duplicate.error().code == astro::core::ErrorCode::AlreadyExists,
        "refuse to overwrite an existing project directory");
    const auto afterDuplicate = readProject(projectFile);
    check(afterDuplicate && afterDuplicate.value().name == "Игра Ω",
        "existing project remains byte-semantically unchanged after duplicate create");

    const PuzzleSaveProjectSettings first{"profile-one", 1, "Сохранения/Кампания"};
    const PuzzleSaveProjectSettings second{"profile-two", 3, "Saves/Updated"};
    check(static_cast<bool>(writePuzzleSaveProjectSettings(project, first)),
        "create project-specific Puzzle settings");
    auto settings = readPuzzleSaveProjectSettings(project);
    check(settings && settings.value() == first, "round-trip Unicode settings through the project file API");
    check(static_cast<bool>(writePuzzleSaveProjectSettings(project, second)),
        "atomically replace existing Puzzle settings");
    settings = readPuzzleSaveProjectSettings(project);
    check(settings && settings.value() == second, "read the replacement settings, not the previous version");

    const auto settingsDirectory = project / ".astro";
    int temporaryFiles = 0;
    for (const auto& entry : std::filesystem::directory_iterator(settingsDirectory, fsError))
    {
        if (entry.path().filename().string().find(".tmp.") != std::string::npos) ++temporaryFiles;
    }
    check(!fsError && temporaryFiles == 0, "successful settings replacement leaves no temporary files");

    std::filesystem::remove_all(root, fsError);
    check(!fsError, "remove only the test-owned temporary tree");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
