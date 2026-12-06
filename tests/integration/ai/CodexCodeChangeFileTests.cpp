#include "astro/ai/CodexCodeChangeFile.hpp"
#include "astro/assets/AssetRegistry.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
int failures = 0;
void check(bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
std::string read(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}
}

int main()
{
    using namespace astro;
    const auto root = std::filesystem::temp_directory_path()
        / ("astro-codex-csharp-change-" + std::to_string(std::chrono::steady_clock::now()
            .time_since_epoch().count()));
    std::filesystem::create_directories(root / "AI" / "Plans");
    std::filesystem::create_directories(root / "Scripts" / "Игрок");
    const auto sourcePath = root / "Scripts" / "Игрок" / "Движение.cs";
    const std::string original = "// исходник Ω\npublic sealed class Player {}\n";
    {
        std::ofstream output(sourcePath, std::ios::binary);
        output.write(original.data(), static_cast<std::streamsize>(original.size()));
    }
    const auto bytes = std::vector<std::uint8_t>(original.begin(), original.end());
    ai::CodexCodeChangeProposal proposal;
    proposal.id = "move-player";
    proposal.relativeScript = std::filesystem::path("Игрок") / "Движение.cs";
    proposal.expectedSourceSha256 = assets::sha256Hex(bytes);
    proposal.replacementSource = "// изменение предложено Ω\npublic sealed class Player { public int Speed; }\n";

    const auto serialized = ai::serializeCodexCodeChangeFile(proposal);
    check(static_cast<bool>(serialized), "serialize a bounded C# source proposal");
    const auto parsed = serialized ? ai::parseCodexCodeChangeFile(serialized.value())
        : core::Result<ai::CodexCodeChangeProposal>::failure({core::ErrorCode::InternalError, "serialize failed"});
    check(parsed && parsed.value().id == proposal.id
        && parsed.value().relativeScript == proposal.relativeScript
        && parsed.value().expectedSourceSha256 == proposal.expectedSourceSha256
        && parsed.value().replacementSource == proposal.replacementSource,
        "round-trip Unicode path and exact source bytes");

    const auto planPath = root / "AI" / "Plans" / "move-player.astro-csharp-change";
    {
        std::ofstream output(planPath, std::ios::binary);
        output << serialized.value();
    }
    const auto loaded = ai::readCodexCodeChangeFile(root, "move-player");
    check(loaded && loaded.value().replacementSource == proposal.replacementSource,
        "read one explicitly named project-local code change proposal");
    check(read(sourcePath) == original, "parsing and project read never modify source code");
    check(!ai::readCodexCodeChangeFile(root, "../move-player"), "reject traversal in proposal ID");

    auto invalidPath = proposal;
    invalidPath.relativeScript = "../outside.cs";
    check(!ai::serializeCodexCodeChangeFile(invalidPath), "reject path traversal in source path");
    invalidPath = proposal;
    invalidPath.relativeScript = "player.txt";
    check(!ai::serializeCodexCodeChangeFile(invalidPath), "reject non-C# source paths");
    auto invalidHash = proposal;
    invalidHash.expectedSourceSha256 = "not-a-hash";
    check(!ai::serializeCodexCodeChangeFile(invalidHash), "require exact lowercase SHA-256");
    auto oversized = proposal;
    oversized.replacementSource.assign(ai::maxCodexCodeChangeSourceBytes + 1, 'x');
    check(!ai::serializeCodexCodeChangeFile(oversized), "reject oversized replacement source");
    check(!ai::parseCodexCodeChangeFile("ASTRO_CSHARP_CHANGE 2\n"), "reject unknown format version");
    check(!ai::parseCodexCodeChangeFile(serialized.value() + "EXTRA\n"), "reject trailing records");

    ai::CodexCodeApplicationReceipt receipt{
        "move-player", proposal.relativeScript, std::string(64, 'a'), proposal.expectedSourceSha256,
        assets::sha256Hex(std::vector<std::uint8_t>(proposal.replacementSource.begin(), proposal.replacementSource.end()))};
    const auto receiptSerialized = ai::serializeCodexCodeApplicationReceipt(receipt);
    check(static_cast<bool>(receiptSerialized), "serialize bounded C# application receipt");
    const auto receiptParsed = receiptSerialized
        ? ai::parseCodexCodeApplicationReceipt(receiptSerialized.value())
        : core::Result<ai::CodexCodeApplicationReceipt>::failure({core::ErrorCode::InternalError, "serialize failed"});
    check(receiptParsed && receiptParsed.value().id == receipt.id
        && receiptParsed.value().relativeScript == receipt.relativeScript
        && receiptParsed.value().proposalCanonicalSha256 == receipt.proposalCanonicalSha256
        && receiptParsed.value().baseSourceSha256 == receipt.baseSourceSha256
        && receiptParsed.value().appliedSourceSha256 == receipt.appliedSourceSha256,
        "round-trip receipt fields including Unicode project path");
    const auto receiptPath = root / "AI" / "Plans" / "move-player.astro-csharp-applied";
    {
        std::ofstream output(receiptPath, std::ios::binary);
        output << receiptSerialized.value();
    }
    const auto loadedReceipt = ai::readCodexCodeApplicationReceipt(root, "move-player");
    check(loadedReceipt && loadedReceipt.value().appliedSourceSha256 == receipt.appliedSourceSha256,
        "read an explicitly named project-local application receipt");
    check(!ai::parseCodexCodeApplicationReceipt(receiptSerialized.value() + "EXTRA\n"),
        "reject trailing receipt data");
    auto invalidReceipt = receipt;
    invalidReceipt.baseSourceSha256 = invalidReceipt.appliedSourceSha256;
    check(!ai::serializeCodexCodeApplicationReceipt(invalidReceipt), "reject no-op application receipt hashes");
    check(!ai::readCodexCodeApplicationReceipt(root, "../move-player"), "reject traversal in receipt ID");

    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
