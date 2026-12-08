#include "CSharpCapabilityStatus.hpp"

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
    for (unsigned mask = 0; mask < 64; ++mask)
    {
        const CSharpCapabilityConfiguration configuration{
            (mask & 1u) != 0, (mask & 2u) != 0, (mask & 4u) != 0,
            (mask & 8u) != 0, (mask & 16u) != 0, (mask & 32u) != 0};
        const auto statuses = csharpCapabilityStatuses(configuration);
        check(statuses.size() == 5, "reports the five supported capability categories");
        check(statuses[0].configured, "source editor is independent from optional C# toolchain modules");
        check(statuses[1].configured == configuration.sdk, "project build follows SDK configuration");
        check(statuses[2].configured == (configuration.sdk && configuration.metadataValidator
            && configuration.metadataWorker && configuration.metadataPathPolicy),
            "metadata inspection requires SDK, validator, worker and path policy");
        check(statuses[3].configured == (configuration.sdk && configuration.runtime),
            "Play runtime requires SDK and linked runtime");
        check(statuses[4].configured == (configuration.sdk && configuration.metadataValidator
            && configuration.metadataWorker && configuration.metadataPathPolicy
            && configuration.gameTestWorker), "AI gameplay tests require SDK, validator and worker");
        for (const auto& status : statuses)
            check(status.configured == (status.reason == CSharpCapabilityReason::None),
                "configured state agrees with its diagnostic reason");
    }

    const auto noSdk = csharpCapabilityStatuses({false, true, true, true, true, true});
    check(noSdk[1].reason == CSharpCapabilityReason::SdkNotConfigured, "build explains missing SDK");
    check(noSdk[2].reason == CSharpCapabilityReason::SdkNotConfigured, "metadata explains missing SDK first");
    check(noSdk[3].reason == CSharpCapabilityReason::SdkNotConfigured, "runtime explains missing SDK first");
    check(noSdk[4].reason == CSharpCapabilityReason::SdkNotConfigured, "game tests explain missing SDK first");
    const auto noValidator = csharpCapabilityStatuses({true, false, true, true, true, true});
    check(noValidator[2].reason == CSharpCapabilityReason::MetadataValidatorNotConfigured,
        "metadata explains missing validator");
    check(noValidator[4].reason == CSharpCapabilityReason::MetadataValidatorNotConfigured,
        "game tests explain missing validator before worker");
    const auto noMetadataWorker = csharpCapabilityStatuses({true, true, false, true, true, true});
    check(noMetadataWorker[2].reason == CSharpCapabilityReason::MetadataWorkerNotConfigured,
        "metadata explains missing platform worker");
    check(noMetadataWorker[4].reason == CSharpCapabilityReason::MetadataWorkerNotConfigured,
        "game tests explain missing platform worker before test worker");
    const auto noPathPolicy = csharpCapabilityStatuses({true, true, true, false, true, true});
    check(noPathPolicy[2].reason == CSharpCapabilityReason::MetadataPathPolicyNotConfigured,
        "metadata explains missing path policy");
    check(noPathPolicy[4].reason == CSharpCapabilityReason::MetadataPathPolicyNotConfigured,
        "game tests explain missing path policy before test worker");
    const auto noRuntime = csharpCapabilityStatuses({true, true, true, true, false, true});
    check(noRuntime[3].reason == CSharpCapabilityReason::RuntimeNotLinked, "runtime explains missing linked runtime");
    const auto noWorker = csharpCapabilityStatuses({true, true, true, true, true, false});
    check(noWorker[4].reason == CSharpCapabilityReason::GameTestWorkerNotConfigured,
        "game tests explain missing worker");

    if (failures != 0) return 1;
    std::cout << "C# capability status checks passed\n";
    return 0;
}
