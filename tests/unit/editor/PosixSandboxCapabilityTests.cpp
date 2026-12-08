#include "PosixSandboxCapability.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "CHECK failed at line " << __LINE__ << ": " #condition << '\n'; return 1; \
} } while (false)

namespace
{
using astro::editor::PosixSandboxApiProbe;
using astro::editor::SandboxApiAvailability;

std::string_view label(const SandboxApiAvailability value)
{
    switch (value)
    {
        case SandboxApiAvailability::NotCompiled: return "not-compiled";
        case SandboxApiAvailability::Unavailable: return "unavailable";
        case SandboxApiAvailability::Available: return "available";
    }
    return "invalid";
}
}

int main(const int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--runtime-probe")
    {
        const auto probe = astro::editor::probeLinuxSandboxApis();
        const auto status = astro::editor::evaluatePosixSandboxCapability(probe);
        CHECK(probe.landlock != SandboxApiAvailability::Available || probe.landlockAbi > 0);
        CHECK(status.candidateApiPrerequisitesAvailable
            == (probe.landlock == SandboxApiAvailability::Available
                && probe.landlockAbi > 0
                && probe.seccompFilterApi == SandboxApiAvailability::Available
                && probe.noNewPrivilegesQuery == SandboxApiAvailability::Available));
        CHECK(!status.workerExecutionEnabled);
        std::cout << "landlock=" << label(probe.landlock) << " abi=" << probe.landlockAbi
            << " seccomp_filter_api=" << label(probe.seccompFilterApi)
            << " no_new_privileges_query=" << label(probe.noNewPrivilegesQuery)
            << " worker_execution=disabled\n";
        return 0;
    }
    CHECK(argc == 1);

    constexpr std::array states{SandboxApiAvailability::NotCompiled,
        SandboxApiAvailability::Unavailable, SandboxApiAvailability::Available};
    for (const auto landlock : states)
    for (const auto seccomp : states)
    for (const auto noNewPrivileges : states)
    {
        for (const std::uint32_t abi : {0u, 1u})
        {
            PosixSandboxApiProbe probe{landlock, abi, seccomp, noNewPrivileges};
            const auto status = astro::editor::evaluatePosixSandboxCapability(probe);
            const bool prerequisites = landlock == SandboxApiAvailability::Available && abi > 0
                && seccomp == SandboxApiAvailability::Available
                && noNewPrivileges == SandboxApiAvailability::Available;
            CHECK(status.candidateApiPrerequisitesAvailable == prerequisites);
            CHECK(!status.workerExecutionEnabled);
            if (landlock != SandboxApiAvailability::Available || abi == 0)
                CHECK(status.reason == astro::editor::PosixSandboxCapabilityReason::LandlockUnavailable);
            else if (seccomp != SandboxApiAvailability::Available)
                CHECK(status.reason == astro::editor::PosixSandboxCapabilityReason::SeccompUnavailable);
            else if (noNewPrivileges != SandboxApiAvailability::Available)
                CHECK(status.reason == astro::editor::PosixSandboxCapabilityReason::NoNewPrivilegesUnavailable);
            else
                CHECK(status.reason == astro::editor::PosixSandboxCapabilityReason::WorkerNotImplemented);
        }
    }

    const auto probe = astro::editor::probeLinuxSandboxApis();
    CHECK(!astro::editor::evaluatePosixSandboxCapability(probe).workerExecutionEnabled);
    std::cout << "PosixSandboxCapabilityTests passed\n";
    return 0;
}
