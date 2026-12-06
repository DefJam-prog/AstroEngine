#include "astro/runtime/CSharpScriptHost.hpp"
#include "astro/runtime/RuntimeSession.hpp"
#include "astro/scene/SceneFile.hpp"

#define NOMINMAX
#include <windows.h>

#include <charconv>
#include <cmath>
#include <cwchar>
#include <cstdint>
#include <cerrno>
#include <fstream>
#include <iostream>
#include <locale>
#include <string>
#include <string_view>

namespace
{
bool parseUnsigned(const wchar_t* text, std::uint64_t& value)
{
    if (!text || !*text) return false;
    for (auto current = text; *current; ++current)
        if (*current < L'0' || *current > L'9') return false;
    errno = 0;
    wchar_t* end = nullptr;
    const auto parsed = std::wcstoull(text, &end, 10);
    if (errno == ERANGE || end == text || !end || *end != L'\0') return false;
    value = static_cast<std::uint64_t>(parsed);
    return true;
}

bool parsePositiveDouble(const wchar_t* text, double& value)
{
    if (!text || !*text) return false;
    wchar_t* end = nullptr;
    value = std::wcstod(text, &end);
    return end != text && end && *end == L'\0' && std::isfinite(value) && value > 0.0;
}

bool wideToUtf8(const wchar_t* text, std::string& value)
{
    if (!text || !*text) return false;
    const int sourceLength = static_cast<int>(std::wcslen(text));
    if (sourceLength > 512) return false;
    const int byteCount = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text,
        sourceLength, nullptr, 0, nullptr, nullptr);
    if (byteCount <= 0 || byteCount > 2048) return false;
    value.resize(static_cast<std::size_t>(byteCount));
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, sourceLength,
        value.data(), byteCount, nullptr, nullptr) == byteCount;
}

bool isRestrictedWorker()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD isAppContainer = 0;
    DWORD bytes = 0;
    const bool appContainer = GetTokenInformation(token, TokenIsAppContainer, &isAppContainer,
        sizeof(isAppContainer), &bytes) && isAppContainer != 0;
    CloseHandle(token);
    BOOL assignedToJob = FALSE;
    return appContainer && IsProcessInJob(GetCurrentProcess(), nullptr, &assignedToJob) && assignedToJob;
}
}

int wmain(int argc, wchar_t** argv)
{
    // Arguments are provided by the AppContainer supervisor. Keep the protocol
    // positional and bounded; no user-controlled command fragments are parsed.
    if (argc != 11 || std::wstring_view(argv[1]) != L"--run") return 2;
    if (!isRestrictedWorker())
    {
        std::cerr << "sandbox worker did not inherit AppContainer and Job Object restrictions\n";
        return 3;
    }
    // Managed Console output is captured as UTF-8 by the supervisor. Establish
    // the same code page before hostfxr initializes System.Console.
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);

    std::uint64_t entityValue = 0;
    std::uint64_t stepValue = 0;
    double deltaSeconds = 0.0;
    std::string managedTypeName;
    if (!wideToUtf8(argv[5], managedTypeName)) return 2;
    if (!parsePositiveDouble(argv[7], deltaSeconds) || deltaSeconds > 0.25
        || !parseUnsigned(argv[8], entityValue) || entityValue == 0
        || !parseUnsigned(argv[9], stepValue) || stepValue == 0 || stepValue > 10000)
        return 2;

    const std::filesystem::path dotnetRoot(argv[2]);
    const std::filesystem::path runtimeConfig(argv[3]);
    const std::filesystem::path assembly(argv[4]);
    const std::filesystem::path sceneInput(argv[6]);
    const std::filesystem::path resultPath(argv[10]);
    auto loadedScene = astro::scene::loadSceneFile(sceneInput);
    if (!loadedScene)
    {
        std::cerr << loadedScene.error().message << '\n';
        return 4;
    }
    auto authoringSnapshot = std::move(loadedScene).value();
    const astro::scene::EntityId entityId{entityValue};
    if (!authoringSnapshot.find(entityId))
    {
        std::cerr << "test entity is absent from the staged scene\n";
        return 4;
    }

    auto hostResult = astro::runtime::CSharpScriptHost::loadManagedComponent(
        dotnetRoot, runtimeConfig, assembly, managedTypeName);
    if (!hostResult)
    {
        std::cerr << hostResult.error().message << '\n';
        return 5;
    }
    auto host = std::move(hostResult).value();
    auto* hostPointer = host.get();
    astro::scene::Scene finalRuntimeScene(0, "sandbox runtime result");
    astro::runtime::RuntimeSession session;
    const astro::core::TimeConfiguration timing{deltaSeconds, deltaSeconds, 1};
    auto started = session.playWithLifecycle(authoringSnapshot,
        [hostPointer, entityId](astro::scene::Scene& scene) { return hostPointer->onCreate(scene, entityId); },
        [hostPointer, entityId](astro::scene::Scene& scene, const double delta) {
            return hostPointer->fixedUpdate(scene, entityId, delta);
        },
        [hostPointer, entityId, &finalRuntimeScene](astro::scene::Scene& scene) {
            auto result = hostPointer->onDestroy(scene, entityId);
            finalRuntimeScene = scene;
            return result;
        }, timing);
    if (!started)
    {
        std::cerr << started.error().message << '\n';
        return 5;
    }
    for (std::uint64_t step = 0; step < stepValue; ++step)
    {
        auto frame = session.tick(deltaSeconds);
        if (!frame || frame.value().fixedStepCount != 1)
        {
            std::cerr << (frame ? "runtime did not execute exactly one fixed step" : frame.error().message) << '\n';
            return 5;
        }
    }
    const auto stopped = session.stopChecked();
    if (!stopped)
    {
        std::cerr << stopped.error().message << '\n';
        return 5;
    }
    const auto* transform = finalRuntimeScene.transform(entityId);
    if (!transform || !std::isfinite(transform->value.position.x)
        || !std::isfinite(transform->value.position.y) || !std::isfinite(transform->value.position.z))
    {
        std::cerr << "script produced a missing or non-finite result transform\n";
        return 5;
    }
    std::ofstream result(resultPath, std::ios::binary | std::ios::trunc);
    if (!result)
    {
        std::cerr << "could not open bounded worker result path\n";
        return 6;
    }
    result.imbue(std::locale::classic());
    result.precision(17);
    result << "{\"schemaVersion\":1,\"status\":\"ok\",\"steps\":" << stepValue
           << ",\"appContainer\":true,\"job\":true,\"position\":["
           << transform->value.position.x << ',' << transform->value.position.y << ','
           << transform->value.position.z << "]}\n";
    result.flush();
    if (!result)
    {
        std::cerr << "could not write bounded worker result\n";
        return 6;
    }
    return 0;
}
