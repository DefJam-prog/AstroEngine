#include "astro/ai/RuntimeFrameTestRunner.hpp"

#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stop_token>
#include <vector>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
}

int main()
{
    using namespace astro;
    scene::Scene authoringScene{991, "Runtime frame integration"};
    const auto created = authoringScene.createEntity("Mover");
    check(static_cast<bool>(created), "create runtime fixture entity");
    if (!created) return EXIT_FAILURE;
    const auto mover = created.value();

    ai::RuntimeFrameTestScenario scenario;
    scenario.id = "fixed-loop";
    scenario.timing = {0.1, 0.2, 2};
    scenario.frameDeltaSeconds = {0.05, 0.05, 0.2, 0.5};
    scenario.expectedFixedStepCount = 5;
    scenario.expectedSimulationTimeSeconds = 0.5;
    std::uint32_t callbackCount = 0;
    auto result = ai::runRuntimeFrameTest(authoringScene, scenario,
        [mover, &callbackCount](scene::Scene& runtimeScene, const double fixedDelta) {
            ++callbackCount;
            auto transform = runtimeScene.transform(mover)->value;
            transform.position.x += fixedDelta;
            return runtimeScene.setTransform(mover, transform);
        });
    check(result && result.value().passed, "run the bounded fixed-step sequence through RuntimeSession");
    check(result && result.value().fixedStepCount == 5 && callbackCount == 5,
        "report the actual callback and fixed-step counts");
    check(result && result.value().frames.size() == 4
            && result.value().frames[0].timing.fixedStepCount == 0
            && result.value().frames[1].timing.fixedStepCount == 1
            && result.value().frames[2].timing.fixedStepCount == 2
            && result.value().frames[3].timing.fixedStepCount == 2,
        "report per-frame fixed-step timing");
    check(result && std::abs(result.value().droppedTimeSeconds - 0.3) < 1.0e-12,
        "report frame clamp time discarded by TimeService");
    check(result && result.value().simulationTimeSeconds == 0.5,
        "report simulated time independently of wall-frame input");
    check(authoringScene.transform(mover)->value.position.x == 0.0,
        "keep authored Scene unchanged while the RuntimeSession copy mutates");
    std::uint32_t loggedSteps = 0;
    auto loggedRun = ai::runRuntimeFrameTestWithLogger(authoringScene, scenario,
        [&loggedSteps](scene::Scene&, const double, core::Logger& logger) {
            ++loggedSteps;
            logger.debug("filtered detail");
            logger.info("Шаг симуляции завершён");
            logger.warning("sample warning");
            return core::Result<void>::success();
        }, core::LogLevel::Info);
    check(loggedRun && loggedRun.value().passed && loggedSteps == 5,
        "run host gameplay steps with the per-test engine logger");
    check(loggedRun && std::find(loggedRun.value().log.begin(), loggedRun.value().log.end(),
            "[info] Шаг симуляции завершён") != loggedRun.value().log.end()
        && std::find(loggedRun.value().log.begin(), loggedRun.value().log.end(),
            "[warning] sample warning") != loggedRun.value().log.end()
        && std::find(loggedRun.value().log.begin(), loggedRun.value().log.end(),
            "[debug] filtered detail") == loggedRun.value().log.end(),
        "capture UTF-8 runtime messages at the configured severity threshold");
    auto boundedLogs = ai::runRuntimeFrameTestWithLogger(authoringScene, scenario,
        [](scene::Scene&, const double, core::Logger& logger) {
            for (std::size_t index = 0; index < ai::maxRuntimeTestLogEntries + 100; ++index)
                logger.info("bounded diagnostic line");
            return core::Result<void>::success();
        });
    check(boundedLogs && std::any_of(boundedLogs.value().log.begin(), boundedLogs.value().log.end(),
            [](const std::string& line) { return line.find("Runtime log capture truncated") != std::string::npos; })
        && boundedLogs.value().log.size() <= ai::maxRuntimeTestLogEntries + 2,
        "bound captured runtime log entries and emit a truncation diagnostic");
    auto byteBoundedLogs = ai::runRuntimeFrameTestWithLogger(authoringScene, scenario,
        [](scene::Scene&, const double, core::Logger& logger) {
            const std::string longLine(ai::maxRuntimeTestLogEntryBytes, 'x');
            for (int index = 0; index < 32; ++index) logger.info(longLine);
            return core::Result<void>::success();
        });
    check(byteBoundedLogs && std::any_of(byteBoundedLogs.value().log.begin(), byteBoundedLogs.value().log.end(),
            [](const std::string& line) { return line.find("Runtime log capture truncated") != std::string::npos; })
        && std::count_if(byteBoundedLogs.value().log.begin(), byteBoundedLogs.value().log.end(),
            [](const std::string& line) { return line.starts_with("[info]"); }) < 32,
        "bound captured runtime log bytes independently of entry count");
    auto mismatch = scenario;
    mismatch.expectedFixedStepCount = 6;
    auto mismatchResult = ai::runRuntimeFrameTest(authoringScene, mismatch,
        [](scene::Scene&, double) { return core::Result<void>::success(); });
    check(mismatchResult && !mismatchResult.value().passed && !mismatchResult.value().log.empty(),
        "return a diagnostic report when measured expectations do not match");

    auto invalidId = scenario;
    invalidId.id = "../escape";
    check(!ai::runRuntimeFrameTest(authoringScene, invalidId,
        [](scene::Scene&, double) { return core::Result<void>::success(); }),
        "reject unsafe scenario identifiers");
    auto invalidDelta = scenario;
    invalidDelta.frameDeltaSeconds[0] = std::numeric_limits<double>::quiet_NaN();
    check(!ai::runRuntimeFrameTest(authoringScene, invalidDelta,
        [](scene::Scene&, double) { return core::Result<void>::success(); }),
        "reject non-finite frame deltas before starting RuntimeSession");
    auto tooManyFrames = scenario;
    tooManyFrames.frameDeltaSeconds.assign(ai::maxRuntimeTestFrames + 1, 0.0);
    check(!ai::runRuntimeFrameTest(authoringScene, tooManyFrames,
        [](scene::Scene&, double) { return core::Result<void>::success(); }),
        "reject frame lists above the documented budget");

    std::stop_source alreadyCancelled;
    alreadyCancelled.request_stop();
    check(!ai::runRuntimeFrameTest(authoringScene, scenario,
        [](scene::Scene&, double) { return core::Result<void>::success(); }, alreadyCancelled.get_token()),
        "cancel before allocating a RuntimeSession copy");

    std::stop_source cancelDuringStep;
    auto cancelledResult = ai::runRuntimeFrameTest(authoringScene, scenario,
        [&cancelDuringStep](scene::Scene&, double) {
            cancelDuringStep.request_stop();
            return core::Result<void>::success();
        }, cancelDuringStep.get_token());
    check(!cancelledResult && cancelledResult.error().code == core::ErrorCode::Cancelled,
        "observe cooperative cancellation immediately after a callback requests stop");

    auto failingResult = ai::runRuntimeFrameTest(authoringScene, scenario,
        [](scene::Scene&, double) -> core::Result<void> {
            return core::Result<void>::failure({core::ErrorCode::ValidationError, "game assertion failed"});
        });
    check(!failingResult && failingResult.error().code == core::ErrorCode::ValidationError,
        "propagate real host runtime callback failures as diagnostics");

    runtime::InputMapping mapping;
    const runtime::InputControl moveControl{runtime::InputDevice::KeyboardKey, 26};
    check(static_cast<bool>(mapping.bind("move.forward", {moveControl, 1.0f, 0.0f})),
        "bind a host-owned input action before deterministic replay");
    ai::RuntimeInputTestScenario inputScenario;
    inputScenario.id = "move-replay";
    inputScenario.timing = {0.1, 0.2, 2};
    inputScenario.frames = {
        {{{moveControl, ai::RuntimeInputSampleKind::Digital, 1.0f}}},
        {{{moveControl, ai::RuntimeInputSampleKind::Digital, 1.0f}}},
        {{{moveControl, ai::RuntimeInputSampleKind::Digital, 0.0f}}}};
    inputScenario.frames[0].expectations.push_back({"move.forward", {1.0f, true, true, false}});
    inputScenario.frames[1].expectations.push_back({"move.forward", {1.0f, true, false, false}});
    inputScenario.frames[2].expectations.push_back({"move.forward", {0.0f, false, false, true}});
    inputScenario.expectedFixedStepCount = 3;
    inputScenario.expectedSimulationTimeSeconds = 0.3;
    std::vector<runtime::InputActionState> observedInput;
    auto inputResult = ai::runRuntimeInputTest(authoringScene, inputScenario, mapping,
        [mover, &observedInput](scene::Scene& runtimeScene, const double fixedDelta,
            const runtime::InputMapping& currentInput) {
            const auto state = currentInput.state("move.forward");
            observedInput.push_back(state);
            auto transform = runtimeScene.transform(mover)->value;
            transform.position.x += static_cast<double>(state.value) * fixedDelta;
            return runtimeScene.setTransform(mover, transform);
        });
    check(inputResult && inputResult.value().passed && inputResult.value().fixedStepCount == 3,
        "replay normalized input through exactly one RuntimeSession fixed step per input frame");
    check(observedInput.size() == 3 && observedInput[0].pressed && observedInput[0].down
            && observedInput[1].down && !observedInput[1].pressed
            && observedInput[2].released && !observedInput[2].down,
        "deliver deterministic pressed, held, and released action states to runtime logic");
    check(inputResult && inputResult.value().frames.size() == 3
            && inputResult.value().frames[0].actions.size() == 1
            && inputResult.value().frames[0].actions[0].state.pressed,
        "include normalized action states in replay evidence");
    check(inputResult && inputResult.value().log.size() >= 4
            && inputResult.value().log[0].find("Frame 0 action move.forward value=1.000000 state=pressed") != std::string::npos
            && inputResult.value().log[1].find("Frame 1 action move.forward value=1.000000 state=held") != std::string::npos
            && inputResult.value().log[2].find("Frame 2 action move.forward value=0.000000 state=released") != std::string::npos,
        "record bounded pressed, held, and released InputMapping events in test evidence");
    check(authoringScene.transform(mover)->value.position.x == 0.0,
        "keep authored Scene unchanged during input replay");
    auto incorrectExpectation = inputScenario;
    incorrectExpectation.frames[0].expectations[0].expected.pressed = false;
    auto failedAssertion = ai::runRuntimeInputTest(authoringScene, incorrectExpectation, mapping,
        [](scene::Scene&, double, const runtime::InputMapping&) { return core::Result<void>::success(); });
    check(failedAssertion && !failedAssertion.value().passed && !failedAssertion.value().log.empty(),
        "return a failed test report when a runtime action assertion does not match");
    auto boundedScenario = inputScenario;
    boundedScenario.id = "bounded-trace";
    boundedScenario.expectedSimulationTimeSeconds.reset();
    boundedScenario.expectedFixedStepCount = 4096;
    boundedScenario.frames.clear();
    boundedScenario.frames.reserve(4096);
    for (std::size_t frame = 0; frame < 4096; ++frame)
        boundedScenario.frames.push_back({{{moveControl, ai::RuntimeInputSampleKind::Digital,
            frame % 2 == 0 ? 1.0f : 0.0f}}});
    auto boundedTrace = ai::runRuntimeInputTest(authoringScene, std::move(boundedScenario), mapping,
        [](scene::Scene&, double, const runtime::InputMapping&) { return core::Result<void>::success(); });
    check(boundedTrace && boundedTrace.value().log.size() == ai::maxRuntimeTestLogEntries
            && boundedTrace.value().log.back().find("Runtime input log capture truncated") != std::string::npos,
        "bound action trace count and report how many entries were omitted");

    auto invalidInput = inputScenario;
    invalidInput.frames[0].samples[0].value = 0.5f;
    check(!ai::runRuntimeInputTest(authoringScene, invalidInput, mapping,
        [](scene::Scene&, double, const runtime::InputMapping&) { return core::Result<void>::success(); }),
        "reject non-binary digital input samples");
    auto unmapped = inputScenario;
    unmapped.frames[0].samples[0].control = {runtime::InputDevice::KeyboardKey, 0};
    check(!ai::runRuntimeInputTest(authoringScene, unmapped, mapping,
        [](scene::Scene&, double, const runtime::InputMapping&) { return core::Result<void>::success(); }),
        "reject invalid physical controls through the production InputMapping validation");
    std::stop_source inputCancelled;
    inputCancelled.request_stop();
    check(!ai::runRuntimeInputTest(authoringScene, inputScenario, mapping,
        [](scene::Scene&, double, const runtime::InputMapping&) { return core::Result<void>::success(); },
        inputCancelled.get_token()), "observe cancellation before starting input replay");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Runtime frame test runner integration checks passed\n";
    return EXIT_SUCCESS;
}
