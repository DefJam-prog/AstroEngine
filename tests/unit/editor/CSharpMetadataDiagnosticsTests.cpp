#include "CSharpMetadataDiagnostics.hpp"

#include <cstdlib>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <iterator>
#include <vector>

#define NOMINMAX
#include <windows.h>

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "CHECK failed at line " << __LINE__ << ": " #condition << '\n'; return 1; \
} } while (false)

namespace
{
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

int fakeDotnetMain(const int argc, wchar_t** argv)
{
    std::string output;
    for (int index = 0; index < argc; ++index)
    {
        output += utf8(argv[index]);
        output.push_back('\n');
    }

    wchar_t sentinelValue[64]{};
    const DWORD sentinelLength = GetEnvironmentVariableW(L"ASTRO_TEST_METADATA_SENTINEL_HANDLE",
        sentinelValue, static_cast<DWORD>(std::size(sentinelValue)));
    bool sentinelProbeAttempted = false;
    bool sentinelHandleAcceptedAsEvent = false;
    if (sentinelLength != 0 && sentinelLength < std::size(sentinelValue))
    {
        wchar_t* end{};
        const auto numeric = _wcstoui64(sentinelValue, &end, 10);
        if (end != sentinelValue && *end == L'\0')
        {
            sentinelProbeAttempted = true;
            sentinelHandleAcceptedAsEvent = SetEvent(
                reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(numeric))) != FALSE;
        }
    }
    output += sentinelProbeAttempted ? "sentinel-probe-attempted=1\n" : "sentinel-probe-attempted=0\n";
    output += sentinelHandleAcceptedAsEvent ? "sentinel-handle-accepted=1\n" : "sentinel-handle-accepted=0\n";

    char inputByte{};
    DWORD read{};
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    const bool inputEof = input != INVALID_HANDLE_VALUE
        && ReadFile(input, &inputByte, 1, &read, nullptr) != FALSE && read == 0;
    output += inputEof ? "stdin-eof\n" : "stdin-invalid\n";

    const HANDLE standardOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written{};
    if (standardOutput == INVALID_HANDLE_VALUE
        || !WriteFile(standardOutput, output.data(), static_cast<DWORD>(output.size()), &written, nullptr)
        || written != output.size())
        return 32;
    return argc == 9 ? 0 : 31;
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
}

