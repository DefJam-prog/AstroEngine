#include "astro/ai/GameTestEvidence.hpp"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <fstream>
#include <limits>
#include <cmath>
#include <optional>
#include <string>
#include <system_error>
#include <type_traits>

namespace astro::ai
{
namespace
{
class EvidenceBuilder final
{
public:
    explicit EvidenceBuilder(const unsigned version = 1)
        : text_("ASTRO_AI_GAME_TEST_REPORT " + std::to_string(version) + "\n")
    {
    }

    bool line(std::string_view key, std::string_view value)
    {
        if (key.empty() || !append(key) || !append(" ") || !escaped(value) || !append("\n"))
            return false;
        return true;
    }

    template <typename Integer>
        requires (std::is_integral_v<Integer> && !std::is_same_v<std::remove_cv_t<Integer>, bool>)
    bool rawLine(std::string_view key, const Integer value)
    {
        return line(key, std::to_string(value));
    }

    bool rawLine(std::string_view key, const bool value)
    {
        return line(key, value ? "true" : "false");
    }

    [[nodiscard]] std::string take() && { return std::move(text_); }

private:
    bool append(const std::string_view value)
    {
        if (value.size() > maxGameTestEvidenceBytes - text_.size()) return false;
        text_.append(value);
        return true;
    }

    bool escaped(const std::string_view value)
    {
        constexpr char hex[] = "0123456789ABCDEF";
        for (const unsigned char character : value)
        {
            if (character == '\\')
            {
                if (!append("\\\\")) return false;
            }
            else if (character == '\n')
            {
                if (!append("\\n")) return false;
            }
            else if (character == '\r')
            {
                if (!append("\\r")) return false;
            }
            else if (character == '\t')
            {
                if (!append("\\t")) return false;
            }
            else if (character < 0x20 || character == 0x7f)
            {
                const char escape[]{'\\', 'x', hex[character >> 4], hex[character & 0x0f]};
                if (!append(std::string_view{escape, sizeof(escape)})) return false;
            }
            else if (!append(std::string_view{reinterpret_cast<const char*>(&character), 1})) return false;
        }
        return true;
    }

    std::string text_;
};

bool validScenarioId(const std::string_view id) noexcept
{
    if (id.empty() || id.size() > 64) return false;
    for (const unsigned char character : id)
        if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
            || (character >= '0' && character <= '9') || character == '-' || character == '_')) return false;
    return true;
}

bool isValidUtf8(std::string_view text) noexcept;

core::Result<std::string> finish(EvidenceBuilder&& builder)
{
    auto text = std::move(builder).take();
    if (text.empty() || text.size() > maxGameTestEvidenceBytes || !isValidUtf8(text))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "AI game-test evidence is invalid UTF-8 or exceeds the 1 MiB output limit"});
    return core::Result<std::string>::success(std::move(text));
}

bool pathIsWithin(const std::filesystem::path& parent, const std::filesystem::path& child)
{
    const auto relative = child.lexically_relative(parent);
    if (relative.empty()) return child == parent;
    const auto first = *relative.begin();
    return first != std::filesystem::path{".."};
}

bool validEvidenceDirectoryName(const std::string_view name) noexcept
{
    constexpr std::string_view prefix{"report-"};
    if (!name.starts_with(prefix)) return false;
    const auto suffix = name.substr(prefix.size());
    const auto separator = suffix.find('-');
    if (separator == std::string_view::npos || separator == 0 || separator + 1 >= suffix.size()
        || suffix.find('-', separator + 1) != std::string_view::npos) return false;
    const auto decimal = [](const std::string_view value) {
        return std::all_of(value.begin(), value.end(), [](const char character) {
            return character >= '0' && character <= '9';
        });
    };
    return decimal(suffix.substr(0, separator)) && decimal(suffix.substr(separator + 1));
}

bool validScreenshotTga(const std::span<const std::uint8_t> bytes) noexcept
{
    constexpr std::size_t headerBytes = 18;
    constexpr std::uint16_t maxDimension = 8192;
    if (bytes.size() < headerBytes || bytes.size() > maxGameTestScreenshotBytes
        || bytes[0] != 0 || bytes[1] != 0 || bytes[2] != 2 || (bytes[17] & 0xc0) != 0) return false;
    const auto width = static_cast<std::uint16_t>(bytes[12]
        | (static_cast<std::uint16_t>(bytes[13]) << 8));
    const auto height = static_cast<std::uint16_t>(bytes[14]
        | (static_cast<std::uint16_t>(bytes[15]) << 8));
    const auto bitsPerPixel = bytes[16];
    if (width == 0 || height == 0 || width > maxDimension || height > maxDimension
        || (bitsPerPixel != 24 && bitsPerPixel != 32)) return false;
    const std::size_t bytesPerPixel = bitsPerPixel / 8;
    const auto pixelBytes = static_cast<std::size_t>(width) * height * bytesPerPixel;
    return pixelBytes <= maxGameTestScreenshotBytes - headerBytes
        && bytes.size() == headerBytes + pixelBytes;
}

