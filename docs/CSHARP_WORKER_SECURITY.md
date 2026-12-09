# C# worker security requirements

Status: design gate only. No POSIX metadata worker or POSIX C# script runner is enabled.

## Separate trust boundaries

1. **Metadata inspection:** the validator parses PE/CLR metadata and names types. The current validator uses `PEReader`/`MetadataReader`; it does not intentionally invoke project code on the `inspect-many` path. Its parser/runtime still processes attacker-controlled bytes, so malformed assemblies can target parser bugs or consume resources.
2. **Project build:** `dotnet build` consumes project files, SDK resolvers and build tasks. A project build is an execution boundary; Editor consent to run a game script does not automatically authorize build tasks.
3. **Play Mode/game tests:** project scripts are intentionally executed. This is the highest-risk path and must use its own isolated worker. `CSharpPlayApproval` represents Editor consent only; it is not a host security mechanism.

The current Win32 metadata worker's restricted inherited-handle list, timeout and output cap are process hygiene; they do not prove AppContainer isolation. The separate Windows game-test supervisor has AppContainer/Job coverage. These boundaries must not be collapsed into one `worker available` Boolean.

## POSIX worker must remain disabled until all required controls are demonstrated

- **Trusted launch:** invoke a known runtime and validator with fixed argv and no shell; verify their provenance. The project assembly is data for metadata inspection and is never executed by that operation.
- **Descriptor/path handling:** use the existing POSIX descriptor API and consume the returned handle rather than re-resolving a project path. Do not pass an inheritable descriptor unless it is explicitly allow-listed and its lifetime/rights are tested.
- **Filesystem policy:** create a private per-run workspace with restrictive permissions; expose only required runtime/validator files read-only, selected inputs read-only, and a bounded temporary/output area. Deny project writes, home-directory reads, credential/configuration paths and unrelated mounts. A descriptor path check is not process confinement.
- **Environment and handles:** replace, rather than extend, the inherited environment with a documented allow-list. Do not inherit API keys, shell startup settings, user PATH, home credentials, terminal handles or unrelated file descriptors. stdin is closed or `/dev/null`; stdout/stderr use bounded capture.
- **Network and process tree:** deny network unless a separately approved test explicitly needs it. Establish a reliable deadline/cancellation path that terminates the full descendant tree, not only the direct child. Do not assume a process group alone cannot be escaped.
- **Resource limits:** bound wall time, CPU, resident/address-space memory, process/thread count, open descriptors, temporary disk use and output bytes. Values must be justified by representative tests and approved budgets; a runtime feature flag is not an enforcement mechanism.
- **Runtime probe and fail closed:** detect the exact OS/kernel sandbox features and policy ABI at runtime. If a required control cannot be installed or its denial probe fails, return “not available” and do not launch an unsandboxed fallback.
- **Separate game execution:** metadata-only inspection and user-script execution have different privileges and capabilities. The latter must not be enabled merely because metadata parsing works.

### Linux candidate controls

Landlock is a candidate for unprivileged filesystem restrictions, subject to runtime ABI detection and tests for the exact handled rights. Seccomp can restrict system calls, but it does not define allowed filesystem paths and requires a carefully tested filter for the actual .NET runtime. They are complementary controls, not interchangeable proofs. Namespace availability, kernel configuration, runtime libraries and managed-runtime behavior must be probed; no assumption that a developer's WSL kernel matches user Linux systems.

### macOS gate

Do not treat POSIX `openat`/`O_NOFOLLOW` as a macOS process sandbox. Apple documents that an embedded command-line tool inherits the containing app's App Sandbox configuration. AstroEngine must validate an actual signed application/helper with restrictive entitlements and test the resulting child process on macOS before reporting the worker capability. Linux Landlock/seccomp status does not transfer to macOS.

## Required integration/security test matrix before enabling

Run against the actual signed/published worker and supported OS/kernel profile, in disposable fixtures only:

| Area | Required evidence |
|---|---|
| Allowed inputs | Read selected assembly/runtime metadata; Unicode project paths; dependencies explicitly included in the manifest |
| Forbidden filesystem | Deny reads of a known outside file, user home/credential fixture and unrelated project file; deny writes to source project and user data |
| Network | Deny loopback and outbound connection probes; report the tested interfaces and skip only when the policy explicitly cannot be tested (worker remains disabled then) |
| Inheritance | Child sees only declared stdin/stdout/stderr/input handles and a sanitized environment; sentinel descriptor/secret variables are absent |
| Process lifetime | Timeout, cancellation, crash and descendant-spawn probes leave no child process or temporary file behind |
| Resource limits | Oversized assembly, type-list, output, memory, CPU/time, file-descriptor and temporary-disk fixtures fail with bounded diagnostics |
| Input mutation | Rename/symlink swap, truncation/growth and malformed PE are handled without path escape, unbounded allocation or stale success |
| Fail-closed | Simulate missing/disabled sandbox API, unsupported ABI, denied policy installation and failed denial probe; verify no worker is started |
| Game script execution | Separate explicit approval, deterministic fixture, access-denial probes and descendant cleanup; never infer coverage from metadata-only tests |

