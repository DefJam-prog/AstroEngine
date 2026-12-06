#include "astro/ai/PhysicsTestScenarioFile.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stop_token>
#include <string>
#include <system_error>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

class TestProject final
{
public:
    TestProject()
    {
        root_ = std::filesystem::temp_directory_path()
            / ("AstroEngine Physics scenario Ω "
                + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::error_code error;
        owned_ = std::filesystem::create_directory(root_, error) && !error;
    }
    ~TestProject()
    {
        if (owned_)
        {
            std::error_code ignored;
            std::filesystem::remove_all(root_, ignored);
        }
    }
    [[nodiscard]] bool valid() const noexcept { return owned_; }
    [[nodiscard]] const std::filesystem::path& root() const noexcept { return root_; }

private:
    std::filesystem::path root_;
    bool owned_ = false;
};

bool writeBytes(const std::filesystem::path& path, const std::string& bytes)
{
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(output);
}

std::string readBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

astro::ai::PhysicsGameTestScenario scenarioFor(const astro::scene::Scene& scene,
    const astro::scene::EntityId floor, const astro::scene::EntityId actor)
{
    astro::ai::PhysicsGameTestScenario scenario;
    scenario.id = "physics-smoke";
    scenario.gravity = {0.0, -10.0};
    scenario.fixedSteps = 3;
    scenario.fixedDeltaSeconds = 0.1;
    scenario.bodies = {
        {floor, {astro::runtime::BodyType2D::Static, {}, 0.0}, {{2.0, 0.5}, false, true}},
        {actor, {astro::runtime::BodyType2D::Dynamic, {}, 1.0}, {{0.5, 0.5}, false, true}}};
    scenario.expectedEvents = {
        {1, astro::runtime::CollisionEventKind::Enter, floor, actor, false},
        {2, astro::runtime::CollisionEventKind::Stay, floor, actor, false}};
    scenario.expectedPositions = {{actor, 0.0, 1.0, 0.001}};
    (void)scene;
    return scenario;
}
}

