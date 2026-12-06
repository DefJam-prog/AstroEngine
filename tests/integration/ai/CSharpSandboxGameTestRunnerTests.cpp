#include "CSharpBuildManifest.hpp"
#include "CSharpSandboxGameTest.hpp"

#include "astro/ai/GameTestSuiteRunner.hpp"
#include "astro/assets/AssetRegistry.hpp"
#include "astro/scene/Scene.hpp"
#include "astro/scene/SceneFile.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stop_token>
#include <string>
#include <vector>

namespace
{
bool writeText(const std::filesystem::path& path, const std::string& value)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(value.data(), static_cast<std::streamsize>(value.size()));
    output.flush();
    return static_cast<bool>(output);
}

std::vector<std::uint8_t> readBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

bool check(const bool condition, const char* message)
{
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool copyFile(const std::filesystem::path& from, const std::filesystem::path& to)
{
    std::error_code error;
    std::filesystem::create_directories(to.parent_path(), error);
    return !error && std::filesystem::copy_file(from, to, std::filesystem::copy_options::none, error) && !error;
}
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 8) return 2;
    const std::filesystem::path dotnetRoot(argv[1]);
    const std::filesystem::path validator(argv[2]);
    const std::filesystem::path worker(argv[3]);
    const std::filesystem::path assembly(argv[4]);
    const std::filesystem::path runtimeConfig(argv[5]);
    const std::filesystem::path source(argv[6]);
    const std::filesystem::path sidecar(argv[7]);
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path()
        / (L"Astro Engine AI CSharp Game Tester " + std::to_wstring(unique));
    std::error_code error;
    if (!std::filesystem::create_directory(root, error) || error) return 1;
    struct Cleanup final
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{root};

    const auto sourceInProject = root / L"Scripts" / L"SceneMotion.cs";
    const auto assemblyInProject = root / L"Library" / L"Scripts" / L"AstroEngine.CSharpSample.dll";
    const auto runtimeConfigInProject = root / L"Library" / L"Scripts" / L"AstroEngine.CSharpSample.runtimeconfig.json";
    const auto sidecarInProject = root / L"Library" / L"Scripts" / L"AstroEngine.CSharpSample.Dependency.dll";
    const auto referenceInProject = root / L"Scripts" / L"References" / L"AstroEngine.CSharpSample.Dependency.dll";
    if (!copyFile(source, sourceInProject) || !copyFile(assembly, assemblyInProject)
        || !copyFile(runtimeConfig, runtimeConfigInProject) || !copyFile(sidecar, sidecarInProject)
        || !copyFile(sidecar, referenceInProject))
        return check(false, "stage managed sample into an isolated temporary project") ? 0 : 1;

    auto registryResult = astro::assets::AssetRegistry::open(root);
    if (!check(registryResult.hasValue(), "open the isolated C# test project asset registry")) return 1;
    auto registry = std::move(registryResult).value();
    astro::editor::CSharpBuildManifest manifest;
    manifest.sdkVersion = "10.0.404";
    manifest.targetFramework = "net10.0";
    manifest.assemblyName = "AstroEngine.CSharpSample";
    manifest.scriptBindings.push_back({"Scripts/SceneMotion.cs", "AstroEngine.CSharpSample.SceneMotion"});
    const auto sidecarBytes = readBytes(sidecarInProject);
    if (sidecarBytes.empty()) return check(false, "read managed sidecar fixture") ? 0 : 1;
    const auto sidecarHash = astro::assets::sha256Hex(sidecarBytes);
    manifest.managedReferences.push_back({"Scripts/References/AstroEngine.CSharpSample.Dependency.dll", sidecarHash});
    if (!check(astro::editor::CSharpBuildManifestFile::write(root, manifest).hasValue(),
            "write a versioned test-only C# build manifest")) return 1;
    const auto manifestText = astro::editor::CSharpBuildManifestFile::serialize(manifest);
    const auto sourceBytes = readBytes(sourceInProject);
    const auto assemblyBytes = readBytes(assemblyInProject);
    const auto runtimeConfigBytes = readBytes(runtimeConfigInProject);
    if (sourceBytes.empty() || assemblyBytes.empty() || runtimeConfigBytes.empty())
        return check(false, "read staged C# build inputs") ? 0 : 1;
    const auto manifestHash = astro::assets::sha256Hex(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(manifestText.data()), manifestText.size()));
    std::ostringstream state;
    state << "ASTRO_CSHARP_PROJECT_BUILD 2\nFINGERPRINT " << std::string(64, 'c')
        << "\nMANIFEST_SHA256 " << manifestHash << "\nSDK_VERSION \"10.0.404\"\n"
        << "TARGET_FRAMEWORK \"net10.0\"\nASSEMBLY_NAME \"AstroEngine.CSharpSample\"\n"
        << "ASSEMBLY_PATH \"Library/Scripts/AstroEngine.CSharpSample.dll\"\nASSEMBLY_SHA256 "
        << astro::assets::sha256Hex(assemblyBytes)
        << "\nRUNTIME_CONFIG_PATH \"Library/Scripts/AstroEngine.CSharpSample.runtimeconfig.json\"\nRUNTIME_CONFIG_SHA256 "
        << astro::assets::sha256Hex(runtimeConfigBytes)
        << "\nMANAGED_DEPENDENCY_COUNT 1\nMANAGED_DEPENDENCY \"Library/Scripts/AstroEngine.CSharpSample.Dependency.dll\" "
        << sidecarHash
        << "\nSOURCE_COUNT 1\nSOURCE \"Scripts/SceneMotion.cs\" " << astro::assets::sha256Hex(sourceBytes)
        << "\nBINDING_COUNT 1\nBINDING \"Scripts/SceneMotion.cs\" \"AstroEngine.CSharpSample.SceneMotion\"\nEND\n";
    const auto stateText = state.str();
    const auto statePath = root / L"Library" / L"Scripts" / L"asset-bindings.state";
    if (!writeText(statePath, stateText)) return 1;
    const auto stateBytes = readBytes(statePath);
    const auto stateHash = astro::assets::sha256Hex(stateBytes);
    if (!writeText(root / L"Library" / L"Scripts" / L"build-state.json",
            "{\"schemaVersion\":2,\"assetStatePath\":\"Library/Scripts/asset-bindings.state\",\"assetStateSha256\":\""
                + stateHash + "\"}\n")) return 1;
    if (!check(registry.inspectScriptBuild().freshness == astro::assets::ScriptBuildFreshness::Current,
            "verify fresh build hashes before executing project C#")) return 1;
    if (!check(registry.inspectScriptBuild().managedDependencies.size() == 1,
            "expose the one hash-validated project sidecar")) return 1;
    if (!writeText(sidecarInProject, std::string(sidecarBytes.begin(), sidecarBytes.end()) + "tamper")
        || !check(registry.inspectScriptBuild().freshness == astro::assets::ScriptBuildFreshness::Stale,
            "reject a managed sidecar changed after build")) return 1;
    if (!writeText(sidecarInProject, std::string(sidecarBytes.begin(), sidecarBytes.end()))
        || !check(registry.inspectScriptBuild().freshness == astro::assets::ScriptBuildFreshness::Current,
            "accept the restored sidecar only after its original bytes return")) return 1;
    const auto registered = registry.registerScriptsFromBuild();
    if (!check(registered && registered.value().size() == 1, "register the sample script by persistent AssetId")) return 1;
    const auto script = registered.value().front();

    astro::scene::Scene scene{91, "sandbox suite scene"};
    const auto entity = scene.createEntity("Scripted entity");
    if (!check(entity.hasValue(), "create the test entity")) return 1;
    astro::scene::Transform initial;
    initial.position = {4.0, 0.0, 0.0};
    if (!check(scene.setTransform(entity.value(), initial).hasValue(), "set the initial Transform")) return 1;
    if (!check(scene.addScriptBehavior(entity.value(), script.id, script.managedTypeName).hasValue(),
            "attach the registered C# script to the selected entity")) return 1;

    const auto sourceHashBefore = astro::assets::sha256Hex(sourceBytes);
    const auto assemblyHashBefore = astro::assets::sha256Hex(assemblyBytes);
    const auto sidecarHashBefore = astro::assets::sha256Hex(sidecarBytes);
    const auto sceneFile = root / L"Scenes" / L"authored.astro-scene";
    std::filesystem::create_directories(sceneFile.parent_path(), error);
    if (error) return 1;
    if (!check(astro::scene::saveSceneFile(sceneFile, scene).hasValue(), "write a source Scene fixture")) return 1;
    const auto sceneBytesBefore = readBytes(sceneFile);
    const auto scenarioText = std::string("ASTRO_CSHARP_GAME_TEST 1\nID motion\nSCRIPT ")
        + std::to_string(script.id.value) + "\nENTITY " + std::to_string(entity.value())
        + "\nSTEPS 3\nEXPECT_POSITION 4.3 2 3 0.000001\nEND\n";
    const auto cappedScenarioText = std::string("ASTRO_CSHARP_GAME_TEST 1\nID capped\nSCRIPT ")
        + std::to_string(script.id.value) + "\nENTITY " + std::to_string(entity.value())
        + "\nSTEPS 200\nEXPECT_POSITION 24 2 3 0.000001\nEND\n";
    if (!writeText(root / L"Tests" / L"AI" / L"motion.astro-csharp-game-test", scenarioText)
        || !writeText(root / L"Tests" / L"AI" / L"capped.astro-csharp-game-test", cappedScenarioText)
        || !writeText(root / L"Tests" / L"AI" / L"regression.astro-game-test-suite",
            "ASTRO_GAME_TEST_SUITE 1\nID regression\nCASE CSHARP motion\nCASE CSHARP capped\nEND\n")) return 1;

    const auto executor = [&](const astro::ai::CSharpGameTestScenario& scenario,
        const astro::scene::Scene& snapshot, const std::stop_token token) {
        return astro::editor::runCSharpGameTestInSandbox(dotnetRoot, validator, worker,
            registry, snapshot, scenario, token);
    };
    const auto report = astro::ai::runGameTestSuiteFromProject(root, "regression", scene, {}, executor);
    if (!report) std::cerr << "C# suite error: " << report.error().message << '\n';
    else if (!report.value().cases.empty())
    {
        std::cerr << "C# suite case: pass=" << report.value().cases.front().passed
            << " summary=" << report.value().cases.front().summary
            << " diagnostic=" << report.value().cases.front().diagnostic << '\n';
        if (report.value().cases.size() > 1)
            std::cerr << "C# capped case: pass=" << report.value().cases.back().passed
                << " summary=" << report.value().cases.back().summary
                << " diagnosticBytes=" << report.value().cases.back().diagnostic.size()
                << " truncated=" << (report.value().cases.back().diagnostic.find("[truncated]") != std::string::npos) << '\n';
        const auto& first = report.value().cases.front();
        std::cerr << "C# assertions: reportPassed=" << report.value().passed
            << " passedCases=" << report.value().passedCases << " caseCount=" << report.value().cases.size()
            << " kind=" << static_cast<int>(first.kind) << " replayChecked=" << first.deterministicReplayChecked
            << " visual=" << first.csharpVisualState.has_value()
            << " entity=" << (first.csharpVisualState && first.csharpVisualState->entity == entity.value())
            << " start=" << (first.csharpVisualState && first.csharpVisualState->startPosition == scene.transform(entity.value())->value.position)
            << " final=" << (first.csharpVisualState && first.csharpVisualState->finalPosition == astro::scene::Vec3{4.3, 2.0, 3.0})
            << " summary=" << (first.summary.find("position=[4.3,2,3]") != std::string::npos)
            << " matched=" << (first.diagnostic.find("expected position matched") != std::string::npos)
            << " utf8=" << (first.diagnostic.find("шаг обновления сцены") != std::string::npos)
            << " cappedPosition=" << (report.value().cases.back().summary.find("position=[24,2,3]") != std::string::npos)
            << " cappedDiagnosticBytes=" << report.value().cases.back().diagnostic.size()
            << " cappedMarker=" << (report.value().cases.back().diagnostic.find("[truncated]") != std::string::npos) << '\n';
    }
    if (!check(report && report.value().passed && report.value().passedCases == 2
            && report.value().cases.size() == 2
            && report.value().cases.front().kind == astro::ai::GameTestSuiteCaseKind::CSharp
            && !report.value().cases.front().deterministicReplayChecked
            && report.value().cases.front().csharpVisualState.has_value()
            && report.value().cases.front().csharpVisualState->entity == entity.value()
            && report.value().cases.front().csharpVisualState->startPosition == scene.transform(entity.value())->value.position
            && std::abs(report.value().cases.front().csharpVisualState->finalPosition.x - 4.3) < 0.000001
            && std::abs(report.value().cases.front().csharpVisualState->finalPosition.y - 2.0) < 0.000001
            && std::abs(report.value().cases.front().csharpVisualState->finalPosition.z - 3.0) < 0.000001
            && report.value().cases.front().summary.find("position=[4.3,2,3]") != std::string::npos
            && report.value().cases.front().diagnostic.find("expected position matched") != std::string::npos
            && report.value().cases.front().diagnostic.find("шаг обновления сцены") != std::string::npos
            && report.value().cases.back().summary.find("position=[24,2,3]") != std::string::npos
            && report.value().cases.back().diagnostic.size() <= astro::ai::maxGameTestSuiteDiagnosticBytes
            && report.value().cases.back().diagnostic.find("[truncated]") != std::string::npos,
            "run C# AppContainer suite cases, assert lifecycle state, preserve UTF-8 logs, and mark bounded truncation")) return 1;
    if (!check(astro::assets::sha256Hex(readBytes(sourceInProject)) == sourceHashBefore
            && astro::assets::sha256Hex(readBytes(assemblyInProject)) == assemblyHashBefore
            && astro::assets::sha256Hex(readBytes(sidecarInProject)) == sidecarHashBefore
            && readBytes(sceneFile) == sceneBytesBefore,
            "preserve authored C# source, assembly, managed sidecar, and Scene bytes")) return 1;

    std::stop_source cancelled;
    cancelled.request_stop();
    const auto cancelledResult = astro::editor::runCSharpGameTestInSandbox(dotnetRoot, validator, worker,
        registry, scene, {"motion", script.id.value, entity.value(), 3, {4.3, 2.0, 3.0}, 0.000001},
        cancelled.get_token());
    if (!check(!cancelledResult && cancelledResult.error().code == astro::core::ErrorCode::Cancelled,
            "honor cancellation before creating a sandbox process")) return 1;

    std::cout << "C# sandbox Game Tester integration passed: suite parsing, fresh registered build, AppContainer lifecycle, Transform assertion, cancellation, and source preservation\n";
    return 0;
}
