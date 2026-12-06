#include "CSharpProjectBuild.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{
int failures = 0;

void check(const bool condition, const std::string_view message)
{
    if (condition) return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

std::string utf8(const std::wstring_view value)
{
    if (value.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
            static_cast<int>(value.size()), result.data(), size, nullptr, nullptr) != size)
        return {};
    return result;
}

class ScopedEnvironment final
{
public:
    explicit ScopedEnvironment(const wchar_t* name) : name_(name)
    {
        const DWORD size = GetEnvironmentVariableW(name_.c_str(), nullptr, 0);
        if (size == 0) return;
        std::vector<wchar_t> value(size);
        const DWORD length = GetEnvironmentVariableW(name_.c_str(), value.data(), size);
        if (length < size)
        {
            existed_ = true;
            value_.assign(value.data(), length);
        }
    }

    ~ScopedEnvironment()
    {
        SetEnvironmentVariableW(name_.c_str(), existed_ ? value_.c_str() : nullptr);
    }

    bool set(const std::wstring& value) const
    {
        return SetEnvironmentVariableW(name_.c_str(), value.c_str()) != FALSE;
    }

private:
    std::wstring name_;
    std::wstring value_;
    bool existed_{};
};

class TemporaryDirectory final
{
public:
    TemporaryDirectory()
    {
        std::array<wchar_t, 32768> temp{};
        const DWORD length = GetTempPathW(static_cast<DWORD>(temp.size()), temp.data());
        if (length == 0 || length >= temp.size()) return;
        path_ = std::filesystem::path(std::wstring(temp.data(), length))
            / (L"astro-csharp-process-test-" + std::to_wstring(GetCurrentProcessId())
                + L"-" + std::to_wstring(GetTickCount64()));
        std::error_code error;
        std::filesystem::create_directories(path_, error);
        if (error) path_.clear();
    }

    ~TemporaryDirectory()
    {
        if (path_.empty()) return;
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

std::wstring executablePath()
{
    std::array<wchar_t, 32768> buffer{};
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) return {};
    return {buffer.data(), length};
}

int fakePowerShellMain(const int argc, wchar_t** argv)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    char inputState[32] = "stdin-read-failed\n";
    DWORD read{};
    if (input != INVALID_HANDLE_VALUE && ReadFile(input, inputState, sizeof(inputState), &read, nullptr))
    {
        constexpr char eof[] = "stdin-eof\n";
        constexpr char bytes[] = "stdin-data\n";
        std::copy(std::begin(eof), std::end(eof), inputState);
        if (read != 0) std::copy(std::begin(bytes), std::end(bytes), inputState);
    }

    std::string output;
    for (int index = 0; index < argc; ++index)
    {
        output += utf8(argv[index]);
        output.push_back('\n');
    }
    output += inputState;
    const HANDLE standardOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written{};
    if (standardOutput != INVALID_HANDLE_VALUE)
        WriteFile(standardOutput, output.data(), static_cast<DWORD>(output.size()), &written, nullptr);

    wchar_t exitText[32]{};
    const DWORD length = GetEnvironmentVariableW(L"ASTRO_TEST_PWSH_EXIT_CODE", exitText,
        static_cast<DWORD>(std::size(exitText)));
    if (length == 0 || length >= std::size(exitText)) return 0;
    wchar_t* end{};
    const long code = std::wcstol(exitText, &end, 10);
    return end == exitText || *end != L'\0' || code < 0 || code > 255 ? 99 : static_cast<int>(code);
}
}

int wmain(const int argc, wchar_t** argv)
{
    if (std::filesystem::path(argv[0]).filename() == L"pwsh.exe") return fakePowerShellMain(argc, argv);

    TemporaryDirectory temporary;
    check(!temporary.path().empty(), "the isolated temporary root is created");
    if (temporary.path().empty()) return 1;

    const auto fakeShellDirectory = temporary.path() / L"fake shell path";
    const auto projectRoot = temporary.path() / L"Проект Тест";
    const auto repositoryRoot = temporary.path() / L"репозиторий source";
    const auto dotnetRoot = temporary.path() / L"SDK tools";
    std::error_code error;
    std::filesystem::create_directories(fakeShellDirectory, error);
    check(!error, "the fake PowerShell directory is created");
    std::filesystem::create_directories(projectRoot, error);
    check(!error, "the Unicode project directory is created");
    std::filesystem::create_directories(repositoryRoot / L"tools" / L"csharp", error);
    check(!error, "the repository script directory is created");
    std::filesystem::create_directories(dotnetRoot, error);
    check(!error, "the SDK directory is created");
    if (error || failures != 0) return 1;

    const auto fakeShell = fakeShellDirectory / L"pwsh.exe";
    const auto executable = executablePath();
    check(!executable.empty(), "the test executable path resolves");
    check(CopyFileW(executable.c_str(), fakeShell.c_str(), FALSE) != FALSE,
        "the test executable is staged as an isolated fake pwsh.exe");
    if (failures != 0) return 1;

    ScopedEnvironment path(L"PATH");
    ScopedEnvironment exitCode(L"ASTRO_TEST_PWSH_EXIT_CODE");
    check(path.set(fakeShellDirectory.wstring()), "PATH is limited to the isolated fake pwsh directory");
    check(exitCode.set(L"0"), "the fake child success exit code is set");
    if (failures != 0) return 1;

    const auto result = astro::editor::buildCSharpProjectWin32(projectRoot, repositoryRoot, dotnetRoot);
    check(result.exitCode == 0, "the child exit code is captured");
    check(result.output.find("-NoLogo\n-NoProfile\n-NonInteractive\n-ExecutionPolicy\nBypass\n-File\n")
            != std::string::npos,
        "PowerShell runs with the existing non-interactive arguments");
    check(result.output.find(utf8((repositoryRoot / L"tools" / L"csharp" / L"build-project.ps1").wstring()))
            != std::string::npos,
        "the repository build script path survives process argument parsing");
    check(result.output.find("-ProjectRoot\n" + utf8(projectRoot.wstring()) + "\n") != std::string::npos,
        "a quoted Unicode project path survives process argument parsing");
    check(result.output.find("-DotnetRoot\n" + utf8(dotnetRoot.wstring()) + "\n") != std::string::npos,
        "the SDK path survives process argument parsing");
    check(result.output.find("stdin-eof\n") != std::string::npos,
        "the child receives the non-interactive NUL input handle");

    check(exitCode.set(L"7"), "the fake child failure exit code is set");
    const auto failedBuild = astro::editor::buildCSharpProjectWin32(projectRoot, repositoryRoot, dotnetRoot);
    check(failedBuild.exitCode == 7, "a nonzero child exit code is preserved");
    check(failedBuild.output == result.output, "combined child output is captured byte-for-byte");

    const auto unavailable = astro::editor::buildCSharpProjectWin32(projectRoot, repositoryRoot, {});
    check(unavailable.exitCode == 1, "an unavailable SDK keeps the failure exit code");
    check(unavailable.output == "C# project build is unavailable in this Editor configuration",
        "an unavailable SDK keeps the existing diagnostic");

    return failures == 0 ? 0 : 1;
}
