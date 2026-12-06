#include "astro/ai/RuntimeFrameTestRunner.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>

namespace astro::ai
{
namespace
{
core::Result<void> cancelled()
{
    return core::Result<void>::failure({core::ErrorCode::Cancelled, "Runtime frame test was cancelled"});
}

core::Result<RuntimeFrameTestReport> validationFailure(const char* message)
{
    return core::Result<RuntimeFrameTestReport>::failure({core::ErrorCode::ValidationError, message});
}
}

core::Result<RuntimeFrameTestReport> runRuntimeFrameTest(const scene::Scene& authoringScene,
    const RuntimeFrameTestScenario& scenario, runtime::FixedStep fixedStep,
    const std::stop_token cancellation)
{
    if (!fixedStep) return validationFailure("Runtime frame test requires a host fixed-step callback");
    return runRuntimeFrameTestWithLogger(authoringScene, scenario,
        [fixedStep = std::move(fixedStep)](scene::Scene& runtimeScene, const double fixedDelta,
            core::Logger&) { return fixedStep(runtimeScene, fixedDelta); }, core::LogLevel::Off, cancellation);
}

core::Result<RuntimeFrameTestReport> runRuntimeFrameTestWithLogger(const scene::Scene& authoringScene,
    const RuntimeFrameTestScenario& scenario, RuntimeFrameFixedStepWithLogger fixedStep,
    const core::LogLevel logThreshold, const std::stop_token cancellation)
{
    if (scenario.id.empty() || scenario.id.size() > 64)
        return validationFailure("Runtime frame test ID must contain 1 to 64 bytes");
    for (const unsigned char character : scenario.id)
        if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
            || (character >= '0' && character <= '9') || character == '-' || character == '_'))
            return validationFailure("Runtime frame test ID contains an unsafe character");
    if (!fixedStep) return validationFailure("Runtime frame test requires a host fixed-step callback");
    if (scenario.frameDeltaSeconds.empty() || scenario.frameDeltaSeconds.size() > maxRuntimeTestFrames)
        return validationFailure("Runtime frame test must contain 1 to 4096 frames");
    if ((scenario.expectedSimulationTimeSeconds
            && (!std::isfinite(*scenario.expectedSimulationTimeSeconds) || *scenario.expectedSimulationTimeSeconds < 0.0))
        || !std::isfinite(scenario.simulationTimeToleranceSeconds)
        || scenario.simulationTimeToleranceSeconds < 0.0 || scenario.simulationTimeToleranceSeconds > 1.0)
        return validationFailure("Runtime frame test has an invalid simulation-time expectation or tolerance");
    if (scenario.expectedFixedStepCount && *scenario.expectedFixedStepCount > maxRuntimeTestFixedSteps)
        return validationFailure("Runtime frame test expected step count exceeds the 65536-step budget");
    for (const double delta : scenario.frameDeltaSeconds)
        if (!std::isfinite(delta) || delta < 0.0)
            return validationFailure("Runtime frame deltas must be finite and non-negative");
    if (cancellation.stop_requested())
        return core::Result<RuntimeFrameTestReport>::failure(cancelled().error());

    RuntimeFrameTestReport report;
    report.scenarioId = scenario.id;
    report.frames.reserve(scenario.frameDeltaSeconds.size());
    std::mutex capturedLogMutex;
    std::vector<std::string> capturedLogs;
    std::size_t capturedLogBytes = 0;
    std::size_t droppedLogEntries = 0;
    const auto levelName = [](const core::LogLevel level) -> std::string_view {
        switch (level)
        {
        case core::LogLevel::Trace: return "trace";
        case core::LogLevel::Debug: return "debug";
        case core::LogLevel::Info: return "info";
        case core::LogLevel::Warning: return "warning";
        case core::LogLevel::Error: return "error";
        case core::LogLevel::Off: return "off";
        }
        return "unknown";
    };
    core::Logger runtimeLogger{[&](const core::LogLevel level, const std::string_view message) {
        if (level == core::LogLevel::Off) return;
        std::string line;
        const auto levelLabel = levelName(level);
        const auto messageLimit = std::min(message.size(), maxRuntimeTestLogEntryBytes);
        line.reserve(levelLabel.size() + messageLimit + 4);
        line.append("["); line.append(levelLabel); line.append("] ");
        line.append(message.substr(0, messageLimit));
        if (message.size() > messageLimit) line.append(" [entry truncated]");
        std::scoped_lock lock(capturedLogMutex);
        if (capturedLogs.size() >= maxRuntimeTestLogEntries - 1
            || line.size() > maxRuntimeTestLogBytes - capturedLogBytes)
        {
            ++droppedLogEntries;
            return;
        }
        capturedLogBytes += line.size();
        capturedLogs.push_back(std::move(line));
    }, logThreshold};
    runtime::RuntimeSession session;
    auto callback = [&, fixedStep = std::move(fixedStep)](scene::Scene& runtimeScene,
        const double fixedDelta) -> core::Result<void> {
        if (cancellation.stop_requested()) return cancelled();
        if (report.fixedStepCount >= maxRuntimeTestFixedSteps)
            return core::Result<void>::failure({core::ErrorCode::ValidationError,
                "Runtime frame test exceeded the 65536-step budget"});
        auto result = fixedStep(runtimeScene, fixedDelta, runtimeLogger);
        if (!result) return result;
        ++report.fixedStepCount;
        if (cancellation.stop_requested()) return cancelled();
        return result;
    };
    const auto started = session.play(authoringScene, std::move(callback), scenario.timing);
    if (!started) return core::Result<RuntimeFrameTestReport>::failure(started.error());

    for (const double delta : scenario.frameDeltaSeconds)
    {
        if (cancellation.stop_requested())
        {
            (void)session.stopChecked();
            return core::Result<RuntimeFrameTestReport>::failure(cancelled().error());
        }
        const auto frame = session.tick(delta);
        if (!frame)
        {
            const auto error = frame.error();
            (void)session.stopChecked();
            return core::Result<RuntimeFrameTestReport>::failure(error);
        }
        report.frames.push_back({delta, frame.value()});
        report.droppedTimeSeconds += frame.value().droppedTimeSeconds;
        if (report.fixedStepCount > maxRuntimeTestFixedSteps)
        {
            (void)session.stopChecked();
            return validationFailure("Runtime frame test exceeded the 65536-step budget");
        }
    }
    report.simulationTimeSeconds = session.simulationTimeSeconds();
    const auto stopped = session.stopChecked();
    if (!stopped) return core::Result<RuntimeFrameTestReport>::failure(stopped.error());

    report.passed = true;
    if (scenario.expectedFixedStepCount && report.fixedStepCount != *scenario.expectedFixedStepCount)
    {
        report.passed = false;
        report.log.emplace_back("Fixed-step count did not match the scenario expectation");
    }
    if (scenario.expectedSimulationTimeSeconds
        && std::abs(report.simulationTimeSeconds - *scenario.expectedSimulationTimeSeconds)
            > scenario.simulationTimeToleranceSeconds)
    {
        report.passed = false;
        report.log.emplace_back("Simulation time did not match the scenario expectation");
    }
    if (report.passed) report.log.emplace_back("Runtime fixed-step scenario passed");
    {
        std::scoped_lock lock(capturedLogMutex);
        report.log.insert(report.log.end(), capturedLogs.begin(), capturedLogs.end());
        if (droppedLogEntries != 0)
            report.log.emplace_back("[warning] Runtime log capture truncated "
                + std::to_string(droppedLogEntries) + " entries at its configured bounds");
    }
    return core::Result<RuntimeFrameTestReport>::success(std::move(report));
}

