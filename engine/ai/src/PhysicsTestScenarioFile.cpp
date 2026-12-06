#include "astro/ai/PhysicsTestScenarioFile.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

namespace astro::ai
{
namespace
{
core::Error scenarioError(const core::ErrorCode code, std::string message)
{
    return {code, std::move(message)};
}

bool validId(const std::string_view id)
{
    if (id.empty() || id.size() > maxPuzzleGameTestIdBytes) return false;
    return std::all_of(id.begin(), id.end(), [](const unsigned char value) {
        return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
            || (value >= '0' && value <= '9') || value == '-' || value == '_';
    });
}

bool containedBy(const std::filesystem::path& path, const std::filesystem::path& root)
{
    const auto relative = path.lexically_relative(root);
    if (relative.empty() || relative.is_absolute()) return false;
    const auto first = relative.begin();
    return first != relative.end() && *first != std::filesystem::path("..")
        && relative != std::filesystem::path(".");
}

template <typename Integer>
bool parseUnsigned(const std::string_view text, Integer& value)
{
    static_assert(std::is_unsigned_v<Integer>);
    if (text.empty()) return false;
    std::uint64_t parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed, 10);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()
        || parsed > static_cast<std::uint64_t>(std::numeric_limits<Integer>::max())) return false;
    value = static_cast<Integer>(parsed);
    return true;
}

bool parseReal(const std::string_view text, double& value)
{
    if (text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value,
        std::chars_format::general);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size() && std::isfinite(value);
}

bool nextToken(std::istringstream& line, std::string& value)
{
    line >> std::ws;
    return static_cast<bool>(line >> value);
}

bool lineFinished(std::istringstream& line)
{
    line >> std::ws;
    return line.eof();
}

bool parseFlag(const std::string_view value, bool& result)
{
    if (value == "0") { result = false; return true; }
    if (value == "1") { result = true; return true; }
    return false;
}

bool validScenario(const PhysicsGameTestScenario& scenario, const scene::Scene& authoringScene,
    std::string& diagnostic)
{
    if (!validId(scenario.id)) diagnostic = "Physics scenario ID is invalid";
    else if (scenario.bodies.empty() || scenario.bodies.size() > maxPhysicsGameTestBodies)
        diagnostic = "Physics scenario must contain 1-32 bodies";
    else if (scenario.fixedSteps == 0 || scenario.fixedSteps > maxPhysicsGameTestSteps)
        diagnostic = "Physics scenario must contain 1-120 fixed steps";
    else if (!std::isfinite(scenario.fixedDeltaSeconds) || scenario.fixedDeltaSeconds <= 0.0
        || scenario.fixedDeltaSeconds > 0.25)
        diagnostic = "Physics fixed delta must be finite and in (0, 0.25] seconds";
    else if (!std::isfinite(scenario.gravity.x) || !std::isfinite(scenario.gravity.y)
        || std::abs(scenario.gravity.x) > 1.0e6 || std::abs(scenario.gravity.y) > 1.0e6)
        diagnostic = "Physics gravity must be finite and within supported bounds";
    else if (scenario.expectedEvents.size() > maxPhysicsTestScenarioEvents)
        diagnostic = "Physics scenario exceeds the 4096-event expectation limit";
    else if (scenario.expectedPositions.size() > scenario.bodies.size())
        diagnostic = "Physics scenario has more position expectations than bodies";
    else
    {
        std::set<scene::EntityId> bodyIds;
        for (const auto& setup : scenario.bodies)
        {
            const auto& body = setup.body;
            const auto& collider = setup.collider;
            if (!setup.entity || !bodyIds.insert(setup.entity).second
                || !authoringScene.transform(setup.entity))
                diagnostic = "Physics scenario bodies must reference distinct active-scene entities with Transform";
            else if ((body.type != runtime::BodyType2D::Static && body.type != runtime::BodyType2D::Dynamic)
                || !std::isfinite(body.velocity.x) || !std::isfinite(body.velocity.y)
                || std::abs(body.velocity.x) > 1.0e6 || std::abs(body.velocity.y) > 1.0e6
                || !std::isfinite(body.gravityScale) || std::abs(body.gravityScale) > 100.0
                || (body.type == runtime::BodyType2D::Static && body.velocity != runtime::Vec2{}))
                diagnostic = "Physics scenario body configuration is invalid";
            else if (!std::isfinite(collider.halfExtents.x) || !std::isfinite(collider.halfExtents.y)
                || collider.halfExtents.x <= 0.0 || collider.halfExtents.y <= 0.0
                || collider.halfExtents.x > 1.0e6 || collider.halfExtents.y > 1.0e6)
                diagnostic = "Physics scenario box collider half-extents are invalid";
            if (!diagnostic.empty()) return false;
        }
        for (const auto& event : scenario.expectedEvents)
        {
            if (event.step >= scenario.fixedSteps || event.first == event.second
                || !bodyIds.contains(event.first) || !bodyIds.contains(event.second)
                || (event.kind != runtime::CollisionEventKind::Enter
                    && event.kind != runtime::CollisionEventKind::Stay
                    && event.kind != runtime::CollisionEventKind::Exit))
            {
                diagnostic = "Physics scenario collision expectation references an invalid step or body";
                return false;
            }
        }
        std::set<scene::EntityId> positionIds;
        for (const auto& position : scenario.expectedPositions)
        {
            if (!bodyIds.contains(position.entity) || !positionIds.insert(position.entity).second
                || !std::isfinite(position.x) || !std::isfinite(position.y)
                || !std::isfinite(position.tolerance) || position.tolerance < 0.0
                || position.tolerance > 1.0e6)
            {
                diagnostic = "Physics scenario final-position expectation is invalid";
                return false;
            }
        }
    }
    return diagnostic.empty();
}