int main()
{
    using namespace astro;
    TestProject project;
    check(project.valid(), "create exclusive Unicode project directory");
    if (!project.valid()) return EXIT_FAILURE;

    scene::Scene authoringScene{451, "Physics scenario Ω"};
    const auto floor = authoringScene.createEntity("Floor");
    const auto actor = authoringScene.createEntity("Actor");
    check(floor && actor, "create scene entities for scenario bindings");
    if (!floor || !actor) return EXIT_FAILURE;
    auto actorTransform = authoringScene.transform(actor.value())->value;
    actorTransform.position.y = 1.1;
    check(static_cast<bool>(authoringScene.setTransform(actor.value(), actorTransform)),
        "position test actor above floor");
    const auto authoredActorPosition = authoringScene.transform(actor.value())->value.position;

    auto scenario = scenarioFor(authoringScene, floor.value(), actor.value());
    const auto serialized = ai::serializePhysicsGameTestScenario(scenario, authoringScene);
    check(static_cast<bool>(serialized), "serialize canonical bounded Physics scenario");
    if (!serialized) return EXIT_FAILURE;

    const auto testDirectory = project.root() / "Tests" / "AI";
    std::error_code error;
    std::filesystem::create_directories(testDirectory, error);
    check(!error, "create allowlisted Tests/AI directory");
    if (error) return EXIT_FAILURE;
    const auto scenarioPath = testDirectory / "physics-smoke.astro-physics-test";
    check(writeBytes(scenarioPath, serialized.value()), "write scenario only inside temporary project");

    const auto parsed = ai::parsePhysicsGameTestScenario(serialized.value(), "physics-smoke", authoringScene);
    check(parsed && parsed.value().bodies.size() == 2 && parsed.value().expectedEvents.size() == 2
        && parsed.value().expectedPositions.size() == 1 && parsed.value().fixedSteps == 3,
        "parse body settings, collision assertions and final-position tolerance");
    const auto canonicalAgain = parsed
        ? ai::serializePhysicsGameTestScenario(parsed.value(), authoringScene)
        : core::Result<std::string>::failure({core::ErrorCode::NotFound, "scenario did not parse"});
    check(canonicalAgain && canonicalAgain.value() == serialized.value(),
        "parse and serialize preserves canonical Physics scenario bytes");

    const auto loaded = ai::readPhysicsGameTestScenario(project.root(), "physics-smoke", authoringScene);
    check(loaded && loaded.value().id == scenario.id && loaded.value().bodies.size() == 2,
        "load scenario through the project-bounded reader");
    const auto report = ai::runPhysicsGameTestScenarioFromProject(project.root(), "physics-smoke", authoringScene);
    check(report && report.value().passed && report.value().deterministicReplayMatches
        && report.value().events == scenario.expectedEvents && report.value().finalPositions.contains(actor.value()),
        "execute the project scenario twice and verify expected events and final position");
    std::stop_source cancelledSource;
    cancelledSource.request_stop();
    const auto cancelled = ai::runPhysicsGameTestScenarioFromProject(project.root(),
        "physics-smoke", authoringScene, cancelledSource.get_token());
    check(!cancelled && cancelled.error().code == core::ErrorCode::Cancelled,
        "cancel project-bound scenario before loading or simulating it");
    check(authoringScene.transform(actor.value())->value.position == authoredActorPosition,
        "leave the authored Scene unchanged during both simulation replays");

    check(!ai::readPhysicsGameTestScenario(project.root(), "../physics-smoke", authoringScene),
        "reject path-like IDs before filesystem access");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 2\n", "bad-version", authoringScene),
        "reject unsupported scenario versions");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 1\nSCENE 999\n",
        "wrong-scene", authoringScene), "reject a scenario from a different SceneId");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 1\nSCENE 451\nGRAVITY 0 -10\n"
        "FIXED_STEPS 3\nFIXED_DELTA 0.1\nBODY 1 DYNAMIC 0 0 1 0 0.5 0 1\nEND\n",
        "zero-extents", authoringScene), "reject non-positive collider extents");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 1\nSCENE 451\nGRAVITY 0 -10\n"
        "FIXED_STEPS 2\nFIXED_DELTA 0.1\nBODY 1 STATIC 1 0 0 1 1 0 1\nEND\n",
        "static-velocity", authoringScene), "reject velocity on a static body");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 1\nSCENE 451\nGRAVITY 0 -10\n"
        "FIXED_STEPS 3\nFIXED_DELTA 0.1\nBODY 1 STATIC 0 0 0 1 1 0 1\n"
        "EVENT 3 ENTER 1 2 0\nEND\n", "event-step", authoringScene),
        "reject event expectations outside the fixed-step range or not bound to bodies");
    check(!ai::parsePhysicsGameTestScenario("ASTRO_PHYSICS_TEST 1\nSCENE 451\nGRAVITY 0 -10\n"
        "FIXED_STEPS 3\nFIXED_DELTA 0.1\nBODY 1 STATIC 0 0 0 1 1 0 1\nEND\nDATA\n",
        "trailing-data", authoringScene), "reject data after END");
    const std::string oversized(ai::maxPhysicsTestScenarioFileBytes + 1, ' ');
    check(!ai::parsePhysicsGameTestScenario(oversized, "oversized", authoringScene),
        "enforce the 64 KiB scenario bound");

    scene::Scene otherScene{452, "Other scene"};
    const auto otherFloor = otherScene.createEntity("Floor");
    const auto otherActor = otherScene.createEntity("Actor");
    check(otherFloor && otherActor && !ai::readPhysicsGameTestScenario(project.root(),
        "physics-smoke", otherScene), "reject loading the same scenario with another scene identity");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Physics scenario file integration checks passed\n";
    return EXIT_SUCCESS;
}
