#include "EditorExecutablePath.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <array>
#include <string>

namespace astro::editor
{
core::Result<std::filesystem::path> resolveCurrentEditorExecutablePath()
{
    std::array<wchar_t, 32768> buffer{};
    SetLastError(ERROR_SUCCESS);
    const auto length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size())
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
            "Win32 could not resolve the current Editor executable path"});

    return core::Result<std::filesystem::path>::success(
        std::filesystem::path(std::wstring(buffer.data(), length)));
}
}