bool isValidUtf8(const std::string_view text) noexcept
{
    for (std::size_t index = 0; index < text.size();)
    {
        const auto first = static_cast<unsigned char>(text[index]);
        if (first <= 0x7f) { ++index; continue; }
        std::size_t continuationCount = 0;
        std::uint32_t codePoint = 0;
        if (first >= 0xc2 && first <= 0xdf) { continuationCount = 1; codePoint = first & 0x1f; }
        else if (first >= 0xe0 && first <= 0xef) { continuationCount = 2; codePoint = first & 0x0f; }
        else if (first >= 0xf0 && first <= 0xf4) { continuationCount = 3; codePoint = first & 0x07; }
        else return false;
        if (continuationCount > text.size() - index - 1) return false;
        for (std::size_t offset = 1; offset <= continuationCount; ++offset)
        {
            const auto next = static_cast<unsigned char>(text[index + offset]);
            if ((next & 0xc0) != 0x80) return false;
            codePoint = (codePoint << 6) | (next & 0x3f);
        }
        if ((continuationCount == 2 && codePoint < 0x800)
            || (continuationCount == 3 && codePoint < 0x10000)
            || (codePoint >= 0xd800 && codePoint <= 0xdfff) || codePoint > 0x10ffff)
            return false;
        index += continuationCount + 1;
    }
    return true;
}

bool isWellFormedEvidence(const std::string_view text) noexcept
{
    constexpr std::string_view versionOneHeader{"ASTRO_AI_GAME_TEST_REPORT 1\n"};
    constexpr std::string_view versionTwoHeader{"ASTRO_AI_GAME_TEST_REPORT 2\n"};
    const auto header = text.starts_with(versionOneHeader) ? versionOneHeader
        : text.starts_with(versionTwoHeader) ? versionTwoHeader : std::string_view{};
    if (header.empty() || text.size() < header.size() || text.back() != '\n' || !isValidUtf8(text)) return false;
    constexpr auto isHex = [](const char character) noexcept {
        return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'F');
    };
    std::size_t lineStart = header.size();
    while (lineStart < text.size())
    {
        const auto lineEnd = text.find('\n', lineStart);
        if (lineEnd == std::string_view::npos || lineEnd == lineStart) return false;
        const auto separator = text.find(' ', lineStart);
        if (separator == std::string_view::npos || separator >= lineEnd || separator == lineStart) return false;
        for (std::size_t index = lineStart; index < separator; ++index)
        {
            const auto character = static_cast<unsigned char>(text[index]);
            if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
                || (character >= '0' && character <= '9') || character == '_')) return false;
        }
        for (std::size_t index = separator + 1; index < lineEnd; ++index)
        {
            const auto character = static_cast<unsigned char>(text[index]);
            if (character < 0x20 || character == 0x7f) return false;
            if (character != '\\') continue;
            if (++index >= lineEnd) return false;
            const char escape = text[index];
            if (escape == '\\' || escape == 'n' || escape == 'r' || escape == 't') continue;
            if (escape == 'x' && index + 2 < lineEnd && isHex(text[index + 1]) && isHex(text[index + 2]))
            {
                const auto hexValue = [](const char character) noexcept {
                    return character <= '9' ? character - '0' : character - 'A' + 10;
                };
                const int decoded = (hexValue(text[index + 1]) << 4) | hexValue(text[index + 2]);
                if (decoded >= 0x20 && decoded != 0x7f) return false;
                index += 2;
                continue;
            }
            return false;
        }
        lineStart = lineEnd + 1;
    }
    return true;
}

std::string evidenceDirectoryName()
{
    static std::atomic<std::uint64_t> sequence{0};
    const auto ticks = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "report-" + std::to_string(ticks) + "-" + std::to_string(sequence.fetch_add(1));
}

bool reportHeader(EvidenceBuilder& builder, const std::string_view provider,
    const std::string_view scenarioId, const bool passed,
    const std::optional<bool> replayMatches)
{
    return validScenarioId(scenarioId)
        && builder.line("provider", provider)
        && builder.line("scenario", scenarioId)
        && builder.rawLine("passed", passed)
        && builder.rawLine("deterministic_replay_checked", replayMatches.has_value())
        && (!replayMatches || builder.rawLine("deterministic_replay_matches", *replayMatches));
}

