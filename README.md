# AstroEngine

## Stage 10.4a — Windows runtime release package smoke (verified)

Configured and built the optional standalone Windows Game UI runtime ZIP using the existing local SDL3/bgfx/ImGui cache. The extracted archive contains the runtime, launcher, README, third-party notices and starter Puzzle campaign; its clean-start and campaign save/restore smoke passed. The package-enabled Release profile passed **75/75 CTest tests**. This verifies only the Windows sample package, not a general exported Editor project. See the [10.4a report](docs/reports/10.4a-windows-runtime-package.md) and [build instructions](docs/BUILD_GUIDE.md#104a-windows-runtime-package).

At the user's direction, macOS/Android/iOS porting is deferred. The hosted macOS job ended as cancelled before any steps ran, so it provides no macOS build evidence. Stage 09 remains open; see D447 and the [10.1 report](docs/reports/10.1-macos-portable-core-ci.md).

## Stage 09 continuation — capture the active project Game View (09.167)

The AI Game Tester evidence smoke now captures the normal `gameTarget` rendered from the temporary project scene's Play copy. D3D11 and Vulkan both produced a 286×166 frame with 676 red, 676 green and 676 blue marker pixels; the old hidden synthetic render target is removed. Full Windows Release CTest passed **185/186** with no failures; the conditional mixed-DPI test skipped because the displays report equal scaling. This verifies one fixed project fixture on two backends, not arbitrary gameplay or per-test-case visual assertions. Stage 08-dependent templates remain blocked by missing prerequisites. See D450 and the [09.167 report](docs/reports/09.167-project-gameview-evidence-scene.md).

## Stage 09 continuation — block worker launch until policy verification (09.164)

Worker startup now passes through one internal gate that verifies the queried Job policy before completion-port setup, process assignment, or thread resume. Its integration self-check proves all launch callbacks stay untouched for **10/10** invalid policies, and the valid policy runs preparation → assignment → resume in order. Release validator build succeeded with zero warnings/errors; focused security and C# Game Tester tests passed **2/2**. See D445 and [09.164 report](docs/reports/09.164-worker-launch-policy-gate.md). The callback check does not simulate native API failures or verify OS handle cleanup after such failures. Stage 09 remains open; Stage 10 was not started.

## Stage 09 continuation — reject every mismatched worker Job policy (09.163)

Added an integration self-check for the same predicate that gates AppContainer worker resume. It accepts the exact required policy and rejects 10 variants: each required flag omitted, process count ±1, and per-process/aggregate memory limits ±1 byte. The existing security integration and C# Game Tester passed **2/2**; the complete Release regression is recorded in [09.163 report](docs/reports/09.163-job-limit-policy-negative-tests.md). This tests the policy predicate, not injected Windows API failures or other operating systems. See D444. Stage 09 remains open; Stage 10 was not started.

## Stage 09 continuation — fail closed before worker launch (09.162)

Before assigning or resuming an AppContainer worker, the supervisor now reads back and verifies the active Job Object policy: kill-on-close, 8 active processes, 512 MiB per process, and 768 MiB aggregate. Any missing flag or unexpected value aborts the launch. The Windows Release build succeeded with zero warnings/errors; focused security and C# Game Tester integrations passed **2/2**. Full Windows Release CTest passed **185/186** with zero failures and one expected same-scale mixed-DPI skip. See D443 and [09.162 report](docs/reports/09.162-windows-job-limits-fail-closed.md).

## Stage 09 continuation — verify the Windows Job memory-limit signal (09.161)

The AppContainer supervisor now reads back the configured Job Object limit and monitors its completion port for `JOB_OBJECT_MSG_JOB_MEMORY_LIMIT` during the aggregate-memory denial probe. Windows 11 read back **805,306,368 bytes (768 MiB)**, denied at 752 MiB of explicit concurrent allocations, and emitted the Job memory-limit event. Event delivery is treated as supplemental evidence because Windows does not guarantee delivery of ordinary Job completion messages; the test's required checks are the read-back limit and allocation denial. Full Windows Release CTest passed **185/186**, with no failures and one expected same-scale mixed-DPI skip. See D442 and [09.161 report](docs/reports/09.161-windows-job-memory-event.md).

## Stage 09 continuation — enforce aggregate Windows worker commit (09.160)

The Windows AppContainer Job now also sets a **768 MiB job-wide committed-memory limit**, alongside the existing 512 MiB per-process and eight-active-process limits. The native security integration holds 448 MiB in one process while a child commits in 4 MiB blocks; Windows rejects the child's next commit before it reaches its individual limit. The current Windows 11 probe reserved/committed 752 MiB across those two allocations and recorded an 808,103,936-byte (770.5 MiB) `PeakJobMemoryUsed`; this peak metric is not resident RAM and can include worker/runtime allocations beyond the two measured blocks. Full Windows Release CTest passed **185/186** with zero failures and one expected same-scale mixed-DPI skip. This covers the tested AppContainer chain only, not POSIX workers, CPU, thread count, or temporary-disk use. See D441 and [09.160 report](docs/reports/09.160-windows-job-memory-limit.md).

## Stage 09 continuation — measure aggregate worker Job memory (09.159)

The native AppContainer test now queries `PeakJobMemoryUsed` from the supervising Job Object after the process probe exits. The fixed Windows 11 probe measured **533,151,744 bytes (~508.4 MiB)** peak aggregate commit while the native child was stopped at 496 MiB. This is observational evidence for that one workload; it does not set or prove a job-wide ceiling. See [09.159 report](docs/reports/09.159-windows-job-memory-peak.md), D440, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — cap active processes in the Windows C# worker (09.158)

The AppContainer Job Object now limits its process tree to **8 active processes**, in addition to the existing 512 MiB per-process commit ceiling and kill-on-close behavior. The native integration probe reached six suspended descendants (worker plus probe plus six), observed `ERROR_NOT_ENOUGH_QUOTA` on the next child, and confirmed every created child exited. Validator security integration passed **1/1**; C# game-test integration and Editor smoke passed **2/2**. This does not impose a thread-count, job-wide memory, or temporary-disk quota. See [09.158 report](docs/reports/09.158-windows-worker-process-limit.md), D439, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — verify the Windows C# worker memory boundary (09.157)

The AppContainer native-child integration now attempts committed virtual-memory allocations in 16 MiB chunks and requires Windows to reject the request before the configured 512 MiB per-process Job Object limit. This host stopped at **520,093,696 bytes (496 MiB)**; allocated regions are released immediately. The metadata-validator security integration passed **1/1**, and C# Game Tester integration/editor smoke passed **2/2**. This verifies only the tested Windows process limit; it does not establish CPU, disk, aggregate-job, or other-platform limits. See [09.157 report](docs/reports/09.157-windows-worker-memory-limit.md), D438, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — POSIX metadata descriptor boundary (09.156)

The POSIX C# metadata assembly opener is now covered for two additional safety properties: opened regular files carry `FD_CLOEXEC`, and a FIFO named with a `.dll` suffix is rejected as a non-regular file. The FIFO test keeps a temporary endpoint open so it cannot hang if nonblocking behavior regresses. The focused POSIX test passed 10 consecutive runs; the full WSL Linux CTest passed **72/72**. This remains a standalone path/read primitive: there is no Linux Editor or POSIX C# worker, and it does not prove a complete sandbox. See [09.156 report](docs/reports/09.156-posix-assembly-descriptor-flags.md), D437, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — assert 3D content in Runtime Game View (09.155)

The fixed Windows Release smoke now checks pixels inside the actual Runtime Game View against its `#121822` clear color and requires at least 64 changed pixels. It also reports the measured count; the current D3D11 test produced **49,800**. This catches a blank frame even if the BGFX adapter reports a mesh submission. All 12 related renderer smokes passed; full Release CTest passed **185/186**, with one conditional mixed-DPI skip. This is one fixed smoke scene/backend, not general gameplay visual testing. See [09.155 report](docs/reports/09.155-runtime-gameview-pixel-smoke.md) and D436.

## Stage 09 continuation — private test workspace and FD budget (09.154)

The Linux sandbox fixture now creates its temporary root atomically with owner-only permissions and verifies the mode. Its child also lowers `RLIMIT_NOFILE` to a bounded value and confirms descriptor creation stops with `EMFILE`. Ten focused repetitions and all 72 Linux tests passed; the fixture left no temp directories. This is a test harness check, not a production worker limit policy. See [09.154 report](docs/reports/09.154-linux-temp-and-fd-budget.md), D435.

## Stage 09 continuation — broaden Linux network syscall denials (09.153)

Extended the Linux sandbox fixture to check `socketpair`, `connect`, `sendto`, and `io_uring_setup` in addition to socket creation. A UDP socket is opened before seccomp is installed; later network operations on that existing descriptor must still fail with `EPERM`. The loopback target is never contacted because seccomp rejects the syscall. This does not cover every network path or inherit/close policies in a production worker. See [09.153 report](docs/reports/09.153-linux-network-denials.md) and D434.

## Stage 09 continuation — inherited descriptor hygiene fixture (09.152)

The Linux test child now uses `close_range` to retain only its report pipe and verifies that a deliberately inherited sentinel pipe is closed before filesystem/network restrictions are applied. This tests a concrete cleanup step only; no production process launcher or C# worker uses it yet. See [09.152 report](docs/reports/09.152-linux-fd-hygiene.md), D433.

## Stage 09 continuation — expand Linux filesystem denial matrix (09.151)

Extended the Linux sandbox denial fixture to test file truncation, file/directory/symlink creation, unlinking in both the project and allow-list, and rename attempts. The parent then verifies fixture bytes and paths remain unchanged. The production worker remains disabled; this still does not cover new/unhandled rights, inherited descriptors, or complete network/process isolation. See [09.151 report](docs/reports/09.151-landlock-denial-matrix.md) and D432.

## Stage 09 continuation — test-only Linux filesystem/network denials (09.150)

Added a Linux integration fixture that applies Landlock filesystem restrictions and a seccomp filter only inside a temporary child process. It verified that the fixture file inside the allow-list remains readable, an outside read is denied, writes to the project fixture and allow-listed file are denied, and creating an IPv4 socket returns `EPERM`. The focused CTest passed on this WSL host. This is a narrow denial test, not a production sandbox: unhandled/new filesystem rights, inherited descriptors, process-tree/resource limits, complete network isolation and worker integration are not covered. POSIX C# execution remains disabled. See the [09.150 report](docs/reports/09.150-landlock-seccomp-denial-fixture.md), D431, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — Linux sandbox API capability probe (09.149)

Added a read-only Linux probe for Landlock ABI, seccomp filter-action discoverability and `PR_GET_NO_NEW_PRIVS` query support. On this WSL host it reported Landlock ABI **7** and both other API checks available. A pure capability model checks **54** state/ABI combinations and deliberately keeps `worker_execution=disabled` even when all APIs are discoverable; the runtime smoke installs no policy. Linux CTest passed **71/71**. This does not prove that a sandbox can be installed or that any process is confined. See [09.149 report](docs/reports/09.149-linux-sandbox-api-probe.md), D430 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — POSIX C# worker security gate (09.148)

Recorded the threat model and acceptance gate for any future POSIX metadata worker. The current POSIX file policy/descriptor does not sandbox a process; metadata inspection, intentional Play Mode script execution and C# build steps have different trust levels. Linux worker execution must fail closed if its runtime filesystem/network/process controls are unavailable; macOS requires its own signed-App-Sandbox/helper validation. No process worker or C# execution was enabled in this step. See [09.148 report](docs/reports/09.148-posix-worker-security-gate.md), [worker security requirements](docs/CSHARP_WORKER_SECURITY.md), D429 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — bounded reads from POSIX assembly handles (09.147)

`PosixAssemblyFile::readAt` now reads directly into a caller-owned span, handles `EINTR`, caps each read to the span, rejects offsets outside `off_t`, and reports short reads/EOF. Tests cover a small chunk, end-of-file, invalid offset, and append/truncate through another handle. Linux CTest passed **69/69**; the security test passed **10 consecutive runs**. This API has no aggregate read/heap cap of its own: callers choose and own buffer sizes, and the handle is not an immutable snapshot. No worker or C# execution is connected. See [09.147 report](docs/reports/09.147-bounded-posix-reads.md), D428 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — descriptor-based POSIX DLL open (09.146)

Added an RAII POSIX file handle that walks the project root and `Library/Scripts` with `openat`, `O_NOFOLLOW`, directory handles, and a final regular-file check. The test opens a Unicode or ASCII DLL, swaps the pathname to a symlink, and verifies the already-open descriptor still reads the original file. Linux CTest passed **69/69**, with the focused path-policy test passing **10 consecutive runs**; Windows Release Editor build and the existing Win32 metadata test passed. This is a safe-open primitive only: no Linux worker/editor, sandbox, immutability against concurrent writes, or C# execution is enabled. See [09.146 report](docs/reports/09.146-posix-descriptor-open.md), D427 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — isolated POSIX metadata path policy (09.145)

Added a POSIX implementation of the C# metadata assembly path policy and a standalone Linux unit test. It accepts only normalized relative `Library/Scripts/*.dll` paths, compares POSIX path components case-sensitively, checks canonical containment and rejects symlink components; the test also covers a Unicode filename. The Linux profile's full CTest passed **69/69**. Windows Release remained green: **185 passed, 0 failed, 1 conditional mixed-DPI skip of 186 (405.27 s)**. This implementation is compiled by the POSIX unit test only: it is not connected to a Linux Editor or C# worker, and the check does not claim resistance to filesystem TOCTOU races. See [09.145 report](docs/reports/09.145-posix-metadata-path-policy.md), D426 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — honest C# metadata availability (09.144)

The Project C# capability panel now marks metadata validation ready only when the SDK, validator, platform worker and path-policy implementation are all compiled in. AI gameplay-test availability also depends on that complete metadata chain. Missing worker and path-policy reasons are shown in English and Russian. The status model exhaustively tests all 64 build-configuration combinations. Full Windows Release CTest passed **185, failed 0, and conditionally skipped 1 equal-scale mixed-DPI test out of 186 (388.70 s)**. This reports compiled configuration only; it does not add Linux Editor or POSIX worker support. See [09.144 report](docs/reports/09.144-csharp-metadata-capability-prerequisites.md), D425 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — metadata assembly path policy boundary (09.143)

Separated metadata assembly-path resolution from diagnostics orchestration behind a small policy contract. The Win32 adapter preserves UTF-8 conversion, normalized `Library/Scripts/*.dll` restriction, case-insensitive Windows comparisons, canonical containment, and reparse-point rejection. Added checks for case-variant valid paths and a similarly named sibling directory escape. Focused tests passed **3/3**; full Windows Release CTest passed **185, failed 0, 1 conditional equal-scale mixed-DPI skip out of 186 (396.87 s)**. The header compiles under WSL GCC, but there is no POSIX implementation and Linux Editor remains disabled. See [09.143 report](docs/reports/09.143-metadata-path-policy-boundary.md), D424 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — metadata worker boundary (09.142)

Moved temporary output-file ownership, bounded output reading and cleanup into the Windows metadata-worker adapter. The platform-neutral batch result leaves metadata type batching and the 128 KiB report cap in the diagnostics layer. The Windows worker security test still verifies the restricted inherited-handle list, Unicode arguments and stdin EOF; it now also checks temporary-file cleanup. Full Windows Release CTest passed **185, failed 0, and conditionally skipped 1 equal-scale mixed-DPI test out of 186 (374.97 s)**. The interface compiles under WSL GCC; no POSIX worker or Linux Editor is claimed. See [09.142 report](docs/reports/09.142-metadata-worker-output-boundary.md), D423 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — Editor process capability reporting (09.141)

The Project C# panel now distinguishes compiled child-process launch, restricted metadata-worker handle inheritance, and the AppContainer + Job benchmark runner. These are build-configuration indicators only: they do not prove the host OS policy, general sandbox effectiveness, or safety of arbitrary scripts. The capability model is platform-neutral and its unit test builds under both MSVC and WSL GCC; this does not enable or validate a Linux Editor. Full Windows Release CTest passed **185, failed 0, and conditionally skipped 1 equal-scale mixed-DPI test out of 186 (358 s)**. See [09.141 report](docs/reports/09.141-editor-native-process-capabilities.md), D422 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — Vulkan Game View evidence smoke (09.140)

Added an opt-in Vulkan run of the same AI Game Tester Game View capture-content check. This machine selected the Vulkan backend on AMD Radeon Graphics and its encoded 286×166 TGA contained **676 red, 676 green and 676 blue fixture pixels**, matching D3D11. The test returns CTest skip code 77 only when BGFX reports Vulkan unavailable. Build/configure succeeded; focused backend/evidence checks passed **3/3**; full CTest passed **184, failed 0, 1 conditional mixed-DPI skip of 185 (328.35 s)**. This covers one Windows Vulkan driver only. See [09.140 report](docs/reports/09.140-vulkan-game-view-evidence.md), D421 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — multi-texture Scene/Game View batching (09.139)

Fixed the Scene View sprite batch index range: each texture batch now uses indices local to its bound vertex subrange, so later texture groups address their own quads. The AI Game Tester Game View capture smoke now checks red, green and blue fixture pixels in the encoded 286×166 TGA (**676 of each** on Windows D3D11). Smoke-only 2D markers are isolated from unrelated 3D alpha/mask baselines; the dedicated sprite-visibility smoke continues to exercise Scene View marker behavior. Focused checks passed **8/8** and final full Windows Release CTest passed **183, 0 failed, 1 conditional mixed-DPI skip of 184 (330.24 s)**. This is not a claim of general gameplay correctness or cross-platform validation. See [09.139 report](docs/reports/09.139-multitexture-sprite-batching.md), D420 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md). Stage 09 remains open.

## Stage 09 continuation — Game View capture content smoke (09.138)

