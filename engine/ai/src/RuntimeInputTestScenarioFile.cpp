#include "astro/ai/RuntimeInputTestScenarioFile.hpp"

#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <system_error>

namespace astro::ai
{
namespace
{
using Device = runtime::InputDevice;

core::Error parseError(const core::ErrorCode code, const char* message)
{
    return {code, message};
}

bool validId(const std::string_view id)
{
    if (id.empty() || id.size() > 64) return false;
    for (const unsigned char value : id)
        if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
            || (value >= '0' && value <= '9') || value == '-' || value == '_')) return false;
    return true;
}

bool containedBy(const std::filesystem::path& path, const std::filesystem::path& root)
{
    const auto relative = path.lexically_relative(root);
    if (relative.empty() || relative.is_absolute() || relative == ".") return false;
    const auto first = relative.begin();
    return first != relative.end() && *first != "..";
}

bool parseDevice(const std::string& value, Device& device)
{
    if (value == "KEY") device = Device::KeyboardKey;
    else if (value == "MOUSE_BUTTON") device = Device::MouseButton;
    else if (value == "MOUSE_DELTA") device = Device::MouseDelta;
    else if (value == "MOUSE_WHEEL") device = Device::MouseWheel;
    else if (value == "GAMEPAD_BUTTON") device = Device::GamepadButton;
    else if (value == "GAMEPAD_AXIS") device = Device::GamepadAxis;
    else return false;
    return true;
}

const char* deviceName(const Device device)
{
    switch (device)
    {
    case Device::KeyboardKey: return "KEY";
    case Device::MouseButton: return "MOUSE_BUTTON";
    case Device::MouseDelta: return "MOUSE_DELTA";
    case Device::MouseWheel: return "MOUSE_WHEEL";
    case Device::GamepadButton: return "GAMEPAD_BUTTON";
    case Device::GamepadAxis: return "GAMEPAD_AXIS";
    }
    return "INVALID";
}

RuntimeInputSampleKind sampleKind(const Device device)
{
    if (device == Device::KeyboardKey || device == Device::MouseButton || device == Device::GamepadButton)
        return RuntimeInputSampleKind::Digital;
    if (device == Device::GamepadAxis) return RuntimeInputSampleKind::Axis;
    return RuntimeInputSampleKind::Transient;
}

template <typename T>
bool parseInteger(const std::string& token, T& result)
{
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), result, 10);
    return !token.empty() && parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
}

bool readFloat(std::istringstream& line, float& value)
{
    return static_cast<bool>(line >> value) && std::isfinite(value);
}

bool readDouble(std::istringstream& line, double& value)
{
    return static_cast<bool>(line >> value) && std::isfinite(value);
}

bool finished(std::istringstream& line)
{
    line >> std::ws;
    return line.eof();
}

core::Result<std::string> readBounded(const std::filesystem::path& path)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > maxRuntimeInputTestFileBytes)
        return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input test file is empty, unavailable, or exceeds 64 KiB"));
    std::ifstream input(path, std::ios::binary);
    if (!input) return core::Result<std::string>::failure(parseError(core::ErrorCode::IoError,
        "Could not open runtime input test file"));
    std::string contents;
    contents.reserve(static_cast<std::size_t>(size));
    char byte = 0;
    while (input.get(byte))
    {
        if (contents.size() >= maxRuntimeInputTestFileBytes)
            return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
                "Runtime input test file grew beyond 64 KiB while reading"));
        contents.push_back(byte);
    }
    if (!input.eof()) return core::Result<std::string>::failure(parseError(core::ErrorCode::IoError,
        "Could not read runtime input test file"));
    return core::Result<std::string>::success(std::move(contents));
}
}

