#include "astro/ai/NativeOptimizationProposal.hpp"
#include "astro/assets/AssetRegistry.hpp"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
int failures{};
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
std::string read(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}
void write(const std::filesystem::path& path, const std::string& value)
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(value.data(), static_cast<std::streamsize>(value.size()));
}
std::string sha256(const std::string& value)
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(value.data());
    return astro::assets::sha256Hex(std::span<const std::uint8_t>{bytes, value.size()});
}
}

int main(const int argc, char** argv)
{
    using namespace astro;
    if (argc == 4 && std::strcmp(argv[1], "--read-project-proposal") == 0)
    {
        const auto loaded = ai::readNativeOptimizationProposal(std::filesystem::path{argv[2]}, argv[3]);
        if (!loaded)
        {
            std::cerr << "FAIL: production reader rejected MCP proposal: " << loaded.error().message << '\n';
            return 1;
        }
        const auto sourcePath = std::filesystem::path{argv[2]} / loaded.value().relativeSource;
        check(read(sourcePath) == loaded.value().baseSource,
            "production reader returns exact MCP-bound source bytes for Editor review");
        std::cout << "PASS: production C++ reader accepted MCP-created native proposal.\n";
        return failures == 0 ? 0 : 1;
    }
    const auto root = std::filesystem::temp_directory_path()
        / ("astro-native-optimization-proposal-" + std::to_string(static_cast<long long>(
            std::chrono::steady_clock::now().time_since_epoch().count())));
    std::filesystem::create_directories(root / "AI" / "Plans");
    const auto sourcePath = root / "engine" / "runtime" / "ScenePacket.cpp";
    std::filesystem::create_directories(sourcePath.parent_path());
    const std::string original = "// база Ω\nint prepareScenePacket() { return 12; }\n";
    const std::string replacement = "// кандидат Ω\nint prepareScenePacket() { return 6 + 6; }\n";
    write(sourcePath, original);

    ai::NativeOptimizationProposal proposal{"packet-cache", "Сократить подготовку пакета сцены",
        std::filesystem::path{"engine"} / "runtime" / "ScenePacket.cpp", sha256(original), replacement, {}, {}};
    const auto serialized = ai::serializeNativeOptimizationProposal(proposal);
    check(static_cast<bool>(serialized), "serializes a bounded native source proposal");
    const auto parsed = serialized ? ai::parseNativeOptimizationProposal(serialized.value())
        : core::Result<ai::NativeOptimizationProposal>::failure({core::ErrorCode::InternalError, "serialize failed"});
    check(parsed && parsed.value().id == proposal.id && parsed.value().summary == proposal.summary
        && parsed.value().relativeSource == proposal.relativeSource
        && parsed.value().expectedSourceSha256 == proposal.expectedSourceSha256
        && parsed.value().replacementSource == replacement,
        "round-trips Unicode summary/path/source and exact expected hash");

    const auto proposalPath = root / "AI" / "Plans" / "packet-cache.astro-native-optimization-change";
    write(proposalPath, serialized.value());
    const auto loaded = ai::readNativeOptimizationProposal(root, "packet-cache");
    if (!loaded) std::cerr << "proposal read error: " << loaded.error().message << '\n';
    check(loaded && loaded.value().replacementSource == replacement
        && loaded.value().baseSource == original,
        "reads one proposal, exposes the hash-verified base for diff preview, and verifies its hash");
    check(read(sourcePath) == original, "parsing and project read never modify source");

    auto invalid = proposal;
    invalid.relativeSource = "../outside.cpp";
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects traversal outside engine source roots");
    invalid.relativeSource = std::filesystem::path{"engine"} / "assets" / "AssetRegistry.cpp";
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects files outside runtime and scene allowlist");
    invalid.relativeSource = std::filesystem::path{"engine"} / "runtime" / "CMakeLists.txt";
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects build configuration and non-source files");
    invalid.relativeSource = std::filesystem::path{"engine"} / "runtime" / "Build.ps1";
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects build scripts");
    invalid = proposal;
    invalid.expectedSourceSha256 = "not-a-hash";
    check(!ai::serializeNativeOptimizationProposal(invalid), "requires lowercase SHA-256 base identity");
    invalid = proposal;
    invalid.replacementSource = original;
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects a no-op replacement");
    invalid = proposal;
    invalid.replacementSource.assign(ai::maxNativeOptimizationSourceBytes + 1, 'x');
    check(!ai::serializeNativeOptimizationProposal(invalid), "rejects an oversized native replacement");
    check(!ai::parseNativeOptimizationProposal("ASTRO_NATIVE_OPTIMIZATION_CHANGE 2\n"),
        "rejects unknown proposal versions");
    check(!ai::parseNativeOptimizationProposal(serialized.value() + "EXTRA\n"),
        "rejects trailing proposal records");
    std::string invalidUtf8 = serialized.value();
    invalidUtf8.push_back(static_cast<char>(0xff));
    check(!ai::parseNativeOptimizationProposal(invalidUtf8), "rejects invalid UTF-8 bytes");
    check(!ai::readNativeOptimizationProposal(root, "../packet-cache"), "rejects traversal in proposal ID");

    const auto mismatchedId = proposalPath.parent_path() / "other-id.astro-native-optimization-change";
    write(mismatchedId, serialized.value());
    check(!ai::readNativeOptimizationProposal(root, "other-id"), "rejects ID mismatch with proposal filename");
    const std::string externalEdit = "// external edit\nint prepareScenePacket() { return 99; }\n";
    write(sourcePath, externalEdit);
    check(!ai::readNativeOptimizationProposal(root, proposal.id), "rejects stale base source before preview");
    check(read(sourcePath) == externalEdit, "stale proposal reader preserves external source edit");

    const auto editorSourcePath = root / "editor" / "main.cpp";
    std::filesystem::create_directories(editorSourcePath.parent_path());
    const std::string editorBase = std::string(300 * 1024, 'x') + "\nvoid prepareSceneViews() { int drawCount = 1000; }\n";
    const std::string oldFragment = "int drawCount = 1000;";
    const std::string newFragment = "int drawCount = 1000; // новый путь Ω";
    write(editorSourcePath, editorBase);
    ai::NativeOptimizationProposal editorProposal;
    editorProposal.id = "editor-patch";
    editorProposal.summary = "Ограниченный diff редактора";
    editorProposal.relativeSource = std::filesystem::path{"editor"} / "main.cpp";
    editorProposal.expectedSourceSha256 = sha256(editorBase);
    editorProposal.patchOldText = oldFragment;
    editorProposal.patchNewText = newFragment;
    editorProposal.formatVersion = 2;
    const auto editorSerialized = ai::serializeNativeOptimizationProposal(editorProposal);
    check(static_cast<bool>(editorSerialized), "serializes a bounded version-2 patch for editor/main.cpp");
    const auto editorParsed = editorSerialized ? ai::parseNativeOptimizationProposal(editorSerialized.value())
        : core::Result<ai::NativeOptimizationProposal>::failure({core::ErrorCode::InternalError, "serialize failed"});
    check(editorParsed && editorParsed.value().formatVersion == 2
        && editorParsed.value().patchOldText == oldFragment && editorParsed.value().patchNewText == newFragment,
        "round-trips exact UTF-8 patch fragments and version 2");
    const auto editorProposalPath = root / "AI" / "Plans" / "editor-patch.astro-native-optimization-change";
    if (editorSerialized) write(editorProposalPath, editorSerialized.value());
    const auto editorLoaded = ai::readNativeOptimizationProposal(root, "editor-patch");
    auto expectedEditorReplacement = editorBase;
    expectedEditorReplacement.replace(expectedEditorReplacement.find(oldFragment), oldFragment.size(), newFragment);
    check(editorLoaded && editorLoaded.value().baseSource == editorBase
        && editorLoaded.value().replacementSource == expectedEditorReplacement,
        "reads a >128-KiB source and expands the unique anchored patch only for read-only preview");
    check(read(editorSourcePath) == editorBase, "v2 proposal parsing leaves the current editor source byte-identical");
    auto invalidEditorProposal = editorProposal;
    invalidEditorProposal.relativeSource = std::filesystem::path{"editor"} / "other.cpp";
    check(!ai::serializeNativeOptimizationProposal(invalidEditorProposal), "v2 rejects every path except editor/main.cpp");
    invalidEditorProposal = editorProposal;
    invalidEditorProposal.patchOldText.assign(ai::maxNativeOptimizationPatchBytes + 1, 'x');
    check(!ai::serializeNativeOptimizationProposal(invalidEditorProposal), "v2 rejects oversized old fragments");
    const auto duplicateBase = editorBase + oldFragment;
    write(editorSourcePath, duplicateBase);
    auto duplicateProposal = editorProposal;
    duplicateProposal.expectedSourceSha256 = sha256(duplicateBase);
    const auto duplicateSerialized = ai::serializeNativeOptimizationProposal(duplicateProposal);
    if (duplicateSerialized) write(editorProposalPath, duplicateSerialized.value());
    check(!ai::readNativeOptimizationProposal(root, "editor-patch"), "v2 rejects ambiguous repeated anchors");
    const auto missingBase = std::string(300 * 1024, 'y');
    write(editorSourcePath, missingBase);
    auto missingProposal = editorProposal;
    missingProposal.id = "editor-patch-missing";
    missingProposal.expectedSourceSha256 = sha256(missingBase);
    const auto missingSerialized = ai::serializeNativeOptimizationProposal(missingProposal);
    if (missingSerialized) write(root / "AI" / "Plans" / "editor-patch-missing.astro-native-optimization-change", missingSerialized.value());
    check(missingSerialized && !ai::readNativeOptimizationProposal(root, "editor-patch-missing"),
        "v2 rejects a missing anchor even when the expected base hash is current");

    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    return failures == 0 ? 0 : 1;
}