Every result must record OS, kernel/runtime versions, sandbox ABI/entitlements, exact capability probe and whether a case passed, failed or was unavailable. “Configured” means only that code was compiled; “available” requires successful runtime enforcement probes. No absence of failures is a guarantee against all exploits.

### Current bounded evidence

On the Windows 11 AppContainer metadata worker, the existing per-process `JOB_OBJECT_LIMIT_PROCESS_MEMORY` is 512 MiB. Stage 09.157's native child probe requested commit in 16 MiB chunks; Windows rejected another request after 520,093,696 bytes (496 MiB), and the probe released the successful allocations. This proves that one per-process committed-virtual-memory ceiling is active for this tested process chain. It does not cover job-wide aggregate memory, physical working set, CPU, temporary disk, all worker operations, or POSIX policy. See [09.157 report](reports/09.157-windows-worker-memory-limit.md).

Stage 09.158 additionally sets `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` to 8 on that AppContainer Job. A test child created six suspended descendants before Windows denied another with `ERROR_NOT_ENOUGH_QUOTA`; all children were terminated and reaped. This bounds concurrent process count for the worker process tree. It does not cap threads, total job memory, or storage consumption. See [09.158 report](reports/09.158-windows-worker-process-limit.md).

Stage 09.159 queries the peak total committed memory reported by the Job for the same fixed native process probe. The host reported 533,151,744 bytes (~508.4 MiB) while one child reached 496 MiB. This is not a representative high-water mark for graphics or user C# workloads and is not an aggregate limit. Measure those paths before selecting a Job-wide memory quota. See [09.159 report](reports/09.159-windows-job-memory-peak.md).

Stage 09.160 configures `JOB_OBJECT_LIMIT_JOB_MEMORY` to 768 MiB on the Windows AppContainer Job, independent of the existing 512 MiB per-process cap. A native integration holds 448 MiB in its parent and launches a second process that requests 4 MiB blocks; the test requires quota/commit denial before the child reaches 512 MiB, then records `PeakJobMemoryUsed`. On the current Windows 11 host, the child committed 304 MiB, the two explicit probe allocations totaled 752 MiB, and Job peak telemetry reported 808,103,936 bytes (~770.5 MiB) including other worker-tree allocations; the child observed `ERROR_COMMITMENT_LIMIT` (1455). The test bounds that metric to 772 MiB, one 4 MiB request interval around the configured cap. Full Windows Release CTest passed 185/186 with zero failures and one expected same-scale mixed-DPI skip. This proves denial on this fixed chain only. It is not a resident-memory bound or proof for graphics-heavy/gameplay workloads beyond the separate existing D3D11/BGFX smoke, other Windows versions, POSIX, CPU, threads, disk, or trusted in-process C# Play. See [09.160 report](reports/09.160-windows-job-memory-limit.md) and D441.

Stage 09.161 strengthens this evidence by requiring the trusted supervisor to read back the live Job's memory-limit flag and exact 768 MiB value. A private completion port also captured `JOB_OBJECT_MSG_JOB_MEMORY_LIMIT` on the current Windows 11 host. The completion event is recorded as supplemental evidence only: Microsoft documents that ordinary Job completion messages are not guaranteed. The memory-limit query and actual denied allocation remain mandatory assertions. See [09.161 report](reports/09.161-windows-job-memory-event.md), D442, [Job completion port](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_associate_completion_port), and [Job Object messages](https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects).

Stage 09.162 moves that trust check to worker startup: immediately after limit configuration, the supervisor reads the Job back while the worker remains suspended. Missing required flags or unexpected process/memory values abort before the Job assignment and thread resume. The security integration also checks the full policy after the native probe. See [09.162 report](reports/09.162-windows-job-limits-fail-closed.md) and D443.

## Official platform references

- [Linux Landlock userspace API](https://docs.kernel.org/userspace-api/landlock.html) — query the runtime ABI and enforce only supported restrictions.
- [Linux `openat(2)`](https://man7.org/linux/man-pages/man2/openat.2.html) — directory descriptors anchor relative path operations and avoid some pathname races; `O_NOFOLLOW` applies to the trailing component, so parent components must be handled deliberately.
- [Linux `seccomp(2)`](https://man7.org/linux/man-pages/man2/seccomp.2.html) — system-call filters constrain syscalls, not filesystem path policy.
- [Apple App Sandbox: protecting user data](https://developer.apple.com/documentation/security/protecting-user-data-with-app-sandbox?language=objc) — embedded command-line tools inherit the containing app's sandbox configuration.
