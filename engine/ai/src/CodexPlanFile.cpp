#include "astro/ai/CodexPlanFile.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace astro::ai
{
namespace
{
constexpr std::size_t kMaxPlanBytes = 1024 * 1024;
constexpr std::size_t kMaxPlanSteps = 256;
constexpr std::size_t kMaxLineBytes = 8192;

core::Error invalid(std::string message)
{ return {core::ErrorCode::ValidationError, std::move(message)}; }

bool validUtf8(const std::string_view text)
{
    std::size_t offset = 0;
    while (offset < text.size())
    {
        const auto first = static_cast<unsigned char>(text[offset]);
        if (first <= 0x7f) { ++offset; continue; }
        std::size_t continuationCount = 0;
        std::uint32_t codePoint = 0;
        std::uint32_t minimum = 0;
        if ((first & 0xe0) == 0xc0) { continuationCount = 1; codePoint = first & 0x1f; minimum = 0x80; }
        else if ((first & 0xf0) == 0xe0) { continuationCount = 2; codePoint = first & 0x0f; minimum = 0x800; }
        else if ((first & 0xf8) == 0xf0) { continuationCount = 3; codePoint = first & 0x07; minimum = 0x10000; }
        else return false;
        if (offset + continuationCount >= text.size()) return false;
        for (std::size_t index = 1; index <= continuationCount; ++index)
        {
            const auto next = static_cast<unsigned char>(text[offset + index]);
            if ((next & 0xc0) != 0x80) return false;
            codePoint = (codePoint << 6) | (next & 0x3f);
        }
        if (codePoint < minimum || codePoint > 0x10ffff
            || (codePoint >= 0xd800 && codePoint <= 0xdfff)) return false;
        offset += continuationCount + 1;
    }
    return true;
}

bool validPlanText(const std::string_view text)
{
    return validUtf8(text) && std::none_of(text.begin(), text.end(), [](const char value) {
        return static_cast<unsigned char>(value) < 0x20;
    });
}

core::Result<std::vector<std::string>> tokenize(std::string_view line)
{
    std::vector<std::string> tokens;
    std::size_t cursor = 0;
    while (cursor < line.size())
    {
        while (cursor < line.size() && (line[cursor] == ' ' || line[cursor] == '\t')) ++cursor;
        if (cursor == line.size()) break;
        std::string token;
        if (line[cursor] == '"')
        {
            ++cursor;
            bool closed = false;
            while (cursor < line.size())
            {
                const char value = line[cursor++];
                if (value == '"') { closed = true; break; }
                if (value == '\\')
                {
                    if (cursor == line.size())
                        return core::Result<std::vector<std::string>>::failure(invalid("Plan string ends with an incomplete escape"));
                    const char escaped = line[cursor++];
                    if (escaped != '"' && escaped != '\\')
                        return core::Result<std::vector<std::string>>::failure(invalid("Plan strings support only quote and backslash escapes"));
                    token.push_back(escaped);
                }
                else
                {
                    if (static_cast<unsigned char>(value) < 0x20)
                        return core::Result<std::vector<std::string>>::failure(invalid("Control characters must not appear literally in plan strings"));
                    token.push_back(value);
                }
            }
            if (!closed) return core::Result<std::vector<std::string>>::failure(invalid("Plan string is not terminated"));
            if (cursor < line.size() && line[cursor] != ' ' && line[cursor] != '\t')
                return core::Result<std::vector<std::string>>::failure(invalid("Plan string token must be followed by whitespace"));
        }
        else
        {
            const auto begin = cursor;
            while (cursor < line.size() && line[cursor] != ' ' && line[cursor] != '\t')
            {
                if (line[cursor] == '"')
                    return core::Result<std::vector<std::string>>::failure(invalid("Quote must begin a plan string token"));
                ++cursor;
            }
            token.assign(line.substr(begin, cursor - begin));
        }
        if (!validUtf8(token)) return core::Result<std::vector<std::string>>::failure(invalid("Plan token is not valid UTF-8"));
        tokens.push_back(std::move(token));
        if (tokens.size() > 32) return core::Result<std::vector<std::string>>::failure(invalid("Plan line has too many fields"));
    }
    return core::Result<std::vector<std::string>>::success(std::move(tokens));
}

template <typename Number>
bool parseInteger(const std::string& token, Number& output)
{
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), output);
    return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
}

