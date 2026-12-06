#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include <d3d11.h>
#include <Windows.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <array>
#include <string>

namespace
{
int WriteResult(char* output, std::uint32_t capacity, const char* status, const char* stage,
    const char* renderer = "", bool readbackVerified = false, bool bgfxReadbackVerified = false) noexcept
{
    if (!output || capacity == 0)
        return 2;
    const auto written = std::snprintf(output, capacity,
        "{\"status\":\"%s\",\"stage\":\"%s\",\"renderer\":\"%s\",\"readbackVerified\":%s,\"bgfxReadbackVerified\":%s}",
        status, stage, renderer, readbackVerified ? "true" : "false", bgfxReadbackVerified ? "true" : "false");
    return written >= 0 && static_cast<std::uint32_t>(written) < capacity ? 0 : 3;
}

bool VerifyD3D11Readback() noexcept
{
    using Microsoft::WRL::ComPtr;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())))
        return false;

    constexpr UINT width = 2;
    constexpr UINT height = 2;
    const std::uint8_t expected[] = {
        0x2a, 0x55, 0x81, 0xff, 0x2a, 0x55, 0x81, 0xff,
        0x2a, 0x55, 0x81, 0xff, 0x2a, 0x55, 0x81, 0xff
    };
    D3D11_TEXTURE2D_DESC sourceDesc{};
    sourceDesc.Width = width;
    sourceDesc.Height = height;
    sourceDesc.MipLevels = 1;
    sourceDesc.ArraySize = 1;
    sourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sourceDesc.SampleDesc.Count = 1;
    sourceDesc.Usage = D3D11_USAGE_DEFAULT;
    D3D11_SUBRESOURCE_DATA initialData{ expected, width * 4, 0 };
    ComPtr<ID3D11Texture2D> source;
    if (FAILED(device->CreateTexture2D(&sourceDesc, &initialData, &source)))
        return false;

    auto readbackDesc = sourceDesc;
    readbackDesc.Usage = D3D11_USAGE_STAGING;
    readbackDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    if (FAILED(device->CreateTexture2D(&readbackDesc, nullptr, &readback)))
        return false;

    context->CopyResource(readback.Get(), source.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        return false;
    bool matches = true;
    for (UINT y = 0; y < height && matches; ++y)
        matches = std::memcmp(static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch,
            expected + y * width * 4, width * 4) == 0;
    context->Unmap(readback.Get(), 0);
    return matches;
}

bool VerifyBgfxReadback(const char*& failedStage, bool forceExpectedMismatch) noexcept
{
    constexpr std::uint16_t size = 2;
    constexpr std::uint32_t renderedPixel = 0x5a5a5aff;
    const std::uint8_t expectedChannel = forceExpectedMismatch ? 0x5b : 0x5a;
    const std::array<std::uint8_t, 4> expectedBytes{ expectedChannel, expectedChannel, expectedChannel, 0xff };
    auto framebuffer = bgfx::createFrameBuffer(size, size, bgfx::TextureFormat::RGBA8);
    if (!bgfx::isValid(framebuffer))
    {
        failedStage = "bgfx-framebuffer-create";
        return false;
    }
    auto readback = bgfx::createTexture2D(size, size, false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(readback))
    {
        bgfx::destroy(framebuffer);
        failedStage = "bgfx-readback-texture-create";
        return false;
    }

    bgfx::setViewFrameBuffer(1, framebuffer);
    bgfx::setViewRect(1, 0, 0, size, size);
    bgfx::setViewClear(1, BGFX_CLEAR_COLOR, renderedPixel);
    bgfx::touch(1);
    bgfx::frame();
    bgfx::blit(2, { .handle = readback }, { .handle = bgfx::getTexture(framebuffer) });
    auto currentFrame = bgfx::frame();

    std::array<std::uint8_t, size * size * 4> pixels{};
    const auto availableFrame = bgfx::read({ .handle = readback }, pixels.data());
    for (unsigned attempt = 0; attempt < 8 && currentFrame < availableFrame; ++attempt)
        currentFrame = bgfx::frame();

    bool matches = currentFrame >= availableFrame;
    for (std::size_t offset = 0; offset < pixels.size() && matches; offset += expectedBytes.size())
        matches = std::equal(expectedBytes.begin(), expectedBytes.end(), pixels.begin() + offset);

    bgfx::destroy(readback);
    bgfx::destroy(framebuffer);
    if (!matches)
        failedStage = currentFrame < availableFrame ? "bgfx-readback-timeout" : "bgfx-readback-pixel-mismatch";
    return matches;
}
}

