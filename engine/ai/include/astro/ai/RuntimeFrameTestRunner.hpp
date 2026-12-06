#pragma once

#include "astro/core/Result.hpp"
#include "astro/core/Logger.hpp"
#include "astro/core/TimeService.hpp"
#include "astro/runtime/InputMapping.hpp"
#include "astro/runtime/RuntimeSession.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace astro::ai
{
inline constexpr std::size_t maxRuntimeTestFrames = 4096;
inline constexpr std::size_t maxRuntimeTestActions = 64;
inline constexpr std::uint64_t maxRuntimeTestFixedSteps = 65536;
inline constexpr std::size_t maxRuntimeTestLogEntries = 1024;
inline constexpr std::size_t maxRuntimeTestLogBytes = 64 * 1024;
inline constexpr std::size_t maxRuntimeTestLogEntryBytes = 4096;

struct RuntimeFrameTestScenario final
{
    std::string id;
    core::TimeConfiguration timing{};
    std::vector<double> frameDeltaSeconds;
    std::optional<std::uint64_t> expectedFixedStepCount;
    std::optional<double> expectedSimulationTimeSeconds;
    double simulationTimeToleranceSeconds = 1.0e-9;
};

struct RuntimeFrameTestFrame final
{
    double inputDeltaSeconds = 0.0;
    core::FrameTiming timing{};
};

struct RuntimeFrameTestReport final
{
    std::string scenarioId;
    bool passed = false;
    std::uint64_t fixedStepCount = 0;
    double simulationTimeSeconds = 0.0;
    double droppedTimeSeconds = 0.0;
    std::vector<RuntimeFrameTestFrame> frames;
    std::vector<std::string> log;
};

enum class RuntimeInputSampleKind : std::uint8_t { Digital, Axis, Transient };

struct RuntimeInputSample final
{
    runtime::InputControl control;
    RuntimeInputSampleKind kind = RuntimeInputSampleKind::Digital;
    float value = 0.0f;
};

struct RuntimeInputActionExpectation final
{
    std::string action;
    runtime::InputActionState expected;
    float valueTolerance = 1.0e-5f;
};

struct RuntimeInputTestFrame final
{
    std::vector<RuntimeInputSample> samples;
    std::vector<RuntimeInputActionExpectation> expectations;
};

struct RuntimeInputActionSample final
{
    std::string action;
    runtime::InputActionState state;
};

struct RuntimeInputTestFrameResult final
{
    core::FrameTiming timing{};
    std::vector<RuntimeInputActionSample> actions;
};

struct RuntimeInputTestScenario final
{
    std::string id;
    core::TimeConfiguration timing{};
    std::vector<RuntimeInputTestFrame> frames;
    std::optional<std::uint64_t> expectedFixedStepCount;
    std::optional<double> expectedSimulationTimeSeconds;
    double simulationTimeToleranceSeconds = 1.0e-9;
};

struct RuntimeInputTestReport final
{
    std::string scenarioId;
    bool passed = false;
    std::uint64_t fixedStepCount = 0;
    double simulationTimeSeconds = 0.0;
    std::vector<RuntimeInputTestFrameResult> frames;
    std::vector<std::string> log;
};

using RuntimeInputFixedStep = std::function<core::Result<void>(scene::Scene&, double,
    const runtime::InputMapping&)>;
using RuntimeFrameFixedStepWithLogger = std::function<core::Result<void>(scene::Scene&, double,
    core::Logger&)>;

// Replays a bounded list of real-frame deltas through RuntimeSession. Game code
// remains a trusted host-supplied fixed-step callback; AI scenario data cannot
// contain scripts or arbitrary code. RuntimeSession owns an isolated Scene copy.
[[nodiscard]] core::Result<RuntimeFrameTestReport> runRuntimeFrameTest(
    const scene::Scene& authoringScene, const RuntimeFrameTestScenario& scenario,
    runtime::FixedStep fixedStep, std::stop_token cancellation = {});

// Variant for trusted host gameplay/test callbacks that need the engine Logger.
// Log messages are copied into the report under per-entry and per-run budgets.
// The logger is valid only for the duration of a callback invocation.
[[nodiscard]] core::Result<RuntimeFrameTestReport> runRuntimeFrameTestWithLogger(
    const scene::Scene& authoringScene, const RuntimeFrameTestScenario& scenario,
    RuntimeFrameFixedStepWithLogger fixedStep, core::LogLevel logThreshold = core::LogLevel::Info,
    std::stop_token cancellation = {});

// Replays one bounded normalized-input sample set per fixed simulation step.
// The mapping is supplied by the host; scenario data cannot add bindings or run code.
[[nodiscard]] core::Result<RuntimeInputTestReport> runRuntimeInputTest(
    const scene::Scene& authoringScene, RuntimeInputTestScenario scenario,
    runtime::InputMapping mapping, RuntimeInputFixedStep fixedStep,
    std::stop_token cancellation = {});
}
