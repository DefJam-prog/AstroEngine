#include "CSharpCodeChangeReview.hpp"

#include "astro/ai/CodexCodeChangeFile.hpp"
#include "astro/assets/AssetRegistry.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
int failures{};
void check(bool condition, const char* message)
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

int main()
{
    using astro::ai::CodexCodeChangeProposal;
    using astro::editor::CSharpCodeChangeReview;
    const auto root = std::filesystem::temp_directory_path()
        / ("astro-csharp-review-" + std::to_string(std::filesystem::file_time_type::clock::now()
            .time_since_epoch().count()));
    const auto script = root / "Scripts" / "Игрок" / "Движение.cs";
    std::filesystem::create_directories(script.parent_path());
    std::filesystem::create_directories(root / "AI" / "Plans");
    const std::string original = "// исходник Ω\npublic sealed class Player { }\n";
    const std::string replacement = "// проверенное предложение\npublic sealed class Player { public int Hp => 10; }\n";
    write(script, original);
    CodexCodeChangeProposal proposal{"review-1", std::filesystem::path("Игрок") / "Движение.cs",
        sha256(original), replacement};

    CSharpCodeChangeReview review;
    check(static_cast<bool>(review.prepare(root, proposal)), "prepares project-bound C# proposal");
    check(review.pending().has_value() && review.pending()->originalSource == original
        && review.pending()->replacementSource == replacement, "exposes before and after source for preview");
    check(read(script) == original, "preview does not modify project source");
    check(!review.confirm(root / "other-project"), "rejects confirmation from another project");
    check(read(script) == original && review.pending().has_value(), "project mismatch preserves file and pending review");
    auto applied = review.confirm(root);
    if (!applied) std::cerr << "confirm error: " << applied.error().message << '\n';
    check(static_cast<bool>(applied), "explicit confirmation applies the reviewed source");
    check(read(script) == replacement && !review.pending(), "applies replacement and clears pending review");
    const auto receiptPath = root / "AI" / "Plans" / "review-1.astro-csharp-applied";
    const auto receipt = astro::ai::readCodexCodeApplicationReceipt(root, "review-1");
    check(receipt && receipt.value().id == proposal.id
        && receipt.value().relativeScript == proposal.relativeScript
        && receipt.value().proposalCanonicalSha256 == sha256(astro::ai::serializeCodexCodeChangeFile(proposal).value())
        && receipt.value().baseSourceSha256 == sha256(original)
        && receipt.value().appliedSourceSha256 == sha256(replacement),
        "writes a project-readable receipt bound to exact base and applied source hashes");
    check(std::filesystem::exists(receiptPath)
        && review.lastApplicationReceipt().has_value()
        && review.lastApplicationReceiptPath() == receiptPath,
        "exposes the non-overwriting receipt path after confirmation");
    const auto receiptBytes = read(receiptPath);
    check(static_cast<bool>(astro::ai::parseCodexCodeApplicationReceipt(receiptBytes)),
        "receipt is strict parseable UTF-8 data");

    write(script, original);
    auto duplicateIdProposal = proposal;
    duplicateIdProposal.replacementSource = "// second confirmed version\npublic sealed class Player { public int Hp => 11; }\n";
    check(static_cast<bool>(review.prepare(root, duplicateIdProposal)), "prepares a same-ID proposal for no-overwrite check");
    check(!review.confirm(root), "refuses to overwrite a prior application receipt");
    check(read(script) == original && read(receiptPath) == receiptBytes,
        "duplicate receipt ID leaves both source and prior receipt unchanged");
    review.cancel();

    write(script, original);
    check(static_cast<bool>(review.prepare(root, proposal)), "prepares proposal for stale-source check");
    const std::string external = "// пользовательская правка\npublic sealed class Player { public int Hp => 42; }\n";
    write(script, external);
    check(!review.confirm(root), "rejects a proposal when source changes after preview");
    check(read(script) == external, "preserves the newer user-authored source on stale confirmation");
    review.cancel();
    check(!review.pending() && read(script) == external, "cancel clears preview without changing project source");

    proposal.expectedSourceSha256 = sha256(original);
    proposal.relativeScript = "../outside.cs";
    check(!review.prepare(root, proposal), "rejects a path outside Scripts");
    proposal.relativeScript = std::filesystem::path("Игрок") / "Движение.cs";
    proposal.expectedSourceSha256 = std::string(64, '0');
    check(!review.prepare(root, proposal), "rejects proposal with stale base hash");

    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    return failures == 0 ? 0 : 1;
}
