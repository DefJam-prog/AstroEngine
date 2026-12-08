#include "PosixSandboxCapability.hpp"

#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#if __has_include(<linux/landlock.h>)
#include <linux/landlock.h>
#endif
#if __has_include(<linux/seccomp.h>)
#include <linux/seccomp.h>
#endif

namespace astro::editor
{
PosixSandboxApiProbe probeLinuxSandboxApis() noexcept
{
    PosixSandboxApiProbe result;

#if defined(__NR_landlock_create_ruleset) && defined(LANDLOCK_CREATE_RULESET_VERSION)
    result.landlock = SandboxApiAvailability::Unavailable;
    const long landlockVersion = ::syscall(__NR_landlock_create_ruleset, nullptr, 0,
        LANDLOCK_CREATE_RULESET_VERSION);
    if (landlockVersion > 0)
    {
        result.landlock = SandboxApiAvailability::Available;
        result.landlockAbi = static_cast<std::uint32_t>(landlockVersion);
    }
#endif

#if defined(__NR_seccomp) && defined(SECCOMP_GET_ACTION_AVAIL) && defined(SECCOMP_RET_ALLOW)
    result.seccompFilterApi = SandboxApiAvailability::Unavailable;
    const unsigned int allowAction = SECCOMP_RET_ALLOW;
    if (::syscall(__NR_seccomp, SECCOMP_GET_ACTION_AVAIL, 0, &allowAction) == 0)
        result.seccompFilterApi = SandboxApiAvailability::Available;
#endif

#ifdef PR_GET_NO_NEW_PRIVS
    result.noNewPrivilegesQuery = SandboxApiAvailability::Unavailable;
    if (::prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0) >= 0)
        result.noNewPrivilegesQuery = SandboxApiAvailability::Available;
#endif

    return result;
}
}