core::Result<std::string> readBoundedFile(const std::filesystem::path& path)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > maxPhysicsTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Physics test file is unavailable or exceeds 64 KiB"));
    std::ifstream input(path, std::ios::binary);
    if (!input) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not open Physics test scenario file"));
    std::string text;
    text.reserve(static_cast<std::size_t>(size));
    char byte = 0;
    while (input.get(byte))
    {
        if (text.size() >= maxPhysicsTestScenarioFileBytes)
            return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
                "Physics test scenario grew beyond 64 KiB while reading"));
        text.push_back(byte);
    }
    if (!input.eof()) return core::Result<std::string>::failure(scenarioError(core::ErrorCode::IoError,
        "Could not read the complete Physics test scenario"));
    return core::Result<std::string>::success(std::move(text));
}

const char* bodyName(const runtime::BodyType2D type)
{
    return type == runtime::BodyType2D::Static ? "STATIC" : "DYNAMIC";
}

const char* eventName(const runtime::CollisionEventKind kind)
{
    switch (kind)
    {
    case runtime::CollisionEventKind::Enter: return "ENTER";
    case runtime::CollisionEventKind::Stay: return "STAY";
    case runtime::CollisionEventKind::Exit: return "EXIT";
    }
    return "";
}
}

core::Result<PhysicsGameTestScenario> parsePhysicsGameTestScenario(const std::string_view text,
    std::string scenarioId, const scene::Scene& authoringScene)
{
    auto failure = [](const core::ErrorCode code, std::string message) {
        return core::Result<PhysicsGameTestScenario>::failure(scenarioError(code, std::move(message)));
    };
    if (!validId(scenarioId)) return failure(core::ErrorCode::ValidationError,
        "Physics scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'");
    if (text.empty() || text.size() > maxPhysicsTestScenarioFileBytes)
        return failure(core::ErrorCode::ValidationError, "Physics scenario text is empty or exceeds 64 KiB");
    for (const unsigned char byte : text)
        if (byte > 0x7f || (byte < 0x20 && byte != '\r' && byte != '\n' && byte != '\t'))
            return failure(core::ErrorCode::ParseError, "Physics scenario format accepts ASCII text and line whitespace only");

    PhysicsGameTestScenario scenario;
    scenario.id = std::move(scenarioId);
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string lineText;
    std::size_t lineNumber = 0;
    bool headerSeen = false, sceneSeen = false, gravitySeen = false;
    bool stepsSeen = false, deltaSeen = false, endSeen = false;
    bool eventsStarted = false, positionsStarted = false;
    std::uint64_t sceneId = 0;
    std::set<scene::EntityId> bodyIds;
    std::set<scene::EntityId> positionIds;

    while (std::getline(input, lineText))
    {
        ++lineNumber;
        std::istringstream line(lineText);
        line.imbue(std::locale::classic());
        std::string directive;
        if (!nextToken(line, directive)) continue;
        if (endSeen)
            return failure(core::ErrorCode::ParseError,
                "Data appears after END at line " + std::to_string(lineNumber));
        if (!headerSeen)
        {
            std::string version;
            if (directive != "ASTRO_PHYSICS_TEST" || !nextToken(line, version)
                || version != "1" || !lineFinished(line))
                return failure(core::ErrorCode::VersionMismatch, "Expected ASTRO_PHYSICS_TEST 1 header");
            headerSeen = true;
            continue;
        }
        if (directive == "SCENE")
        {
            if (sceneSeen || gravitySeen) return failure(core::ErrorCode::ParseError, "SCENE must appear once before physics settings");
            std::string value;
            if (!nextToken(line, value) || !parseUnsigned(value, sceneId) || !lineFinished(line))
                return failure(core::ErrorCode::ParseError, "SCENE requires one unsigned SceneId");
            if (sceneId != authoringScene.id())
                return failure(core::ErrorCode::ValidationError, "Physics scenario SceneId does not match the active scene");
            sceneSeen = true;
        }
        else if (directive == "GRAVITY")
        {
            std::array<std::string, 2> values;
            if (!sceneSeen || gravitySeen || !nextToken(line, values[0]) || !nextToken(line, values[1])
                || !lineFinished(line) || !parseReal(values[0], scenario.gravity.x)
                || !parseReal(values[1], scenario.gravity.y))
                return failure(core::ErrorCode::ParseError, "GRAVITY requires two finite decimal values after SCENE");
            gravitySeen = true;
        }
        else if (directive == "FIXED_STEPS")
        {
            std::string value;
            if (!gravitySeen || stepsSeen || !nextToken(line, value)
                || !parseUnsigned(value, scenario.fixedSteps) || !lineFinished(line))
                return failure(core::ErrorCode::ParseError, "FIXED_STEPS requires one unsigned integer after GRAVITY");
            stepsSeen = true;
        }
        else if (directive == "FIXED_DELTA")
        {
            std::string value;
            if (!stepsSeen || deltaSeen || !nextToken(line, value)
                || !parseReal(value, scenario.fixedDeltaSeconds) || !lineFinished(line))
                return failure(core::ErrorCode::ParseError, "FIXED_DELTA requires one finite decimal after FIXED_STEPS");
            deltaSeen = true;
        }
        else if (directive == "BODY")
        {
            if (!deltaSeen || eventsStarted || positionsStarted || scenario.bodies.size() >= maxPhysicsGameTestBodies)
                return failure(core::ErrorCode::ValidationError, "BODY is misplaced or exceeds the 32-body limit");
            std::array<std::string, 9> values;
            for (auto& value : values)
                if (!nextToken(line, value)) return failure(core::ErrorCode::ParseError, "BODY requires nine values");
            if (!lineFinished(line)) return failure(core::ErrorCode::ParseError, "BODY has extra fields");
            scene::EntityId entity = 0;
            PhysicsBodyTestSetup setup;
            if (!parseUnsigned(values[0], entity)) return failure(core::ErrorCode::ParseError, "BODY entity ID is invalid");
            setup.entity = entity;
            if (values[1] == "STATIC") setup.body.type = runtime::BodyType2D::Static;
            else if (values[1] == "DYNAMIC") setup.body.type = runtime::BodyType2D::Dynamic;
            else return failure(core::ErrorCode::ParseError, "BODY type must be STATIC or DYNAMIC");
            if (!parseReal(values[2], setup.body.velocity.x) || !parseReal(values[3], setup.body.velocity.y)
                || !parseReal(values[4], setup.body.gravityScale)
                || !parseReal(values[5], setup.collider.halfExtents.x)
                || !parseReal(values[6], setup.collider.halfExtents.y)
                || !parseFlag(values[7], setup.collider.trigger)
                || !parseFlag(values[8], setup.collider.enabled))
                return failure(core::ErrorCode::ParseError, "BODY numeric or boolean fields are invalid");
            if (!bodyIds.insert(entity).second) return failure(core::ErrorCode::ValidationError, "BODY entity ID is duplicated");
            if (!authoringScene.transform(entity)) return failure(core::ErrorCode::NotFound,
                "BODY entity is absent from the active scene or has no Transform");
            scenario.bodies.push_back(setup);
        }
        else if (directive == "EVENT")
        {
            if (!deltaSeen || positionsStarted || scenario.expectedEvents.size() >= maxPhysicsTestScenarioEvents)
                return failure(core::ErrorCode::ValidationError, "EVENT is misplaced or exceeds the 4096-event limit");
            eventsStarted = true;
            std::array<std::string, 5> values;
            for (auto& value : values)
                if (!nextToken(line, value)) return failure(core::ErrorCode::ParseError, "EVENT requires five values");
            if (!lineFinished(line)) return failure(core::ErrorCode::ParseError, "EVENT has extra fields");
            PhysicsGameTestEvent event;
            if (!parseUnsigned(values[0], event.step))
                return failure(core::ErrorCode::ParseError, "EVENT step is invalid");
            if (values[1] == "ENTER") event.kind = runtime::CollisionEventKind::Enter;
            else if (values[1] == "STAY") event.kind = runtime::CollisionEventKind::Stay;
            else if (values[1] == "EXIT") event.kind = runtime::CollisionEventKind::Exit;
            else return failure(core::ErrorCode::ParseError, "EVENT kind must be ENTER, STAY or EXIT");
            if (!parseUnsigned(values[2], event.first) || !parseUnsigned(values[3], event.second)
                || !parseFlag(values[4], event.trigger))
                return failure(core::ErrorCode::ParseError, "EVENT IDs or trigger flag are invalid");
            scenario.expectedEvents.push_back(event);
        }
        else if (directive == "POSITION")
        {
            if (!deltaSeen || scenario.expectedPositions.size() >= maxPhysicsGameTestBodies)
                return failure(core::ErrorCode::ValidationError, "POSITION is misplaced or exceeds the body limit");
            positionsStarted = true;
            std::array<std::string, 4> values;
            for (auto& value : values)
                if (!nextToken(line, value)) return failure(core::ErrorCode::ParseError, "POSITION requires four values");
            if (!lineFinished(line)) return failure(core::ErrorCode::ParseError, "POSITION has extra fields");
            PhysicsPositionExpectation position;
            if (!parseUnsigned(values[0], position.entity) || !parseReal(values[1], position.x)
                || !parseReal(values[2], position.y) || !parseReal(values[3], position.tolerance))
                return failure(core::ErrorCode::ParseError, "POSITION numeric fields are invalid");
            if (!positionIds.insert(position.entity).second)
                return failure(core::ErrorCode::ValidationError, "POSITION entity is duplicated");
            scenario.expectedPositions.push_back(position);
        }
        else if (directive == "END")
        {
            if (!sceneSeen || !gravitySeen || !stepsSeen || !deltaSeen || scenario.bodies.empty()
                || !lineFinished(line))
                return failure(core::ErrorCode::ParseError,
                    "END requires Scene, gravity, timing and at least one body, with no extra fields");
            endSeen = true;
        }
        else return failure(core::ErrorCode::ParseError,
            "Unknown Physics test directive at line " + std::to_string(lineNumber));
    }
    if (!headerSeen || !sceneSeen || !gravitySeen || !stepsSeen || !deltaSeen || !endSeen)
        return failure(core::ErrorCode::ParseError, "Physics test scenario is missing required directives or END");

    std::string diagnostic;
    if (!validScenario(scenario, authoringScene, diagnostic))
        return failure(core::ErrorCode::ValidationError, std::move(diagnostic));
    return core::Result<PhysicsGameTestScenario>::success(std::move(scenario));
}