bool parseDouble(const std::string& token, double& output)
{
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), output,
        std::chars_format::general);
    return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size() && std::isfinite(output);
}

bool parseBool(const std::string& token, bool& output)
{
    if (token == "true") { output = true; return true; }
    if (token == "false") { output = false; return true; }
    return false;
}

bool parseEntity(const std::string& token, scene::EntityId& output)
{ return parseInteger(token, output) && output != 0; }

bool parseOptionalEntity(const std::string& token, std::optional<scene::EntityId>& output)
{
    if (token == "-") { output.reset(); return true; }
    scene::EntityId entity = 0;
    if (!parseEntity(token, entity)) return false;
    output = entity;
    return true;
}

core::Result<std::variant<scene::SetScenePropertyPayload, scene::SetTransformPayload,
    scene::SetEntityParentPayload, scene::SetSpriteRendererPayload,
    scene::CreatePrimitiveEntityPayload, scene::AddCamera3DPayload,
    scene::SetCamera3DLensPayload, scene::SetActiveCamera3DPayload,
    scene::SetPrimitiveRendererPayload>> parsePayload(
        const std::string& command, const std::vector<std::string>& fields)
{
    using Payload = std::variant<scene::SetScenePropertyPayload, scene::SetTransformPayload,
        scene::SetEntityParentPayload, scene::SetSpriteRendererPayload,
        scene::CreatePrimitiveEntityPayload, scene::AddCamera3DPayload,
        scene::SetCamera3DLensPayload, scene::SetActiveCamera3DPayload,
        scene::SetPrimitiveRendererPayload>;
    scene::EntityId entity = 0;
    if (command == "entity.set_property")
    {
        if (fields.size() != 9 || !parseEntity(fields[5], entity) || fields[6].empty() || fields[6].size() > 128)
            return core::Result<Payload>::failure(invalid("entity.set_property payload is invalid"));
        if (fields[7] == "string" && fields.size() == 9)
            return core::Result<Payload>::success(scene::SetScenePropertyPayload{entity, fields[6], fields[8]});
        if (fields[7] == "unsigned" && fields.size() == 9)
        {
            std::uint64_t value = 0;
            if (parseInteger(fields[8], value))
                return core::Result<Payload>::success(scene::SetScenePropertyPayload{entity, fields[6], value});
        }
        return core::Result<Payload>::failure(invalid("entity.set_property requires 'string <value>' or 'unsigned <value>'"));
    }
    if (command == "entity.set_transform")
    {
        if (fields.size() != 15 || !parseEntity(fields[5], entity))
            return core::Result<Payload>::failure(invalid("entity.set_transform payload is invalid"));
        std::array<double, 9> values{};
        for (std::size_t index = 0; index < values.size(); ++index)
            if (!parseDouble(fields[6 + index], values[index]))
                return core::Result<Payload>::failure(invalid("entity.set_transform contains an invalid number"));
        return core::Result<Payload>::success(scene::SetTransformPayload{entity,
            {{values[0], values[1], values[2]}, {values[3], values[4], values[5]},
                {values[6], values[7], values[8]}}});
    }
    if (command == "entity.reparent")
    {
        scene::SetEntityParentPayload payload;
        if (fields.size() != 7 || !parseEntity(fields[5], payload.entity)
            || !parseOptionalEntity(fields[6], payload.parent))
            return core::Result<Payload>::failure(invalid("entity.reparent payload is invalid"));
        return core::Result<Payload>::success(payload);
    }
    if (command == "entity.set_sprite_renderer")
    {
        scene::SetSpriteRendererPayload payload;
        if (fields.size() != 8 || !parseEntity(fields[5], payload.entity)
            || !parseInteger(fields[6], payload.texture.value) || payload.texture.value == 0
            || !parseBool(fields[7], payload.visible))
            return core::Result<Payload>::failure(invalid("entity.set_sprite_renderer payload is invalid"));
        return core::Result<Payload>::success(payload);
    }
    if (command == "entity.create_primitive")
    {
        if (fields.size() != 9 || fields[5].empty() || fields[5].size() > 240)
            return core::Result<Payload>::failure(invalid("entity.create_primitive payload is invalid"));
        scene::CreatePrimitiveEntityPayload payload;
        payload.name = fields[5];
        unsigned int primitive = 0;
        if (!parseOptionalEntity(fields[6], payload.parent) || !parseInteger(fields[7], primitive)
            || primitive < 1 || primitive > 4 || !parseBool(fields[8], payload.visible))
            return core::Result<Payload>::failure(invalid("entity.create_primitive payload is invalid"));
        payload.primitive = static_cast<scene::Primitive3D>(primitive);
        return core::Result<Payload>::success(std::move(payload));
    }
    if (command == "camera3d.add")
    {
        if (fields.size() != 6 || !parseEntity(fields[5], entity))
            return core::Result<Payload>::failure(invalid("camera3d.add payload is invalid"));
        return core::Result<Payload>::success(scene::AddCamera3DPayload{entity});
    }
    if (command == "camera3d.set_lens")
    {
        scene::SetCamera3DLensPayload payload;
        if (fields.size() != 9 || !parseEntity(fields[5], payload.entity)
            || !parseDouble(fields[6], payload.verticalFovDegrees)
            || !parseDouble(fields[7], payload.nearPlane) || !parseDouble(fields[8], payload.farPlane))
            return core::Result<Payload>::failure(invalid("camera3d.set_lens payload is invalid"));
        return core::Result<Payload>::success(payload);
    }
    if (command == "camera3d.set_active")
    {
        scene::SetActiveCamera3DPayload payload;
        if (fields.size() != 6 || !parseInteger(fields[5], payload.entity))
            return core::Result<Payload>::failure(invalid("camera3d.set_active payload is invalid"));
        return core::Result<Payload>::success(payload);
    }
    if (command == "entity.set_primitive_renderer")
    {
        scene::SetPrimitiveRendererPayload payload;
        unsigned int primitive = 0;
        if (fields.size() != 8 || !parseEntity(fields[5], payload.entity)
            || !parseInteger(fields[6], primitive) || primitive < 1 || primitive > 4
            || !parseBool(fields[7], payload.visible))
            return core::Result<Payload>::failure(invalid("entity.set_primitive_renderer payload is invalid"));
        payload.primitive = static_cast<scene::Primitive3D>(primitive);
        return core::Result<Payload>::success(payload);
    }
    return core::Result<Payload>::failure({core::ErrorCode::PermissionDenied,
        "Codex plan file contains a command without a typed payload codec: " + command});
}