extern "C" __declspec(dllexport) int AstroEngineRunAppContainerGraphicsProbe(std::uint32_t mode,
    char* output, std::uint32_t capacity) noexcept
{
    if (!output || capacity == 0)
        return 2;
    if (mode > 2)
        return WriteResult(output, capacity, "error", "invalid-probe-mode");

    if (!VerifyD3D11Readback())
        return WriteResult(output, capacity, "error", "D3D11-staging-readback");
    if (!SDL_Init(SDL_INIT_VIDEO))
        return WriteResult(output, capacity, "error", "SDL_Init");

    auto* window = SDL_CreateWindow("AstroEngine trusted sandbox probe", 64, 64, SDL_WINDOW_HIDDEN);
    if (!window)
    {
        const auto result = WriteResult(output, capacity, "error", "SDL_CreateWindow");
        SDL_Quit();
        return result;
    }

    bgfx::Init config;
    config.type = bgfx::RendererType::Direct3D11;
    config.fallback = false;
    config.swapChain.nwh = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    config.swapChain.width = 64;
    config.swapChain.height = 64;
    config.reset = BGFX_RESET_NONE;

    int result = 0;
    if (!config.swapChain.nwh)
        result = WriteResult(output, capacity, "error", "SDL_GetHWND");
    else if (!bgfx::init(config))
        result = WriteResult(output, capacity, "error", "bgfx::init");
    else if (mode == 2)
    {
        // Fixed test-only hang: the parent must terminate the containing Job Object.
        const DWORD outputRootCapacity = GetEnvironmentVariableW(L"ASTRO_WORKER_PROFILE_ROOT", nullptr, 0);
        if (outputRootCapacity > 1 && outputRootCapacity <= 32768)
        {
            std::wstring outputRoot(outputRootCapacity, L'\0');
            const DWORD outputRootLength = GetEnvironmentVariableW(L"ASTRO_WORKER_PROFILE_ROOT",
                outputRoot.data(), outputRootCapacity);
            if (outputRootLength > 0 && outputRootLength < outputRootCapacity)
            {
                outputRoot.resize(outputRootLength);
                auto markerPath = outputRoot + L"\\graphics-timeout-entered.marker";
                const auto marker = CreateFileW(markerPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, nullptr);
                if (marker != INVALID_HANDLE_VALUE)
                {
                    constexpr char markerContents[] = "bgfx-initialized";
                    DWORD written = 0;
                    if (WriteFile(marker, markerContents, static_cast<DWORD>(sizeof(markerContents) - 1), &written, nullptr)
                        && written == sizeof(markerContents) - 1)
                        FlushFileBuffers(marker);
                    CloseHandle(marker);
                }
            }
        }
        Sleep(INFINITE);
        result = WriteResult(output, capacity, "error", "graphics-timeout-probe-returned");
        bgfx::shutdown();
    }
    else if (const char* failedStage = nullptr; !VerifyBgfxReadback(failedStage, mode == 1))
    {
        result = WriteResult(output, capacity, "error", failedStage ? failedStage : "bgfx-readback-failed",
            bgfx::getRendererName(bgfx::getRendererType()), true);
        bgfx::shutdown();
    }
    else if (mode == 1)
    {
        result = WriteResult(output, capacity, "error", "bgfx-readback-mismatch-was-not-detected",
            bgfx::getRendererName(bgfx::getRendererType()), true);
        bgfx::shutdown();
    }
    else
    {
        bgfx::touch(0);
        bgfx::frame();
        const auto renderer = bgfx::getRendererName(bgfx::getRendererType());
        result = WriteResult(output, capacity, "ok", "complete", renderer ? renderer : "unknown", true, true);
        bgfx::shutdown();
    }

    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
