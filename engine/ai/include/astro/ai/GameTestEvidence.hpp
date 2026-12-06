#pragma once

#include "astro/ai/GameTestRunner.hpp"
#include "astro/ai/GameTestSuiteRunner.hpp"
#include "astro/ai/PuzzleCampaignGameTestRunner.hpp"
#include "astro/ai/PuzzleSaveTestRunner.hpp"
#include "astro/ai/RuntimeFrameTestRunner.hpp"
#include "astro/ai/RuntimeInputTestScenarioFile.hpp"
#include "astro/ai/VisualImageComparison.hpp"
#include "astro/core/Result.hpp"

#include <filesystem>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace astro::ai
{
inline constexpr std::size_t maxGameTestEvidenceBytes = 1024 * 1024;
inline constexpr std::size_t maxGameTestScreenshotBytes = 64 * 1024 * 1024;

enum class GameTestScreenshotKind : std::uint8_t { EditorWindow, GameView };

struct GameTestEvidenceField final
{
    std::string key;
    std::string value;
};

struct GameTestEvidenceDocument final
{
    std::uint32_t version = 0;
    // Field order and duplicate keys are significant for repeated report rows.
    std::vector<GameTestEvidenceField> fields;
};

// Parses bounded v1/v2 UTF-8 evidence and decodes the writer's \n, \r, \t,
// \\, and \xHH escapes. Unknown keys are preserved for forward-compatible
// inspection; this does not reconstruct typed reports or migrate schemas.
[[nodiscard]] core::Result<GameTestEvidenceDocument> parseGameTestEvidence(
    std::string_view utf8Report);

// Reads one existing evidence file returned by writeGameTestEvidence (or its
// project-relative equivalent), restricted to the canonical project
// .astro/AIReports/report-<ticks>-<sequence>/report.astro-ai-report layout.
// It is read-only and validates the bounded envelope before returning it.
[[nodiscard]] core::Result<GameTestEvidenceDocument> readGameTestEvidence(
    const std::filesystem::path& projectRoot, const std::filesystem::path& evidenceFile);

// Reads one existing project baseline from Tests/AI/VisualBaselines/<safe-id>.tga.
// It never creates or modifies project files.
[[nodiscard]] core::Result<std::vector<std::uint8_t>> readGameViewVisualBaseline(
    const std::filesystem::path& projectRoot, std::string_view baselineId);

// Converts bounded BGRA8 render-target readback to a top-left-origin TGA.
[[nodiscard]] core::Result<std::vector<std::uint8_t>> encodeGameTestScreenshotTga(
    std::uint16_t width, std::uint16_t height, std::span<const std::uint8_t> bgraPixels,
    bool sourceTopLeft);

// Versioned UTF-8 diagnostic report. This is evidence for review, not a
// cryptographic attestation or a guarantee that the tested game is bug-free.
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const PuzzleGameTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const PuzzleCampaignGameTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const PhysicsGameTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const PuzzleSaveLoadTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const RuntimeFrameTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const RuntimeInputTestReport& report);
[[nodiscard]] core::Result<std::string> serializeGameTestEvidence(
    const GameTestSuiteReport& report);

// Creates a new report-only directory under <project>/.astro/AIReports. It
// never replaces an existing report or writes into authored Assets/Scenes.
[[nodiscard]] core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, std::string_view utf8Report);

// Optional BGFX TGA capture is copied into the same unique report directory.
// The writer accepts only bounded, uncompressed true-color TGA data and never
// interprets image content. An empty span writes a report without an image.
[[nodiscard]] core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, std::string_view utf8Report,
    std::span<const std::uint8_t> screenshotTga);
[[nodiscard]] core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, std::string_view utf8Report,
    std::span<const std::uint8_t> screenshotTga, GameTestScreenshotKind screenshotKind);
}