core::Result<PhysicsGameTestScenario> readPhysicsGameTestScenario(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene)
{
    if (!validId(scenarioId)) return core::Result<PhysicsGameTestScenario>::failure(scenarioError(
        core::ErrorCode::ValidationError, "Physics scenario ID must contain 1-64 ASCII letters, digits, '-' or '_'"));
    std::error_code error;
    const auto root = std::filesystem::canonical(projectRoot, error);
    if (error || !std::filesystem::is_directory(root))
        return core::Result<PhysicsGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Physics test project root does not exist"));
    const auto testsDirectory = std::filesystem::canonical(root / "Tests" / "AI", error);
    if (error || !containedBy(testsDirectory, root))
        return core::Result<PhysicsGameTestScenario>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Physics test directory must resolve beneath the project root"));
    const auto file = std::filesystem::canonical(testsDirectory / (scenarioId + ".astro-physics-test"), error);
    if (error || !containedBy(file, testsDirectory) || !std::filesystem::is_regular_file(file))
        return core::Result<PhysicsGameTestScenario>::failure(scenarioError(core::ErrorCode::NotFound,
            "Physics test scenario was not found inside Tests/AI"));
    auto text = readBoundedFile(file);
    if (!text) return core::Result<PhysicsGameTestScenario>::failure(text.error());
    return parsePhysicsGameTestScenario(text.value(), std::move(scenarioId), authoringScene);
}