core::Result<RuntimeInputTestFile> parseRuntimeInputTestFile(std::string_view text, std::string scenarioId)
{
    if (!validId(scenarioId))
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input test ID must contain 1-64 safe ASCII characters"));
    if (text.empty() || text.size() > maxRuntimeInputTestFileBytes)
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input test text is empty or exceeds 64 KiB"));
    for (const unsigned char byte : text)
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                "Runtime input test format accepts ASCII text and line whitespace only"));

    RuntimeInputTestFile result;
    result.scenario.id = scenarioId;
    runtime::InputMapping validationMapping;
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string textLine;
    bool headerSeen = false;
    bool idSeen = false;
    bool fixedDeltaSeen = false;
    bool inFrame = false;
    bool endSeen = false;
    std::set<std::string> bindingKeys;
    std::set<runtime::InputControl> frameControls;
    std::set<std::string> frameActions;
    std::size_t samples = 0;
    std::size_t expectations = 0;

    while (std::getline(input, textLine))
    {
        std::istringstream line(textLine);
        line.imbue(std::locale::classic());
        std::string token;
        if (!(line >> token)) continue;
        if (!headerSeen)
        {
            std::string version;
            if (token != "ASTRO_RUNTIME_INPUT_TEST" || !(line >> version) || version != "1" || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "Runtime input test must start with 'ASTRO_RUNTIME_INPUT_TEST 1'"));
            headerSeen = true;
            continue;
        }
        if (endSeen)
            return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                "Unexpected data after runtime input test END"));
        if (token == "ID")
        {
            std::string value;
            if (idSeen || inFrame || !(line >> value) || value != scenarioId || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input test ID must occur once and match the requested ID"));
            idSeen = true;
        }
        else if (token == "FIXED_DELTA")
        {
            double delta = 0.0;
            if (!idSeen || fixedDeltaSeen || inFrame || !readDouble(line, delta) || delta <= 0.0
                || delta > 0.25 || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "FIXED_DELTA must be finite, in (0, 0.25], and appear once before frames"));
            result.scenario.timing.fixedDeltaSeconds = delta;
            result.scenario.timing.maxFrameDeltaSeconds = delta;
            result.scenario.timing.maxCatchUpSteps = 1;
            fixedDeltaSeen = true;
        }
        else if (token == "BIND")
        {
            std::string action;
            std::string deviceToken;
            std::string codeToken;
            std::string deviceIdToken;
            Device device{};
            std::int32_t code = 0;
            std::int64_t deviceId = 0;
            runtime::InputBinding binding;
            if (!idSeen || inFrame || !result.scenario.frames.empty()
                || !(line >> std::quoted(action) >> deviceToken >> codeToken >> deviceIdToken)
                || !parseDevice(deviceToken, device) || !parseInteger(codeToken, code)
                || !parseInteger(deviceIdToken, deviceId) || !readFloat(line, binding.scale)
                || !readFloat(line, binding.deadzone) || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "Malformed BIND directive"));
            binding.control = {device, code, deviceId};
            const auto key = action + "\n" + deviceToken + "\n" + codeToken + "\n" + deviceIdToken;
            if (!bindingKeys.insert(key).second)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::AlreadyExists,
                    "Duplicate runtime input binding"));
            auto bound = validationMapping.bind(action, binding);
            if (!bound) return core::Result<RuntimeInputTestFile>::failure(bound.error());
            if (validationMapping.actions().size() > maxRuntimeTestActions
                || result.bindings.size() >= 256)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input test exceeds the 64-action or 256-binding budget"));
            result.bindings.push_back({std::move(action), binding});
        }
        else if (token == "FRAME")
        {
            if (!idSeen || !fixedDeltaSeen || inFrame || result.scenario.frames.size() >= maxRuntimeTestFrames
                || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "FRAME is misplaced or the frame budget is exceeded"));
            result.scenario.frames.emplace_back();
            frameControls.clear();
            frameActions.clear();
            inFrame = true;
        }
        else if (token == "SET")
        {
            std::string deviceToken;
            std::string codeToken;
            std::string deviceIdToken;
            Device device{};
            std::int32_t code = 0;
            std::int64_t deviceId = 0;
            float value = 0.0f;
            if (!inFrame || !(line >> deviceToken >> codeToken >> deviceIdToken)
                || !parseDevice(deviceToken, device) || !parseInteger(codeToken, code)
                || !parseInteger(deviceIdToken, deviceId) || !readFloat(line, value) || !finished(line)
                || ++samples > 16384)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "Malformed SET directive or sample budget exceeded"));
            auto& current = result.scenario.frames.back();
            if (current.samples.size() >= 256 || !frameControls.insert({device, code, deviceId}).second)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input frame exceeds 256 samples or repeats a physical control"));
            current.samples.push_back({{device, code, deviceId}, sampleKind(device), value});
        }
        else if (token == "EXPECT")
        {
            std::string action;
            int down = 0;
            int pressed = 0;
            int released = 0;
            RuntimeInputActionExpectation expected;
            if (!inFrame || !(line >> std::quoted(action)) || !readFloat(line, expected.expected.value)
                || !(line >> down >> pressed >> released) || (down != 0 && down != 1)
                || (pressed != 0 && pressed != 1) || (released != 0 && released != 1)
                || !readFloat(line, expected.valueTolerance) || !finished(line) || ++expectations > 16384
                || action.empty() || action.size() > 128 || std::abs(expected.expected.value) > 1.0f
                || expected.valueTolerance < 0.0f || expected.valueTolerance > 1.0f
                || !frameActions.insert(action).second)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "Malformed EXPECT directive or expectation budget exceeded"));
            expected.action = std::move(action);
            expected.expected.down = down != 0;
            expected.expected.pressed = pressed != 0;
            expected.expected.released = released != 0;
            auto& current = result.scenario.frames.back();
            if (current.expectations.size() >= 256)
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input frame exceeds 256 expectations"));
            current.expectations.push_back(std::move(expected));
        }
        else if (token == "END_FRAME")
        {
            if (!inFrame || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "END_FRAME without an open frame"));
            inFrame = false;
        }
        else if (token == "EXPECT_RUN")
        {
            std::string stepToken;
            std::uint64_t steps = 0;
            double time = 0.0;
            double tolerance = 0.0;
            if (!idSeen || inFrame || result.scenario.frames.empty() || result.scenario.expectedFixedStepCount
                || !(line >> stepToken) || !parseInteger(stepToken, steps) || !readDouble(line, time)
                || !readDouble(line, tolerance) || time < 0.0 || tolerance < 0.0 || tolerance > 1.0
                || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                    "Malformed or misplaced EXPECT_RUN directive"));
            result.scenario.expectedFixedStepCount = steps;
            result.scenario.expectedSimulationTimeSeconds = time;
            result.scenario.simulationTimeToleranceSeconds = tolerance;
        }
        else if (token == "END")
        {
            if (!idSeen || !fixedDeltaSeen || inFrame || result.scenario.frames.empty() || !finished(line))
                return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
                    "END requires a valid ID, fixed delta, and at least one complete frame"));
            endSeen = true;
        }
        else
            return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
                "Unknown runtime input test directive"));
    }

    if (!headerSeen || !idSeen || !fixedDeltaSeen || !endSeen)
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ParseError,
            "Runtime input test is incomplete"));
    return core::Result<RuntimeInputTestFile>::success(std::move(result));
}