std::string_view collisionEventName(const runtime::CollisionEventKind kind) noexcept
{
    switch (kind)
    {
    case runtime::CollisionEventKind::Enter: return "enter";
    case runtime::CollisionEventKind::Stay: return "stay";
    case runtime::CollisionEventKind::Exit: return "exit";
    }
    return "unknown";
}

template <typename Range>
bool appendLogs(EvidenceBuilder& builder, const Range& logs)
{
    if (!builder.rawLine("log_count", logs.size())) return false;
    for (const auto& entry : logs)
        if (!builder.line("log", entry)) return false;
    return true;
}

std::string formatMeasurement(const double value)
{
    char buffer[64]{};
    const auto formatted = std::to_chars(buffer, buffer + sizeof(buffer), value,
        std::chars_format::general, std::numeric_limits<double>::max_digits10);
    return formatted.ec == std::errc{} ? std::string{buffer, formatted.ptr} : std::string{"invalid"};
}
}

core::Result<GameTestEvidenceDocument> parseGameTestEvidence(const std::string_view text)
{
    constexpr std::string_view versionOneHeader{"ASTRO_AI_GAME_TEST_REPORT 1\n"};
    constexpr std::string_view versionTwoHeader{"ASTRO_AI_GAME_TEST_REPORT 2\n"};
    const auto header = text.starts_with(versionOneHeader) ? versionOneHeader
        : text.starts_with(versionTwoHeader) ? versionTwoHeader : std::string_view{};
    if (header.empty() || text.size() > maxGameTestEvidenceBytes || text.back() != '\n'
        || !isValidUtf8(text))
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
            "AI game-test evidence has an unsupported version, invalid UTF-8, or exceeds the 1 MiB limit"});

    GameTestEvidenceDocument document;
    document.version = header == versionOneHeader ? 1u : 2u;
    constexpr auto hexValue = [](const char character) noexcept -> int {
        if (character >= '0' && character <= '9') return character - '0';
        if (character >= 'A' && character <= 'F') return character - 'A' + 10;
        return -1;
    };
    std::size_t lineStart = header.size();
    while (lineStart < text.size())
    {
        const auto lineEnd = text.find('\n', lineStart);
        if (lineEnd == std::string_view::npos || lineEnd == lineStart)
            return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                "AI game-test evidence contains an empty or unterminated field"});
        const auto separator = text.find(' ', lineStart);
        if (separator == std::string_view::npos || separator >= lineEnd || separator == lineStart)
            return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                "AI game-test evidence contains a field without a key/value separator"});

        GameTestEvidenceField field;
        field.key.assign(text.substr(lineStart, separator - lineStart));
        for (const unsigned char character : field.key)
            if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
                || (character >= '0' && character <= '9') || character == '_'))
                return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                    "AI game-test evidence contains an invalid field name"});

        const auto encodedValue = text.substr(separator + 1, lineEnd - separator - 1);
        field.value.reserve(encodedValue.size());
        for (std::size_t index = 0; index < encodedValue.size(); ++index)
        {
            const auto character = static_cast<unsigned char>(encodedValue[index]);
            if (character < 0x20 || character == 0x7f)
                return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                    "AI game-test evidence contains an unescaped control character"});
            if (character != '\\')
            {
                field.value.push_back(static_cast<char>(character));
                continue;
            }
            if (++index >= encodedValue.size())
                return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                    "AI game-test evidence ends with an incomplete escape"});
            switch (encodedValue[index])
            {
            case '\\': field.value.push_back('\\'); break;
            case 'n': field.value.push_back('\n'); break;
            case 'r': field.value.push_back('\r'); break;
            case 't': field.value.push_back('\t'); break;
            case 'x':
                if (index + 2 >= encodedValue.size())
                    return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                        "AI game-test evidence contains an incomplete hexadecimal escape"});
                {
                    const int high = hexValue(encodedValue[index + 1]);
                    const int low = hexValue(encodedValue[index + 2]);
                    const int decoded = high < 0 || low < 0 ? -1 : (high << 4) | low;
                    if (decoded < 0 || (decoded >= 0x20 && decoded != 0x7f))
                        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                            "AI game-test evidence contains a non-canonical hexadecimal escape"});
                    field.value.push_back(static_cast<char>(decoded));
                    index += 2;
                }
                break;
            default:
                return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                    "AI game-test evidence contains an unknown escape"});
            }
        }
        if (!isValidUtf8(field.value))
            return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
                "AI game-test evidence contains an invalid decoded UTF-8 field"});
        document.fields.push_back(std::move(field));
        lineStart = lineEnd + 1;
    }
    return core::Result<GameTestEvidenceDocument>::success(std::move(document));
}