core::Result<RuntimeInputTestReport> runRuntimeInputTest(const scene::Scene& authoringScene,
    RuntimeInputTestScenario scenario, runtime::InputMapping mapping,
    RuntimeInputFixedStep fixedStep, const std::stop_token cancellation)
{
    if (scenario.id.empty() || scenario.id.size() > 64)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::InvalidArgument,
            "Runtime input test ID must contain 1 to 64 bytes"});
    for (const unsigned char character : scenario.id)
        if (!((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
            || (character >= '0' && character <= '9') || character == '-' || character == '_'))
            return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                "Runtime input test ID contains an unsafe character"});
    if (!fixedStep)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::InvalidArgument,
            "Runtime input test requires a host fixed-step callback"});
    if (scenario.frames.empty() || scenario.frames.size() > maxRuntimeTestFrames)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
            "Runtime input test must contain 1 to 4096 fixed-step frames"});
    if ((scenario.expectedSimulationTimeSeconds
            && (!std::isfinite(*scenario.expectedSimulationTimeSeconds) || *scenario.expectedSimulationTimeSeconds < 0.0))
        || !std::isfinite(scenario.simulationTimeToleranceSeconds)
        || scenario.simulationTimeToleranceSeconds < 0.0 || scenario.simulationTimeToleranceSeconds > 1.0)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
            "Runtime input test has an invalid simulation-time expectation or tolerance"});
    if (scenario.expectedFixedStepCount && *scenario.expectedFixedStepCount > maxRuntimeTestFixedSteps)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
            "Runtime input test expected step count exceeds the 65536-step budget"});
    std::size_t sampleCount = 0;
    std::size_t expectationCount = 0;
    for (const auto& frame : scenario.frames)
    {
        if (frame.samples.size() > 256 || sampleCount > 16384 - frame.samples.size())
            return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                "Runtime input test exceeds the 256-sample-per-frame or 16384-total-sample budget"});
        sampleCount += frame.samples.size();
        for (const auto& sample : frame.samples)
            if (!std::isfinite(sample.value))
                return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                    "Runtime input samples must be finite"});
        if (frame.expectations.size() > 256 || expectationCount > 16384 - frame.expectations.size())
            return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                "Runtime input test exceeds the 256-expectation-per-frame or 16384-total-expectation budget"});
        expectationCount += frame.expectations.size();
        for (const auto& expectation : frame.expectations)
            if (expectation.action.empty() || expectation.action.size() > 128
                || !std::isfinite(expectation.expected.value) || std::abs(expectation.expected.value) > 1.0f
                || !std::isfinite(expectation.valueTolerance) || expectation.valueTolerance < 0.0f
                || expectation.valueTolerance > 1.0f)
                return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                    "Runtime input action expectation is invalid"});
    }
    if (scenario.expectedFixedStepCount && *scenario.expectedFixedStepCount > scenario.frames.size())
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
            "Expected fixed-step count cannot exceed the number of input frames"});
    if (cancellation.stop_requested())
        return core::Result<RuntimeInputTestReport>::failure(cancelled().error());

    RuntimeInputTestReport report;
    report.scenarioId = scenario.id;
    if (mapping.actions().size() > maxRuntimeTestActions)
        return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
            "Runtime input test action map exceeds the 64-action evidence budget"});
    report.frames.reserve(scenario.frames.size());
    report.passed = true;
    std::size_t logBytes = 0;
    std::size_t droppedLogEntries = 0;
    const auto appendLog = [&](std::string entry) {
        constexpr std::size_t truncationReserve = 128;
        constexpr std::size_t reservedEntries = 1;
        if (entry.size() > maxRuntimeTestLogEntryBytes)
            entry.resize(maxRuntimeTestLogEntryBytes);
        if (report.log.size() >= maxRuntimeTestLogEntries - reservedEntries
            || entry.size() > maxRuntimeTestLogBytes - truncationReserve
                - std::min(logBytes, maxRuntimeTestLogBytes - truncationReserve))
        {
            ++droppedLogEntries;
            return;
        }
        logBytes += entry.size();
        report.log.push_back(std::move(entry));
    };
    runtime::RuntimeSession session;
    std::optional<core::Error> callbackError;
    auto callback = [&](scene::Scene& runtimeScene, const double fixedDelta) -> core::Result<void> {
        if (cancellation.stop_requested()) return cancelled();
        if (report.fixedStepCount >= maxRuntimeTestFixedSteps)
            return core::Result<void>::failure({core::ErrorCode::ValidationError,
                "Runtime input test exceeded the 65536-step budget"});
        auto result = fixedStep(runtimeScene, fixedDelta, mapping);
        if (!result) callbackError = result.error();
        else ++report.fixedStepCount;
        if (cancellation.stop_requested()) return cancelled();
        return result;
    };
    const auto started = session.play(authoringScene, std::move(callback), scenario.timing);
    if (!started) return core::Result<RuntimeInputTestReport>::failure(started.error());

    for (const auto& frame : scenario.frames)
    {
        if (cancellation.stop_requested())
        {
            (void)session.stopChecked();
            return core::Result<RuntimeInputTestReport>::failure(cancelled().error());
        }
        mapping.beginFrame();
        for (const auto& sample : frame.samples)
        {
            core::Result<void> applied = core::Result<void>::failure({core::ErrorCode::InvalidArgument,
                "Unknown runtime input sample kind"});
            switch (sample.kind)
            {
            case RuntimeInputSampleKind::Digital:
                if (sample.value != 0.0f && sample.value != 1.0f)
                {
                    (void)session.stopChecked();
                    return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                        "Digital runtime input samples must be exactly zero or one"});
                }
                applied = mapping.setDigital(sample.control, sample.value != 0.0f);
                break;
            case RuntimeInputSampleKind::Axis:
                applied = mapping.setAxis(sample.control, sample.value);
                break;
            case RuntimeInputSampleKind::Transient:
                applied = mapping.addTransient(sample.control, sample.value);
                break;
            }
            if (!applied)
            {
                (void)session.stopChecked();
                return core::Result<RuntimeInputTestReport>::failure(applied.error());
            }
        }

        RuntimeInputTestFrameResult frameResult;
        const auto actions = mapping.actions();
        for (const auto& action : actions)
            frameResult.actions.push_back({action, mapping.state(action)});
        for (const auto& expected : frame.expectations)
        {
            if (std::find(actions.begin(), actions.end(), expected.action) == actions.end())
            {
                report.passed = false;
                appendLog("Frame " + std::to_string(report.frames.size())
                    + " expects an action that is not bound: " + expected.action);
                continue;
            }
            const auto actual = mapping.state(expected.action);
            if (std::abs(actual.value - expected.expected.value) > expected.valueTolerance
                || actual.down != expected.expected.down || actual.pressed != expected.expected.pressed
                || actual.released != expected.expected.released)
            {
                report.passed = false;
                appendLog("Frame " + std::to_string(report.frames.size())
                    + " action expectation failed: " + expected.action);
            }
        }
        for (const auto& actionState : frameResult.actions)
        {
            const auto& state = actionState.state;
            if (!state.down && !state.released) continue;
            const auto event = state.pressed ? "pressed" : state.released ? "released" : "held";
            appendLog("Frame " + std::to_string(report.frames.size()) + " action " + actionState.action
                + " value=" + std::to_string(state.value) + " state=" + event);
        }
        const auto timing = session.tick(scenario.timing.fixedDeltaSeconds);
        if (!timing)
        {
            const auto error = timing.error();
            (void)session.stopChecked();
            return core::Result<RuntimeInputTestReport>::failure(error);
        }
        if (timing.value().fixedStepCount != 1)
        {
            (void)session.stopChecked();
            return core::Result<RuntimeInputTestReport>::failure({core::ErrorCode::ValidationError,
                "Runtime input test requires exactly one fixed simulation step per input frame"});
        }
        frameResult.timing = timing.value();
        report.frames.push_back(std::move(frameResult));
    }

    report.simulationTimeSeconds = session.simulationTimeSeconds();
    const auto stopped = session.stopChecked();
    if (!stopped) return core::Result<RuntimeInputTestReport>::failure(stopped.error());
    if (scenario.expectedFixedStepCount && report.fixedStepCount != *scenario.expectedFixedStepCount)
    {
        report.passed = false;
        appendLog("Fixed-step count did not match the scenario expectation");
    }
    if (scenario.expectedSimulationTimeSeconds
        && std::abs(report.simulationTimeSeconds - *scenario.expectedSimulationTimeSeconds)
            > scenario.simulationTimeToleranceSeconds)
    {
        report.passed = false;
        appendLog("Simulation time did not match the scenario expectation");
    }
    if (report.passed) appendLog("Runtime fixed-step input scenario passed");
    if (droppedLogEntries != 0)
        report.log.emplace_back("[warning] Runtime input log capture truncated "
            + std::to_string(droppedLogEntries) + " entries at its configured bounds");
    return core::Result<RuntimeInputTestReport>::success(std::move(report));
}
}
