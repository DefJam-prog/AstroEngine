#include "CSharpProjectBuild.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

namespace astro::editor
{
namespace
{
std::wstring quoteProcessArgument(const std::wstring& value)
{
    std::wstring result = L"\"";
    std::size_t slashes = 0;
    for (const wchar_t ch : value)
    {
        if (ch == L'\\') { ++slashes; continue; }
        if (ch == L'"') { result.append(slashes * 2 + 1, L'\\'); result.push_back(ch); slashes = 0; continue; }
        result.append(slashes, L'\\');
        slashes = 0;
        result.push_back(ch);
    }
    result.append(slashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}
}

CSharpBuildResult buildCSharpProjectWin32(const std::filesystem::path& projectRoot,
    const std::filesystem::path& repositoryRoot, const std::filesystem::path& dotnetRoot)
{
    CSharpBuildResult result;
    if (dotnetRoot.empty())
    {
        result.output = "C# project build is unavailable in this Editor configuration";
        return result;
    }

    const auto outputPath = std::filesystem::temp_directory_path()
        / (L"astro-csharp-build-output-" + std::to_wstring(GetCurrentProcessId()) + L"-"
            + std::to_wstring(GetTickCount64()) + L".log");
    std::error_code ec;
    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE output = CreateFileW(outputPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &inheritable, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (output == INVALID_HANDLE_VALUE) { result.output = "Cannot create C# build log"; return result; }
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (input == INVALID_HANDLE_VALUE)
    {
        CloseHandle(output);
        std::filesystem::remove(outputPath, ec);
        result.output = "Cannot open a non-interactive input handle for C# build";
        return result;
    }
    wchar_t pwsh[MAX_PATH]{};
    if (!SearchPathW(nullptr, L"pwsh.exe", nullptr, MAX_PATH, pwsh, nullptr))
    {
        CloseHandle(output);
        CloseHandle(input);
        std::filesystem::remove(outputPath, ec);
        result.output = "PowerShell 7 (pwsh.exe) is not available on PATH";
        return result;
    }
    const std::filesystem::path script = repositoryRoot / L"tools" / L"csharp" / L"build-project.ps1";
    std::wstring command = quoteProcessArgument(pwsh) + L" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "
        + quoteProcessArgument(script.wstring()) + L" -ProjectRoot " + quoteProcessArgument(projectRoot.wstring())
        + L" -DotnetRoot " + quoteProcessArgument(dotnetRoot.wstring());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = output;
    startup.hStdError = output;
    startup.hStdInput = input;
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(pwsh, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
        nullptr, projectRoot.c_str(), &startup, &process);
    CloseHandle(output);
    CloseHandle(input);
    if (!started)
    {
        std::filesystem::remove(outputPath, ec);
        result.output = "Could not start PowerShell C# build (Windows error " + std::to_string(GetLastError()) + ")";
        return result;
    }
    const DWORD waitResult = WaitForSingleObject(process.hProcess, 300000);
    if (waitResult == WAIT_TIMEOUT)
    {
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, 5000);
        result.exitCode = 124;
    }
    else
    {
        DWORD exitCode = result.exitCode;
        GetExitCodeProcess(process.hProcess, &exitCode);
        result.exitCode = exitCode;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    std::ifstream log(outputPath, std::ios::binary);
    result.output.assign(std::istreambuf_iterator<char>(log), std::istreambuf_iterator<char>());
    std::filesystem::remove(outputPath, ec);
    return result;
}
}
