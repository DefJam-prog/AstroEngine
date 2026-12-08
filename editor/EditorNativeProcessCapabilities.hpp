#pragma once

#include <array>

namespace astro::editor
{
struct EditorNativeProcessConfiguration
{
    bool processService{};
    bool restrictedMetadataWorker{};
    bool appContainerJobBenchmark{};
};

enum class EditorNativeProcessCapabilityKind
{
    ChildProcessLaunch,
    RestrictedMetadataWorker,
    AppContainerJobBenchmark
};

enum class EditorNativeProcessCapabilityReason
{
    None,
    ProcessServiceNotCompiled,
    RestrictedMetadataWorkerNotCompiled,
    AppContainerJobBenchmarkNotCompiled
};

struct EditorNativeProcessCapabilityStatus
{
    EditorNativeProcessCapabilityKind kind{};
    bool configured{};
    EditorNativeProcessCapabilityReason reason{};
};

// Reports which Editor process paths were compiled. It does not probe OS policy,
// prove sandbox effectiveness, or certify arbitrary native or managed code.
[[nodiscard]] constexpr std::array<EditorNativeProcessCapabilityStatus, 3>
editorNativeProcessCapabilityStatuses(EditorNativeProcessConfiguration configuration) noexcept
{
    const bool restrictedWorkerReady = configuration.processService && configuration.restrictedMetadataWorker;
    const bool benchmarkReady = configuration.processService && configuration.appContainerJobBenchmark;

    return {{
        {EditorNativeProcessCapabilityKind::ChildProcessLaunch, configuration.processService,
            configuration.processService ? EditorNativeProcessCapabilityReason::None
                : EditorNativeProcessCapabilityReason::ProcessServiceNotCompiled},
        {EditorNativeProcessCapabilityKind::RestrictedMetadataWorker, restrictedWorkerReady,
            !configuration.processService ? EditorNativeProcessCapabilityReason::ProcessServiceNotCompiled
                : configuration.restrictedMetadataWorker ? EditorNativeProcessCapabilityReason::None
                : EditorNativeProcessCapabilityReason::RestrictedMetadataWorkerNotCompiled},
        {EditorNativeProcessCapabilityKind::AppContainerJobBenchmark, benchmarkReady,
            !configuration.processService ? EditorNativeProcessCapabilityReason::ProcessServiceNotCompiled
                : configuration.appContainerJobBenchmark ? EditorNativeProcessCapabilityReason::None
                : EditorNativeProcessCapabilityReason::AppContainerJobBenchmarkNotCompiled}
    }};
}
}
