#include "CSharpMetadataWorkerWin32.hpp"

#define NOMINMAX
#include <windows.h>

#include <string>

namespace astro::editor
{
namespace
{
constexpr DWORD validatorTimeoutMs = 90'000;

std::wstring toWideUtf8(const std::string& value)
{
    if (value.empty()) return {};
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) return {};
    std::wstring decoded(static_cast<std::size_t>(length), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
        decoded.data(), length) != length)
        return {};
    return decoded;
}

std::wstring quoteArgument(const std::wstring& value)
{
    std::wstring result = L"\"";
    std::size_t backslashes = 0;
    for (const wchar_t character : value)
    {
        if (character == L'\\') { ++backslashes; continue; }
        if (character == L'"')
        {
            result.append(backslashes * 2 + 1, L'\\');
            result.push_back(character);
            backslashes = 0;
            continue;
        }
        result.append(backslashes, L'\\');
        backslashes = 0;
        result.push_back(character);
    }
    result.append(backslashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}
}

bool launchCSharpMetadataWorkerWin32(const std::filesystem::path& dotnetRoot,
    const std::filesystem::path& validatorAssembly, const CSharpMetadataValidationPlan& plan,
    void* outputFileValue, std::uint32_t& exitCode, bool& timedOut)
{
    const auto dotnet = dotnetRoot / L"dotnet.exe";
    if (!std::filesystem::is_regular_file(dotnet) || !std::filesystem::is_regular_file(validatorAssembly))
        return false;

    std::wstring command = quoteArgument(dotnet.wstring()) + L" " + quoteArgument(validatorAssembly.wstring())
        + L" inspect-many --dotnet-root " + quoteArgument(dotnetRoot.wstring())
        + L" --assembly " + quoteArgument(plan.assemblyPath.wstring());
    for (const auto& typeName : plan.managedTypes)
    {
        const auto wide = toWideUtf8(typeName);
        if (wide.empty()) return false;
        command += L" --type " + quoteArgument(wide);
    }
    if (command.size() >= 30'000) return false;

    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &attributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullInput == INVALID_HANDLE_VALUE) return false;

    SIZE_T attributeListBytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeListBytes);
    auto* attributeList = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(), 0, attributeListBytes));
    if (!attributeList || attributeListBytes == 0)
    {
        CloseHandle(nullInput);
        return false;
    }
    bool initialized = false;
    HANDLE allowedHandles[] = {nullInput, static_cast<HANDLE>(outputFileValue)};
    PROCESS_INFORMATION process{};
    bool started = false;
    if (InitializeProcThreadAttributeList(attributeList, 1, 0, &attributeListBytes))
    {
        initialized = true;
        started = UpdateProcThreadAttribute(attributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, allowedHandles,
            sizeof(allowedHandles), nullptr, nullptr);
    }
    if (started)
    {
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof(startup);
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = nullInput;
        startup.StartupInfo.hStdOutput = static_cast<HANDLE>(outputFileValue);
        startup.StartupInfo.hStdError = static_cast<HANDLE>(outputFileValue);
        startup.lpAttributeList = attributeList;
        started = CreateProcessW(dotnet.c_str(), command.data(), nullptr, nullptr, TRUE,
            EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, plan.projectRoot.c_str(),
            &startup.StartupInfo, &process);
    }
    if (initialized) DeleteProcThreadAttributeList(attributeList);
    if (attributeList) HeapFree(GetProcessHeap(), 0, attributeList);
    CloseHandle(nullInput);
    if (!started) return false;

    const auto wait = WaitForSingleObject(process.hProcess, validatorTimeoutMs);
    if (wait == WAIT_TIMEOUT)
    {
        timedOut = true;
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, 2000);
    }
    else if (wait != WAIT_OBJECT_0)
    {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 2000);
    }
    DWORD childExitCode = exitCode;
    GetExitCodeProcess(process.hProcess, &childExitCode);
    exitCode = childExitCode;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return wait == WAIT_OBJECT_0 || wait == WAIT_TIMEOUT;
}
}
