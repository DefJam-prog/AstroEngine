#include "EditorNativeProcessCapabilities.hpp"

#include <iostream>

namespace
{
int failures{};

void check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}
}

int main()
{
    using namespace astro::editor;
    for (unsigned mask = 0; mask < 8; ++mask)
    {
        const EditorNativeProcessConfiguration configuration{
            (mask & 1u) != 0, (mask & 2u) != 0, (mask & 4u) != 0};
        const auto statuses = editorNativeProcessCapabilityStatuses(configuration);
        check(statuses.size() == 3, "reports the three implemented process paths");
        check(statuses[0].configured == configuration.processService,
            "child process launch follows native service configuration");
        check(statuses[1].configured == (configuration.processService && configuration.restrictedMetadataWorker),
            "restricted metadata worker requires the native service and its explicit handle policy");
        check(statuses[2].configured == (configuration.processService && configuration.appContainerJobBenchmark),
            "isolated benchmark requires the native service and AppContainer plus Job implementation");
        for (const auto& status : statuses)
            check(status.configured == (status.reason == EditorNativeProcessCapabilityReason::None),
                "configured state agrees with its explanation");
    }

    const auto unavailable = editorNativeProcessCapabilityStatuses({false, true, true});
    check(unavailable[1].reason == EditorNativeProcessCapabilityReason::ProcessServiceNotCompiled,
        "missing platform service takes precedence for metadata worker");
    check(unavailable[2].reason == EditorNativeProcessCapabilityReason::ProcessServiceNotCompiled,
        "missing platform service takes precedence for isolated benchmark");
    const auto noRestrictedWorker = editorNativeProcessCapabilityStatuses({true, false, true});
    check(noRestrictedWorker[1].reason == EditorNativeProcessCapabilityReason::RestrictedMetadataWorkerNotCompiled,
        "metadata worker explains missing restricted-handle implementation");
    const auto noSandboxRunner = editorNativeProcessCapabilityStatuses({true, true, false});
    check(noSandboxRunner[2].reason == EditorNativeProcessCapabilityReason::AppContainerJobBenchmarkNotCompiled,
        "benchmark explains missing AppContainer and Job implementation");

    if (failures != 0) return 1;
    std::cout << "Editor native process capability checks passed\n";
    return 0;
}