core::Result<GameTestEvidenceDocument> readGameTestEvidence(
    const std::filesystem::path& projectRoot, const std::filesystem::path& evidenceFile)
{
    std::error_code error;
    const auto canonicalRoot = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(canonicalRoot, error) || error)
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::NotFound,
            "AI game-test evidence project root is not an existing directory"});

    const auto requestedPath = evidenceFile.is_absolute() ? evidenceFile : projectRoot / evidenceFile;
    const auto entryStatus = std::filesystem::symlink_status(requestedPath, error);
    if (error || std::filesystem::is_symlink(entryStatus) || !std::filesystem::is_regular_file(entryStatus))
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::NotFound,
            "AI game-test evidence path is missing or is not a regular file"});

    const auto canonicalFile = std::filesystem::canonical(requestedPath, error);
    if (error || !pathIsWithin(canonicalRoot, canonicalFile))
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::PermissionDenied,
            "AI game-test evidence resolves outside the project root"});

    const auto relative = canonicalFile.lexically_relative(canonicalRoot);
    auto part = relative.begin();
    if (relative.empty() || part == relative.end() || *part++ != std::filesystem::path{".astro"}
        || part == relative.end() || *part++ != std::filesystem::path{"AIReports"}
        || part == relative.end())
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::PermissionDenied,
            "AI game-test evidence must be inside .astro/AIReports"});
    const auto reportDirectory = *part++;
    const auto reportDirectoryUtf8 = reportDirectory.u8string();
    const std::string reportDirectoryName{
        reinterpret_cast<const char*>(reportDirectoryUtf8.data()), reportDirectoryUtf8.size()};
    if (!validEvidenceDirectoryName(reportDirectoryName) || part == relative.end()
        || *part++ != std::filesystem::path{"report.astro-ai-report"} || part != relative.end())
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::PermissionDenied,
            "AI game-test evidence must use a generated report directory and filename"});

    const auto byteCount = std::filesystem::file_size(canonicalFile, error);
    if (error || byteCount == 0 || byteCount > maxGameTestEvidenceBytes)
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::ValidationError,
            "AI game-test evidence file is empty or exceeds the 1 MiB limit"});

    std::string bytes(static_cast<std::size_t>(byteCount), '\0');
    std::ifstream input(canonicalFile, std::ios::binary);
    input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!input || input.gcount() != static_cast<std::streamsize>(bytes.size()))
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::IoError,
            "Could not read the complete AI game-test evidence file"});
    const auto finalByteCount = std::filesystem::file_size(canonicalFile, error);
    if (error || finalByteCount != byteCount)
        return core::Result<GameTestEvidenceDocument>::failure({core::ErrorCode::InvalidState,
            "AI game-test evidence changed size while it was being read"});
    return parseGameTestEvidence(bytes);
}

