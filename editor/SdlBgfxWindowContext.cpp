#include "SdlBgfxWindowContext.hpp"

#include <SDL3/SDL.h>

#include <limits>
#include <string>

namespace astro::editor
{
astro::core::Result<SdlBgfxWindowContext> resolveSdlBgfxWindowContext(
    const std::string_view videoDriver, void* const win32Hwnd, void* const x11Display,
    const std::int64_t x11WindowId)
{
    using astro::core::ErrorCode;
    using astro::core::Result;

    if (videoDriver == "windows")
    {
        if (!win32Hwnd)
            return Result<SdlBgfxWindowContext>::failure(
                {ErrorCode::InvalidArgument, "SDL did not expose a Win32 HWND"});
        return Result<SdlBgfxWindowContext>::success({win32Hwnd, nullptr});
    }
    if (videoDriver == "x11")
    {
        if (!x11Display || x11WindowId <= 0
            || static_cast<std::uint64_t>(x11WindowId) > std::numeric_limits<std::uintptr_t>::max())
            return Result<SdlBgfxWindowContext>::failure(
                {ErrorCode::InvalidArgument, "SDL did not expose valid X11 display/window handles"});
        return Result<SdlBgfxWindowContext>::success({
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(x11WindowId)), x11Display});
    }
    return Result<SdlBgfxWindowContext>::failure({ErrorCode::DependencyError,
        "SDL video driver is not supported by the Editor BGFX window bridge: " + std::string(videoDriver)});
}

astro::core::Result<SdlBgfxWindowContext> inspectSdlBgfxWindowContext(SDL_Window* const window)
{
    using astro::core::ErrorCode;
    using astro::core::Result;
    if (!window)
        return Result<SdlBgfxWindowContext>::failure(
            {ErrorCode::InvalidArgument, "SDL Editor window is unavailable"});

    const char* const driver = SDL_GetCurrentVideoDriver();
    if (!driver)
        return Result<SdlBgfxWindowContext>::failure(
            {ErrorCode::DependencyError, "SDL did not report an active video driver"});

    const auto properties = SDL_GetWindowProperties(window);
    return resolveSdlBgfxWindowContext(driver,
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr),
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr),
        SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
}
}
