#pragma once

#include <array>

namespace astro::editor
{
struct CSharpCapabilityConfiguration
{
    bool sdk{};
    bool metadataValidator{};
    bool metadataWorker{};
    bool metadataPathPolicy{};
    bool runtime{};
    bool gameTestWorker{};
};

enum class CSharpCapabilityKind
{
    SourceEditor,
    ProjectBuild,
    MetadataValidation,
    PlayRuntime,
    AiGameplayTests
};

enum class CSharpCapabilityReason
{
    None,
    SdkNotConfigured,
    MetadataValidatorNotConfigured,
    MetadataWorkerNotConfigured,
    MetadataPathPolicyNotConfigured,
    RuntimeNotLinked,
    GameTestWorkerNotConfigured
};

struct CSharpCapabilityStatus
{
    CSharpCapabilityKind kind{};
    bool configured{};
    CSharpCapabilityReason reason{};
};

[[nodiscard]] constexpr std::array<CSharpCapabilityStatus, 5> csharpCapabilityStatuses(
    CSharpCapabilityConfiguration configuration) noexcept
{
    const auto requireSdk = configuration.sdk ? CSharpCapabilityReason::None
        : CSharpCapabilityReason::SdkNotConfigured;
    const auto requireMetadata = !configuration.sdk ? CSharpCapabilityReason::SdkNotConfigured
        : !configuration.metadataValidator ? CSharpCapabilityReason::MetadataValidatorNotConfigured
        : !configuration.metadataWorker ? CSharpCapabilityReason::MetadataWorkerNotConfigured
        : !configuration.metadataPathPolicy ? CSharpCapabilityReason::MetadataPathPolicyNotConfigured
        : CSharpCapabilityReason::None;

    const bool metadataReady = requireMetadata == CSharpCapabilityReason::None;
    const bool runtimeReady = configuration.sdk && configuration.runtime;
    const bool gameTestsReady = metadataReady && configuration.gameTestWorker;

    return {{
        {CSharpCapabilityKind::SourceEditor, true, CSharpCapabilityReason::None},
        {CSharpCapabilityKind::ProjectBuild, configuration.sdk, requireSdk},
        {CSharpCapabilityKind::MetadataValidation, metadataReady, requireMetadata},
        {CSharpCapabilityKind::PlayRuntime, runtimeReady,
            !configuration.sdk ? CSharpCapabilityReason::SdkNotConfigured
                : configuration.runtime ? CSharpCapabilityReason::None : CSharpCapabilityReason::RuntimeNotLinked},
        {CSharpCapabilityKind::AiGameplayTests, gameTestsReady,
            !metadataReady ? requireMetadata
                : configuration.gameTestWorker ? CSharpCapabilityReason::None
                : CSharpCapabilityReason::GameTestWorkerNotConfigured}
    }};
}
}
