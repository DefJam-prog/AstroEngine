#pragma once

#include <cstdint>

namespace astro::editor
{
enum class SandboxApiAvailability
{
    NotCompiled,
    Unavailable,
    Available
};

struct PosixSandboxApiProbe final
{
    SandboxApiAvailability landlock{SandboxApiAvailability::NotCompiled};
    std::uint32_t landlockAbi{};
    SandboxApiAvailability seccompFilterApi{SandboxApiAvailability::NotCompiled};
    SandboxApiAvailability noNewPrivilegesQuery{SandboxApiAvailability::NotCompiled};
};

enum class PosixSandboxCapabilityReason
{
    None,
    LandlockUnavailable,
    SeccompUnavailable,
    NoNewPrivilegesUnavailable,
    WorkerNotImplemented
};

struct PosixSandboxCapabilityStatus final
{
    bool candidateApiPrerequisitesAvailable{};
    bool workerExecutionEnabled{};
    PosixSandboxCapabilityReason reason{PosixSandboxCapabilityReason::None};
};

// Reports API discoverability only; it never claims that a sandbox policy is enforced.
[[nodiscard]] constexpr PosixSandboxCapabilityStatus evaluatePosixSandboxCapability(
    const PosixSandboxApiProbe& probe) noexcept
{
    if (probe.landlock != SandboxApiAvailability::Available || probe.landlockAbi == 0)
        return {false, false, PosixSandboxCapabilityReason::LandlockUnavailable};
    if (probe.seccompFilterApi != SandboxApiAvailability::Available)
        return {false, false, PosixSandboxCapabilityReason::SeccompUnavailable};
    if (probe.noNewPrivilegesQuery != SandboxApiAvailability::Available)
        return {false, false, PosixSandboxCapabilityReason::NoNewPrivilegesUnavailable};

    // Even discoverable APIs are not proof of an installed policy. No POSIX worker exists yet.
    return {true, false, PosixSandboxCapabilityReason::WorkerNotImplemented};
}

[[nodiscard]] PosixSandboxApiProbe probeLinuxSandboxApis() noexcept;
}
