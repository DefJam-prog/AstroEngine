#include "EditorExecutablePath.hpp"

#include <filesystem>
#include <iostream>
#include <string_view>

namespace
{
int failures = 0;

void check(const bool condition, const std::string_view message)
{
    if (condition) return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}
}

int main()
{
    const auto executable = astro::editor::resolveCurrentEditorExecutablePath();
    check(static_cast<bool>(executable), "the current Editor executable path resolves");
    if (executable)
    {
        check(executable.value().is_absolute(), "the executable path is absolute");
        std::error_code error;
        check(std::filesystem::is_regular_file(executable.value(), error) && !error,
            "the resolved path names the running Editor executable");
    }
    return failures == 0 ? 0 : 1;
}