core::Result<std::string> serializeGameTestEvidence(const PuzzleGameTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "puzzle", report.scenarioId, report.passed, report.deterministicReplayMatches)
        || !builder.rawLine("actions_completed", report.actionsCompleted)
        || !builder.rawLine("initial_fingerprint", report.initialFingerprint)
        || !builder.rawLine("final_fingerprint", report.finalFingerprint)
        || !builder.rawLine("final_score", report.finalScore)
        || !builder.rawLine("step_count", report.steps.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Puzzle test evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    for (const auto& step : report.steps)
    {
        if (!builder.rawLine("step", step.index)
            || !builder.rawLine("step_first_x", step.first.column)
            || !builder.rawLine("step_first_y", step.first.row)
            || !builder.rawLine("step_second_x", step.second.column)
            || !builder.rawLine("step_second_y", step.second.row)
            || !builder.rawLine("step_accepted", step.accepted)
            || !builder.rawLine("step_score", step.score)
            || !builder.rawLine("step_passed", step.passed)
            || !builder.line("step_diagnostic", step.diagnostic))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Puzzle test evidence exceeds the 1 MiB output limit"});
    }
    if (!appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Puzzle test evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const PuzzleCampaignGameTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "puzzle_campaign", report.scenarioId,
            report.passed, report.deterministicReplayMatches)
        || !builder.rawLine("campaign_ended", report.campaignEnded)
        || !builder.rawLine("visit_count", report.visits.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Campaign test evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    for (const auto& visit : report.visits)
    {
        if (!builder.line("visit_level", visit.levelId)
            || !builder.rawLine("visit_score", visit.finalScore)
            || !builder.rawLine("visit_fingerprint", visit.finalFingerprint)
            || !builder.line("visit_next", visit.nextLevelId.value_or("END"))
            || !builder.rawLine("visit_passed", visit.passed)
            || !builder.line("visit_diagnostic", visit.diagnostic)
            || !builder.rawLine("visit_step_count", visit.steps.size()))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Campaign test evidence exceeds the 1 MiB output limit"});
        for (const auto& step : visit.steps)
            if (!builder.rawLine("step", step.index)
                || !builder.rawLine("step_accepted", step.accepted)
                || !builder.rawLine("step_score", step.score)
                || !builder.rawLine("step_passed", step.passed)
                || !builder.line("step_diagnostic", step.diagnostic))
                return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                    "Campaign test evidence exceeds the 1 MiB output limit"});
    }
    if (!appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Campaign test evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const PhysicsGameTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "physics2d", report.scenarioId, report.passed, report.deterministicReplayMatches)
        || !builder.rawLine("event_count", report.events.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Physics2D test evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    for (const auto& event : report.events)
    {
        if (!builder.rawLine("event_step", event.step)
            || !builder.line("event_kind", collisionEventName(event.kind))
            || !builder.rawLine("event_first_entity", event.first)
            || !builder.rawLine("event_second_entity", event.second)
            || !builder.rawLine("event_trigger", event.trigger))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Physics2D test evidence exceeds the 1 MiB output limit"});
    }
    if (!builder.rawLine("position_count", report.finalPositions.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Physics2D test evidence exceeds the 1 MiB output limit"});
    for (const auto& [entity, position] : report.finalPositions)
    {
        if (!builder.rawLine("position_entity", entity)
            || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)
            || !builder.line("position_x", formatMeasurement(position.x))
            || !builder.line("position_y", formatMeasurement(position.y))
            || !builder.line("position_z", formatMeasurement(position.z)))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Physics2D test evidence exceeds the 1 MiB output limit"});
    }
    if (!builder.rawLine("state_fingerprint", report.stateFingerprint) || !appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Physics2D test evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const PuzzleSaveLoadTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "puzzle_save_load", report.scenarioId, report.passed, std::nullopt)
        || !builder.rawLine("mutation_was_distinct", report.mutationWasDistinct)
        || !builder.rawLine("saved_state_fingerprint", report.savedStateFingerprint)
        || !builder.rawLine("loaded_state_fingerprint", report.loadedStateFingerprint)
        || !appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Save/Load test evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const RuntimeFrameTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "runtime_fixed_step", report.scenarioId, report.passed, std::nullopt)
        || !builder.rawLine("fixed_step_count", report.fixedStepCount)
        || !builder.line("simulation_time_seconds", formatMeasurement(report.simulationTimeSeconds))
        || !builder.line("dropped_time_seconds", formatMeasurement(report.droppedTimeSeconds))
        || !builder.rawLine("frame_count", report.frames.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Runtime frame evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    for (const auto& frame : report.frames)
        if (!std::isfinite(frame.inputDeltaSeconds) || !std::isfinite(frame.timing.frameDeltaSeconds)
            || !std::isfinite(frame.timing.interpolationAlpha)
            || !std::isfinite(frame.timing.simulationTimeSeconds)
            || !std::isfinite(frame.timing.droppedTimeSeconds)
            || !builder.line("frame_input_delta", formatMeasurement(frame.inputDeltaSeconds))
            || !builder.line("frame_clamped_delta", formatMeasurement(frame.timing.frameDeltaSeconds))
            || !builder.rawLine("frame_fixed_steps", frame.timing.fixedStepCount)
            || !builder.line("frame_interpolation_alpha", formatMeasurement(frame.timing.interpolationAlpha))
            || !builder.line("frame_simulation_time", formatMeasurement(frame.timing.simulationTimeSeconds))
            || !builder.line("frame_dropped_time", formatMeasurement(frame.timing.droppedTimeSeconds)))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Runtime frame evidence contains invalid measurements or exceeds the 1 MiB output limit"});
    if (!appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Runtime frame evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const RuntimeInputTestReport& report)
{
    EvidenceBuilder builder;
    if (!reportHeader(builder, "runtime_input_map", report.scenarioId, report.passed, std::nullopt)
        || !builder.rawLine("fixed_step_count", report.fixedStepCount)
        || !builder.line("simulation_time_seconds", formatMeasurement(report.simulationTimeSeconds))
        || !builder.rawLine("frame_count", report.frames.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Runtime input evidence contains an invalid ID or exceeds the 1 MiB output limit"});
    for (const auto& frame : report.frames)
    {
        if (!std::isfinite(frame.timing.simulationTimeSeconds)
            || !std::isfinite(frame.timing.interpolationAlpha)
            || !std::isfinite(frame.timing.droppedTimeSeconds)
            || !builder.rawLine("frame_action_count", frame.actions.size())
            || !builder.rawLine("frame_fixed_steps", frame.timing.fixedStepCount)
            || !builder.line("frame_simulation_time", formatMeasurement(frame.timing.simulationTimeSeconds)))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Runtime input evidence contains invalid timing or exceeds the 1 MiB output limit"});
        for (const auto& action : frame.actions)
            if (action.action.empty() || action.action.size() > 128
                || !std::isfinite(action.state.value)
                || !builder.line("action", action.action)
                || !builder.line("action_value", formatMeasurement(action.state.value))
                || !builder.rawLine("action_down", action.state.down)
                || !builder.rawLine("action_pressed", action.state.pressed)
                || !builder.rawLine("action_released", action.state.released))
                return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                    "Runtime input evidence contains an invalid action or exceeds the 1 MiB output limit"});
    }
    if (!appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Runtime input evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::string> serializeGameTestEvidence(const GameTestSuiteReport& report)
{
    auto validatedReport = serializeGameTestSuiteReport(report);
    if (!validatedReport) return core::Result<std::string>::failure(validatedReport.error());
    const bool hasVisualResults = std::any_of(report.cases.begin(), report.cases.end(),
        [](const auto& testCase) { return testCase.visualCompared; });
    EvidenceBuilder builder{hasVisualResults ? 2u : 1u};
    if (!reportHeader(builder, "regression_suite", report.suiteId, report.passed, std::nullopt)
        || !builder.rawLine("passed_cases", report.passedCases)
        || !builder.rawLine("failed_cases", report.failedCases)
        || !builder.rawLine("case_count", report.cases.size()))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Game test suite evidence contains invalid counts or exceeds the 1 MiB output limit"});
    for (const auto& testCase : report.cases)
    {
        if (!validScenarioId(testCase.scenarioId)
            || !builder.line("case_kind", testCase.kind == GameTestSuiteCaseKind::Puzzle ? "PUZZLE"
                : testCase.kind == GameTestSuiteCaseKind::Campaign ? "CAMPAIGN"
                : testCase.kind == GameTestSuiteCaseKind::Physics ? "PHYSICS"
                : testCase.kind == GameTestSuiteCaseKind::RuntimeInput ? "INPUT"
                : testCase.kind == GameTestSuiteCaseKind::PuzzleSave ? "SAVE" : "CSHARP")
            || !builder.line("case_scenario", testCase.scenarioId)
            || !builder.rawLine("case_passed", testCase.passed)
            || !builder.rawLine("case_replay_checked", testCase.deterministicReplayChecked)
            || !builder.rawLine("case_replay_matches", testCase.deterministicReplayMatches)
            || !builder.line("case_summary", testCase.summary)
            || !builder.line("case_diagnostic", testCase.diagnostic))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Game test suite evidence contains an invalid case or exceeds the 1 MiB output limit"});
        if (testCase.visualCompared
            && (!builder.line("case_visual", testCase.scenarioId + " "
                    + (testCase.visualPassed ? "true" : "false") + " "
                    + std::to_string(testCase.visualDifferentPixels) + " "
                    + std::to_string(testCase.visualComparedPixels) + " "
                    + std::to_string(testCase.visualMaxChannelDifference))
                || !builder.line("case_visual_diagnostic", testCase.visualDiagnostic)))
            return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
                "Game test suite visual evidence exceeds the 1 MiB output limit"});
    }
    if (!appendLogs(builder, report.log))
        return core::Result<std::string>::failure({core::ErrorCode::ValidationError,
            "Game test suite evidence exceeds the 1 MiB output limit"});
    return finish(std::move(builder));
}

core::Result<std::vector<std::uint8_t>> encodeGameTestScreenshotTga(
    const std::uint16_t width, const std::uint16_t height,
    const std::span<const std::uint8_t> bgraPixels, const bool sourceTopLeft)
{
    constexpr std::size_t headerBytes = 18;
    if (width == 0 || height == 0 || width > 8192 || height > 8192)
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "Game View readback dimensions are outside the 1..8192 pixel limit"});
    const auto pixelBytes64 = static_cast<std::uint64_t>(width) * height * 4;
    if (pixelBytes64 > maxGameTestScreenshotBytes - headerBytes
        || pixelBytes64 != bgraPixels.size())
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "Game View readback is incomplete or exceeds the 64 MiB image limit"});

    std::vector<std::uint8_t> output(headerBytes + bgraPixels.size(), 0);
    output[2] = 2;
    output[12] = static_cast<std::uint8_t>(width & 0xff);
    output[13] = static_cast<std::uint8_t>(width >> 8);
    output[14] = static_cast<std::uint8_t>(height & 0xff);
    output[15] = static_cast<std::uint8_t>(height >> 8);
    output[16] = 32;
    output[17] = 0x28; // 8 alpha bits and top-left origin.
    const auto rowBytes = static_cast<std::size_t>(width) * 4;
    for (std::size_t y = 0; y < height; ++y)
    {
        const auto sourceY = sourceTopLeft ? y : static_cast<std::size_t>(height) - 1 - y;
        std::copy_n(bgraPixels.data() + sourceY * rowBytes, rowBytes,
            output.data() + headerBytes + y * rowBytes);
    }
    return core::Result<std::vector<std::uint8_t>>::success(std::move(output));
}

