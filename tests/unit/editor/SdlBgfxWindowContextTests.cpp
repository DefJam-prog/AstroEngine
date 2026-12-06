#include "SdlBgfxWindowContext.hpp"

#include <cstdio>
#include <cstdint>

namespace
{
int fail(const char* message)
{
    std::fprintf(stderr, "%s\n", message);
    return 1;
}
}

int main()
{
    using astro::editor::resolveSdlBgfxWindowContext;

    auto win32 = resolveSdlBgfxWindowContext("windows", reinterpret_cast<void*>(0x1234), nullptr, 0);
    if (!win32 || win32.value().nativeWindow != reinterpret_cast<void*>(0x1234)
        || win32.value().nativeDisplay != nullptr)
        return fail("Win32 HWND was not mapped to the BGFX native window handle");

    auto x11 = resolveSdlBgfxWindowContext("x11", nullptr, reinterpret_cast<void*>(0x5678), 0x4321);
    if (!x11 || x11.value().nativeWindow != reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x4321))
        || x11.value().nativeDisplay != reinterpret_cast<void*>(0x5678))
        return fail("X11 Window and Display handles were not mapped to BGFX swap-chain handles");

    if (resolveSdlBgfxWindowContext("windows", nullptr, nullptr, 0))
        return fail("Missing Win32 HWND was accepted");
    if (resolveSdlBgfxWindowContext("x11", nullptr, nullptr, 0x4321))
        return fail("Missing X11 Display was accepted");
    if (resolveSdlBgfxWindowContext("x11", nullptr, reinterpret_cast<void*>(0x5678), 0))
        return fail("Zero X11 Window was accepted");
    if (resolveSdlBgfxWindowContext("wayland", nullptr, nullptr, 0))
        return fail("Unsupported Wayland context was accepted");

    std::puts("SDL to BGFX native window context tests passed");
    return 0;
}