core::Result<std::string> serializeRuntimeInputTestFile(const RuntimeInputTestFile& scenario)
{
    if (!validId(scenario.scenario.id))
        return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input test ID is invalid"));
    runtime::InputMapping mapping;
    for (const auto& entry : scenario.bindings)
    {
        auto bound = mapping.bind(entry.action, entry.binding);
        if (!bound) return core::Result<std::string>::failure(bound.error());
    }
    if (scenario.scenario.frames.empty() || scenario.scenario.frames.size() > maxRuntimeTestFrames
        || !std::isfinite(scenario.scenario.timing.fixedDeltaSeconds)
        || scenario.scenario.timing.fixedDeltaSeconds <= 0.0 || scenario.scenario.timing.fixedDeltaSeconds > 0.25)
        return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input scenario timing or frame count is invalid"));

    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "ASTRO_RUNTIME_INPUT_TEST 1\nID " << scenario.scenario.id << "\nFIXED_DELTA "
        << std::setprecision(17) << scenario.scenario.timing.fixedDeltaSeconds << '\n';
    for (const auto& entry : scenario.bindings)
        output << "BIND " << std::quoted(entry.action) << ' ' << deviceName(entry.binding.control.device) << ' '
            << entry.binding.control.code << ' ' << entry.binding.control.deviceId << ' '
            << std::setprecision(9) << entry.binding.scale << ' ' << entry.binding.deadzone << '\n';
    for (const auto& frame : scenario.scenario.frames)
    {
        if (frame.samples.size() > 256 || frame.expectations.size() > 256)
            return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
                "Runtime input frame exceeds sample or expectation budget"));
        output << "FRAME\n";
        for (const auto& sample : frame.samples)
        {
            if (!std::isfinite(sample.value))
                return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input sample must be finite"));
            if (sample.kind != sampleKind(sample.control.device))
                return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime input sample kind does not match its physical control"));
            output << "SET " << deviceName(sample.control.device) << ' ' << sample.control.code << ' '
                << sample.control.deviceId << ' ' << std::setprecision(9) << sample.value << '\n';
        }
        for (const auto& expected : frame.expectations)
        {
            if (!std::isfinite(expected.expected.value) || !std::isfinite(expected.valueTolerance))
                return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
                    "Runtime action expectation must be finite"));
            output << "EXPECT " << std::quoted(expected.action) << ' ' << std::setprecision(9)
                << expected.expected.value << ' ' << expected.expected.down << ' ' << expected.expected.pressed
                << ' ' << expected.expected.released << ' ' << expected.valueTolerance << '\n';
        }
        output << "END_FRAME\n";
    }
    if (scenario.scenario.expectedFixedStepCount && scenario.scenario.expectedSimulationTimeSeconds)
        output << "EXPECT_RUN " << *scenario.scenario.expectedFixedStepCount << ' '
            << std::setprecision(17) << *scenario.scenario.expectedSimulationTimeSeconds << ' '
            << scenario.scenario.simulationTimeToleranceSeconds << '\n';
    output << "END\n";
    const auto text = output.str();
    if (text.size() > maxRuntimeInputTestFileBytes)
        return core::Result<std::string>::failure(parseError(core::ErrorCode::ValidationError,
            "Serialized Runtime input test exceeds 64 KiB"));
    auto validated = parseRuntimeInputTestFile(text, scenario.scenario.id);
    if (!validated) return core::Result<std::string>::failure(validated.error());
    return core::Result<std::string>::success(text);
}