core::Result<std::vector<std::uint8_t>> readGameViewVisualBaseline(
    const std::filesystem::path& projectRoot, const std::string_view baselineId)
{
    if (!validScenarioId(baselineId))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "Visual baseline ID must contain 1-64 safe ASCII characters"});

    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::NotFound,
            "Visual baseline project root is not an existing directory"});
    const auto baselineDirectory = std::filesystem::canonical(
        root / "Tests" / "AI" / "VisualBaselines", error);
    if (error || !pathIsWithin(root, baselineDirectory)
        || !std::filesystem::is_directory(baselineDirectory))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::NotFound,
            "Project VisualBaselines directory does not exist"});
    const auto baselinePath = std::filesystem::canonical(
        baselineDirectory / (std::string{baselineId} + ".tga"), error);
    if (error || !pathIsWithin(baselineDirectory, baselinePath)
        || !std::filesystem::is_regular_file(baselinePath))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::NotFound,
            "Visual baseline is missing or resolves outside Tests/AI/VisualBaselines"});
    const auto byteCount = std::filesystem::file_size(baselinePath, error);
    if (error || byteCount < 18 || byteCount > maxGameTestScreenshotBytes)
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "Visual baseline size is outside the supported TGA bounds"});

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(byteCount));
    std::ifstream input(baselinePath, std::ios::binary);
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input || input.gcount() != static_cast<std::streamsize>(bytes.size()))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::IoError,
            "Could not read the complete visual baseline"});
    if (!validScreenshotTga(bytes))
        return core::Result<std::vector<std::uint8_t>>::failure({core::ErrorCode::ValidationError,
            "Visual baseline must be bounded, uncompressed 24/32-bit true-color TGA"});
    return core::Result<std::vector<std::uint8_t>>::success(std::move(bytes));
}