core::Result<std::string> serializePhysicsGameTestScenario(const PhysicsGameTestScenario& scenario,
    const scene::Scene& authoringScene)
{
    std::string diagnostic;
    if (!validScenario(scenario, authoringScene, diagnostic))
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            std::move(diagnostic)));
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10)
        << "ASTRO_PHYSICS_TEST 1\nSCENE " << authoringScene.id()
        << "\nGRAVITY " << scenario.gravity.x << ' ' << scenario.gravity.y
        << "\nFIXED_STEPS " << scenario.fixedSteps
        << "\nFIXED_DELTA " << scenario.fixedDeltaSeconds << '\n';
    for (const auto& setup : scenario.bodies)
        output << "BODY " << setup.entity << ' ' << bodyName(setup.body.type) << ' '
            << setup.body.velocity.x << ' ' << setup.body.velocity.y << ' ' << setup.body.gravityScale << ' '
            << setup.collider.halfExtents.x << ' ' << setup.collider.halfExtents.y << ' '
            << (setup.collider.trigger ? 1 : 0) << ' ' << (setup.collider.enabled ? 1 : 0) << '\n';
    for (const auto& event : scenario.expectedEvents)
        output << "EVENT " << event.step << ' ' << eventName(event.kind) << ' '
            << event.first << ' ' << event.second << ' ' << (event.trigger ? 1 : 0) << '\n';
    for (const auto& position : scenario.expectedPositions)
        output << "POSITION " << position.entity << ' ' << position.x << ' ' << position.y
            << ' ' << position.tolerance << '\n';
    output << "END\n";
    const auto text = output.str();
    if (text.size() > maxPhysicsTestScenarioFileBytes)
        return core::Result<std::string>::failure(scenarioError(core::ErrorCode::ValidationError,
            "Serialized Physics test scenario exceeds 64 KiB"));
    return core::Result<std::string>::success(text);
}

core::Result<PhysicsGameTestReport> runPhysicsGameTestScenarioFromProject(
    const std::filesystem::path& projectRoot, std::string scenarioId,
    const scene::Scene& authoringScene, const std::stop_token cancellation)
{
    if (cancellation.stop_requested()) return core::Result<PhysicsGameTestReport>::failure(
        {core::ErrorCode::Cancelled, "Physics test run was cancelled"});
    auto scenario = readPhysicsGameTestScenario(projectRoot, std::move(scenarioId), authoringScene);
    if (!scenario) return core::Result<PhysicsGameTestReport>::failure(scenario.error());
    return runPhysicsGameTest(scenario.value(), authoringScene, cancellation);
}
}