std::string quote(std::string_view text)
{
    std::string output{"\""};
    for (const char value : text)
    {
        if (value == '"' || value == '\\') output.push_back('\\');
        output.push_back(value);
    }
    output.push_back('"');
    return output;
}

template <typename Number>
std::string number(Number value)
{
    std::array<char, 64> buffer{};
    const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    return converted.ec == std::errc{} ? std::string(buffer.data(), converted.ptr) : std::string{};
}

std::string floating(const double value)
{
    std::array<char, 64> buffer{};
    const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
        std::chars_format::general, std::numeric_limits<double>::max_digits10);
    return converted.ec == std::errc{} ? std::string(buffer.data(), converted.ptr) : std::string{};
}

std::string boolToken(const bool value) { return value ? "true" : "false"; }

core::Result<std::string> serializePayload(const CodexPlanStep& step)
{
    if (!step.payload) return core::Result<std::string>::failure(invalid("Codex plan interchange requires a typed payload for every step"));
    std::string line = "STEP " + quote(step.id) + " " + quote(step.commandId) + " "
        + number(step.commandSchemaVersion) + " " + quote(step.intent);
    const auto append = [&line](const std::string& token) { line.push_back(' '); line += token; };
    const auto result = std::visit([&](const auto& payload) -> bool {
        using Payload = std::decay_t<decltype(payload)>;
        if constexpr (std::is_same_v<Payload, scene::SetScenePropertyPayload>)
        {
            append(number(payload.entity)); append(quote(payload.property));
            if (const auto* text = std::get_if<std::string>(&payload.value))
            { append("string"); append(quote(*text)); }
            else { append("unsigned"); append(number(std::get<std::uint64_t>(payload.value))); }
        }
        else if constexpr (std::is_same_v<Payload, scene::SetTransformPayload>)
        {
            append(number(payload.entity));
            for (const double value : {payload.value.position.x, payload.value.position.y, payload.value.position.z,
                payload.value.rotationDegrees.x, payload.value.rotationDegrees.y, payload.value.rotationDegrees.z,
                payload.value.scale.x, payload.value.scale.y, payload.value.scale.z}) append(floating(value));
        }
        else if constexpr (std::is_same_v<Payload, scene::SetEntityParentPayload>)
        { append(number(payload.entity)); append(payload.parent ? number(*payload.parent) : "-"); }
        else if constexpr (std::is_same_v<Payload, scene::SetSpriteRendererPayload>)
        { append(number(payload.entity)); append(number(payload.texture.value)); append(boolToken(payload.visible)); }
        else if constexpr (std::is_same_v<Payload, scene::CreatePrimitiveEntityPayload>)
        {
            append(quote(payload.name)); append(payload.parent ? number(*payload.parent) : "-");
            append(number(static_cast<unsigned int>(payload.primitive))); append(boolToken(payload.visible));
        }
        else if constexpr (std::is_same_v<Payload, scene::AddCamera3DPayload>) append(number(payload.entity));
        else if constexpr (std::is_same_v<Payload, scene::SetCamera3DLensPayload>)
        {
            append(number(payload.entity)); append(floating(payload.verticalFovDegrees));
            append(floating(payload.nearPlane)); append(floating(payload.farPlane));
        }
        else if constexpr (std::is_same_v<Payload, scene::SetActiveCamera3DPayload>) append(number(payload.entity));
        else if constexpr (std::is_same_v<Payload, scene::SetPrimitiveRendererPayload>)
        {
            append(number(payload.entity));
            append(number(static_cast<unsigned int>(payload.primitive)));
            append(boolToken(payload.visible));
        }
        else return false;
        return true;
    }, *step.payload);
    if (!result) return core::Result<std::string>::failure({core::ErrorCode::PermissionDenied,
        "Codex plan contains a payload without an interchange codec"});
    if (std::any_of(line.begin(), line.end(), [](const char value) {
            return static_cast<unsigned char>(value) < 0x20;
        }))
        return core::Result<std::string>::failure(invalid("Codex plan payload strings cannot contain control characters"));
    if (line.size() > kMaxLineBytes)
        return core::Result<std::string>::failure(invalid("Codex plan step exceeds the line byte limit"));
    return core::Result<std::string>::success(std::move(line));
}
}