core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, const std::string_view utf8Report)
{
    return writeGameTestEvidence(projectRoot, utf8Report, {});
}

core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, const std::string_view utf8Report,
    const std::span<const std::uint8_t> screenshotTga)
{
    return writeGameTestEvidence(projectRoot, utf8Report, screenshotTga,
        GameTestScreenshotKind::EditorWindow);
}

core::Result<std::filesystem::path> writeGameTestEvidence(
    const std::filesystem::path& projectRoot, const std::string_view utf8Report,
    const std::span<const std::uint8_t> screenshotTga, const GameTestScreenshotKind screenshotKind)
{
    if (utf8Report.empty() || utf8Report.size() > maxGameTestEvidenceBytes
        || !isWellFormedEvidence(utf8Report))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::ValidationError,
            "AI test evidence is empty, oversized, or has an unsupported header"});
    if (!screenshotTga.empty() && !validScreenshotTga(screenshotTga))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::ValidationError,
            "AI test screenshot is not a bounded uncompressed 24/32-bit TGA image"});

    std::string reportText{utf8Report};
    if (!screenshotTga.empty())
    {
        const std::string_view filename = screenshotKind == GameTestScreenshotKind::GameView
            ? "game-view.tga" : "editor-window.tga";
        const auto attachmentLine = std::string{"attachment screenshot "} + std::string{filename} + "\n";
        if (reportText.size() > maxGameTestEvidenceBytes - attachmentLine.size())
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::ValidationError,
                "AI test report plus screenshot reference exceeds the 1 MiB output limit"});
        reportText.append(attachmentLine);
    }

    std::error_code error;
    const auto canonicalRoot = std::filesystem::weakly_canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(canonicalRoot, error) || error)
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
            "AI test evidence requires an existing project directory"});

    const auto metadataDirectory = canonicalRoot / ".astro";
    auto canonicalMetadataDirectory = std::filesystem::weakly_canonical(metadataDirectory, error);
    if (error || !pathIsWithin(canonicalRoot, canonicalMetadataDirectory))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
            "The project metadata directory resolves outside the project root"});
    if (std::filesystem::exists(metadataDirectory, error))
    {
        if (error || !std::filesystem::is_directory(canonicalMetadataDirectory, error) || error)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "The project metadata path is not a directory"});
    }
    else
    {
        error.clear();
        if (!std::filesystem::create_directory(metadataDirectory, error) || error)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not create the project metadata directory: " + error.message()});
        canonicalMetadataDirectory = std::filesystem::weakly_canonical(metadataDirectory, error);
        if (error || !pathIsWithin(canonicalRoot, canonicalMetadataDirectory))
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
                "The created metadata directory resolves outside the project root"});
    }

    const auto outputDirectory = canonicalMetadataDirectory / "AIReports";
    auto canonicalOutputDirectory = std::filesystem::weakly_canonical(outputDirectory, error);
    if (error || !pathIsWithin(canonicalRoot, canonicalOutputDirectory))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
            "The project AIReports directory resolves outside the project root"});
    if (std::filesystem::exists(outputDirectory, error))
    {
        if (error || !std::filesystem::is_directory(canonicalOutputDirectory, error) || error)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "The project AIReports path is not a directory"});
    }
    else
    {
        error.clear();
        if (!std::filesystem::create_directory(outputDirectory, error) || error)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not create the project AIReports directory: " + error.message()});
        canonicalOutputDirectory = std::filesystem::weakly_canonical(outputDirectory, error);
        if (error || !pathIsWithin(canonicalRoot, canonicalOutputDirectory))
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
                "The created AIReports directory resolves outside the project root"});
    }

    std::filesystem::path reportDirectory;
    for (int attempt = 0; attempt < 16; ++attempt)
    {
        const auto candidate = canonicalOutputDirectory / evidenceDirectoryName();
        if (std::filesystem::create_directory(candidate, error))
        {
            reportDirectory = candidate;
            break;
        }
        if (error && error != std::errc::file_exists)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not reserve a unique AI test evidence directory: " + error.message()});
        error.clear();
    }
    if (reportDirectory.empty())
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::InvalidState,
            "Could not reserve a unique AI test evidence directory"});

    const auto canonicalReportDirectory = std::filesystem::weakly_canonical(reportDirectory, error);
    if (error || !pathIsWithin(canonicalOutputDirectory, canonicalReportDirectory))
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::PermissionDenied,
            "The new AI test evidence directory resolves outside AIReports"});

    const auto temporaryPath = canonicalReportDirectory / "report.tmp";
    const auto reportPath = canonicalReportDirectory / "report.astro-ai-report";
    const auto screenshotTemporaryPath = canonicalReportDirectory
        / (screenshotKind == GameTestScreenshotKind::GameView ? "game-view.tmp" : "editor-window.tmp");
    const auto screenshotPath = canonicalReportDirectory
        / (screenshotKind == GameTestScreenshotKind::GameView ? "game-view.tga" : "editor-window.tga");
    bool screenshotFinalized = false;
    if (!screenshotTga.empty())
    {
        std::ofstream output(screenshotTemporaryPath, std::ios::binary | std::ios::out);
        if (!output)
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not create the AI test screenshot attachment"});
        output.write(reinterpret_cast<const char*>(screenshotTga.data()),
            static_cast<std::streamsize>(screenshotTga.size()));
        output.flush();
        if (!output)
        {
            output.close();
            std::filesystem::remove(screenshotTemporaryPath, error);
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not finish writing the AI test screenshot attachment"});
        }
        output.close();
        std::filesystem::rename(screenshotTemporaryPath, screenshotPath, error);
        if (error)
        {
            std::error_code cleanupError;
            std::filesystem::remove(screenshotTemporaryPath, cleanupError);
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not finalize the AI test screenshot attachment: " + error.message()});
        }
        screenshotFinalized = true;
    }
    {
        std::ofstream output(temporaryPath, std::ios::binary | std::ios::out);
        if (!output)
        {
            if (screenshotFinalized) std::filesystem::remove(screenshotPath, error);
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not create the AI test evidence file"});
        }
        output.write(reportText.data(), static_cast<std::streamsize>(reportText.size()));
        output.flush();
        if (!output)
        {
            output.close();
            std::filesystem::remove(temporaryPath, error);
            if (screenshotFinalized) std::filesystem::remove(screenshotPath, error);
            return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
                "Could not finish writing the AI test evidence file"});
        }
    }
    std::filesystem::rename(temporaryPath, reportPath, error);
    if (error)
    {
        std::error_code cleanupError;
        std::filesystem::remove(temporaryPath, cleanupError);
        if (screenshotFinalized) std::filesystem::remove(screenshotPath, cleanupError);
        return core::Result<std::filesystem::path>::failure({core::ErrorCode::IoError,
            "Could not finalize the AI test evidence file: " + error.message()});
    }
    return core::Result<std::filesystem::path>::success(reportPath);
}
}