The AI Game Tester Game View evidence smoke now checks that the captured, encoded framebuffer contains the red marker sprite from its disposable Editor smoke project. Previously it validated attachment/save plumbing and a self-copied visual baseline, without asserting rendered content. The new assertion covers one known marker only; it is not a gameplay correctness test or a general visual baseline. Focused Release checks passed **4/4**; full Windows Release CTest passed **183, skipped 1 conditional mixed-DPI test, failed 0 (184 total, 352.75 s)**. Stage 09 remains open; see [09.138 report](docs/reports/09.138-game-view-capture-content-smoke.md), D419, and the [completion audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — stable Editor smoke layout at high system DPI (09.137)

Coordinate-driven Editor smoke tests now use a validated test-only UI scale of 100%, so they remain deterministic on systems whose SDL display scale is higher. The override is honored only by smoke-mode Editor launches; ordinary Editor windows continue to follow SDL, and the dedicated mixed-DPI test does not receive the override. Added direct 200% policy coverage. Also corrected a false-positive Win32 child-handle test: it now checks whether the specific parent event was signaled instead of treating a reused numeric handle as proof of inheritance. Full Windows Release CTest passed **183 tests with 1 conditional mixed-DPI skip (184 total)**. Stage 09 remains open; see [09.137 report](docs/reports/09.137-editor-smoke-dpi-stability.md), D418, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — candidate provenance and paired review 09.135

Native candidate benchmark reports can now bind a hash-verified build result to the proposal ID/hash, candidate snapshot/tree, post-build provenance, and candidate executable. Three Windows Release pairs used the isolated AppContainer + Job route and report v3; every fixed-scene image comparison had zero different pixels. The tested direct model-origin read candidate was rejected: 1000-mesh preparation p95 regressed by 33.7% and the executable grew by 512 bytes. It was not applied to production. Full CTest was affected by this session's `uiScale=2` GUI harness (109/184 passed, 73 failed, 2 conditional skips); focused candidate, AppContainer and pair checks passed. See [09.135 report](docs/reports/09.135-native-candidate-provenance-binding.md), D416, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — sandboxed native benchmark pairs 09.134

The paired native optimization runner now sends baseline and candidate through the existing AppContainer + Job supervisor; it no longer directly launches either Editor executable, including for image comparison. Four verified Scene View TGA captures are exported create-new into an empty `build/` run directory and compared locally. Focused security tests passed, and full Windows Release CTest passed **182/183** with one conditional mixed-DPI skip. The self-pair showed zero pixel differences; it is not evidence that a distinct candidate is beneficial or signed. See [09.134 report](docs/reports/09.134-sandboxed-native-benchmark-pairs.md), D414 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — dense Scene View preparation 09.131

Scene View collection now reads `MeshRenderer` and `PrimitiveRenderer` optionals directly from each `Entity` already being traversed, avoiding repeated linear `Scene::find` lookups. A separate Release candidate showed lower preparation p95 medians on the fixed 500/1000-mesh scenes; all five matched pairs had identical captures. Full-frame timing remained VSync-limited and did not establish a whole-Editor speedup. Windows Release build succeeded; CTest passed **182/183**, with one conditional mixed-DPI skip. See [09.131 report](docs/reports/09.131-dense-scene-entity-lookups.md), D413, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — native optimization experiment 09.130

Tested a hash-bound Scene View depth-sort candidate in an isolated Release snapshot under the existing AppContainer + Job benchmark harness. Across three matched pairs, all four controlled-scene pixel hashes were identical, but total mesh-preparation p95 regressed slightly on 500/1000-mesh scenes and the executable grew by 512 bytes. The candidate was rejected; production source is unchanged. See [09.130 report](docs/reports/09.130-native-depth-sort-candidate.md), D412, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — Codex CLI → local MCP → Editor (09.129)

In the ignored `build/09.102 Live Plan Review` scratch project, Codex CLI 0.174.0-alpha.17 generated one bounded cube plan and called only `astroengine.create_change_plan` on the local MCP bridge. The Editor previewed and explicitly applied it; Undo removed it, Redo restored it, and final Undo returned the in-memory scene to its initial state. The Editor exited without saving, and no `.scene` file was present. The invocation used ephemeral CLI config and a one-run auto-review override; global Codex settings and the pre-existing root `AI/` were left untouched. This verifies one CLI-to-MCP route, not arbitrary Codex desktop routing, a named provider guarantee, or all Stage 09 requirements. Release build was current; focused CTest passed **4/4**. See [09.129 report](docs/reports/09.129-codex-cli-mcp-editor.md), D411 and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — assistant-generated plan through MCP (09.128)

Generated a bounded one-cube Scene plan in this assistant session, sent it through the local MCP stdio bridge scoped to the isolated `build/09.102 Live Plan Review` project, then reviewed and applied it in the Editor. The object appeared in Hierarchy; Undo/Redo worked, and a final Undo returned the scratch scene to empty without saving it. Release build was current and focused CTest passed **4/4** after the UI run. This demonstrates assistant-generated plan content → local MCP → Editor review, but not automatic user-prompt routing inside Codex, an external model/provider, or provider permission policy. Stage 09 remains open. See [09.128 report](docs/reports/09.128-assistant-plan-through-mcp.md), D410, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — live MCP → Editor apply/history (09.127)

Ran one deterministic MCP-created Scene-plan through the local stdio bridge and the actual Editor in an isolated `build/` scratch project: preview showed one cube addition, explicit Apply created it, Undo removed it, Redo restored it, and a final Undo returned the in-memory Scene to empty. The Scene was not saved. Focused Release CTest passed **4/4**. This verifies the same-project handoff and history, but the plan text was authored for validation, not generated by an upstream model/provider; provider connectivity, permissions/policy, and production-project safety are not established. Stage 09 remains open. See [09.127 report](docs/reports/09.127-live-mcp-editor-apply-history.md), D409, and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — gap audit refresh (09.126)

The current audit reconciles the Stage 09 gaps with the 09.125 Windows Release evidence. Live model-originated MCP authoring, beneficial native-candidate provenance, general gameplay-frame visuals, Stage 08 template prerequisites, and Linux/macOS/mobile builds remain open. No user `AI/` files or product sources changed. See [09.126 report](docs/reports/09.126-stage09-gap-review.md) and [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — C# capability status (09.125)

The Project C# panel now shows whether source editing, project build, metadata validation, Play runtime, and AI gameplay tests are configured in this Editor build. Missing SDK, validator, runtime, or test-worker configuration is identified with a specific reason. Focused checks passed 4/4; full Windows Release CTest passed 182/183, with one expected mixed-DPI skip. These are build-configuration indicators; they do not prove a project is built, grant Play approval, or claim that arbitrary scripts are sandboxed. Russian labels are included. See [09.125 report](docs/reports/09.125-csharp-capability-status.md) and D408.

## Stage 09 continuation — metadata worker Win32 boundary (09.124)

Moved metadata-validator process startup, Windows command-line quoting, UTF-8 argument conversion, restricted handle inheritance and timeout handling into `CSharpMetadataWorkerWin32`. The orchestration still validates paths, batches types and reads bounded output. The 09.123 sentinel-handle test passed with this new boundary; focused regressions passed **4/4**. Full Windows Release CTest passed **181/182**, with zero failures and one conditional mixed-DPI skip. No sandbox policy or public API changed. See [09.124 report](docs/reports/09.124-metadata-worker-win32-boundary.md).

## Stage 09 continuation — metadata worker handle-inheritance test (09.123)

Extended the Windows metadata-validation test to launch a controlled fake `dotnet.exe` and verify the worker receives its intended `NUL` input and output handles, while an unrelated inheritable Event handle remains absent. It also checks parsed Unicode paths and the managed type argument. The production process launcher and its restricted handle list are unchanged. Focused test passed **1/1**; full Windows Release CTest passed **181/182**, zero failures and one conditional mixed-DPI skip. See D406 and [09.123](docs/reports/09.123-metadata-worker-handle-inheritance.md).

## Stage 09 continuation — C# project-build process service (09.122)

The Editor's project-build button now calls a small Win32 service instead of keeping PowerShell process setup in `editor/main.cpp`. It retains `pwsh.exe` lookup, non-interactive standard handles, project-root working directory, five-minute timeout, exit code, and captured log. A Windows test launches a controlled fake `pwsh.exe` and checks argument parsing for Unicode/space-containing paths and captured output. Focused regression passed **5/5**; full Windows Release CTest passed **181/182**, with one conditional mixed-DPI skip and zero failures. This remains a normal user-triggered project build, not a sandbox; metadata and game-test workers were not changed. See D405 and [09.122](docs/reports/09.122-csharp-project-build-process-service.md).

## Stage 09 continuation — Editor executable-path service (09.121)

Moved the three Editor `GetModuleFileNameW` lookups into `EditorExecutablePathWin32.cpp` behind a `Result<filesystem::path>` interface. Benchmark capture validation, optimization-report executable size, and TGA comparison preserve their prior behavior. The new path unit test passed, focused benchmark/AppContainer checks passed **4/4**, and full Windows Release CTest passed **180 passed, 0 failed, 1 conditional mixed-DPI skip of 181 in 339.25 s**. Other process and AppContainer calls remain Win32-specific; Linux Editor is still gated. See [09.121](docs/reports/09.121-editor-executable-path-service.md), D404.

## Stage 09 continuation — Editor native-service portability boundary (09.120)

Updated the current Windows/Linux Editor portability map from source and CMake inspection. Linux SDL/BGFX/Vulkan smoke exists, but `editor/main.cpp`, C# metadata worker and game-test sandbox still compile/use Win32 process and AppContainer APIs; the C# host is Windows-gated. POSIX project/save/workspace file paths are already implemented. No behavior or platform gate changed. See [09.120](docs/reports/09.120-editor-native-service-portability.md) and D403.

## Stage 09 continuation — opt-in Linux graphics smoke (09.119)

Added `ASTRO_BUILD_LINUX_GRAPHICS_SMOKE` for the local SDL3 + BGFX + Vulkan + X11 integration smoke on Linux x64; it is off by default and explicitly refuses to configure alongside `ASTRO_BUILD_EDITOR`. WSLg Release built the full portable targets and passed CTest **67/67**, including a two-frame BGFX Vulkan/X11 window smoke. Windows Editor/spike focused regression passed **4/4**. This does not enable Linux Editor or Wayland/macOS/mobile support. See [09.119](docs/reports/09.119-linux-graphics-smoke-cmake.md) and D402.

## Stage 09 continuation — stack-spike CMake separation (09.118)

SDL/BGFX/ImGui dependency setup is now in `cmake/AstroStackGraphicsDependencies.cmake`; the Windows-only stack-spike executable, AppContainer graphics probe and SDL/BGFX window-context test are in `samples/stack_spike/WindowsTargets.cmake`. Focused Windows checks passed 4/4. Full Release CTest passed 179 tests, 0 failed, with one conditional mixed-DPI skip (180 total, 353.20 s). Linux Editor remains disabled at the explicit Windows x64 MSVC dependency gate. See [09.118](docs/reports/09.118-stack-spike-cmake-separation.md) and D401.

## Stage 09 continuation — Editor platform CMake policy (09.117)

The Editor's warning flags and Windows graphics/system libraries now come from `cmake/AstroEditorPlatform.cmake`; Windows/MSVC settings are preserved, and a standalone policy fixture configures/builds on both Windows and WSL/Linux. Windows `astro_editor` relinked successfully; full Release CTest passed 179/180 with zero failures and one conditional mixed-DPI skip. Linux Editor is still not enabled: the existing 00.3 stack-spike dependency setup stops configuration first. See [09.117](docs/reports/09.117-editor-platform-cmake-policy.md) and D400.

## Stage 09 continuation — Linux Vulkan shader CMake (09.116)

The Linux Vulkan Scene View shader path now uses a build-tree CMake target to compile the ten SPIR-V outputs from the local BGFX `shadercRelease`. The WSL CMake/CTest fixture generated all ten, passed its output validation, and matched SHA-256 against the existing manual build. Windows x64 Release regression passed 179/180 tests with zero failures and one conditional equal-scale mixed-DPI skip. This is shader-generation evidence only: `astro_editor` still has a Windows/MSVC platform gate and has not been built on Linux. See [09.116](docs/reports/09.116-linux-editor-shader-cmake.md) and D399.

## Stage 09 continuation — SDL/BGFX platform diagnostics (09.114–09.115)

The Editor now validates SDL native handles before passing them to BGFX on Windows and X11, and Vulkan diagnostics create their surface through SDL instead of Win32-specific calls. Windows Release CTest passed **179/180 runnable tests**, with one conditional mixed-DPI skip; the focused SDL/BGFX bridge tests passed. A standalone WSLg X11 smoke compiled the production bridge and Vulkan diagnostic, rendered two frames on BGFX's selected `llvmpipe` device, and detected `VK_FORMAT_B8G8R8A8_UNORM`. This is not a Linux Editor build: Editor CMake, Win32 services and shader outputs remain Windows-specific; Wayland, macOS and mobile are not validated. See [09.114](docs/reports/09.114-sdl-bgfx-window-bridge.md), [09.115](docs/reports/09.115-sdl-vulkan-surface-diagnostic.md), and D397–D398.

## Stage 09 continuation — 09.110 WSL SDL/BGFX/Vulkan foundation

Installed a narrow 24-package X11/Vulkan development set in Ubuntu WSL with zero upgrades. The existing SDL3 cache built for Linux; a real WSLg X11 window supplied native handles. Local GENie then built BGFX/BX/BIMG and Linux `shaderc`; the temporary smoke initialized Vulkan, rendered two frames, and shut down. Ten Editor Scene View/ImGui SPIR-V shader binaries compiled. The Editor itself remains Windows-only and was not built on Linux. See [09.110 report](docs/reports/09.110-linux-sdl-bgfx-vulkan-probe.md), D393.

## Stage 09 continuation — 09.109 Linux graphics dependency readiness

Проверен локальный SDL3 source в WSL без установки пакетов. WSLg exposes X11/Wayland sessions, but their development headers are absent; SDL configured only dummy/offscreen video and failed its Unix desktop-window check. A broad SDL dependency install dry-run would add 51 packages and upgrade 18, so it was not applied. See [09.109 report](docs/reports/09.109-linux-graphics-dependency-readiness.md), D392. Linux Editor remains unsupported.

## Stage 09 continuation — 09.108 карта переносимости Editor

Разобраны реальные CMake, renderer, shader и Win32-зависимости после Linux configure blocker 09.107. Editor сейчас нельзя включить на Linux одним флагом: стек использует Win64 BGFX binaries, D3D11/Win32 window handle и Win32-only C# sandbox/filesystem services. Добавлены карта и порядок будущего переноса; код и зависимости не менялись. See [09.108 report](docs/reports/09.108-linux-editor-portability-map.md), D391.

## Stage 09 continuation — 09.107 Linux Editor feasibility probe

Tested the existing WSL Ubuntu 24.04 toolchain with an isolated, disconnected CMake configure for `ASTRO_BUILD_EDITOR=ON`. Configuration stops in `samples/stack_spike/CMakeLists.txt`: the current editor stack requires Windows x64 MSVC. Linux also has no SDL3/bgfx/ImGui development packages installed. No packages were installed and no dependency was fetched. Linux Editor, macOS and mobile support remain open; see [09.107 report](docs/reports/09.107-linux-editor-feasibility.md), D390.

## Stage 09 continuation — 09.106 MCP plan confirmation and Undo

In an isolated Editor-created test project, a local MCP bridge created a Scene plan in that same project's `AI/Plans`; the Editor previewed and explicitly applied it, and Undo/Redo restored and replayed the one entity change. The final state was undone and the Editor exited without saving the Scene. This was a deterministic plan authored for the test, not output from an external model provider. Focused Release checks passed 3/3. See [09.106 report](docs/reports/09.106-live-mcp-editor-confirm-undo.md), D389. Stage 09 remains open.

## Stage 09 continuation — 09.105 AI Game Tester visual clarity

Physics2D case comparison is now labeled specifically, and all provider-specific case previews say they are diagnostics rather than full gameplay frames. Focused visual/localization checks passed 7/7; full Windows x64 Release CTest passed 177/178 with zero failures and one conditional equal-scale mixed-DPI skip. Stage 09 remains open. See [09.105 report](docs/reports/09.105-game-tester-visual-labels.md), D388.

## Stage 09 continuation — 09.101 current gap review

Current review reconciles older audit notes with 09.66–09.68 and 09.90–09.100. Bounded per-case diagnostic visuals now cover Puzzle, Campaign, Save, Physics2D, Runtime Input and isolated C# tests, but these are not full rendered gameplay frames. Linux portable + glTF importer regression passes; Linux Editor, macOS and mobile are still unverified. Stage 09 remains open for live model-to-Editor confirmation evidence, grounded optimization proposal provenance/workflow, unfinished Stage 08 template prerequisites, and broader platform/gameplay coverage. See [09.101 audit](docs/reports/09.101-current-stage09-gap-review.md), D385.

## Stage 09 continuation — 09.100 Linux glTF importer regression

Using only the already staged, pinned local dependencies, configured and built `astro_gltf_importer_tests` on WSL Ubuntu 24.04/GCC 13.3. Full backend-neutral + glTF Release CTest passed **66/66 in 1.00 s**. The Linux cache still disables Editor, so it does not compile the desktop UI. Build emitted existing GCC initializer and vendored-header warnings. See [09.100 report](docs/reports/09.100-linux-gltf-importer-regression.md), D384.

## Stage 09 continuation — 09.99 Linux backend-neutral regression

Rebuilt the current portable targets in WSL Ubuntu 24.04 with GCC 13.3/CMake 3.28.3; build succeeded and CTest passed **65/65**. This configuration has `ASTRO_BUILD_EDITOR=OFF` and `ASTRO_BUILD_GLTF_IMPORTER=OFF`, so it validates shared/core/runtime code but not the Windows Editor reimport UI or importer backend. Apple/mobile checks remain open. See [09.99 report](docs/reports/09.99-linux-backend-neutral-regression.md), D383.

## Stage 09 continuation — 09.98 end-to-end glTF reimport smoke

The model-preview Editor smoke now changes only a generated PNG sidecar in its isolated temporary project, drives the same reimport action used by the UI, and requires a stable AssetId with a changed import digest. It also retains the existing alpha-composition and 3D preview assertions. Full Release CTest: **177 passed, 0 failed, 1 conditional mixed-DPI skip of 178**. See [09.98 report](docs/reports/09.98-gltf-reimport-editor-smoke.md), D382. No authored project resources are touched.

## Stage 09 continuation — 09.97 explicit glTF reimport

Project → Model Preview now has a **Reimport model / Переимпортировать модель** action. It runs the existing bounded glTF importer and updates the registered import digest; the Scene View mesh cache refreshes on its next draw. Source files are read-only to this action. Release CTest: **177 passed, 0 failed, 1 conditional mixed-DPI skip of 178**. The smoke checks the control is visible; importer integration covers changed external-buffer reimport. This is explicit refresh, not a filesystem watcher. See [09.97 report](docs/reports/09.97-explicit-gltf-model-reimport.md), D381. Stage 09 remains open.

## Stage 09 continuation — 09.96 Scene View mesh-cache freshness

GPU mesh cache entries now carry the registered model `importContentHash`; an explicit reimport that changes the digest invalidates the entity cache even when its AssetId stays stable. Missing registration also invalidates old geometry. Release CTest: **177 passed, 0 failed, 1 conditional mixed-DPI skip**; final four-scene D3D11 self-pair captured identical pixels. This does not poll source files every frame: model and external buffer edits must go through reimport. See [09.96 report](docs/reports/09.96-scene-view-reimport-cache-invalidation.md), D380. Stage 09 remains open.

## Stage 09 continuation — 09.94 Scene View model resolution

Повторные ссылки на одну модель в одном кадре Scene View теперь используют общий frame-local импорт: на переходе к тестовой сцене с 1000 мешами smoke подтвердил 1 импорт и 499 повторных использований. Геометрия между кадрами этим изменением не кэшируется. Release CTest: **177 passed, 0 failed, 1 условный equal-scale mixed-DPI skip**; финальный self-pair сохранил точные пиксельные данные в четырёх fixed scenes. Финальное повторное сравнение с P92 не удалось из-за отсутствующих provenance/CMakeCache у сохранённого старого exe; старые paired значения отмечены в [отчёте 09.94](docs/reports/09.94-frame-local-model-import-reuse.md), D378. Stage 09 остаётся открытым.

## Stage 09 continuation — 09.93 Scene View cache and geometry profile

The fixed Release benchmark now reports warm-frame mesh/primitive cache hits, misses and refreshes, plus p50/p95 cache lookup, asset resolution, CPU geometry conversion, bounds, material preparation and GPU buffer upload times. It also records one first frame after each benchmark scene transition. For 1000 meshes, all 48 measured steady-state frames had 1000 mesh-cache hits and no misses/refreshes; the transition frame had 500 hits and 500 misses, so it is not an empty-cache cold-start. The 500 miss resolutions took about **599 ms** in the transition frame, while geometry conversion, bounds and GPU upload together were around **1.26 ms**. Three Release pairs kept exact pixel hashes. Preparation p50 varied lower in p93, but full-frame ranges overlapped and instrumentation is not a performance optimization; no speedup is claimed. See [09.93 report](docs/reports/09.93-scene-view-cache-profile.md), D377. Stage 09 remains open.

## Stage 09 continuation — 09.92 Scene View preparation timings

The fixed Release benchmark now breaks Scene View preparation into collection/cache work, camera setup, sort-key generation, and stable sorting. The four per-frame phase timings are checked against the existing total and emitted as p50/p95. On the fixed 1000-mesh scene, collection/cache work dominated (median **3.966 ms**); camera setup, key generation, and sort medians were **0.004 / 0.008 / 0.015 ms**. This identifies where to profile next; the paired full-frame measurements were noisy and do not establish instrumentation overhead or a frame-speed change. See [09.92 report](docs/reports/09.92-scene-view-preparation-profile.md). Stage 09 remains open.

## Stage 09 continuation — 09.89 bounded Editor-source diff proposals

Native optimization proposals now retain compatible v1 full-file replacement for `engine/runtime`/`engine/scene` and add v2 exact-fragment proposals for only `editor/main.cpp`. V2 binds to the exact whole-file SHA-256, requires one unique nonempty old fragment, and is expanded in memory for read-only Editor preview; the snapshot builder applies it only to an isolated copy. The MCP read exception is capped at 2 MiB for that exact file. This is proposal/snapshot support, not proof of speedup or a general native-code sandbox. Verification is in [09.89 report](docs/reports/09.89-editor-native-patch-proposals.md). Stage 09 remains open.

## Stage 09 continuation — 09.88 benchmark-backed optimization target assessment

Three Windows x64 Release runs of the fixed 1000-mesh scene consistently identify mesh preparation as the measured focus: p50 **12.06–13.05 ms** versus submission **0.21–0.26 ms**; full Editor frame p50 was **29.87–34.48 ms**. The likely bounded candidate is to carry each draw item's index through the existing stable sort and remove the per-frame entity-to-index `unordered_map`, with a policy unit test for index preservation. The native proposal writer currently excludes `editor/main.cpp`, so no proposal or source edit was created. Widening that safety allowlist and snapshotting the dirty worktree need separate approval. See [09.88 assessment](docs/reports/09.88-optimization-candidate-assessment.md).

## Stage 09 continuation — 09.87 native child process boundary

The Windows security integration now launches one fixed, test-only native `.exe` from the existing no-capability AppContainer/Job worker. The child itself verifies AppContainer and Job membership, outside-file and loopback denial; a controlled hang verifies timeout termination and temporary-root cleanup. The probe is not connected to AI proposals or a generic executable API. Focused security integration passed **1/1 in 44.72 s**; full Windows x64 Release CTest passed **176/177, 0 failed, 1 conditional same-scale mixed-DPI skip in 401.95 s**. Arbitrary native proposal execution remains unproven and disabled. See [09.87 report](docs/reports/09.87-native-child-appcontainer-boundary.md).

## Stage 09 continuation — 09.86 isolated candidate build runner

Added `scripts/build-native-candidate.ps1` to validate a manifest-backed native candidate snapshot, configure a fresh Ninja/MSVC Release tree with local dependencies and CMake FetchContent disconnected, build only `astro_editor`, and verify executable provenance. Each run gets a new directory under ignored `build/`; configure/build timeouts and 4-MiB per-stream logs are enforced. The result says `built-not-executed`; the script never starts the candidate executable. The integration exercises this flow only on a small controlled CMake fixture. It does not prove OS network isolation or sandbox safety for arbitrary CMake/build scripts. No real candidate was built. Full Windows Release CTest passed **176/177** in **407.74 s**, with one conditional equal-scale mixed-DPI skip. Stage 09 remains open. See [09.86 report](docs/reports/09.86-isolated-native-candidate-build.md).

## Stage 09 continuation — 09.85 snapshot-backed build provenance

The existing provenance writer now accepts an explicit candidate snapshot manifest. It re-hashes every copied file, checks byte/file limits, validates the referenced proposal and replacement, and binds the output provenance to the exact snapshot manifest and tree. This path does not query Git, even when the snapshot has a parent repository. Fixture-backed tests passed; the candidate build and native execution remain unavailable. Full Windows Release CTest passed **176/177** (one conditional mixed-DPI skip). See [09.85 report](docs/reports/09.85-snapshot-build-provenance.md).

## Stage 09 continuation — 09.84 native candidate snapshot

Added an opt-in PowerShell snapshot builder for an existing hash-bound native proposal. It prompts before writing (`-WhatIf` is read-only), copies current Git worktree state into a unique ignored `build/native-candidate-snapshots/` directory, excludes Git/local config/build output/secrets and reparse points, verifies input and replacement hashes, and writes an unsigned manifest. It never writes to the live source and does not build or execute the candidate. The temporary-Git integration and full Windows Release CTest passed **176/177**, with zero failures and one conditional mixed-DPI skip, in **365.34 s**; the snapshot integration passed again after the final confirmation-gate change. This capability has not been run against the full user worktree. See [09.84 report](docs/reports/09.84-native-candidate-snapshot.md).

## Stage 09 continuation — 09.83 AppContainer graphics timeout

The fixed trusted SDL/BGFX probe can now deliberately hang after renderer initialization. It writes a post-init marker; the Windows supervisor verified it, terminated the Job Object at the 10-second timeout and removed temporary artifacts. Focused security integration passed **1/1 in 36.48 s**; full Windows x64 Release CTest passed **175/176**, with no failures and one conditional mixed-DPI skip, in **366.41 s**. Backend-neutral WSL Ubuntu 24.04 CTest passed **65/65 in 1.14 s**. This does not execute AI/native proposals or establish macOS/mobile support. See [09.83 report](docs/reports/09.83-appcontainer-graphics-timeout.md).

## Stage 09 continuation — 09.82 BGFX readback failure diagnostics

The trusted AppContainer probe now also runs a deliberate expected-pixel mismatch and verifies it reports `bgfx-readback-pixel-mismatch`, while the normal known-pixel readback still passes. The controlled negative case is not counted as success by itself; the integration passes only when both outcomes match expectations. Focused integration passed **1/1 in 26.05 s**; full Windows x64 Release CTest passed **175/176**, with zero failures and one conditional mixed-DPI skip, in **376.08 s**. See [09.82 report](docs/reports/09.82-bgfx-readback-failure-diagnostics.md).

## Stage 09 continuation — 09.81 BGFX framebuffer readback in AppContainer

The trusted AppContainer graphics probe cleared a 2×2 BGFX Direct3D 11 framebuffer, blitted into a CPU-readback texture, and verified the known 16-byte pixel result; the D3D11 staging check, file/network denials and worker cleanup also passed. Full Release CTest passed **175/176**, with one display-dependent skip and no failures. This still does not launch Editor or AI/native proposals. See [09.81 report](docs/reports/09.81-bgfx-appcontainer-readback.md).

## Stage 09 continuation — 09.80 D3D11 readback and worker cleanup

Inside the restricted worker a 2×2 D3D11 staging texture round-tripped a known RGBA pattern exactly; the same AppContainer run completed SDL/BGFX D3D11 init/frame/shutdown, retained file/network denial, and confirmed the temporary worker root was removed. Full Release CTest passed **175/176**, with one display-dependent skip and no failures. This is not a BGFX backbuffer capture or Editor candidate execution. See [09.80 report](docs/reports/09.80-appcontainer-readback-cleanup.md).

## Stage 09 continuation — 09.79 SDL/BGFX AppContainer smoke

A separate trusted probe loaded inside the no-capability AppContainer created a hidden SDL3 window, initialized BGFX Direct3D 11, submitted one frame, and shut down; outside-file and loopback denial checks passed in the same worker. Full Release CTest passed **175/176**, with one display-dependent skip and no failures. This still does not execute Editor code or native proposals. See [09.79 report](docs/reports/09.79-sdl-bgfx-appcontainer-smoke.md).

## Stage 09 continuation — 09.78 D3D11 AppContainer probe

The trusted Windows sandbox probe created a hardware D3D11 device inside the no-capability AppContainer (`HRESULT=0x00000000`, feature level `0xB000` / 11.0) while still denying outside-file and loopback access. This establishes device creation only; SDL/BGFX Editor startup and native candidate execution remain unverified. Full Release CTest passed **175/176** with one display-dependent skip and no failures. See [09.78 report](docs/reports/09.78-d3d11-appcontainer-probe.md).

## Stage 09 continuation — 09.77 native execution sandbox assessment

Verified the existing Windows AppContainer/Job Object boundary for the .NET metadata/game-test workers: its tests deny an outside-file read and loopback network access, and enforce a 512 MiB process-memory cap and timeout. This is not a tested sandbox for the SDL/BGFX native Editor or a native optimization candidate; no such candidate was launched. Focused security/renderer checks passed **3/3**. See [09.77 report](docs/reports/09.77-native-execution-sandbox-assessment.md).

## Stage 09 continuation — 09.76 MCP native proposal draft writer

The optional local MCP bridge can create a new `.astro-native-optimization-change` draft for an existing `.cpp/.hpp` under `engine/runtime` or `engine/scene`. It records the current source hash, accepts an optional expected hash to reject stale observations, and never modifies, builds or runs source. The offline MCP integration also passes its generated file through the production C++ reader. See [09.76 report](docs/reports/09.76-mcp-native-proposal-writer.md).

## Stage 09 continuation — 09.75 native proposal diff preview

The Editor can now load a hash-bound native optimization proposal and show the verified current source beside its replacement. Cancel closes the preview without editing the project; this screen has no Apply, Build, or Run action. Windows Release build and the focused native proposal/Editor review tests passed. See [09.75 report](docs/reports/09.75-native-proposal-diff-preview.md).

## Stage 09 continuation — 09.74 inert native optimization proposal reader

Added a bounded versioned proposal format and read-only reader for a single `.cpp`/`.hpp` under `engine/runtime` or `engine/scene`. It checks the current source hash and rejects stale or unsafe paths; it cannot edit, build or execute the candidate. Windows Release full CTest: **174 passed, 0 failed, 1 expected equal-scale mixed-DPI skip of 175**; WSL/Linux full CTest: **65/65 passed**. See [09.74 report](docs/reports/09.74-native-optimization-proposal-format.md).

## Stage 09 continuation — 09.73 native optimization candidate safety contract

The paired Release benchmark already accepts built editor binaries and validates their build manifests, but the AI bridge cannot produce native C++ proposals and running a native candidate executes arbitrary code. This substage records the required isolated, review-first workflow; no candidate was built, run, or represented as an optimization. Existing optimization unit/pair checks passed **2/2**. See [09.73 report](docs/reports/09.73-native-candidate-safety-contract.md).

## Stage 09 continuation — 09.72 Linux Release verification

The current source rebuilt in WSL2 Ubuntu 24.04 with GCC 13.3/CMake 3.28.3; all 64 backend-neutral Linux CTests passed. The focused set includes C# workspace/build-manifest and proposal/receipt checks. This validates Linux/WSL only and does not establish macOS support. See [09.72 report](docs/reports/09.72-linux-release-verification.md).

## Stage 09 continuation — 09.71 C# application receipts

After the Editor explicitly confirms a bounded C# proposal, AstroEngine verifies the written source and creates a project-local `AI/Plans/<id>.astro-csharp-applied` receipt. The receipt contains proposal/source SHA-256 values and is never overwritten. Release build and all 174 registered CTests completed: **173 passed, 0 failed, 1 expected equal-scale mixed-DPI skip**. It is unsigned local traceability, not an authenticated approval or optimization benchmark proof. See [09.71 report](docs/reports/09.71-csharp-application-receipts.md).

## Stage 09 continuation — 09.70 optimization build provenance

Windows Release builds configured with PowerShell 7 and Git now write a sidecar manifest for `astro_editor.exe`, recording its hash, Release configuration, compiler, Git commit/dirty flag and a fingerprint of tracked and non-ignored C++/C#/shader/build-script inputs. The paired optimization benchmark carries both manifests into report v2 and rejects executable/configuration changes during measurement. Release build passed; full CTest passed **173 with 0 failures and 1 expected same-scale mixed-DPI skip of 174 in 432.24 s**. This improves local traceability; the manifest is unsigned and does not prove AI authorship, exact compiler input identity, or approval. Stage 09 remains open. See [09.70 report](docs/reports/09.70-optimization-build-provenance.md).

## Stage 09 continuation — 09.69 проверенные C# sidecar-сборки

Проектный C# build manifest может явно закрепить SHA-256 до 16 локальных managed DLL из `Scripts/References/`. Сборка проверяет путь, размер и хэш, публикует зависимости в неизменяемое поколение, а AssetRegistry повторно проверяет их при запуске теста. AI Game Tester передаёт только эти файлы в одноразовую папку AppContainer worker; произвольные пути и нативные DLL не принимаются. Проверено на реальной второй C# сборке, вызываемой тестовым скриптом. Профильные проверки — **7/7**, полный Release CTest — **173 passed, 0 failed, 1 ожидаемый same-scale mixed-DPI skip из 174**. Ограничения и лог: [отчёт 09.69](docs/reports/09.69-csharp-game-test-managed-sidecars.md). Stage 09 остаётся незавершённым.

## Stage 09 continuation — 09.68 C# case visual result

Успешный изолированный C# Game Tester теперь передаёт ограниченное transient-состояние позиции Transform, и редактор показывает начальную и итоговую координаты X/Y/Z в read-only Game View, с привязкой к конкретному case и стандартным pixel-compare. Новый Windows smoke выполняет настоящий собранный C# пример через AppContainer/Job worker в одноразовом тестовом проекте. Фокусные проверки прошли **5/5**, полный Release CTest — **173 passed, 0 failed, 1 same-scale mixed-DPI skip of 174 in 394.93 s**. Временный smoke не изменяет ресурсы игрового проекта. Это диаграмма трансформации, не визуализация полного игрового кадра; Stage 09 остаётся незавершённым. Подробности и логи: [отчёт 09.68](docs/reports/09.68-csharp-case-visual-state.md).

## Stage 09 continuation — 09.67 Runtime Input case visual results

Regression cases for Physics2D and Runtime Input now have bounded transient visuals for their actual test results. Input cases show an action-by-frame state chart, capped at 128 frames and 32 actions, and can be compared through the existing visual-evidence workflow. Focused integration, localization and Editor Preview/Compare smoke passed 4/4; full Windows Release CTest passed 168 with zero failures and one expected same-scale mixed-DPI skip. The diagram shows mapped control state only; it does not run or depict gameplay scripts. Stage 09 remains open for C# visual state and broader AI/security/optimization acceptance items; see [09.67 report](docs/reports/09.67-runtime-input-case-visual-state.md) and [audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — 09.66 Physics2D case visual results

Physics2D regression cases now carry a bounded transient body-layout snapshot when deterministic replay matches. The Editor can preview it in Game View and run the same per-case pixel comparison used by Puzzle, Campaign, and Save/Load. Windows Release integration and an actual Editor UI smoke verify the visual mismatch is attached to the Physics case and the temporary baseline remains unchanged. This preview is a 2D test-collider diagram, not a render of a full gameplay scene. Stage 09 remains open: input-map/C# visual state, trusted optimization candidate generation and application, Stage 08 game-template prerequisites, live Codex workflow evidence, and macOS/mobile builds remain unresolved. See [09.66 report](docs/reports/09.66-physics2d-case-visual-state.md) and [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

## Stage 09 continuation — 09.65 Campaign/Save visual result recording

Puzzle, final-visit Campaign, and Puzzle Save/Load suite cases carry verified transient Puzzle snapshots into read-only Preview/Compare; the editor records metrics for all three case kinds, while evidence v2 stores metrics/provider identity only. Dedicated actual-UI mismatch smokes pass for all three provider types. Windows x64 Release CTest passed **166/167**, with zero failures and one expected same-scale mixed-DPI skip; Linux backend-neutral CTest passed **64/64**. Stage 09 remains open: Physics/input/C# visual state, trusted optimization candidate provenance, Stage 08 prerequisites for game templates, and macOS/mobile builds remain unresolved. See [09.65 report](docs/reports/09.65-campaign-save-visual-result-recording.md) and the [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

Stage 09.47 adds an optional automatic comparison of one current BGFX Game View frame after a project regression suite. The screenshot is compared with the read-only `Tests/AI/VisualBaselines/<id>.tga` and contributes to the saved suite report. The Editor labels this as a post-suite view check: providers execute on isolated copies, so this is not a gameplay screenshot for each case. Windows x64 Release build and full CTest: 162 passed, 0 failed, 1 expected mixed-DPI skip of 163. Details and limits: [09.47 report](docs/reports/09.47-automatic-suite-visual-check.md); Stage 09 remains open.

Stage 09.48 adds detached SHA-256 integrity checking to paired optimization reports. The verifier checks the bounded report schema, fixed scene/sample contract, and referenced TGA hashes/dimensions; the integration rejects a byte-modified copy against its original digest. This detects inconsistent evidence if the digest is retained, not a forged/recomputed report or authentic producer. Full Windows x64 Release CTest: 162 passed, 0 failed, 1 expected mixed-DPI skip of 163. See [09.48 report](docs/reports/09.48-optimization-report-integrity.md); optimization candidate generation/application and Stage 09 remain unfinished.

В 09.34–09.36 AI Game Tester получил project-local наборы поддерживаемых Puzzle, кампаний, Physics2D, input-map и Save/Load проверок. Общий отчёт включает ограниченные журналы каждого провайдера; произвольный C# и игровые скрипты не исполняются. В 09.37 Windows metadata worker перестал получать реальные профильные пути/имя пользователя из среды Editor; тест подтверждает AppContainer deny для файла/сети и перенаправление стандартных profile values во временное пространство. Это сужает утечку метаданных окружения, но не закрывает аудит Stage 09. Этап остаётся открытым. Подробности: [AI Integration](docs/AI_INTEGRATION.md), [09.37 report](docs/reports/09.37-worker-profile-isolation.md), [Stage 09 audit](docs/reports/09-stage-completion-audit.md).
Stage 09.39 adds an optional local Codex MCP stdio bridge with startup-granted read roots and new-file-only plan drafts. Stage 09.40 adds reviewed plans for changing an existing primitive's shape/visibility via the existing typed command. Stage 09.41 lets the bridge create a hash-bound, inert C# change proposal for an explicitly granted script; it does not edit, build or run that code. Stage 09.42–09.43 adds paired Release 3D benchmark evidence with bounded TGA capture and pixel comparison when both binaries support it. Stage 09.76 adds an inert native proposal writer. Reports remain unsigned, omit gameplay behavior, and never auto-accept a candidate. A machine-local project config enables five tools with per-call approval; CLI discovery and offline bridge tests pass, but a live desktop tool call is not yet verified. Reading files through an AI client may send their contents to its model. See [Codex MCP bridge](docs/CODEX_MCP_BRIDGE.md), the [09.39 report](docs/reports/09.39-codex-mcp-stdio-bridge.md), [09.40 report](docs/reports/09.40-ai-primitive-renderer-plan.md), [09.41 report](docs/reports/09.41-codex-csharp-proposal-bridge.md), [09.43 report](docs/reports/09.43-benchmark-visual-pair.md), and [09.76 report](docs/reports/09.76-mcp-native-proposal-writer.md).

Latest generic Release regression after 09.44: **162 passed, 0 failed, 1 skipped of 163 in 178.18 s**. Only the mixed-DPI smoke skipped because attached displays shared the same scale. The 09.43 Scene View-only capture produces identical pixels for all four fixed benchmark scenes in a same-binary control; it does not prove gameplay or cross-build acceptance. Stage 09 remains open: Editor-wide gameplay execution/telemetry, automatic visual checks, trusted optimization candidate generation/application and Stage 08 prerequisites for templates are not complete. Read-only MCP list/read is now verified; model-generated plan and live Editor Apply are not.

Stage 09.45–09.46 connects project-authored C# gameplay scenarios to the Editor AI Game Tester and captures bounded UTF-8 Console output from the isolated worker. A fresh registered build and attached ScriptBehavior are required; the lifecycle runs against a temporary Scene copy in the Windows AppContainer/Job Object worker, then checks the authored Transform expectation and adds at most 3 KiB of stdout to the local case diagnostic. Full Release suites passed: generic **162/163 in 180.91 s**, C#-enabled **166/167 in 219.20 s**; the only skip in both is mixed-DPI with equal display scales. Screenshots, sidecar assemblies, untrusted in-process Play and non-Windows validation remain unsupported. See [09.45](docs/reports/09.45-csharp-game-tester.md), [09.46](docs/reports/09.46-csharp-game-test-logs.md); Stage 09 remains incomplete.

В 09.38 оптимизационный review дополнительно требует совпадающие fingerprints сцены и окружения, а также одинаковое ненулевое число измерений для baseline/candidate. Это предотвращает случайное сравнение разных прогонов, но не подтверждает подлинность переданных чисел. Проверки: **161 passed, 0 failed, 1 skipped из 162** в полном Release CTest; пропуск — mixed-DPI при одинаковом scale дисплеев. Подробности: [09.38 report](docs/reports/09.38-optimization-context-pairing.md). Этап 09 остаётся открытым; полный аудит — [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

Stage 09 contains a restricted AI Change Review, deterministic Game Tester providers, Editor plan-file review, a local opt-in Codex MCP stdio bridge, Runtime fixed-step input-map tests and a 3D frame benchmark. The Editor can read `.astro-codex-plan` only from granted `AI/Plans`, show a dry-run diff and apply only after separate confirmation. A bounded `.astro-csharp-change` proposal can preview and replace one existing `Scripts/*.cs` file after a second confirmation and source-hash check; it never compiles or runs proposed code. Project-local `.astro-runtime-input-test` scenarios run from the AI Game Tester and assert normalized physical controls/action edges without running scripts. Test evidence can attach full Editor or isolated BGFX Game View screenshots. Trusted host fixed-step callbacks can also emit bounded UTF-8 logs into runtime test reports. These are bounded subsystems, not an autonomous AI agent or OS security sandbox. General Editor gameplay execution/log collection, automatic per-scenario visual checks, candidate optimization generation/application and Stage 08 prerequisites for game templates remain incomplete; Stage 09 is still in progress. The current desktop session verified MCP path listing and a bounded README read, but not a model-generated plan or live Editor Apply. See [AI Integration](docs/AI_INTEGRATION.md), [Codex MCP bridge](docs/CODEX_MCP_BRIDGE.md), [09.95 report](docs/reports/09.95-live-mcp-read-check.md), [09.39 report](docs/reports/09.39-codex-mcp-stdio-bridge.md), [09.28 report](docs/reports/09.28-runtime-test-log-capture.md), [Stage 09 audit](docs/reports/09-stage-completion-audit.md).

В 09.16 добавлена локальная функция явного чтения project files с default-deny grants и ограничениями путей/размера. В 09.33 она дополнена эвристическим отказом на распространённые признаки встроенных ключей и токенов. Это не полный поиск секретов и не OS sandbox; файлы не отправляются наружу. Полный Release CTest текущего среза: **160 passed, 0 failed, 1 skipped из 161 за 170.67 s**; [отчёт 09.33](docs/reports/09.33-codex-embedded-secret-screen.md) и [аудит Stage 09](docs/reports/09-stage-completion-audit.md).

В 09.20 добавлены ограниченный UTF-8 формат плана и панель Editor для импорта из `AI/Plans`, просмотра diff и отдельного подтверждения. Подробности и фактические результаты проверок указаны в [отчёте 09.20](docs/reports/09.20-codex-plan-file-format.md); полный статус и оставшиеся критерии — в [аудите Этапа 09](docs/reports/09-stage-completion-audit.md).

В 09.3ak добавлен Runtime Game View GPU smoke для MASK без текстуры: тестовый Play-примитив проходит через не-текстурированный vertex-color shader Runtime BGFX адаптера. Проверяются один реальный adapter draw, ноль texture submissions/cache, cutout coverage и framebuffer/window readback с alpha. Focused Runtime Game View tests прошли **3/3**; полный Release CTest — **136 passed, 0 failed, 1 skipped из 137**. Пропущен mixed-DPI тест из-за одинакового масштаба доступных дисплеев. Проверен Windows x64/D3D11; lit Runtime MASK варианты и другие backend не проверялись. См. [отчёт 09.3ak](docs/reports/09.3ak-runtime-mask-vertex-color.md).

В 09.3aj Scene View получает отдельный GPU smoke для **unlit vertex-color MASK**: тест принудительно подаёт тестовый mesh через color shader (не 1×1 texture), проверяет ровно один submission целевой сущности и BGFX framebuffer против снимка окна вместе с alpha. Новый smoke и оба lit MASK smoke прошли **3/3**; прежняя MASK-регрессия — **6/6**; полный Release CTest — **135 passed, 0 failed, 1 skipped из 136**. Пропущен тест mixed-DPI из-за одинакового масштаба подключённых дисплеев. Полная матрица четырёх Scene View shader-вариантов теперь покрыта на Windows x64/D3D11; Runtime и другие GPU/backend остаются отдельными проверками. См. [отчёт 09.3aj](docs/reports/09.3aj-unlit-mask-color-smoke.md).

В 09.3ag исправлен MASK alpha output: прошедший cutoff фрагмент выводит alpha=1; Scene/Game readback учитывает alpha. Полный Release CTest прошёл при Windows scale 125% (**133/133**) и при 100% (**132 passed, 1 ожидаемый skip**). В 09.3ah проверена матрица alpha smoke: имеющиеся fixtures подтверждают unlit vertex-color и unlit textured, но не lit варианты, поскольку glTF fixture не содержит NORMAL и нет активного света. Это ограничение задокументировано; рекомендуемый следующий шаг — отдельные lit MASK fixtures и smoke для текстурированного и vertex-color путей. См. [отчёт 09.3ah](docs/reports/09.3ah-mask-shader-coverage-assessment.md).

В подэтапе 09.3n Hierarchy получила групповое переподчинение: Ctrl+Click формирует выбор, перетаскивание переносит выбранные верхние корни одной транзакцией `entity.reparent_many`. Локальные Transform сохраняются, выбранные предок и потомок не переносятся дважды, Undo/Redo отменяет или повторяет всю группу. Smoke проверяет ввод, историю и сохранение/повторное открытие сцены; подробности — [отчёт 09.3n](docs/reports/09.3n-group-reparent.md).

Подэтап 09.3p добавил групповой Inspector для локального Transform: смешанные значения отмечаются явно, поля изменяются относительно родителя, а применение всей группы использует одну транзакцию с Undo/Redo и сохранением сцены. Редакторы остальных компонентов относятся только к основному выбранному объекту. См. [отчёт 09.3p](docs/reports/09.3p-multi-transform-inspector.md).

Подэтап 09.2 добавляет локальный read-only Codex adapter: он отдаёт снимок активной загруженной сцены и каталог зарегистрированных команд, а также проверяет ссылки команд в описательном плане. Адаптер не подключён к сетевому/JSON-транспорту, не читает дерево файлов и не исполняет план. Подробности и ограничения — в [AI integration](docs/AI_INTEGRATION.md) и [отчёте 09.2](docs/reports/09.2.md).

Срезы 09.3b–09.3g расширяют панель **AI Change Review**: она показывает diff переименования сущности или видимости уже назначенного SpriteRenderer, а также позволяет проверить и подтвердить создание встроенного 3D-примитива, Camera3D и изменения её объектива/активного выбора. До подтверждения Scene не меняется; после применяется существующая транзакционная команда с Undo/Redo и сохранением сцены. В 09.3i добавлена typed-транзакция `entity.set_transform`, а 09.3j подключает к ней AI review: пользователь редактирует локальные позицию, вращение и масштаб, просматривает diff и подтверждает применение. Для сущности с Camera3D UI отдельно показывает вычисленную мировую позицию, цель и up-вектор. Перед подтверждением сверяется ID Transform и вся цепочка родителей; устаревший preview отклоняется. См. [Command API](docs/COMMAND_API.md), [интеграцию AI](docs/AI_INTEGRATION.md) и [отчёт 09.3j](docs/reports/09.3j-transform-review.md).

В 09.3k AI Change Review также умеет предложить нового родителя сущности и показать число затрагиваемых потомков. После подтверждения команда `entity.reparent` сохраняет локальный Transform и связи внутри поддерева; мировая поза вычисляется по новой иерархии. Preview перед применением повторно сверяет исходную/целевую цепочки и снимок всего поддерева, поэтому устаревшее предложение отклоняется. Для сущностей с Camera3D показываются мировые позы до/после. Это операция текущего Scene и локальный UX внутри Editor, не граница безопасности. См. [Command API](docs/COMMAND_API.md), [AI Integration](docs/AI_INTEGRATION.md) и [отчёт 09.3k](docs/reports/09.3k-entity-reparent-review.md).

07.2cd assessed Scene/Game transparency and presentation. Current BGFX 3D BLEND shaders encode RGB before blending into ordinary BGRA8, so the overlap is not linear-light correct; the opaque viewport is then passed through ImGui unchanged. BGFX in the local cache exposes a capability-gated sRGB attachment path, but it is not yet tested on this adapter. 2D sprite textures/tints must join any color-managed target change to avoid double encoding. No runtime behavior changed. Baseline focused Release CTest: **14/14 passed**. See [07.2cd assessment](docs/reports/07.2cd-alpha-blend-target-assessment.md).

07.2cc corrected the optional BGFX color transfer path: CPU-prepared base-color textures stay linear BGRA8, shader decode is no longer repeated, material factors are applied once, and shaders encode RGB for ordinary BGRA8 output. A Windows x64/D3D11 GPU screenshot smoke verifies four production shader paths exactly: unlit texture 93, lit texture 66, unlit vertex-color 128, lit vertex-color 66. Full Release CTest: **110 passed, 0 failed, 1 skipped of 111** (mixed-DPI display pair unavailable). BGFX alpha blending into ordinary BGRA8 remains a known color-management limitation; this is not PBR or cross-backend validation. See [07.2cc report](docs/reports/07.2cc-bgfx-color-transfer.md).

В 07.2bu Runtime BGFX Game View поддерживает ограниченный MASK-путь для base-color материалов: alpha cutoff применяется в текстурированном и vertex-color shader, а texture mip chain строится с сохранением alpha coverage. Детерминированный Play smoke с прозрачным checker подтвердил 2 BGFX texture submissions, отсутствие fallback и видимые cutout texels. Windows x64/D3D11 полный CTest: **108 passed, 1 skipped из 109**. BLEND и прочие неподдержанные PBR/UV пути остаются на Editor renderer. [Отчёт 07.2bu](docs/reports/07.2bu-runtime-bgfx-mask.md).

В 07.2bt Runtime BGFX Game View проверяет все четыре glTF mip min-filter mode на сильно уменьшенной checker-текстуре: `NEAREST_MIPMAP_NEAREST` (9984), `LINEAR_MIPMAP_NEAREST` (9985), `NEAREST_MIPMAP_LINEAR` (9986), `LINEAR_MIPMAP_LINEAR` (9987). Фильтры реально передаются в sampler, тест также сверяет диапазон видимых пикселей текстуры. Windows x64/D3D11 Release: четыре новых smoke прошли; финальный полный повтор — **107 passed, 1 skipped из 108**. Предыдущий единичный сбой `editor.asset_model_preview.smoke` не воспроизвёлся в 10 повторах и повторном полном CTest; код не менялся. Mixed-DPI пропущен без подходящих дисплеев. [Отчёт 07.2bt](docs/reports/07.2bt-runtime-bgfx-mipmap-comparison.md).

![Scene View с видимым 3D-примитивом и назначенным проектным материалом](docs/reports/07.2bi-primitive-material-game-view.png)

Для встроенных 3D-примитивов Inspector позволяет назначить зарегистрированный проектный материал. Назначение сохраняется, поддерживает Undo/Redo и используется в Scene/Game View. См. [3D rendering](docs/3D_RENDERING.md) и [формат сцен](docs/FILE_FORMATS.md).

Подготовка 3D объектов из Scene выделена в backend-neutral CPU render packet. При включённом `ASTRO_BUILD_RUNTIME_BGFX_3D` Game View во время Play передаёт поддерживаемые opaque сцены BGFX adapter. Для project и local external glTF base-color textures поддерживаются UV0 и четыре min-фильтра mip-chain в ограниченном opaque subset; alpha/PBR/UV-transform пути остаются на Editor renderer. WIC читает внешние пути после canonical containment check внутри `Assets`. Runtime Game View smoke проверяет фактическую mip-текстуру и цветной результат; подробности — [07.2bs](docs/reports/07.2bs-runtime-bgfx-mipmap.md), [07.2bq](docs/reports/07.2bq-runtime-bgfx-gltf-source-texture.md) и [07.2bp](docs/reports/07.2bp-runtime-bgfx-textured-game-view.md).

В Hierarchy можно добавить встроенные 3D-фигуры через меню «+ Примитив 3D»: куб, плоскость, сферу или цилиндр. Выбранную форму и видимость можно менять в Inspector; размер и положение задаются через Transform. Создание, изменение и удаление поддерживают Undo/Redo. Геометрия создаётся в памяти, файлы в `Assets` не создаются. Подробности: [3D rendering](docs/3D_RENDERING.md), [отчёт 07.2bf](docs/reports/07.2bf-primitive-inspector-authoring.md).

В «Открыть проект» кнопка «Обзор…» выбирает файл `project.astro`. В «Новый проект» она выбирает существующий родительский каталог; редактор создаёт в нём новую папку с указанным именем проекта. Если папка с таким именем уже есть, она не перезаписывается. Проверка: [07.2bc](docs/reports/07.2bc-project-path-browse.md).

В 07.2bb правый orbit и средний pan основной Scene View продолжаются после выхода курсора за viewport, если drag начат внутри; отпускание завершает capture, внешние нажатия игнорируются. SDL smoke подтверждает `sceneViewRightDrag=1`, `sceneViewMiddleDrag=1`, `sceneViewOutsidePressIgnored=1`, `sceneViewDragReleased=1`. Windows x64 Release/BGFX D3D11: focused CTest **5/5 за 6,24 с**, полный **96/96 за 129,49 с**. Ввод синтетический, через SDL/ImGui очередь; физическая мышь и другие backends не проверялись. [Отчёт 07.2bb](docs/reports/07.2bb-scene-view-drag-capture.md).

В 07.2ba правый orbit и средний pan выбранной модели в Project продолжаются при выходе курсора за изображение, если drag начался внутри preview. Нажатие снаружи не начинает вращение/сдвиг; отпускание и смена asset сбрасывают захват. SDL smoke подтвердил все четыре условия (`sdlRightDrag=1`, `sdlMiddleDrag=1`, `outsidePressIgnored=1`, `dragReleased=1`), 2 234 пикселя модели. Release CTest: focused **5/5 за 9,39 с**, полный **96/96 за 129,06 с**. Синтетический SDL input, не физическая мышь. [Отчёт 07.2ba](docs/reports/07.2ba-project-preview-drag-capture.md).

В 07.2az расширен model preview smoke: изолированный 864×608 Editor принимает через SDL/ImGui раздельные synthetic right-drag и middle-drag события; тест подтвердил изменение yaw и focus камеры (`sdlRightDrag=1`, `sdlMiddleDrag=1`). Модель осталась видимой — screenshot crop 2 313 пикселей. Release сборка успешна, focused CTest **5/5 за 9,22 с**, полный **96/96 за 128,57 с**. Это автоматизированный SDL event-path тест, не физический mouse input. [Отчёт 07.2az](docs/reports/07.2az-project-preview-mouse-input.md).

В 07.2ay исправлена прокрутка Project dock после resize: при изменении размера панели прокрутка снова позиционирует выбранный model viewport. Release smoke теперь заканчивает при 864×608 и сверяет полный прямоугольник изображения с активной ImGui clip area; подтверждено `viewportFullyVisible=1`, 2 202 видимых пикселя модели при UI scale 1,25. Сборка прошла, focused CTest **5/5 за 9,44 с**, полный **96/96 за 129,11 с**. Лог проверки: [07.2ay](docs/reports/07.2ay-project-preview-resize.md).

В 07.2ax вручную открыт изолированный Project glTF preview с двумя разнесёнными primitives и source material; реальное колесо мыши меняло масштаб. Preview в узкой панели сохраняет aspect 4:3. Подтвердить orbit/pan правой/средней кнопкой средствами текущей UI automation нельзя; поддерживается только левый drag. Пользовательские OBJ/FBX проверены только на наличие, не изменялись и текущим importer-ом не поддерживаются. Полный Release CTest после проверки **96/96 за 122,80 с**; подробности и ограничения — [отчёт 07.2ax](docs/reports/07.2ax-manual-model-preview-review.md).

В 07.2aw smoke проекта теперь проверяет модель с двумя glTF primitives, два BGFX draw submissions, Frame All и фактическое изменение orbit/pan/zoom камеры в изолированном Project viewport. Сцена создаётся во временном каталоге теста. Windows Release focused CTest **5/5 за 16,76 с**, полный CTest **96/96 за 123,28 с**; сборка прошла. Отчёт: [07.2aw](docs/reports/07.2aw-model-preview-controls.md).

В 07.2av выбранная glTF-модель получила отдельный BGFX 3D viewport в Project: камера автоматически кадрирует модель; правая кнопка вращает, средняя сдвигает, колесо приближает/отдаляет. Preview использует отдельные view/framebuffer и GPU cache, не меняет редактируемую сцену и исходники. Windows Release CTest: focused **5/5**, полный **96/96 за 123,80 с**; model screenshot smoke измерил **2 178 видимых пикселей**. Подробности — [отчёт 07.2av](docs/reports/07.2av-project-model-viewport.md).

В 07.2au Project показывает миниатюру выбранного зарегистрированного изображения и статистику геометрии выбранной модели (meshes, primitives, vertices, indices). Для моделей это информационный обзор, не отдельный 3D viewport. Изображение читается из проверенного cache, glTF — через текущий importer; исходные Assets не изменяются. Windows Release CTest: focused **5/5**, полный **96/96 за 131,11 с**; логи и ограничения — [отчёт 07.2au](docs/reports/07.2au-asset-previews.md).

В 07.2at окно Project получило первый read-only Asset Browser: он показывает зарегистрированные images, models, materials и scripts, ищет по UTF-8 подстроке пути или десятичному AssetId и фильтрует по типу. Каталог строится из AssetRegistry, сортируется по ID и использует clipping списка. Он не сканирует диск, не открывает и не изменяет ресурсы. Детали — [отчёт 07.2at](docs/reports/07.2at-read-only-asset-browser.md).

В 07.2as диагностика Game View может выбрать зарегистрированную модель или материал в Project: отображаются тип, AssetId и registry-relative source path. Ссылка показывается только после повторной проверки активного корня проекта и AssetRegistry; отсутствующие ресурсы остаются без ссылки. Файлы не открываются и не изменяются. Windows Release CTest прошёл **93/93**; подробности и ограничения — [отчёт 07.2as](docs/reports/07.2as-game-view-registered-asset-navigation.md).

В 07.2ao Game View выводит 3D MeshRenderer из активной Camera3D: world-поза камеры иерархически компонуется из Transform, а view/projection строятся по размеру framebuffer. Scene View сохраняет отдельную orbit-камеру; 2D-спрайты Game View остаются ортографическим overlay. Release CTest прошёл **89/89 за 116,02 с**. Ограничения BGFX-пути и отсутствие Game View material rendering записаны в [отчёте 07.2ao](docs/reports/07.2ao-active-camera-game-view.md).

В 07.2ap Game View показывает локализованную диагностику 3D поверх кадра. Release smoke проверяет отсутствие активной камеры и вырожденный Transform камеры, а unit-тест — русский текст диагностик. Результаты и ограничения записаны в [отчёте 07.2ap](docs/reports/07.2ap-game-view-diagnostics.md).

В 07.2aq диагностики 3D Game View также появляются в общем окне Diagnostics. Для ошибки активной камеры Console может выбрать её сущность и перевести Hierarchy к ней; если активной камеры нет, показывает и позволяет выбрать Camera3D-кандидатов. Полный отчёт: [07.2aq](docs/reports/07.2aq-game-view-diagnostics-console-navigation.md).

В 07.2ar ошибки подготовки конкретного 3D mesh/material в Game View показывают связанную сущность и позволяют перейти к ней в Hierarchy. Сообщения без достоверного EntityId остаются без ссылки; рендеринг остальных объектов продолжается. [Отчёт 07.2ar](docs/reports/07.2ar-game-view-mesh-diagnostic-navigation.md).

В 07.2an Inspector позволяет добавлять/удалять Camera3D, редактировать lens-поля через typed transactional commands с Undo/Redo и назначать единственную активную камеру; формат Scene v9 мигрирует v8 Camera3D v1 как неактивную. Smoke и integration-тесты проверяют UI, выбор, сериализацию и транзакции. [Отчёт 07.2an](docs/reports/07.2an-active-camera-inspector.md).

В 07.2am добавлена сохраняемая основа 3D камеры на уровне сцены: Camera3D хранит поле зрения и near/far clipping planes, а поза остаётся у существующего Transform сущности. Scene-файл обновлён до v8; файлы v1–v7 читаются без добавления камеры и переписываются только при явном сохранении. Обнаружено и исправлено отсутствие Ninja header dependencies при русской локали MSVC: для неё задаётся `ASTRO_MSVC_SHOWINCLUDES_PREFIX`. Полная чистая Release сборка и CTest прошли **88/88**. [Отчёт 07.2am](docs/reports/07.2am-scene-camera-component.md).

В 07.2al добавлен автоматический mixed-DPI smoke реального SDL окна: тест находит подключённые дисплеи с разными content scale, переносит Editor между ними и подтверждает фактический scale ImGui в обоих направлениях. На текущей машине переход `1@1.25 → 2@1.0 → 1@1.25` прошёл; вперёд SDL display/scale events не пришли, поэтому per-frame опрос масштаба остался необходимым fallback, а обратный переход сообщил оба события. После проверки настроек Release CTest повторно прошёл **88/88 за 113,63 с**. Scale, разрешение и ориентация активного дисплея в Settings недоступны; глобальный Custom scaling не менялся, полный прогон при 100% не подтверждён. [Отчёт 07.2al](docs/reports/07.2al-mixed-dpi-window-transition.md).

В 07.2ak исправлена проверка компактного Scene/Game smoke: при 125% оба alpha-ramp теста проходят, а общая 2D-проверка больше не требует видеть спрайты, перекрытые 3D-мешами в compact Scene View; обычный `editor.smoke` продолжает проверять красный, синий и blend маркеры. Геометрическое ограничение окна вынесено в unit policy и подтверждается SDL display-change smoke. Windows Release: полный CTest **87/87 за 108,06 с** на фактическом `displayScale=1.25`. Вернуть системный масштаб в Settings не удалось: список масштаба открывал страницу Custom scaling с пустым полем; это поле не применялось. Поэтому полный регресс при 100% после 07.2aj не подтверждён. [Отчёт 07.2ak](docs/reports/07.2ak-window-geometry-and-compact-smokes.md).

В 07.2ai Editor применяет `SDL_GetWindowDisplayScale()` к ImGui шрифту и размерам style. В 07.2aj стартовое окно ограничено рабочей областью дисплея, compact ширина выбирает отдельные dock-пропорции, Game View ограничивается окном. Первый полный прогон 07.2aj при 125% дал 84/86; оба compact alpha smoke затем разобраны и исправлены в 07.2ak. Полный текущий CTest — 87/87 при 125%; подтверждённого прогона после возврата к 100% пока нет. Подробности: [отчёт 07.2aj](docs/reports/07.2aj-responsive-editor-layout.md), [07.2ai](docs/reports/07.2ai-editor-dpi-scaling.md) и [07.2ak](docs/reports/07.2ak-window-geometry-and-compact-smokes.md).

AstroEngine is a universal modular 2D/3D game engine and editor in development. Its intended differentiator is AI-assisted game creation through the same typed project operations used by the GUI, with reviewable changes, validation and tests. Puzzle is the current vertical-slice example, not the product's genre limit. Unity/Godot/Unreal/CryEngine are long-term breadth references; current implementation status is recorded below and in [PRODUCT_REQUIREMENTS.md](docs/PRODUCT_REQUIREMENTS.md).

The optional 07.1 3D prototypes add bounded glTF static geometry import and Scene references, plus an Editor-only BGFX preview in Scene View. In 07.1g, right-drag orbits, middle-drag pans, the wheel zooms, and **Frame All** fits visible mesh bounds after hierarchy transforms. The 07.1h smoke checks two visible meshes, an unresolved asset diagnostic, their combined framing, and coarse mesh pixel coverage inside a cropped Scene View screenshot. The 07.1i `astro_editor.exe --benchmark-3d` profile measures mesh CPU preparation/submission and full Editor frame timings on deterministic scenes with 1/100/500/1000 meshes; on the current Windows D3D11 host, the 1000-mesh Scene View pass used 1.42–1.60 ms CPU p50 and the complete editor frame remained about 16.65–16.68 ms p50 with VSync. These are machine-specific observations, not performance budgets. 07.2b adds the versioned material value format and registry; 07.2c imports a supported glTF metallic-roughness subset, primitive material indices, and typed source image references. 07.2d adds a project material override on a Scene primitive, a typed Undo/Redo command, and Scene v7 migration; 07.2e exposes the source slot, registered material choices, and link diagnostics in Inspector. 07.2f adds a separate standalone BGFX flat-tint smoke, and 07.2g adds validated optional normals and UV0 to mesh import. 07.2h adds shared bounded WIC decoding and a BGFX base-color texture sampling smoke. 07.2i tests sRGB decoding, linear `baseColorFactor` multiplication, linear BGRA8 preparation and sRGB backbuffer output. In 07.2j–07.2k, Editor Scene View previews a project override or glTF source base-color material with vertex-color fallback and diagnostics. 07.2l makes the active preview source visible in Inspector. 07.2m assessed sampler support; 07.2n applies glTF source base-color wrap/filter and `KHR_texture_transform`; 07.2o adds v2 project material sampler/UV authoring with v1 read migration and explicit safe save. 07.2p adds bounded linear-space mip generation and a shared, reference-counted Scene View texture cache for all six minification filters. 07.2q assessed alpha modes and 07.2r implements bounded `OPAQUE`, `MASK` and `BLEND` rendering in the Windows Editor Scene View with stable far-to-near object ordering. 07.2s adds premultiplied-alpha BLEND mips and MASK cutoff-coverage preservation; 07.2t verifies actual D3D11 pixels below, at and above the MASK cutoff; 07.2u tests a split alpha texture at two scales; 07.2v adds checker and center-hole alpha patterns; 07.2w checks coverage precision on binary alpha inputs; 07.2x adds partial-alpha patterns and a cutoff sweep; 07.2y adds two D3D11 Scene View minification smokes using partial alpha; 07.2z tests cutoffs 0.25 and 0.75 at both minification scales. Game View, other texture roles, full PBR, lighting and shadows remain unsupported. See the [3D rendering guide](docs/3D_RENDERING.md), [07.2z report](docs/reports/07.2z-partial-alpha-mask-cutoff-smoke.md), and [07.2z tests](docs/TESTING.md#072z-partial-alpha-mask-cutoff-minification-sweep).

07.2aa проверяет mip-фильтрованный D3D11 MASK на 8-битных alpha-значениях по обе стороны cutoff 0,5: 127/255, 128/255 и 129/255 при UV-scale 2 и 4. 128/255 — первый представимый UNORM8 уровень выше 0,5; точного 0,5 байт не кодирует. [Отчёт](docs/reports/07.2aa-mask-cutoff-edge-smoke.md).

07.2ab проверяет одну mip-фильтруемую текстуру с вертикальными alpha-полосами 127/128/129/127 при cutoff 0,5 и UV-scale 2/4: в обоих запусках MASK-области сосуществуют с видимой подложкой через отброшенные полосы. Это smoke текущего Windows D3D11 пути, не golden image или проверка точного mip LOD. [Отчёт](docs/reports/07.2ab-mixed-mask-boundary-smoke.md).

07.2ac проверяет гладкую alpha-рампу 112–143 около cutoff 0,5 с mip-фильтрацией на UV-scale 2/4; оба smoke подтверждают MASK и проходящую подложку. Результат относится только к текущей Windows D3D11 Scene View. [Отчёт](docs/reports/07.2ac-mask-cutoff-transition-smoke.md).

07.2ad добавляет 64 пространственные колонки к ramp smoke и проверяет, что на стороне alpha ниже cutoff преобладает blend-through, а на стороне выше — MASK, с повторным чередованием после Repeat UV scale. Валидация остаётся count-based и ограничена текущим Windows D3D11. [Отчёт](docs/reports/07.2ad-mask-spatial-transition.md).

07.2ae прогоняет near/far spatial MASK ramp smoke на окнах 900×650, 1100×720 и 1440×900; последний запрашивает high-pixel-density SDL surface. Проверка перешла на относительную плотность пикселей в bins. Все 6 вариантов прошли, полный Release CTest — 84/84. Текущий экран сообщил density 1.0, поэтому проверка другого физического DPI ещё требуется. [Отчёт](docs/reports/07.2ae-window-density-spatial-smoke.md).

Начало разработки модульного 2D/3D-движка на C++20. Headless-приложение выводит информацию о запуске. В `astro_core` есть базовые сервисы, ModuleRegistry, typed EventBus, TimeService/fixed timestep, typed CommandRegistry и in-memory транзакции/Undo/Redo. Optional Windows editor показывает Hierarchy, Inspector с Name и SpriteRenderer, сохраняет Astro Scene v7 и показывает WIC image preview. Scene v7 хранит ScriptBehavior-ссылки; Asset index v4 объединяет IDs ресурсов и разрешает зарегистрированный Script AssetId в source/type/assembly/runtimeconfig. При включённом optional C# host Editor после односессионного согласия запускает lifecycle enabled ScriptBehavior в изолированном Play. Подэтап 04.15 добавил базовую C# Code workspace для файлов проекта: просмотр `Scripts/**/*.cs`, создание/открытие/сохранение UTF-8, подтверждение при переключении грязного документа и запуск существующей сборки с диагностикой/переходом к строке. Редактор не имеет подсветки синтаксиса, LSP или отладчика; C# build доступен только в конфигурации с локальным SDK/host support. Core API поддерживает nested prefabs, overrides и обновление экземпляров; UI управления префабами ещё нет. Scene/Game View отображают иерархические SpriteRenderer; Game View поддерживает изолированный Play и optional Puzzle sample с ручными SaveStore-слотами. Это не полноценные игровые шаблоны. WIC loader пока ограничен Windows.

Для editor integrations доступен начальный in-process C++ `AIEditorApi`: каталог реально зарегистрированных команд, typed validation и вызов через общий CommandRegistry. Это пока не Codex adapter, JSON/network API или security boundary; детали и ограничения в [COMMAND_API.md](docs/COMMAND_API.md) и [AI_INTEGRATION.md](docs/AI_INTEGRATION.md).

В продуктовое ТЗ внесено P15: отдельная встроенная Code workspace для ручного редактирования игровых скриптов на C#. В 04.5–04.6 проверен экспериментальный Windows x64 C++ host через .NET `hostfxr` и versioned ABI v1. В 04.7 Scene v5 сохраняет ScriptBehavior; 04.8–04.10 связывают его с project build; 04.12 добавил одноразовое Editor-согласие; 04.13 подключил lifecycle в RuntimeSession. Подэтап 04.15 добавил базовый текстовый workflow для C# файлов. Sandbox, hot reload, LSP/отладчик и cross-platform host пока отсутствуют. Host остаётся опциональным (`ASTRO_BUILD_CSHARP_RUNTIME=OFF` по умолчанию). Подробности: [C# scripting API](docs/CSHARP_SCRIPTING_API.md) и [отчёт 04.15](docs/reports/04.15-csharp-code-workspace.md).

Windows Editor позволяет переключать интерфейс English/Russian через **Edit → Settings… → Language → Русский → Apply**; выбор сохраняется в каталоге пользователя SDL. SDL Game UI demo предоставляет отдельный переключатель языка на экране Settings и сохраняет его там же, вне проекта и игровых данных. Границы перевода и поведение системных диагностик описаны в [руководстве по языку](docs/LOCALIZATION.md).

В 00.2 добавлены локальные проверки с JSON-отчётом, настройка форматирования и опциональный статический анализ. Фактические результаты и ограничения: [отчёт 00.2](docs/reports/00.2.md). Подэтапы ядра 01.1–01.5 покрыты в [отчётах](docs/reports/).

## Сборка на Windows 11

Нужны CMake 3.20+, Ninja и настроенный C++20-компилятор с Windows SDK. Для MSVC используйте Developer PowerShell/Command Prompt x64. Windows x64 Debug-сборка и CTest подтверждены в Visual Studio 2022 Build Tools; актуальные результаты этапов указаны в `docs/reports/`. Эти инструменты не устанавливаются проектом.

```powershell
Set-Location 'C:\Users\zheka\Desktop\gpt\AstroEngine'
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
& '.\build\windows-debug\engine\runtime\astro_headless.exe'
```

Каждую команду выполнять только после успешного завершения предыдущей. Подробности и чистая сборка: [BUILD_GUIDE](docs/BUILD_GUIDE.md).

Ожидаемый вывод headless приложения:

```text
[info] AstroEngine
[info] Mode: headless
[info] Language: C++20
[info] Startup complete
```

## Структура и ограничения

Для полного локального отчёта: `pwsh -NoProfile -File scripts/verify.ps1`. Нужен PowerShell 7+. Код 0 означает прохождение обязательных проверок, 1 — ошибку, 2 — неполную проверку из-за недоступных инструментов. Отчёты и отдельные логи находятся в новом каталоге `build/verification/<UTC-время>-<ID>/` каждого запуска. Скрипт не устанавливает инструменты и не отправляет данные.

Подэтап 06.50 сделал архивирование malformed campaign-transfer journal устойчивее: запись сначала завершается и проверяется во временном файле, затем публикуется атомарно без замены существующего архива. Исходный журнал остаётся для ручного разбора. При аварийном завершении временный остаток не удаляется автоматически; подробности и ограничения — в [SAVE_SYSTEM](docs/SAVE_SYSTEM.md#archive-a-readable-malformed-journal-0644-behavior-revised-in-0645) и [отчёте 06.50](docs/reports/06.50-staged-journal-archive.md).

Подэтап 06.51 проверяет остановку дочернего процесса в середине staging-записи, после проверки до публикации и сразу после публикации. Повторное архивирование сохраняет исходный журнал, slot-файл и прежние staging-остатки. Проверяется процессный сбой, а не потеря питания. См. [отчёт 06.51](docs/reports/06.51-archive-interruption-tests.md).

Оценка 06.52 установила, что чужой файл на итоговом пути архива нельзя распознать по fingerprint или совпадающему префиксу. В 06.53 Editor получил read-only диагностику: показывает ожидаемый путь, тип объекта, размер и сравнение ограниченного содержимого; ссылки не разыменовываются. Конфликт остаётся нетронутым, автоматического удаления/перемещения/замены нет. Подробности и ограничения: [отчёт 06.53](docs/reports/06.53-archive-conflict-diagnostics.md), [D116](docs/DECISIONS.md#d116--read-only-diagnostics-for-archive-conflicts-0653).

В 06.54 оценён будущий способ сохранить неизвестный обычный файл конфликта отдельной копией. Это пока только политика: продукт не создаёт такие копии. Предложение ограничено явным подтверждением, no-follow чтением обычных файлов не больше 4096 байт, новой соседней целью без замены, сохранением оригинала и ручной проверкой. Само копирование не доказывает происхождение файла и не разблокирует исходный путь. См. [отчёт 06.54](docs/reports/06.54-conflict-copy-assessment.md) и [D117](docs/DECISIONS.md#d117--bounded-explicit-copy-of-unknown-archive-occupants-0654-assessment).

В 06.55 реализована отдельная подтверждаемая копия ограниченного файла-конфликта: диалог показывает исходный и целевой путь, размер и предупреждает о неизвестном авторстве. API удерживает no-follow источник, проверяет точные байты и публикует соседнюю копию без замены; исходный конфликт, журнал и slot сохраняются. Копия остаётся непроверенной и не снимает конфликт. Проверены коллизии, устаревший источник, небезопасные типы и завершение процесса до/после публикации. См. [отчёт 06.55](docs/reports/06.55-conflict-copy.md), [D118](docs/DECISIONS.md#d118--explicit-bounded-copy-aside-for-archive-conflicts-0655).

В 06.56 проверен тот же copy-aside путь в Unicode-каталоге `Проверка копии Ω` на Windows и POSIX; байты копии, исходника, журнала и слота совпали с ожиданиями. Подтверждающий диалог вручную осмотрен в изолированном Editor smoke и отменён без копирования. Для повторного визуального просмотра есть тестовый запуск `astro_editor.exe --smoke-inspect-copy-dialog`; он сам использует временную фикстуру и ждёт ручной отмены. См. [отчёт 06.56](docs/reports/06.56-unicode-copy-and-dialog-review.md).

Приложение принимает `--help`; неизвестные или лишние аргументы дают код 2 и сообщение `[error]` в stderr. Обычный запуск возвращает 0; сбой вывода/исключение — 1. Текст stdout получил префикс `[info]`; внешним потребителям точного вывода нужно учитывать этот префикс. Это ранний CLI, не стабильный API движка.

- `engine/runtime/` — минимальная консольная точка входа, не готовый игровой runtime.
- `tests/smoke/` — проверка запуска процесса, кода возврата и вывода.
- `docs/` — требования, архитектура, дорожная карта и фактический статус.

Основная headless-сборка не требует внешних библиотек. Optional Windows editor, графический spike, Game UI demo и экспериментальный 3D BGFX packet adapter используют локальные зависимости из build-кэша. 2D runtime имеет только минимальную AABB физику; общий Play host пока не подключает 3D adapter. AI Editor API остаётся in-process прототипом, поддержка целевых платформ кроме Windows не проверена. Лицензия проекта не выбрана.

См. [архитектуру](docs/ARCHITECTURE.md), [план](docs/ROADMAP.md), [статус](docs/STATUS.md), [решения](docs/DECISIONS.md), [проверки](docs/TESTING.md) и [отчёт 00.1](docs/reports/00.1.md).

Редактор 02.1: [запуск и ограничения](docs/reports/02.1.md). EXE: build/stack-spike/editor/astro_editor.exe.
Редактор 02.2: [модель сцены, Hierarchy и Scene View](docs/reports/02.2.md). Панели позволяют создавать сцену, root/child сущности, выбирать и удалять поддеревья. Scene View показывает структуру, не пространственные объекты.

Подэтап 03.3: [SpriteRenderer и image preview](docs/reports/03.3.md). AssetId сохраняется в сцене, компонент редактируется транзакционной командой; это preview выбранного компонента, не пространственный/runtime renderer.

Подэтап 03.4: [Prefab API](docs/reports/03.4.md). Есть versioned файлы, вложенные ссылки, overrides и update; панели editor для authoring пока отсутствуют.
Редактор 02.3: [Inspector и schema properties](docs/reports/02.3.md). Сейчас схема включает обязательное имя сущности и read-only ID; команда изменения проверяет UTF-8 и ограничение 240 байт.

Подэтап 06.1: optional Editor содержит Visual Logic dataflow prototype с типизированными числами/логическими/текстовыми узлами и пошаговой трассой. Соединения выбираются из типизированного меню; графы пока не сохраняются и не меняют Scene. См. [документацию Visual Logic](docs/VISUAL_LOGIC.md).

Подэтап 06.2: панель `View → UI Editor` создаёт Text/Button/Panel элементы, редактирует тёмную/светлую тему и responsive anchors/offsets, показывает Desktop/Tablet/Phone preview и поддерживает привязки `Entity.Name` и `SpriteRenderer.Visible`. UI-документы пока живут только в памяти редактора и не отображаются в игровой сборке. См. [руководство UI Editor](docs/UI_EDITOR.md).

Подэтап 06.3: панели `View → Timeline` и `View → Camera Presets` редактируют/проигрывают один scalar animation track и вычисляют camera pose через существующие пресеты CameraRig. Это editor preview: animation не привязана к Scene properties, camera pose не рендерится, документы не сохраняются. См. [Timeline](docs/TIMELINE_EDITOR.md) и [Camera Rig](docs/CAMERA_RIG.md).

Подэтап 06.4: окно `View → Save System` позволяет создавать пустые профили, явно выбирать сохраняемые свойства, составлять группы сущностей, подключать правила группы к профилю, настраивать checkpoint и проверять активацию/respawn на копии сцены с временным хранилищем. Данные authoring пока in-memory; ограничения: [Save System Editor](docs/SAVE_SYSTEM_EDITOR.md), результаты: [отчёт 06.4](docs/reports/06.4.md).

Подготовительная основа для 06.5: optional `astro_runtime_render2d`, SDL3 адаптер и отдельный Play preview с fixed-step RuntimeSession, цветной геометрией и root `SpriteRenderer` из AssetRegistry. Детали и ограничения: [RENDERER_2D.md](docs/RENDERER_2D.md).

Для T01 Puzzle есть детерминированный `PuzzleSnapshot`, optional `astro_runtime_puzzle_save` адаптер и Game View preview с фиксированным шагом и ручными слотами только для выбранных свойств. Авторские уровни хранятся в `Puzzle/Levels/<ID>.astro-puzzle-level`; кампании — в `Puzzle/Campaigns/<ID>.astro-puzzle-campaign`. Окно **View → Puzzle Campaign Browser** показывает ссылки и позволяет редактировать порядок, START и переходы; подтверждённое сохранение проходит строгую проверку. Переименование уровня блокируется, если на него ссылается кампания или ссылки не удалось проверить: сначала обновите и сохраните кампанию. Editor Game View запускает кампанию по ID и явно продолжает после достижения цели; при `END` финальная доска остаётся видимой. Теперь в Game View можно вручную сохранять и загружать кампанийный прогресс в слотах 0–9; профиль проверяет ID кампании и уровня, END и Puzzle snapshot. Файлы лежат в SDL user data отдельно от проекта. При смене ID кампании выбирается отдельный namespace без переноса старых слотов. Перенос или копия проекта с `.astro/puzzle-save.settings` сохраняет ту же папку прогресса, поэтому копии делят слоты, пока не задан другой каталог в настройках. Автоматической миграции нет. Это не готовый T01 шаблон. См. [Puzzle Level Authoring](docs/PUZZLE_LEVELS.md), [Puzzle Campaign Format](docs/PUZZLE_CAMPAIGNS.md), [Save System](docs/SAVE_SYSTEM.md) и [отчёты 06.31–06.33](docs/reports/06.31-editor-campaign-progress.md).

### Сцены редактора (02.4)

В редакторе доступны сохранение/открытие сцены (Ctrl+S, Ctrl+O), Undo/Redo (Ctrl+Z, Ctrl+Y или Ctrl+Shift+Z) и панель Diagnostics. Astro Scene v5 сохраняет ID/имена сцены и сущностей, иерархию, Transform, SpriteRenderer AssetId, prefab instance metadata и ScriptBehavior binding records. Загрузчик читает v1–v4; старые файлы переписываются в v5 только при явном сохранении. Asset index v2 добавляет глобальные script AssetIds и разрешение существующей сборки, мигрируя v1 только при явной операции записи. При несохранённых правках переключение проекта/сцены блокируется. Форматы и миграции описаны в [FILE_FORMATS.md](docs/FILE_FORMATS.md).

Каждая новая сущность получает обязательный Transform с позицией, углами Эйлера в градусах и масштабом. Доступен C++ API `scene.transform(entityId)` и `scene.setTransform(entityId, value)`; значения должны быть конечными числами. Пространственный рендеринг и вычисление мировых матриц пока отсутствуют.

### Импорт изображений в проекте (03.2)

`astro_assets` предоставляет `AssetRegistry::open(projectRoot)`, `importImage(relativePath)` и `reimport(AssetId)`. Источники PNG/JPEG должны находиться внутри `Assets/`; их исходные байты не меняются. Индекс стабильных ID находится в `.astro/assets.index`, проверенные исходники зеркалируются по SHA-256 в генерируемый `Library/Assets` (эта папка добавлена в `.gitignore`). Пример и ограничения: [ASSET_PIPELINE.md](docs/ASSET_PIPELINE.md).

Подэтап 03.5: реализованы явный граф AssetId и target-tagged deterministic package из выбранных ресурсов и зависимостей. Формат сохраняет исходные PNG/JPEG bytes; см. [pipeline](docs/ASSET_PIPELINE.md) и [отчёт](docs/reports/03.5.md). Это не полноценный платформенный экспорт.

Подэтап 04.1: появился headless `RuntimeSession` с изолированной Scene-копией и Play/Pause/Resume/Step/Stop. Проверки и границы: [runtime API](docs/RUNTIME.md), [отчёт 04.1](docs/reports/04.1.md). Редакторские кнопки, рендеринг и игровые системы пока не подключены.

Подэтап 04.2: добавлены backend-neutral actions и optional SDL3 adapter для keyboard/mouse/gamepad событий. Тесты и ограничения: [Input Mapping API](docs/INPUT_MAPPING.md), [отчёт 04.2](docs/reports/04.2.md). Профили ввода, editor UI назначения клавиш и другие платформенные adapters не входят в эту реализацию.

Подэтап 04.2: backend-neutral Input Mapping и optional SDL3 adapter для клавиатуры, мыши и геймпада; [описание API](docs/INPUT_MAPPING.md), [отчёт](docs/reports/04.2.md).

Подэтап 04.3: добавлен headless `CameraRig` для camera pose, preset modes, следования за target Transform, smoothing, bounds и zoom. Он не визуализирует изображение и не добавляет camera component в формат Scene. См. [описание](docs/CAMERA_RIG.md) и [отчёт 04.3](docs/reports/04.3.md).

Подэтап 04.3: runtime CameraRig для pose/follow, пресетов, smoothing, границ и zoom. Рендеринг камеры и Scene camera component пока отсутствуют; [API](docs/CAMERA_RIG.md), [отчёт](docs/reports/04.3.md).

Подэтап 04.4: runtime InteractionSystem связывает entity с code-defined InteractableBehavior, проверяет дальность/активацию и публикует события Requested/Activated/Rejected через typed EventBus. Система может менять только переданную runtime Scene; это не сохранённый no-code component. [API и ограничения](docs/INTERACTION_SYSTEM.md), [отчёт](docs/reports/04.4.md).

Подэтап 05.1: `astro_runtime_physics2d` предоставляет fixed-step runtime API для динамических тел, axis-aligned box overlaps, простого solid resolution и collision Enter/Stay/Exit events. Данные пока не сериализуются и не настраиваются через GUI; ограничения и пример: [PHYSICS_2D](docs/PHYSICS_2D.md), [отчёт 05.1](docs/reports/05.1.md).

Подэтап 05.2: `GameUiModel` управляет меню, запуском/паузой `RuntimeSession`, HUD и настройками. 05.3 добавляет match-three rules, scalar animation sampling и optional SDL3 cues; 05.4 — selective save slots; 05.5 — runtime checkpoint triggers и respawn поверх явно выбранного SaveProfile. В 05.7 в Game UI demo появилась Puzzle-доска, 05.8 подключил авторские campaign-файлы, а 05.9 добавил ручное сохранение выбранного прогресса кампании в standalone runtime. См. [Save System и Checkpoints](docs/SAVE_SYSTEM.md), [Puzzle campaigns](docs/PUZZLE_CAMPAIGNS.md) и [отчёт 05.9](docs/reports/05.9-campaign-progress-save.md).

Подэтап 05.6 упаковывает Game UI runtime demo в Windows ZIP с README и лицензиями SDL3/ImGui. В 05.10 к архиву добавлены пример кампании в `game-data/puzzle-campaign` и launcher `launch_puzzle_campaign.cmd`, запускающий пример относительно расположения самого архива. Demo вручную сохраняет выбранный прогресс в пользовательском каталоге. ZIP не содержит редактора, build tools или произвольный проект; полноценный экспорт и завершённая 2D-игра остаются незавершёнными. Чистая распаковка проверяет меню и bundled campaign save/restore; launcher также проверен вручную из другого рабочего каталога. Инструкции: [Windows runtime packaging](docs/BUILD_GUIDE.md#упаковка-windows-runtime-этап-056), [отчёт 05.10](docs/reports/05.10-self-contained-campaign-package.md).

2D SpriteRenderer показывается в Editor **Scene View** и **Game View**; Scene View также сохраняет вкладку карты иерархии. Обычный Play/Pause/Step/Stop управляет изолированной Scene-копией. Дополнительно `Play Puzzle` запускает optional Puzzle runtime с кликабельной доской и fixed-step ходами. Это не изменяет редактируемую сцену. Подробности и ограничения: [2D renderer и редакторские preview](docs/RENDERER_2D.md), [результаты 06.15](docs/reports/06.15-puzzle-game-view.md).

Для сравнения Scene/Game View preview запустите `build/stack-spike/editor/astro_editor.exe --benchmark`. Editor рисует окна напрямую в bgfx framebuffer; результаты сравнения с предыдущим CPU preview приведены в [отчёте 06.10](docs/reports/06.10-bgfx-framebuffer-renderer.md), исходный baseline — [отчёт 06.9](docs/reports/06.9-renderer-performance.md).

## 04.12–04.13 — согласие и C# ScriptBehavior в Play

Перед Play Editor показывает проект/сцену, точный список включённых `ScriptBehavior`, source/type и fingerprint с SHA-256 выходов свежей сборки. Подтверждение действует на одну сессию и отзывается при Stop, новом Play, смене проекта/сцены или ошибке. В 04.13 RuntimeSession запускает lifecycle callbacks на изолированной копии сцены; ошибка загрузки/`OnCreate` отменяет Play и выполняет rollback, Stop вызывает `OnDestroy` в обратном порядке. Скрипты остаются доверенным in-process кодом без sandbox. Подробности: [C# scripting API](docs/CSHARP_SCRIPTING_API.md), [отчёт 04.12](docs/reports/04.12-csharp-editor-approval.md) и [отчёт 04.13](docs/reports/04.13-csharp-runtime-lifecycle.md).

## 04.14 — авторинг ScriptBehavior

Выберите сущность в Hierarchy, затем в Inspector выберите скрипт из зарегистрированных актуальных bindings и нажмите **Add disabled script**. Новый компонент сохраняется выключенным; включить его можно только при актуальной сборке. Команды добавления, включения и удаления поддерживают Undo/Redo, а сохранение сцены записывает компонент в Astro Scene v5. Для подготовки binding сначала обновите состояние сборки C# и зарегистрируйте её в панели Project. Это authoring существующих привязок, не встроенный редактор C# кода. Ограничения и тесты: [отчёт 04.14](docs/reports/04.14-scriptbehavior-editor-authoring.md).

## 04.15 — C# Code workspace

Откройте View → **C# Code**. Панель показывает `.cs` файлы проекта в `Scripts/`; поле пути указывает путь относительно этой папки. Создание, открытие и атомарное сохранение поддерживают UTF-8, а переключение изменённого документа спрашивает о сохранении/отмене. Кнопка сборки запускает существующий offline C# build pipeline; диагностика компилятора открывает файл и переводит каретку на указанную строку. Код остаётся доверенным in-process кодом: подтверждение Play не является sandbox. Workspace ограничивает файлы папкой `Scripts` и принимает исходники размером до 4 MiB. Подсветки, IntelliSense, автодополнения и отладчика нет. См. [отчёт 04.15](docs/reports/04.15-csharp-code-workspace.md).

В C# Code workspace можно открыть **Build settings** и настроить проектный `.astro/csharp-build.json`: SDK 10.0.x, имя сборки и bindings `Scripts/**/*.cs` → managed type. Framework пока фиксирован на `net10.0`; сохранение выполняется отдельно. См. [отчёт 04.16](docs/reports/04.16-csharp-build-manifest-editor.md).

В панели **Project → C# scripts** диагностика различает отсутствующий/несовпадающий binding, устаревший source hash и другую generation сборки. После успешной сборки используйте **Register current C# build** для явной синхронизации AssetRegistry; AssetId исходника сохраняется. Это проверка build/index metadata. CLR тип проверяется только при явном одобренном Play-запуске. Подробности: [C# scripting API](docs/CSHARP_SCRIPTING_API.md), [04.17](docs/reports/04.17-csharp-binding-diagnostics.md).

### C# metadata diagnostics after 04.20

In Project → C# scripts, **Inspect registered C# types** runs an explicit asynchronous metadata check for a current registered build. The worker is a separate AppContainer process; the Editor confines the selected DLL to canonical `Library/Scripts` and blocks concurrent C# builds while it runs. It inspects metadata and does not load or execute user script code. This is Windows-only and not a security certification for hostile PE files; the C# Play host remains trusted-code-only in-process. See [C# scripting API](docs/CSHARP_SCRIPTING_API.md), [D085](docs/DECISIONS.md#d085--project-panel-c-metadata-diagnostics-0420), and [04.20 report](docs/reports/04.20-csharp-project-metadata-diagnostics.md).

### C# metadata batch performance (04.21)

The validator checks up to 64 registered types in one isolated worker session; the Editor can split a project inspection of up to 256 types across sessions. The aggregated scrollable report is capped at 128 KiB and shows type/batch counts. In a local synthetic 256-type Release profile, a 64-type worker session took about 1.35 s median; four 16-type sessions previously took about 5.48 s for the same 64 types. Runtime staging still repeats for each batch. These figures measure this Windows host and ABI-shaped fixture, not a user's project. See [benchmark instructions](docs/TESTING.md#04.21--c-metadata-batch-profile) and [report 04.21](docs/reports/04.21-csharp-metadata-batch-performance.md).
# Campaign save migration status

## 06.57 — macOS/POSIX durability assessment

The copy-aside implementation uses Darwin-supported descriptor-relative file operations, but macOS has not been built or tested in this workspace. POSIX tests ran on WSL/Ubuntu only. Apple documents ordinary `fsync` as insufficient to guarantee physical persistence through a crash or power loss; exact guarantees depend on the filesystem and storage. See [06.57 assessment](docs/reports/06.57-posix-macos-portability-assessment.md), [D120](docs/DECISIONS.md#d120--macos-posix-copy-aside-portability-assessment-0657), and [save-system notes](docs/SAVE_SYSTEM.md#macosposix-durability-assessment-0657).

Campaign progress is namespaced by project settings and campaign ID. Renaming the campaign selects another namespace, and the current save adapter rejects payloads belonging to a different campaign ID. There is no automatic migration or file-copy tool. A future same-ID transfer needs a read-only preview and explicit approval before any user save files are written; see [06.34 assessment](docs/reports/06.34-campaign-save-transfer-assessment.md).

The Editor's Puzzle Save Settings supports same-ID campaign save copying after a read-only preview, with explicit confirmation and exclusive no-overwrite writes. A versioned journal reports transfers interrupted by process exit. The Editor can explicitly resume a valid interrupted transfer after rechecking the journal and source artifacts: complete targets are preserved and skipped, and only missing targets are created. Changed sources and partial, changed, or unsafe targets block resume; partial files remain untouched and require manual inspection. Invalid journals are categorized without inferring target files. On Windows, copy/resume/archive/acknowledgement coordinate through an exclusive `LockFileEx` journal lease; POSIX uses no-follow opens, advisory `flock`, directory-relative identity verification and `unlinkat` for acknowledgement. A readable malformed journal can be copied to an adjacent archive only after separate confirmation; archive creation holds the same source lease, verifies the exact copy, and retains the original for manual review. POSIX locks coordinate only cooperating processes. An interrupted archive write can leave a partial final-path file; retry refuses to replace it and preserves both it and the malformed source journal for manual review. No archive resume or automatic cleanup exists. Archive-name collisions are never replaced; unreadable, unsafe and oversized journals still require manual handling. Save slots are not changed by journal archival or acknowledgement. Copying is not migration and the multi-file write is not atomic across power failure. Tests use isolated temporary fixtures. See [06.36](docs/reports/06.36-campaign-save-transfer-editor-preview.md), [06.37](docs/reports/06.37-campaign-save-transfer-preflight.md), [06.38](docs/reports/06.38-campaign-save-copy-transaction.md), [06.39](docs/reports/06.39-campaign-save-transfer-editor-confirmation.md), [06.40](docs/reports/06.40-campaign-save-transfer-recovery-journal.md), [06.41](docs/reports/06.41-campaign-save-transfer-resume.md), [06.42](docs/reports/06.42-partial-campaign-save-transfer-policy.md), [06.43](docs/reports/06.43-invalid-campaign-transfer-journal-diagnostics.md), [06.44](docs/reports/06.44-malformed-campaign-journal-archive.md), [06.45](docs/reports/06.45-race-safe-malformed-journal-archive.md), [06.47](docs/reports/06.47-posix-journal-acknowledgement-readiness.md), [06.48](docs/reports/06.48-malformed-journal-archive-lock.md), and [06.49 assessment](docs/reports/06.49-partial-journal-archive-assessment.md).

## 07.2cn — Vulkan Game View target/window tap diagnostics

The opt-in Vulkan smoke now prints Game View target, BGFX backbuffer and final-window screenshot dimensions, viewport rectangle, UV orientation, 24 per-row match counts, and five fixed pixel pairs. It is diagnostic only and retains the 99.5% parity contract. On this Windows/AMD run, the target was 624×416, BGFX backbuffer 1100×720, screenshot 1280×800; matches were 563/768 (alternate Y 564/768). This does not establish parity or explain the discrepancy. Full Release CTest: 115 passed, 2 skipped, 0 failed of 117. See [report](docs/reports/07.2cn-game-view-target-window-taps.md).

## 07.2co — Vulkan capture coordinate scaling

The opt-in smoke now compares controlled 1100×720 and 1280×800 client sizes. On this AMD/Vulkan host, 1100×720 captures a 1280×800 TGA with a 726×462 viewport over a 624×416 target and remains at 563/768; 1280×800 captures 1280×800 with a viewport matching the 624×416 target and reaches 768/768. This points to a size/capture mapping discrepancy but does not prove the backend cause. No production rendering changed. See [07.2co report](docs/reports/07.2co-vulkan-capture-coordinate-scaling.md).

## 07.2cp — Vulkan resize extent diagnostics

At 1100×720, SDL drawable, `bgfx::reset`, BGFX stats, and a separate Vulkan surface-capabilities query all report 1100×720, but the BGFX screenshot TGA remains 1280×800. At 1280×800 these extents agree and the framebuffer comparison matches 768/768. This narrows the discrepancy to the BGFX screenshot target path after resize; it does not identify the selected internal framebuffer or establish a fix. See [07.2cp report](docs/reports/07.2cp-vulkan-swapchain-extent-after-resize.md).
# Directional light data (07.2bw)

Scene v13 stores optional DirectionalLight3D and PointLight3D settings. BGFX D3D11 Scene/Game views support bounded Lambert diffuse for up to four lights of each kind; point-light positions follow hierarchical Transforms and directional lights use the entity's local -Z axis through parent rotations. Their Inspector sections add/remove components and edit enabled state, linear color, and intensity through transactional commands with Undo/Redo. Current behavior, file migration, limits, and tests are documented in [3D_RENDERING](docs/3D_RENDERING.md), [FILE_FORMATS](docs/FILE_FORMATS.md), and [TESTING](docs/TESTING.md).

## 07.2cf — Scene/Game framebuffer verification

The Windows D3D11 directional-light smoke now copies the Scene and Game sRGB framebuffer attachments through BGFX's read-back texture path and compares interior samples with the final Editor window capture. Current results are 768/768 matching samples per view with maximum channel delta 0. The Asset Browser orbit/pan drag smoke feeds ImGui after SDL polling, removing dependence on OS delivery to an inactive test window; five consecutive Release runs passed. This is a test-harness verification for the current Windows backend, not a cross-platform image golden. See [the report](docs/reports/07.2cf-framebuffer-readback-and-smoke-input.md).

## 07.2cg — material and alpha framebuffer matrix

The Windows D3D11 smoke now checks the viewport relevant to each scenario: Scene View BLEND/MASK and Runtime Game View texture/MASK/mip filters. Opaque texture and mip-filter views matched 768/768 sampled points exactly; Game MASK matched 767/768. Scene BLEND and MASK use an empirical 98.5% acceptance threshold because some final-window samples differ from the attachment; they measured 762/768 and 758/768. This is backend/fixture-specific smoke evidence, not a portable visual golden. See [the report](docs/reports/07.2cg-framebuffer-material-alpha-matrix.md).

## 07.2ch — alternate BGFX backend availability assessment

The machine has a Vulkan 1.4 loader and AMD Radeon driver, but the Editor cannot currently select Vulkan: `bgfx::Init` explicitly requests D3D11 with fallback disabled, and the Editor shader build emits only Windows `s_5_0` binaries. System Vulkan availability is not evidence of AstroEngine Vulkan support. No alternate-backend smoke was run. See [the assessment](docs/reports/07.2ch-alternate-bgfx-backend-assessment.md).

## 07.2ci — opt-in BGFX Vulkan startup smoke

Windows Editor keeps D3D11 as its default. A test-only `--smoke-bgfx-vulkan` mode selects Vulkan explicitly and loads local SPIR-V variants for ImGui and Editor 3D shaders; `--smoke-bgfx-backend` verifies the unchanged default. On this PC both paths initialized and rendered 14 UI draw calls; full Release CTest passed 112 tests with one mixed-DPI skip. This confirms startup and shader-program creation on this AMD/Vulkan setup, not visual parity or a supported cross-platform Vulkan release. See [07.2ci report](docs/reports/07.2ci-bgfx-vulkan-startup-smoke.md).

### Vulkan Scene View smoke (07.2cj)

Optional Vulkan now renders the existing 3D primitive/material fixture in the Editor Scene View. The test compares localized screenshot material coverage to the D3D11 baseline (current host: 402 pixels on both); regular Editor startup stays on D3D11. Full Windows Release CTest: **113 passed, 0 failed, 1 skipped of 114**. Vulkan Game View and other GPUs/platforms remain unverified. Details: [07.2cj report](docs/reports/07.2cj-vulkan-scene-view-smoke.md).
### Vulkan Game View validation (07.2ck)

The opt-in Vulkan Play smoke reaches the Runtime BGFX adapter with an active 3D camera and two textured mesh submissions. The D3D11 control matches the final Game View screenshot at 768/768 samples. Vulkan currently matches only 563/768 at 8/255 RGB tolerance (vertical flip alternative 564/768); this does not meet the 99.5% threshold, so Vulkan Game View composition remains unverified and its CTest is explicitly skipped with the measured mismatch in output. See [07.2ck report](docs/reports/07.2ck-vulkan-game-view-readback.md).

### Vulkan Game View color-path investigation (07.2cl)

Explicit sRGB render-target sampling broke both D3D11 and Vulkan readbacks (0/768); BGFX ImGui sRGB output mode also produced 0/768 on Vulkan. Both experiments were reverted. Vulkan Game View remains unverified; see [07.2cl report](docs/reports/07.2cl-vulkan-imgui-color-transfer.md).

### Vulkan surface format and color chart (07.2cm)

The current AMD/Vulkan host selects BGRA8 UNORM with sRGB-nonlinear color space. A four-color mutable BGRA8 texture sampled through ImGui matches the final-window capture at 4/4 samples, maximum delta 3/255. This does not resolve Game View parity: Vulkan still measures 563/768 against the unchanged 99.5% threshold and remains explicitly unverified. See [07.2cm report](docs/reports/07.2cm-vulkan-surface-format-and-color-chart.md).

07.2cr added an opt-in frame-by-frame Vulkan resize trace to the 1100×720 Game View tap smoke. A baseline BGFX screenshot before resize measured 1100×720. After resizing to 1280×800, four consecutive captures measured 1280×800. After returning the window to 1100×720, BGFX stats switched to 1100×720 on the next frame, but four consecutive screenshot captures stayed at 1280×800. The persistent Game View parity mismatch measured 563/768 and remains skipped under the unchanged 99.5% rule. This reproduces the shrink-transition discrepancy but does not yet identify why the BGFX Vulkan screenshot extent is retained. Full Release CTest: **116 passed, 2 skipped, 0 failed of 118**. See [07.2cr report](docs/reports/07.2cr-bgfx-resize-frame-capture-trace.md).
07.2cs traced the Vulkan backend's resize behavior. On the current Windows AMD host, BGFX first created a 1100×720 swapchain; on the subsequent 1280×800 surface transition it recreated with a stored descriptor still at 1100×720, while Vulkan presentation scaling selected a 1280×800 image extent. On the way back to 1100×720, the descriptor matched its prior 1100×720 value and `needToRecreateSwapchain` was false, so BGFX did not recreate and screenshots stayed 1280×800. This identifies the backend condition; no vendor or production fix was retained. The existing Vulkan parity result remains 563/768 and skipped. Full restored Release CTest: **116 passed, 2 skipped, 0 failed of 118**. See [07.2cs report](docs/reports/07.2cs-bgfx-vulkan-shrink-recreate-root-cause.md).

### BGFX Vulkan shrink-resize fix (07.2ct)

The pinned local BGFX Vulkan backend checks a fixed surface extent against its selected swapchain image extent when evaluating recreation. The focused smoke verifies stable 1100×720, grow to 1280×800 and shrink back to 1100×720; all nine captured BGFX screenshots have the expected size. Vulkan Game View readback on this Windows AMD host matched **768/768** samples (max channel delta 0). Full Release CTest: **117 passed, 0 failed, 1 skipped** (mixed-DPI pair unavailable). Apply and rebuild the local dependency with `pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1`; it accepts only BGFX revision `eebf5686a8c5f1c77e1af2dad17b5746ba17da8f` and refuses an unrelated dirty checkout. This is verified on one Windows Vulkan driver; D3D11 remains the default and other Vulkan drivers are unverified. See [the report](docs/reports/07.2ct-bgfx-vulkan-resize-fix.md).

### BGFX patch clean-copy build (07.2cu)

The 07.2ct patch was applied and built successfully from a fresh local copy of the pinned BGFX/BX/BIMG commits; a second invocation verified idempotence. The editor's Vulkan resize smoke remains **3/3 passed** on the existing Windows AMD host. A second Vulkan machine was unavailable, so this does not add cross-driver evidence. See [the report](docs/reports/07.2cu-bgfx-patch-clean-build.md).

### Vulkan resize repeatability on the available host (07.2cv)

The Vulkan texture, 1100×720 grow/shrink, and 1280×800 fixed-size smoke tests each passed five consecutive runs (**15/15 total**) on the sole physical Vulkan adapter detected here, an AMD Radeon Graphics GPU. The shrink capture returned to 1100×720 and readback matched 768/768 samples. No second Vulkan host was available; portability remains unverified. See [the report](docs/reports/07.2cv-vulkan-resize-repeatability.md).

### Vulkan multi-cycle resize smoke (07.2cw)

Added a bounded opt-in stress test that performs two 1100×720 → 1280×800 → 1100×720 cycles in one Editor process and verifies every captured extent. The test passed five consecutive launches; full Release CTest: **118 passed, 0 failed, 1 skipped of 119** (mixed-DPI pair unavailable). Readback was 768/768, maxDelta 0 on the same AMD Vulkan host. See [the report](docs/reports/07.2cw-vulkan-multi-cycle-resize-smoke.md).

### Light Inspector pointer smoke (07.2d0)

The point and directional light smoke tests now click each Inspector's Apply button through queued ImGui mouse events in a fixed, uniquely identified test window. They verify that the existing typed command changes the light, then undo the test edit so the smoke does not leave its fixture dirty. Focused Release tests passed **3/3**; full Release CTest passed **119 tests, 0 failed, 1 skipped of 120**. The mixed-DPI test was unavailable on this host. See [the report](docs/reports/07.2d0-light-inspector-pointer-smoke.md).

### Light Inspector control input smoke (07.2d1)

The same test windows now toggle each light's Enabled checkbox and drag its intensity slider from 25% to 75%, then Apply and Undo through the existing command path. Both applied and restored component values are checked. Focused Release tests passed **3/3**; full Release CTest passed **119 tests, 0 failed, 1 skipped of 120**. See [the report](docs/reports/07.2d1-light-inspector-control-input.md).

### Light Inspector RGB pointer input (07.2d2)

Point and directional light smokes now drag each RGB channel separately, apply the resulting color through the existing command and undo it. Focused Release tests passed **3/3**; full Release CTest passed **119 tests, 0 failed, 1 skipped of 120** (the mixed-DPI test requires a monitor pair unavailable on this host). This checks UI input and command transactions on one Windows x64/D3D11 machine, not cross-platform color parity. See [the report](docs/reports/07.2d2-light-inspector-rgb-pointer-input.md).

### Inspector accessibility assessment (07.2d3)

Keyboard navigation is enabled in ImGui but is not yet verified through Inspector controls. Editor gamepad navigation is not active: SDL Gamepad is not initialized and ImGui gamepad navigation is not enabled. Runtime gamepad mapping tests do not cover Editor UI. The assessment recommends a separate implementation with focused keyboard and virtual-gamepad smoke coverage; no functionality was changed here. See [the report](docs/reports/07.2d3-inspector-accessibility-assessment.md).

### Light Inspector keyboard test (07.2d5)

Focused Point/Directional Light smoke tests send Tab and Enter as SDL events through the Editor event loop and ImGui SDL backend. They confirm focus reaches Enabled/intensity, the Enabled draft changes, and the Scene component remains untouched until Apply. This is synthetic SDL evidence, not physical keyboard validation. Numeric slider editing, keyboard Apply/Undo and Editor gamepad navigation remain unverified. See [the report](docs/reports/07.2d5-light-inspector-sdl-keyboard.md) and [the previous ImGui-level check](docs/reports/07.2d4-light-inspector-keyboard-navigation.md).

### Light Inspector keyboard edit diagnosis (07.2d6)

The Point/Directional smoke and a normal interactive Editor check both reproduce the numeric-entry gap: focus reaches the slider, but Enter/Right/text input leave the draft unchanged. The interactive check used Windows UI keyboard injection; physical keyboard hardware remains unverified. A global navigation-cursor setting caused a pointer-smoke regression and was removed. Keyboard Apply/Undo remain unverified; no fix is claimed. Full Release CTest passed **119/120**, with the mixed-DPI display test skipped. See [the report](docs/reports/07.2d6-light-inspector-keyboard-edit.md).

### 09.3l — Hierarchy drag reparent

In Hierarchy, drag one entity row onto another entity to change its parent, or drop it on **Scene root (drop here to unparent)**. The existing `entity.reparent` transaction keeps local Transform and supports Undo/Redo; save through the normal Scene workflow. Cycles and invalid parents are rejected by the command. Multi-selection and preserving world pose are not part of this interaction. See [the 09.3l report](docs/reports/09.3l-hierarchy-drag-reparent.md).


### 09.3m — оценка группового переподчинения (assessment only)

Подэтап 09.3m оценил контракт, а 09.3n реализовал множественное выделение через Ctrl+Click и групповое переподчинение одной typed-транзакцией `entity.reparent_many` v1; одиночная `entity.reparent` v1 сохранена. Реализация, проверки и ограничения описаны в [отчёте 09.3n](docs/reports/09.3n-group-reparent.md).

В 09.3p общий выбор также доступен в Inspector для девяти полей локального Transform. Групповая команда `entity.set_transforms` v1 сохраняет 64-битные EntityId через отдельный структурированный typed payload и создаёт одну запись Undo. Сетевой/JSON-кодек для этого нового поля схемы не добавлен.

Подэтап 09.3q добавил автоматизированную проверку реального SDL/ImGui ввода Transform с клавиатуры, черновика до применения и блокировки устаревшего черновика после внешнего изменения сцены. Физическая клавиатура вручную не проверялась; подробности и результаты — в [отчёте 09.3q](docs/reports/09.3q-multi-transform-keyboard-stale-draft.md).

Подэтап 09.3r проверяет и вторую границу жизни черновика: изменение multi-selection сбрасывает неприменённое поле и показывает предупреждение. Smoke затем возвращает группу и проходит транзакцию, Undo/Redo и save/reload; детали в [отчёте 09.3r](docs/reports/09.3r-multi-transform-selection-draft-discard.md).

Подэтап 09.3s проверяет сброс черновика при замене одной пары выделенных сущностей другой парой того же размера. Значение не переносится между наборами объектов; детали и результаты в [отчёте 09.3s](docs/reports/09.3s-multi-transform-same-count-selection.md).

Подэтап 09.3t покрывает удаление выбранной сущности во время группового Transform draft: draft очищается с предупреждением, Undo возвращает сущность с прежним Component ID и значением. Проверены повторяемый smoke и полный Release CTest; см. [отчёт 09.3t](docs/reports/09.3t-multi-transform-delete-selection.md).

В 09.3u тестовая сцена проверяет удаление выбранного родителя вместе с дочерним объектом и восстановление всей иерархии через Undo, включая стабильные Entity/Component ID и локальные Transform. См. [отчёт 09.3u](docs/reports/09.3u-multi-transform-subtree-delete.md).


В 09.3v Editor smoke нажимает настоящий контрол **Delete subtree** в Hierarchy при активном групповом Transform draft: проверяет удаление родителя и потомка, сброс черновика, уведомление и восстановление через Undo. Для hit testing smoke временно скрывает перекрывающие окна. См. [отчёт 09.3v](docs/reports/09.3v-hierarchy-delete-button-smoke.md).

В 09.3w проверка выполняет удаление в обычной раскладке с открытыми Game View и Settings: Game View расположен в отдельной области рядом с Visual Logic, а Open Scene закрывается кликом по заголовку. Ни одно окно не скрывается и фокус Hierarchy не задаётся кодом smoke. См. [отчёт 09.3w](docs/reports/09.3w-hierarchy-delete-normal-layout.md).

В 09.3x доля Game View адаптируется к ширине рабочей области, а smoke измеряет реальные размеры dock node и проверяет отсутствие пересечения с Hierarchy. На компактном 900×650 получено 284×182 logical px; см. [отчёт 09.3x](docs/reports/09.3x-compact-hidpi-layout.md).

В 09.3z framebuffer pixel-readback smoke перестал показывать Scene View tooltip в тестовом режиме: выяснилось, что именно его плавающий прямоугольник попадал в скриншот и создавал ложное расхождение с framebuffer. Все пять затронутых smoke прошли, а полный Release CTest завершился с 132 passed, 0 failed и 1 skipped; реальный 125% повтор для AI Transform в этом подэтапе не выполнялся. Подробности: [отчёт 09.3z](docs/reports/09.3z-dpi-pixel-readback-diagnosis.md).

В 09.3aa AI Transform review smoke проверен при настоящем Windows scale 125%. Увеличена только высота тестового окна, чтобы кнопка подтверждения diff оставалась видимой при масштабировании ImGui. Проверка прошла 3/3; [отчёт 09.3aa](docs/reports/09.3aa-ai-transform-review-dpi.md).

В 09.3ab временные каталоги Editor smoke получили имя с монотонной отметкой времени наряду с SDL ticks, чтобы повторные процессы не конфликтовали со старыми каталогами. Benchmark повторён 3/3, полный Release CTest — 132 passed, 0 failed, 1 пропуск; [отчёт 09.3ab](docs/reports/09.3ab-benchmark-smoke-temp-isolation.md).

В 09.3ac mixed-DPI smoke проверен при текущих настройках дисплеев: SDL обнаружил два экрана, но оба сообщили `contentScale=1.0`, поэтому тест корректно пропущен. Для запуска нужен различный Windows scaling на двух экранах; системные настройки не менялись. [Отчёт 09.3ac](docs/reports/09.3ac-mixed-dpi-current-displays.md).

В 09.3ad реальный mixed-DPI window smoke прошёл на двух экранах с `1.0` и `1.25`: окно перешло на второй дисплей, UI scale обновился и восстановился при возврате. Экран 3 после теста возвращён к 100%; [отчёт 09.3ad](docs/reports/09.3ad-mixed-dpi-transition.md).

## 09.3ag — MASK alpha output

Исправлен alpha-контракт BGFX MASK: фрагмент, прошедший cutoff, теперь выводит alpha=1 во всех четырёх fragment shader; фрагменты ниже cutoff отбрасываются, BLEND и Opaque не изменялись. Runtime Game View smoke сравнил alpha каждого образца и прошёл 768/768 (maxDelta=0). Scene View cutoff/mip readback включают alpha в сравнение и прошли 3/3 при 100% и 125%. Полный Release CTest: при 100% — 132 passed, 0 failed, 1 skipped из 133 (одинаковый DPI экранов); при 125% — 133 passed, 0 failed, 0 skipped. Масштаб возвращён к 100%, разрешение 2560×1440. См. [отчёт 09.3ag](docs/reports/09.3ag-mask-alpha-output.md).
В 09.3ai добавлены и проверены GPU smoke для lit vertex-color и lit textured MASK: **2/2 focused**, полный Release CTest — **134 passed, 0 failed, 1 mixed-DPI skip**. Unlit vertex-color MASK остаётся без отдельного GPU smoke. Подробности и команды — [отчёт 09.3ai](docs/reports/09.3ai-lit-mask-shader-smokes.md).

09.14 добавляет явный project-local экспорт versioned evidence отчётов Game Tester и тесты UTF-8, path containment и сохранности Assets. Подэтап и ограничения описаны в [отчёте](docs/reports/09.14-game-test-evidence-export.md); Stage 09 остаётся незавершённым.

Stage 09.49 adds a fail-closed check that optimization-review requests identify different baseline and candidate executables using valid SHA-256-shaped values. Since the caller supplies these values, this prevents accidental self-pairs only and does not attest to the binary or measurements. Verification and remaining Stage 09 limits are in [09.49 report](docs/reports/09.49-optimization-distinct-executable-review.md); Stage 09 remains open.

Stage 09.50 adds a machine-local, ignored Codex MCP project configuration with explicit read roots and approval prompts, and registers the offline MCP security/protocol integration in Windows CTest when local prerequisites exist. Stage 09.76 extends it with a fifth native draft tool; the local config enables all five. The live desktop session's read-only list and README read are verified in [09.95](docs/reports/09.95-live-mcp-read-check.md); model-generated plans and Editor Apply remain unverified. Release CTest at 09.50: 163 passed, 0 failed, 1 mixed-DPI skip of 164. Details: [09.50 report](docs/reports/09.50-codex-mcp-project-setup-and-ctest.md).

### Stage 09 continuation — 09.59 changed-baseline Puzzle visual regression

The isolated Puzzle case-visual Editor smoke now deliberately corrupts only its temporary baseline and proves the real Preview/Compare flow rejects it: all 11,025 compared pixels differed, the case and aggregate suite failed, and the saved v2 evidence records that failure. The smoke also verifies baseline bytes remain unchanged during comparison. Focused tests passed **3/3**; full Windows x64 Release CTest passed **164, 0 failed, 1 skipped of 165 in 238.45 s** (same-scale mixed-DPI skip). This tests only the bounded Puzzle capture workflow, not other providers or platforms. Stage 09 remains open; see [09.59 report](docs/reports/09.59-puzzle-changed-baseline-regression.md).
### Stage 09 continuation — 09.52 MCP plan handoff

The offline MCP integration now passes the actual newly created Scene-plan file to the native Editor read-policy/parser and typed dry-run review harness. It confirms preview isolation and cancel behavior without applying the plan. Focused tests passed 2/2; full Release CTest passed 163/164, with one equal-scale mixed-DPI skip. This is not a live model/Codex call. Stage 09 remains open; see [09.52 report](docs/reports/09.52-mcp-plan-handoff.md).
### Stage 09 continuation — 09.53 MCP plan confirmation and history

Extended the offline MCP handoff test through explicit Editor-model confirmation and the shared Undo/Redo history. It confirms the plan changes only the test Scene, Undo restores the original value, and Redo reapplies the reviewed result. Focused bridge/review tests passed 2/2; see [09.53 report](docs/reports/09.53-mcp-plan-confirm-undo.md). No live model call was made; Stage 09 remains open.
### Stage 09 continuation — 09.58 persisted Puzzle case visual metrics

When a regression suite contains per-case visual results, the Editor now saves them as `ASTRO_AI_GAME_TEST_REPORT 2` with each Puzzle scenario ID, pass/fail, different/compared pixel counts, maximum channel delta, and diagnostic. Reports with no visual results stay at version 1. Saving after Compare uses the exact updated suite report. Tests cover legacy v1, v2 round-trip, failed visual state, invalid counts/provider kinds, and the Editor save path. See [09.58 report](docs/reports/09.58-puzzle-case-visual-evidence.md).

### Stage 09 continuation — 09.57 automated Puzzle case visual smoke

The separate `editor.ai_game_tester.case_visual.smoke` drives the same read-only Preview and Compare actions used by the Editor. It writes its comparison baseline only under the smoke's canonical temporary project root, refuses an occupied target, checks the exact Puzzle suite report even while other provider reports update, verifies the per-case pixel result, and confirms the baseline bytes are unchanged after comparison. It is a same-frame capture/plumbing check, not a visual-regression sensitivity test. Focused CTest passed **6/6**; the complete Release suite passed **164/165**, with one same-scale mixed-DPI skip (**297.35 s**). Visual evidence is not persisted. See [09.57 report](docs/reports/09.57-puzzle-case-visual-smoke.md).

### Stage 09 continuation — 09.54 per-case visual assertion assessment

Assessment found that current suite providers return test values, not renderable case state, while BGFX capture belongs to the Editor frame thread. Repeatedly capturing the active Game View would not test each case. Related baseline checks passed 3/3; no product code changed. The required implementation contract and remaining work are documented in [09.54 assessment](docs/reports/09.54-per-case-visual-assertion-assessment.md). Stage 09 remains open.
### Stage 09 continuation — 09.55 Puzzle case render-state handoff

Puzzle Game Tester results carry the bounded final `PuzzleSnapshot` for the exact tested case through the in-memory suite report. In 09.56 the Editor can preview this snapshot without input and compare a crop of the board against that case's existing TGA baseline. Capture/comparison metrics remain transient Editor-session state; missing baselines fail the requested comparison, and baselines are never written by the compare path. 09.62 additionally enables the last visited level of Campaign cases; Physics/input/save/C# cases still have no visual assertion. See [09.55](docs/reports/09.55-puzzle-case-visual-state.md), [09.56](docs/reports/09.56-puzzle-case-visual-comparison.md), and [09.62](docs/reports/09.62-campaign-case-visual-state.md).

## Stage 09.132 — dense-scene transform reuse

Scene View now resolves hierarchical world transforms through one reusable per-frame cache. The candidate improved measured mesh-preparation p95 by 37% on 500 meshes and 38% on 1,000 meshes; full-frame timing stayed near the VSync interval, so this is not an Editor FPS claim. The five-pair Release measurements, exact capture hashes, and regression results are in [report 09.132](docs/reports/09.132-hierarchical-transform-cache.md). Stage 09 remains open.

## Stage 09.133 — real-project profile availability

The checkout and `C:\Users\zheka\Desktop\gpt` contain no user-authored project Scene; the only `.astro-scene` files are renderer/C# test fixtures. No real-project performance run was made. See [09.133 assessment](docs/reports/09.133-real-project-profile-assessment.md). The synthetic 3D mesh-grid benchmark remains explicitly labeled synthetic.

## Stage 09.136 — hierarchical transform scratch reuse

Scene View reuses the parent-chain scratch vector inside its per-frame world-transform cache and uses a constant-space cycle check, avoiding transient per-entity hash-set allocations without changing transform results or error diagnostics. Five matched Windows Release AppContainer + Job pairs showed mesh-preparation p95 improvement of 11.9% for 1,000 meshes; the 500-mesh p95 gain was small at 2.1%, with a 9.4% p50 improvement. All 20 captures were pixel-identical. Full-frame p50 remained around 10 ms and no general FPS gain is claimed. See [09.136 report](docs/reports/09.136-transform-resolver-scratch-reuse.md). Stage 09 remains open; Stage 10 has not started.

### Stage 09 continuation — Windows worker cleanup

Substage 09.165 hardens cleanup when an isolated Windows C# worker fails during startup. The focused security integration covers 14 partial-ownership and injected-failure cases. This does not complete Stage 09; remaining acceptance gaps are tracked in [the completion audit](docs/reports/09-stage-completion-audit.md). Details: [09.165 report](docs/reports/09.165-worker-launch-cleanup-failure-injection.md).

### Stage 09 continuation — startup error survives cleanup failures (09.166)

The Windows C# worker security self-check now verifies that an injected cleanup failure does not replace the original launch failure and that later cleanup steps still run. It covers four combined startup/cleanup failure cases. Focused security integration passed 1/1; full sequential Windows Release CTest passed 185/186 with one same-scale mixed-DPI skip. Stage 09 remains open; see [09.166 report](docs/reports/09.166-cleanup-failure-preserves-launch-error.md).