core::Result<CodexChangePlan> parseCodexChangePlan(const std::string_view text)
{
    if (text.empty() || text.size() > kMaxPlanBytes || !validUtf8(text))
        return core::Result<CodexChangePlan>::failure(invalid("Codex plan file must be valid UTF-8 between 1 byte and 1 MiB"));
    std::vector<std::vector<std::string>> lines;
    std::size_t cursor = 0;
    while (cursor < text.size())
    {
        const auto end = text.find('\n', cursor);
        auto line = text.substr(cursor, end == std::string_view::npos ? text.size() - cursor : end - cursor);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.size() > kMaxLineBytes)
            return core::Result<CodexChangePlan>::failure(invalid("Codex plan line exceeds 8192 bytes"));
        auto tokens = tokenize(line);
        if (!tokens) return core::Result<CodexChangePlan>::failure(tokens.error());
        if (!tokens.value().empty()) lines.push_back(std::move(tokens).value());
        if (end == std::string_view::npos) break;
        cursor = end + 1;
    }
    if (lines.size() < 3 || lines[0].size() != 2 || lines[0][0] != "ASTRO_CODEX_PLAN" || lines[0][1] != "1")
        return core::Result<CodexChangePlan>::failure(invalid("Codex plan must start with 'ASTRO_CODEX_PLAN 1'"));
    if (lines[1].size() != 2 || lines[1][0] != "SUMMARY" || lines[1][1].empty()
        || lines[1][1].size() > 4096 || !validPlanText(lines[1][1]))
        return core::Result<CodexChangePlan>::failure(invalid("Codex plan requires one bounded SUMMARY string"));

    CodexChangePlan plan;
    plan.summary = lines[1][1];
    std::unordered_set<std::string> ids;
    bool ended = false;
    for (std::size_t index = 2; index < lines.size(); ++index)
    {
        const auto& fields = lines[index];
        if (fields.size() == 1 && fields[0] == "END")
        {
            if (index + 1 != lines.size())
                return core::Result<CodexChangePlan>::failure(invalid("END must be the final non-empty plan record"));
            ended = true;
            break;
        }
        if (fields.size() < 6 || fields[0] != "STEP" || plan.steps.size() >= kMaxPlanSteps)
            return core::Result<CodexChangePlan>::failure(invalid("Codex plan contains an invalid STEP record or exceeds 256 steps"));
        std::uint32_t schemaVersion = 0;
        if (fields[1].empty() || fields[1].size() > 64 || !validPlanText(fields[1]) || !ids.insert(fields[1]).second
            || fields[2].empty() || fields[2].size() > 64 || !validPlanText(fields[2])
            || !parseInteger(fields[3], schemaVersion) || schemaVersion == 0
            || fields[4].empty() || fields[4].size() > 1024 || !validPlanText(fields[4]))
            return core::Result<CodexChangePlan>::failure(invalid("Codex plan step identity, version or intent is invalid"));
        auto payload = parsePayload(fields[2], fields);
        if (!payload) return core::Result<CodexChangePlan>::failure(payload.error());
        plan.steps.push_back({fields[1], fields[2], schemaVersion, fields[4], std::move(payload).value()});
    }
    if (!ended) return core::Result<CodexChangePlan>::failure(invalid("Codex plan is missing the final END record"));
    if (plan.steps.empty()) return core::Result<CodexChangePlan>::failure(invalid("Codex plan must contain at least one typed step"));
    return core::Result<CodexChangePlan>::success(std::move(plan));
}