core::Result<RuntimeInputTestFile> readRuntimeInputTestFile(const std::filesystem::path& projectRoot,
    std::string scenarioId)
{
    if (!validId(scenarioId))
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::ValidationError,
            "Runtime input test ID must contain 1-64 safe ASCII characters"));
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root))
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::NotFound,
            "Runtime input test project root is not an existing directory"));
    const auto file = std::filesystem::canonical(root / "Tests" / "AI"
        / (scenarioId + ".astro-runtime-input-test"), error);
    if (error || !containedBy(file, root) || !std::filesystem::is_regular_file(file))
        return core::Result<RuntimeInputTestFile>::failure(parseError(core::ErrorCode::NotFound,
            "Runtime input test file is missing or resolves outside the project"));
    auto contents = readBounded(file);
    if (!contents) return core::Result<RuntimeInputTestFile>::failure(contents.error());
    return parseRuntimeInputTestFile(contents.value(), std::move(scenarioId));
}

core::Result<RuntimeInputTestReport> runRuntimeInputTestFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene, const std::stop_token cancellation)
{
    auto file = readRuntimeInputTestFile(projectRoot, std::move(scenarioId));
    if (!file) return core::Result<RuntimeInputTestReport>::failure(file.error());
    runtime::InputMapping mapping;
    for (const auto& binding : file.value().bindings)
    {
        auto result = mapping.bind(binding.action, binding.binding);
        if (!result) return core::Result<RuntimeInputTestReport>::failure(result.error());
    }
    return runRuntimeInputTest(authoringScene, std::move(file.value().scenario), std::move(mapping),
        [](scene::Scene&, double, const runtime::InputMapping&) {
            return core::Result<void>::success();
        }, cancellation);
}
}
