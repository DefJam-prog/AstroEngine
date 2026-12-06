#include "SdlBgfxWindowContext.hpp"
#include "VulkanSurfaceFormatProbe.hpp"

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>

#include <cstdint>
#include <iostream>

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    auto* const window = SDL_CreateWindow("AstroEngine SDL BGFX X11 smoke", 480, 300,
        SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN);
    if (!window)
    {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 2;
    }

    int result = 0;
    const auto context = astro::editor::inspectSdlBgfxWindowContext(window);
    if (!context)
    {
        std::cerr << "SDL/BGFX native handle inspection failed: " << context.error().message << '\n';
        result = 3;
    }
    else
    {
        const auto properties = SDL_GetWindowProperties(window);
        const auto windowId = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        bgfx::Init init{};
        init.type = bgfx::RendererType::Vulkan;
        init.platformData.type = bgfx::NativeWindowHandleType::Default;
        init.swapChain.nwh = context.value().nativeWindow;
        init.swapChain.ndt = context.value().nativeDisplay;
        init.swapChain.width = 480;
        init.swapChain.height = 300;
        init.reset = BGFX_RESET_VSYNC;
        if (!bgfx::init(init))
        {
            std::cerr << "BGFX Vulkan initialization failed with SDL-derived X11 handles\n";
            result = 4;
        }
        else
        {
            bgfx::setViewRect(0, 0, 0, 480, 300);
            bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x223344ff);
            bgfx::touch(0);
            bgfx::frame();
            bgfx::frame();
            const auto renderer = bgfx::getRendererType();
            const auto* const caps = bgfx::getCaps();
            if (renderer != bgfx::RendererType::Vulkan)
            {
                std::cerr << "BGFX selected a renderer other than Vulkan\n";
                result = 5;
            }
            else if (!caps)
            {
                std::cerr << "BGFX did not expose renderer capabilities\n";
                result = 6;
            }
            else
            {
                std::string surfaceError;
                const auto surface = astro::editor::inspectVulkanSurfaceFormat(window,
                    caps->vendorId, caps->deviceId, surfaceError);
                if (!surface)
                {
                    std::cerr << "SDL Vulkan surface format inspection failed: " << surfaceError << '\n';
                    result = 7;
                }
                else if (surface->deviceName.empty() || surface->availableFormats.empty()
                    || surface->selectedBgfxFormat.empty())
                {
                    std::cerr << "SDL Vulkan surface query returned incomplete format data\n";
                    result = 8;
                }
                else
                    std::cout << "renderer=Vulkan x11-window=" << windowId << " frames=2 device="
                              << surface->deviceName << " selected=" << surface->selectedVkFormat << '\n';
            }
            bgfx::shutdown();
        }
    }

    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