core::Result<std::string> serializeCodexChangePlan(const CodexChangePlan& plan)
{
    if (plan.schemaVersion != 1 || plan.summary.empty() || plan.summary.size() > 4096
        || !validPlanText(plan.summary) || plan.steps.empty() || plan.steps.size() > kMaxPlanSteps)
        return core::Result<std::string>::failure(invalid("Codex plan metadata is outside supported version-1 limits"));
    std::string output = "ASTRO_CODEX_PLAN 1\nSUMMARY " + quote(plan.summary) + "\n";
    std::unordered_set<std::string> ids;
    for (const auto& step : plan.steps)
    {
        if (step.id.empty() || step.id.size() > 64 || !validPlanText(step.id) || !ids.insert(step.id).second
            || step.commandId.empty() || step.commandId.size() > 64 || !validPlanText(step.commandId)
            || step.commandSchemaVersion == 0 || step.intent.empty() || step.intent.size() > 1024
            || !validPlanText(step.intent))
            return core::Result<std::string>::failure(invalid("Codex plan step metadata is invalid"));
        auto line = serializePayload(step);
        if (!line) return line;
        output += line.value();
        output.push_back('\n');
        if (output.size() > kMaxPlanBytes)
            return core::Result<std::string>::failure(invalid("Serialized Codex plan exceeds the 1 MiB limit"));
    }
    output += "END\n";
    return core::Result<std::string>::success(std::move(output));
}
}