int wmain(const int argc, wchar_t** argv)
{
    namespace fs = std::filesystem;
    if (fs::path(argv[0]).filename() == L"dotnet.exe") return fakeDotnetMain(argc, argv);

    const auto root = fs::temp_directory_path() / (L"Astro metadata проект Ω "
        + std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(GetTickCount64()));
    std::error_code ignored;
    CHECK(fs::create_directory(root, ignored) && !ignored);
    struct Cleanup final { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
    fs::create_directories(root / L"Scripts", ignored);
    CHECK(!ignored);
    fs::create_directories(root / L"Library" / L"Scripts", ignored);
    CHECK(!ignored);

    {
        std::ofstream source(root / L"Scripts" / L"Scene.cs", std::ios::binary);
        source << "namespace Game; public static class Scene {}\n";
    }
    {
        std::ofstream assembly(root / L"Library" / L"Scripts" / L"GameScripts.dll", std::ios::binary);
        assembly << "fixture bytes";
        std::ofstream config(root / L"Library" / L"Scripts" / L"GameScripts.runtimeconfig.json", std::ios::binary);
        config << "{}";
    }

    auto registryResult = astro::assets::AssetRegistry::open(root);
    if (!registryResult)
        std::cerr << "AssetRegistry open failed: " << registryResult.error().message << '\n';
    CHECK(registryResult);
    auto registry = std::move(registryResult).value();
    const auto registered = registry.registerScript(fs::path(L"Scripts") / L"Scene.cs", "Game.Пример",
        fs::path(L"Library") / L"Scripts" / L"GameScripts.dll",
        fs::path(L"Library") / L"Scripts" / L"GameScripts.runtimeconfig.json");
    CHECK(registered);

    astro::assets::ScriptBuildReport report;
    report.freshness = astro::assets::ScriptBuildFreshness::Current;
    report.assemblyRelativePath = "Library/Scripts/GameScripts.dll";
    astro::assets::ScriptBuildBindingStatus binding;
    binding.sourceRelativePath = "Scripts/Scene.cs";
    binding.managedTypeName = "Game.Пример";
    binding.assetId = registered.value().id;
    binding.registered = true;
    report.bindings.push_back(binding);

    const auto plan = astro::editor::prepareCSharpMetadataValidation(registry, report);
    CHECK(plan);
    CHECK(plan.value().assemblyPath == fs::canonical(root / L"Library" / L"Scripts" / L"GameScripts.dll"));
    auto caseVariant = report;
    caseVariant.assemblyRelativePath = "library/scripts/gamescripts.dll";
    CHECK(astro::editor::prepareCSharpMetadataValidation(registry, caseVariant));
    CHECK(plan.value().managedTypes.size() == 1 && plan.value().managedTypes.front() == "Game.Пример");

    auto largePlan = plan.value();
    largePlan.managedTypes.clear();
    for (std::size_t index = 0; index < 256; ++index)
        largePlan.managedTypes.push_back("Game.Binding" + std::to_string(index));
    const auto batches = astro::editor::splitCSharpMetadataValidationPlan(largePlan);
    CHECK(batches && batches.value().size() == 4);
    for (const auto& batch : batches.value()) CHECK(batch.managedTypes.size() <= 64);

    largePlan.managedTypes.assign(33, std::string(512, 'T'));
    const auto byteBoundedBatches = astro::editor::splitCSharpMetadataValidationPlan(largePlan);
    CHECK(byteBoundedBatches && byteBoundedBatches.value().size() == 3);
    for (const auto& batch : byteBoundedBatches.value())
    {
        std::size_t typeNameBytes = 0;
        for (const auto& typeName : batch.managedTypes) typeNameBytes += typeName.size();
        CHECK(batch.managedTypes.size() <= 64 && typeNameBytes <= 8192);
    }

    largePlan.managedTypes.assign(257, "Game.Overflow");
    CHECK(!astro::editor::splitCSharpMetadataValidationPlan(largePlan));
    largePlan.managedTypes.assign(1, std::string("Game.Bad\x01Type", 13));
    CHECK(!astro::editor::splitCSharpMetadataValidationPlan(largePlan));

    auto stale = report;
    stale.freshness = astro::assets::ScriptBuildFreshness::Stale;
    CHECK(!astro::editor::prepareCSharpMetadataValidation(registry, stale));

    auto traversal = report;
    traversal.assemblyRelativePath = "Library/Scripts/../../outside.dll";
    CHECK(!astro::editor::prepareCSharpMetadataValidation(registry, traversal));
    auto siblingPrefix = report;
    siblingPrefix.assemblyRelativePath = "Library/ScriptsBackup/GameScripts.dll";
    CHECK(!astro::editor::prepareCSharpMetadataValidation(registry, siblingPrefix));

    auto unregistered = report;
    unregistered.bindings.front().registered = false;
    unregistered.bindings.front().assetId.reset();
    CHECK(!astro::editor::prepareCSharpMetadataValidation(registry, unregistered));

    const auto outside = root / L"outside.dll";
    { std::ofstream file(outside, std::ios::binary); file << "outside"; }
    const auto junctionCandidate = root / L"Library" / L"Scripts" / L"linked.dll";
    fs::create_symlink(outside, junctionCandidate, ignored);
    if (!ignored)
    {
        auto linked = report;
        linked.assemblyRelativePath = "Library/Scripts/linked.dll";
        CHECK(!astro::editor::prepareCSharpMetadataValidation(registry, linked));
    }

    const auto dotnetRoot = root / L"runtime root";
    fs::create_directories(dotnetRoot, ignored);
    CHECK(!ignored);
    const auto currentExecutable = fs::path(argv[0]);
    const auto fakeDotnet = dotnetRoot / L"dotnet.exe";
    CHECK(CopyFileW(currentExecutable.c_str(), fakeDotnet.c_str(), FALSE) != FALSE);
    const auto fakeValidator = root / L"metadata validator Ω.dll";
    { std::ofstream file(fakeValidator, std::ios::binary); file << "controlled child fixture"; }

    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    const HANDLE unrelated = CreateEventW(&inheritable, TRUE, FALSE, nullptr);
    CHECK(unrelated != nullptr);
    DWORD unrelatedFlags{};
    CHECK(GetHandleInformation(unrelated, &unrelatedFlags) != FALSE
        && (unrelatedFlags & HANDLE_FLAG_INHERIT) != 0);
    ScopedEnvironment sentinelEnvironment(L"ASTRO_TEST_METADATA_SENTINEL_HANDLE");
    CHECK(sentinelEnvironment.set(std::to_wstring(reinterpret_cast<std::uintptr_t>(unrelated))));
    ScopedEnvironment temporaryDirectory(L"TMP");
    CHECK(temporaryDirectory.set(root.wstring()));
    const auto countWorkerOutputFiles = [&]() {
        return std::count_if(fs::directory_iterator(root), fs::directory_iterator{}, [](const auto& entry) {
            const auto filename = entry.path().filename();
            return filename.native().starts_with(L"ast") && filename.extension() == L".tmp";
        });
    };
    const auto workerOutputCountBefore = countWorkerOutputFiles();

    const auto workerResult = astro::editor::runCSharpMetadataValidation(dotnetRoot, fakeValidator, plan.value());
    CHECK(countWorkerOutputFiles() == workerOutputCountBefore);
    const auto sentinelWaitResult = WaitForSingleObject(unrelated, 0);
    CloseHandle(unrelated);
    CHECK(workerResult.passed);
    CHECK(workerResult.exitCode == 0);
    CHECK(workerResult.managedTypeCount == 1 && workerResult.workerBatchCount == 1);
    if (workerResult.output.find("sentinel-probe-attempted=1\n") == std::string::npos
        || sentinelWaitResult != WAIT_TIMEOUT)
    {
        std::cerr << "Metadata worker sentinel check failed (wait=" << sentinelWaitResult << "):\n"
                  << workerResult.output << '\n';
        return 1;
    }
    CHECK(workerResult.output.find("stdin-eof\n") != std::string::npos);
    CHECK(workerResult.output.find(utf8(fakeValidator.wstring())) != std::string::npos);
    CHECK(workerResult.output.find(utf8(plan.value().assemblyPath.wstring())) != std::string::npos);
    CHECK(workerResult.output.find("Game.Пример") != std::string::npos);

    return 0;
}
