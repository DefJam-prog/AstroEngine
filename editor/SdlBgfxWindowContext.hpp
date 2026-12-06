#pragma once

#include "astro/core/Result.hpp"

#include <cstdint>
#include <string_view>

struct SDL_Window;

namespace astro::editor
{
struct SdlBgfxWindowContext final
{
    void* nativeWindow = nullptr;
    void* nativeDisplay = nullptr;
};

astro::core::Result<SdlBgfxWindowContext> resolveSdlBgfxWindowContext(
    std::string_view videoDriver, void* win32Hwnd, void* x11Display, std::int64_t x11WindowId);
astro::core::Result<SdlBgfxWindowContext> inspectSdlBgfxWindowContext(SDL_Window* window);
}
