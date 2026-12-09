# Проверки и критерии готовности функций

## Stage 09.167 — visual evidence from the active project Game View

Build the Editor from an x64 Visual Studio 2022 Developer PowerShell, then run both fixed Game View evidence backend smokes and the complete Release profile:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^editor\.ai_game_tester\.game_view_evidence"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build/07.2d-release-clean/09.167-full-ctest.log
```

The first command requires an initialized MSVC developer environment. Both focused tests capture the same `gameTarget` rendered for the temporary project scene's Play copy and require red, green and blue sprite markers in the TGA. The verified Windows Release result was **2/2 focused** and **185 passed, 0 failed, 1 conditional skip of 186 total in 385.87 s**; the skip was the mixed-DPI test because attached displays report equal scales. Vulkan ran on the local AMD Radeon Graphics adapter. This is a fixed fixture and backend pair, not certification for arbitrary user scenes, all GPU drivers, or per-case gameplay visuals. See [09.167 report](reports/09.167-project-gameview-evidence-scene.md).

## 10.4a — Windows standalone runtime package

From an x64 Visual Studio 2022 Developer PowerShell with the local `build/spike-deps` cache already prepared:

```powershell
cmake -S . -B build/10.4-windows-package -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=OFF -DASTRO_BUILD_STACK_SPIKE=ON -DASTRO_BUILD_GAME_UI_DEMO=ON -DASTRO_BUILD_WINDOWS_RUNTIME_PACKAGE=ON
cmake --build build/10.4-windows-package --config Release --parallel 8
ctest --test-dir build/10.4-windows-package -C Release --output-on-failure --parallel 8 --output-log build/10.4-windows-package/ctest-stage104-final.log
```

The complete profile passed **75/75** tests on the current Windows x64 host. The package smoke creates and extracts the CPack ZIP, checks required runtime/campaign/license files, launches the packaged runtime, and verifies the bundled campaign save/restore path. This is not Editor packaging. `ai.native_candidate_snapshot.integration` is registered only in a compatible Editor + BGFX + C# + .NET SDK Release profile, not in this runtime-only profile. See [10.4a report](reports/10.4a-windows-runtime-package.md).

## Stage 10.1a — macOS portable-core workflow

The hosted job must use a real Apple Silicon macOS runner, report its CMake/Ninja/Clang versions, configure a clean Release tree with `BUILD_TESTING=ON` and `ASTRO_BUILD_EDITOR=OFF`, build, and run CTest. No SDL/bgfx/ImGui packages are installed by this first slice.

Equivalent local preflight used WSL Ubuntu 24.04 with the same CMake profile:

```powershell
wsl.exe --exec bash -lc "cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && cmake -S . -B build/10.1-portable-macos-profile -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=OFF && cmake --build build/10.1-portable-macos-profile --parallel 4 && ctest --test-dir build/10.1-portable-macos-profile --output-on-failure --parallel 2 --output-log build/10.1-portable-macos-profile/ctest.log"
```

Local Linux preflight: build succeeded and **71/71** tests passed in **1.55 s**. It does not substitute for or predict the macOS result. The first hosted result is pending. See [10.1 report](reports/10.1-macos-portable-core-ci.md).

## 09.164 — worker startup gate ordering

The self-check invokes the same gate used by production with callback recorders. For a valid policy, expected order is `prepare`, `assign`, `resume`; for each invalid Job flag/value variant, the expected callback count is zero. The test makes no Win32 calls and does not claim native error/cleanup coverage.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration)$'
```

Focused Windows Release CTest passed **2/2 in 42.12 s**. See [09.164 report](reports/09.164-worker-launch-policy-gate.md).

## 09.163 — negative policy checks for the Windows worker Job

`runtime.csharp_metadata_validator.integration` runs the validator's built-in policy self-check before its AppContainer probe. A correct policy must pass; removing each of the four required flags or changing any of the three exact resource limits must fail (10 invalid variants total). The existing native integration then checks the real configured Job and worker behavior.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration)$'
```

Focused Windows Release CTest passed **2/2 in 45.63 s**. This does not inject failures from `SetInformationJobObject` or `QueryInformationJobObject`; the production read-back/mismatch cleanup path remains guarded by code inspection and prior successful-path tests. See [09.163 report](reports/09.163-job-limit-policy-negative-tests.md).

## 09.162 — fail-closed read-back before worker launch

The AppContainer launcher must query the Job Object after `SetInformationJobObject`, while the worker is still suspended, and require `KILL_ON_JOB_CLOSE`, `JOB_OBJECT_LIMIT_ACTIVE_PROCESS`, `JOB_OBJECT_LIMIT_PROCESS_MEMORY`, and `JOB_OBJECT_LIMIT_JOB_MEMORY` with exact values 8, 512 MiB, and 768 MiB. If the read-back fails or differs, launch must fail before assignment and `ResumeThread`. The native security integration independently verifies the same values through the supervisor after the worker finishes.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_appcontainer_native_process_probe astro_csharp_sandbox_game_test_worker astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$|^ai\.csharp_game_test_suite\.integration$'
```

Focused Windows Release build completed with zero warnings/errors; security and C# Game Tester integrations passed **2/2**. Full Windows Release CTest passed **185/186**, with zero failures and one expected same-scale mixed-DPI skip in **365.51 s**. Log: `build/07.2d-release-clean/09.162-full-ctest.log`. See [09.162 report](reports/09.162-windows-job-limits-fail-closed.md).

## 09.161 — read back the aggregate Job limit and capture its event

The trusted supervisor must query the live Job Object after the native allocation fixture and require `JOB_OBJECT_LIMIT_JOB_MEMORY` in the active flags with `JobMemoryLimit == 805306368`. It also records (but does not require) `JOB_OBJECT_MSG_JOB_MEMORY_LIMIT` from the associated completion port because standard Job message delivery is best-effort. The fixture still requires OS allocation denial below the per-process 512 MiB ceiling and checks the Job peak.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_appcontainer_native_process_probe astro_csharp_sandbox_game_test_worker astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$'
```

The focused Windows 11 Release security integration passed **1/1 in 47.05 s**. Full Windows Release CTest passed **185/186**, zero failures and one expected same-scale mixed-DPI skip in **364.54 s**. Exact limit read-back and event observation are recorded in [09.161 report](reports/09.161-windows-job-memory-event.md). Full log: `build/07.2d-release-clean/09.161-full-ctest.log`.

## 09.160 — Windows aggregate AppContainer Job commit limit

The native process probe keeps 448 MiB committed in the probe parent, then launches a child in the same AppContainer Job and commits 4 MiB blocks. The child must receive `ERROR_NOT_ENOUGH_QUOTA` or `ERROR_COMMITMENT_LIMIT` before reaching its own 512 MiB process limit; the Job peak must be 736–772 MiB around the configured 768 MiB cap. The test also retains existing filesystem/network denial, eight-process, timeout/cleanup, D3D11 and BGFX readback checks.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_appcontainer_native_process_probe astro_csharp_sandbox_game_test_worker astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^ai\.csharp_game_test_suite\.integration$'
```

On the current Windows 11 Release build, the security integration and C# Game Tester suite passed; full CTest passed **185/186** with zero failures and one expected same-scale mixed-DPI skip in **375.90 s**. The probe measured 304 MiB in the child, 752 MiB in its two explicit allocations, and 808,103,936 bytes (~770.5 MiB) `PeakJobMemoryUsed` across the Job. This reports committed-memory accounting, not physical working set. Full run log: `build/07.2d-release-clean/09.160-full-ctest.log`. See [09.160 report](reports/09.160-windows-job-memory-limit.md).

## 09.155 — Runtime Game View rendered pixels

The Runtime BGFX smoke records the actual Game View image rectangle, then checks the saved TGA for >=64 pixels differing from BGRA clear color `#121822` by more than 3 in any RGB channel. The smoke executable and CMake wrapper both validate/report the count.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R 'runtime_bgfx_(game_view|directional_light)'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build/07.2d-release-clean/09.155-full-ctest.log
```

Release editor target build succeeded. Related renderer smokes: **12/12 passed**. Full CTest: **185 passed, 0 failed, 1 conditional mixed-DPI skip of 186 in 321.17 s**. Current D3D11 fixed-scene count: **49,800** changed pixels. The single skip is `editor.window_mixed_dpi.sdl.smoke`, because available displays shared one content scale. See [09.155 report](reports/09.155-runtime-gameview-pixel-smoke.md).

## 09.154 — private temp root and file-descriptor limit

The Linux denial fixture creates a unique owner-only directory with `mkdtemp`, verifies the mode, and applies RAII cleanup immediately. The child caps `RLIMIT_NOFILE` at 32 or the lower inherited hard limit, then requires opening `/dev/null` to stop with `EMFILE`. A limit below 8 is a CTest skip because the host cannot exercise the probe safely. The full test result is in [09.154 report](reports/09.154-linux-temp-and-fd-budget.md).

## 09.153 — selected network syscall denials

The Linux integration child checks `socket`, `socketpair`, `connect`, `sendto`, and `io_uring_setup` when available. It creates a local UDP socket before seccomp setup; after filter installation, connect/sendto to loopback must return `EPERM`. No listener is started and no external network is used. This is a finite deny matrix; it does not prove complete network isolation. See [09.153 report](reports/09.153-linux-network-denials.md).

## 09.152 — inherited descriptor hygiene

The same Linux integration test creates an extra sentinel pipe before `fork`. The child closes every descriptor from 3 upward except the report channel with `close_range` and must observe `EBADF` for the inherited sentinel. If the syscall is absent at compile time or returns `ENOSYS`, CTest reports a skip (77); other cleanup failures fail. This proves only the exercised test helper, not a production launcher or post-`exec` descriptor policy. Results are in [09.152 report](reports/09.152-linux-fd-hygiene.md).

## 09.151 — filesystem mutation denial matrix

```sh
cmake --build build/09.119-linux-graphics --target astro_posix_sandbox_enforcement_tests -j2
ctest --test-dir build/09.119-linux-graphics -R editor.posix_sandbox_enforcement.integration --repeat until-fail:10 --output-on-failure
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1 --output-log build/09.119-linux-graphics/09.151-full-ctest.log
```

The test checks denied truncation, file/directory/symlink creation, unlink of project and allow-list fixtures, and rename, then confirms the fixture contents and paths remain unchanged. Build and final test results are recorded in [09.151 report](reports/09.151-landlock-denial-matrix.md). Unsupported runtime prerequisites are CTest skips, not passes.

## 09.150 — Linux Landlock/seccomp denial fixture

Build/run the focused enforcement test:

```sh
cmake --build build/09.119-linux-graphics --target astro_posix_sandbox_enforcement_tests -j2
ctest --test-dir build/09.119-linux-graphics -R editor.posix_sandbox_enforcement.integration --output-on-failure
```

The test returns CTest skip code 77 when the required headers/syscalls or Landlock ABI >= 3 are unavailable; an installation failure after the runtime probe reports support is a failure, not a skip. On the current WSL host, the focused test passed **10 consecutive runs**. It forks a temporary child, allows read access only beneath a temporary fixture directory, checks denied reads/writes, and verifies that seccomp rejects IPv4 socket creation with `EPERM`. This is a narrow policy test and not a production worker sandbox. The full Linux build succeeded and CTest passed **72/72** in **2.38 s**. Log: `build/09.119-linux-graphics/09.150-full-ctest.log`. See [09.150 report](reports/09.150-landlock-seccomp-denial-fixture.md).

## 09.149 — Linux sandbox API probe

```bash
cmake --build build/09.119-linux-graphics --parallel 4
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1 --output-log build/09.119-linux-graphics/09.149-full-ctest.log
build/09.119-linux-graphics/tests/astro_posix_sandbox_capability_tests --runtime-probe
```

Linux build succeeded; full CTest passed **71/71** in **2.65 s**. `editor.posix_sandbox_capability.unit` checks 54 model combinations; `editor.posix_sandbox_api_probe.smoke` makes only read-only availability queries. This host reported Landlock ABI 7, seccomp action query available, and `PR_GET_NO_NEW_PRIVS` query available. No filter or process attribute was changed; the model always reports execution disabled. These results do not prove that an enforcing policy can be installed. See [09.149 report](reports/09.149-linux-sandbox-api-probe.md).

## 09.148 — POSIX C# worker security gate (design only)

Изменений кода/поведения нет, поэтому новый CTest не запускался. Для будущего worker критерии и обязательные реальные denial-тесты описаны в [CSHARP_WORKER_SECURITY.md](CSHARP_WORKER_SECURITY.md): недоступные запрещённые файлы и запись в проект, сетевые попытки, наследование лишних fd/env, fork/descendant cleanup, timeout/cancel, CPU/memory/output limits, malformed metadata, отсутствие runtime sandbox capability и отказ без unsandboxed fallback. Проверки должны выполняться на конкретной поддерживаемой ОС/ядре/entitlement-сборке; документ не подтверждает, что они уже пройдены. См. [09.148 report](reports/09.148-posix-worker-security-gate.md).

## 09.147 — bounded POSIX assembly reads

```bash
cmake --build build/09.119-linux-graphics --parallel 4
ctest --test-dir build/09.119-linux-graphics --output-on-failure --repeat until-fail:10 -R "^editor\.csharp_metadata_path_policy\.posix\.unit$"
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1 --output-log build/09.119-linux-graphics/09.147-full-ctest.log
```

Full Linux CTest passed **69/69** in **2.26 s**; the focused test passed **10/10** repetitions. `readAt` tests a three-byte caller buffer, short final read, EOF, an invalid `uint64_t` offset, and observing append/truncate changes from a separate file handle. The API allocates no heap memory and never requests more than the provided span, but does not impose an aggregate memory/byte budget across multiple calls or provide a stable file snapshot. The POSIX worker is not enabled. See [09.147 report](reports/09.147-bounded-posix-reads.md).

## 09.146 — descriptor-based POSIX assembly open

Linux build and full profile:

```bash
cmake --build build/09.119-linux-graphics --parallel 4
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1 --output-log build/09.119-linux-graphics/09.146-full-ctest.log
ctest --test-dir build/09.119-linux-graphics --output-on-failure --repeat until-fail:10 -R "^editor\.csharp_metadata_path_policy\.posix\.unit$"
```

Full Linux CTest passed **69/69** in **2.60 s**; the security test passed **10/10** consecutive runs. Coverage includes ASCII/Unicode valid paths, path syntax, NUL and traversal rejection, symlinks in project root and assembly components, non-regular `.dll` rejection, and reading the original opened file after replacing its name with a symlink. Windows Release Editor and `astro_csharp_metadata_diagnostics_tests` build succeeded without rebuild work; `editor.csharp_metadata_diagnostics.unit` passed **1/1**. The descriptor API is not wired into a worker, and this test does not provide process sandboxing or concurrent-content immutability. See [09.146 report](reports/09.146-posix-descriptor-open.md).

## 09.145 — POSIX metadata path policy

WSL Ubuntu 24.04 / GCC 13 / Ninja profile:

```bash
cmake --build build/09.119-linux-graphics --parallel 4
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1 --output-log build/09.119-linux-graphics/09.145-full-ctest.log
```

The standalone `editor.csharp_metadata_path_policy.posix.unit` test covers a valid path, Unicode filename, traversal, absolute path, sibling-prefix escape, case-sensitive extension, missing file and file/directory symlinks where the host permits them. Linux build and full profile passed **69/69**. Windows Release was also rebuilt (no work required) and full CTest passed **185**, failed **0**, conditionally skipped only the equal-scale mixed-DPI test (**186 total, 405.27 s**). The POSIX policy is not linked into Editor or a worker and does not address TOCTOU races. Logs are ignored under `build/`; see [09.145 report](reports/09.145-posix-metadata-path-policy.md).

## 09.144 — C# metadata capability prerequisites

Windows Release verification:

```powershell
cmake --build build\07.2d-release-clean --config Release --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.144-full-ctest.log
```

The capability unit checks all **64** combinations of SDK, metadata validator, metadata worker, path policy, runtime and AI game-test worker, including prerequisite-reason precedence. Focused capability/localization tests passed **2/2**. Full CTest passed **185**, failed **0**, and conditionally skipped only `editor.window_mixed_dpi.sdl.smoke` because attached displays report the same scale (**186 total, 388.70 s**). Full log: ignored `build/07.2d-release-clean/09.144-full-ctest.log`. See [09.144 report](reports/09.144-csharp-metadata-capability-prerequisites.md).

## 09.143 — C# metadata path policy

Windows Release verification:

```powershell
cmake --build build\07.2d-release-clean --config Release --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.143-full-ctest.log
```

Focused diagnostics/capability/process unit tests passed **3/3**. Full CTest passed **185**, failed **0**, and conditionally skipped only `editor.window_mixed_dpi.sdl.smoke` because attached displays report the same scale (**186 total, 396.87 s**). `editor.csharp_metadata_diagnostics.unit` validates the extracted Win32 policy through `prepareCSharpMetadataValidation`: normalized valid path, case-insensitive path match, traversal rejection, similarly prefixed sibling rejection and symlink/reparse rejection if symlink creation is supported by the host. WSL GCC 13 passed `-fsyntax-only` for `CSharpMetadataPathPolicy.hpp`; it does not compile a POSIX implementation. Full log: ignored `build/07.2d-release-clean/09.143-full-ctest.log`. See [09.143 report](reports/09.143-metadata-path-policy-boundary.md).

## 09.142 — C# metadata worker output boundary

Windows Release verification:

```powershell
cmake --build build\07.2d-release-clean --config Release --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.142-full-ctest.log
```

Focused `editor.csharp_metadata_diagnostics.unit`, `editor.native_process_capabilities.unit`, and `editor.csharp_project_build_process.unit` passed **3/3** before the full run. Full CTest passed **185**, failed **0**, and conditionally skipped only `editor.window_mixed_dpi.sdl.smoke` because attached displays report the same scale (**186 total, 374.97 s**). The metadata diagnostics integration test launches its controlled fake `dotnet.exe`, checks the restricted inherited-handle set and Unicode arguments, and now compares `ast*.tmp` files in its isolated test temp directory before/after. WSL GCC 13 `-fsyntax-only` also passed for `CSharpMetadataWorker.hpp`; this is interface compile evidence only. Full log: ignored `build/07.2d-release-clean/09.142-full-ctest.log`. See [09.142 report](reports/09.142-metadata-worker-output-boundary.md).

## 09.141 — Editor process capability status

Windows Release build and the complete CTest suite were run with the current VS 2022 Build Tools environment:

```powershell
cmake --build build\07.2d-release-clean --config Release --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.141-full-ctest-final2.log
```

The full suite passed **185 tests**, failed **0**, and conditionally skipped only `editor.window_mixed_dpi.sdl.smoke` because attached displays report the same scale (**186 total, 358.00 s**). `editor.native_process_capabilities.unit` exhaustively checks all eight combinations of the three compile-time services and verifies reason precedence. The same test source was compiled and run with WSL Ubuntu 24.04 GCC 13 using `g++ -std=c++20 -Wall -Wextra -Wpedantic`; this validates the portable model only, not a Linux Editor build. Full log is in ignored `build/07.2d-release-clean/09.141-full-ctest-final2.log`. See [09.141 report](reports/09.141-editor-native-process-capabilities.md).

## 09.140 — D3D11 and Vulkan Game View evidence capture

```powershell
cmake -S . -B build/07.2d-release-clean -DCMAKE_BUILD_TYPE=Release
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.game_view_evidence(\.vulkan)?\.smoke|editor\.bgfx\.backend\.vulkan\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build/07.2d-release-clean/09.140-full-ctest-final.log
```

Configure and build succeeded. Focused D3D11/Vulkan evidence and Vulkan backend tests passed **3/3**. Full CTest passed **184**, failed **0**, and conditionally skipped only the equal-scale mixed-DPI test (**1 of 185**, 328.35 s). Verbose evidence output showed `renderer Vulkan`, device `AMD Radeon Graphics`, 286×166 TGA and **676 red, 676 green, 676 blue** fixture pixels. Vulkan test uses return code 77 only for backend unavailability; it is not reported as passed in that case. The captured backend evidence is one Windows driver, not a mobile or cross-platform validation. See [09.140 report](reports/09.140-vulkan-game-view-evidence.md).

## 09.139 — multi-texture sprite batches and encoded Game View pixels

Release build and focused regression command:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 8'
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.game_view_evidence\.smoke|editor\.primitive_material\.smoke|editor\.smoke|editor\.ai_change_review\.smoke|editor\.runtime_bgfx_game_view_fallback\.smoke|editor\.scene_view_mask_lit\.color\.smoke|editor\.scene_view_mask_mips\.far\.smoke|editor\.ai_sprite_visibility_review\.smoke)$"
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.139-full-ctest-final.log
```

Release Editor build succeeded. Focused checks passed **8/8**. Full CTest passed **183**, failed **0**, and conditionally skipped the mixed-DPI test (**1 of 184**, 330.24 s) because attached displays report the same scale. The verbose Game View evidence test captured a valid 286×166 TGA and counted **676 red, 676 green and 676 blue fixture pixels**; its screenshot evidence and report stayed under ignored `build/`. `editor.scene_view_mask_lit.textured.smoke` additionally verifies 768/768 framebuffer samples with `maxDelta=0`; its intentional MASK-only fixture does not require the generic opaque base-color threshold. Direct UI, alpha/mask, sprite visibility and capture checks remain active. This run covers Windows x64 Release on Direct3D 11; it does not validate Vulkan sprite texture batching, other OSes, or arbitrary gameplay visuals. See [09.139 report](reports/09.139-multitexture-sprite-batching.md).

## 09.138 — rendered content in Game View evidence smoke

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 8'
ctest --test-dir build/07.2d-release-clean --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.game_view_evidence\.smoke|editor\.ai_game_tester\.evidence\.smoke|editor\.localization\.unit|editor\.primitive_material\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build/07.2d-release-clean/09.138-full-ctest.log
```

Release build and focused checks passed; focused result **4/4**. Full CTest passed **183**, failed **0**, and conditionally skipped the mixed-DPI test (**1 of 184**, 352.75 s). The skip was because attached displays share the same scale. Final full output: `build/07.2d-release-clean/09.138-full-ctest-final.log`; see [09.138 report](reports/09.138-game-view-capture-content-smoke.md).

## 09.137 — Editor smoke DPI isolation and metadata worker handle check

Windows x64, MSVC 19.44, Ninja, CMake 4.4.4, Release. Build and targeted checks:

```powershell
cmake -S . -B build/07.2d-release-clean
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_ui_scale_policy_tests astro_csharp_metadata_diagnostics_tests --parallel 8
ctest --test-dir build/07.2d-release-clean --output-on-failure --parallel 1 -R "^(editor\.smoke|editor\.primitive_material\.smoke|editor\.ui_scale_policy\.unit|editor\.window_mixed_dpi\.sdl\.smoke)$"
ctest --test-dir build/07.2d-release-clean --output-on-failure --repeat until-fail:5 -R "^editor\.csharp_metadata_diagnostics\.unit$"
ctest --test-dir build/07.2d-release-clean --output-on-failure --parallel 1
```

Release Editor and policy unit targets built. Final targeted set: **4 passed, 0 failed, 1 conditional mixed-DPI skip**. The C# metadata diagnostics unit passed **5 consecutive runs**. Final full suite: **183 passed, 0 failed, 1 conditional mixed-DPI skip of 184 in 321.49 s**. Full log: `build/07.2d-release-clean/09.137-full-ctest-final2-20261207.log` (ignored build output).

CTest applies UI override 1.0 only to Editor tests labelled `smoke`, except `editor.window_mixed_dpi.sdl.smoke`. The app ignores the variable outside smoke mode and reports both SDL `displayScale` and whether the test override was active. This stabilizes fixed screen-coordinate checks on the host reporting `displayScale=2`; it does not validate editor usability at 200%. The unit policy covers 2.0 scaling directly, and the mixed-monitor transition remains conditional; it was skipped here because no pair of attached displays had differing SDL scale values.

The earlier full run exposed a false positive in the C# handle-inheritance test: a child may reuse an un-inherited numeric handle slot for another object. The revised fixture checks that the specific parent event remains unsignaled after the worker finishes. The actual `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` and production worker are unchanged.

## 09.135 — hash-bound native candidate pair evidence

Windows x64, MSVC 19.44, Ninja, PowerShell 7 and local .NET SDK 10.0.404:

```powershell
cmake --build build\07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.native_candidate_binding\.integration|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$"
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.native_candidate_snapshot\.integration|ai\.codex_mcp_stdio\.integration)$"
```

The binding integration test verifies a valid result plus tampered-byte, proposal-hash and executable-hash refusal. The pair runner accepts `-CandidateBuildResultPath` only under repository `build/`; with that option it embeds the exact result bytes, emits v3 and revalidates the candidate identity against post-build provenance and EXE hashes. Without that option the existing v2 self-pair remains unchanged. Three actual v3 Release pairs on 2026-12-08 used one candidate build and D3D11/AppContainer+Job; all four image comparisons per pair reported zero changed pixels. The candidate regressed the 1000-mesh preparation and full-frame p95 and was rejected. Full suite in this display session: **109/184 passed, 73 failed, 2 conditional skips** in **292.91 s**; `uiScale=2` caused the GUI screenshot/click failures. The `csharp_metadata_diagnostics.unit` failure (`sentinel-inherited=0`) remains reproducible. Following CMake cache provenance refresh, the pair and candidate binding focused checks passed; see the report for the exact command evidence and hashes.

## 09.134 — sandboxed native optimization pair

Build and focused checks (Windows x64, MSVC 19.44, Ninja, local .NET SDK 10.0.404):

```powershell
cmake --build build\07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure -R "editor.native_editor_appcontainer_benchmark.integration|editor.ai_optimization_pair.integration"
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The build succeeded; the focused AppContainer and pair tests passed **2/2**. The final full regression passed **182 tests, 0 failed, 1 conditional mixed-DPI skip of 183 in 345.28 s**. One preceding full rerun had a single non-reproduced `editor.csharp_metadata_diagnostics.unit` failure; five isolated reruns and this final full regression passed. In the generated CTest self-pair report, both sides used Direct3D 11, both had four captures, all four comparisons reported zero different pixels, and automatic acceptance remained false. The report's digest/structure verifier passed. The pair self-test also verifies an 8-channel delta stays within tolerance and a 9-channel delta is counted as one changed pixel. This is a self-pair of one executable and does not establish a distinct candidate's improvement or authenticate its unsigned provenance. The occupied-export test confirms a non-empty directory is rejected before running the native worker and its marker remains unchanged.

## 09.131 — Scene View dense-scene component lookup optimization

Baseline and candidate were Windows x64 Release builds using MSVC 19.44, Ninja, Direct3D 11 and the fixed 617×376 mesh-grid benchmark. Each of five matched pairs used the isolated `NativeEditorBenchmarkTests.ps1` runner; all baseline/candidate runs reported `AppContainer=True`, `Job=True`, rendered every expected mesh, collected 48 frames per scene and emitted four captures. Every capture SHA-256 matched across the pair. Report medians across the five run-level results:

| Scene | `mesh_prepare_p50` baseline → candidate | `mesh_prepare_p95` baseline → candidate | `mesh_collect_p95` baseline → candidate | Full-frame wall p95 baseline → candidate |
|---|---:|---:|---:|---:|
| 100 meshes | 0.1381 → 0.1518 ms | 0.2176 → 0.2483 ms | 0.2114 → 0.2408 ms | 10.8913 → 10.7272 ms |
| 500 meshes | 0.9626 → 0.9050 ms | 1.2047 → 1.1631 ms | 1.1848 → 1.1474 ms | 10.9165 → 10.9858 ms |
| 1000 meshes | 2.7184 → 2.4563 ms | 3.4958 → 3.1381 ms | 3.4664 → 3.1079 ms | 10.6225 → 10.7808 ms |

The 500/1000 mesh collection p95 medians improved; 100 did not. Full-frame p50 medians were essentially unchanged (~9.9 ms), while full-frame p95 shifted slightly in both directions and remained tied to the display's ~10 ms VSync interval. Do not infer a whole-Editor speedup from this experiment.

Build and full regression commands from the VS 2022 x64 Developer environment:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8'
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Result: build exit 0; full CTest **182 passed, 0 failed, 1 conditional equal-scale mixed-DPI skip of 183**. The pre-change optimization/security focus also passed **5/5** before candidate creation; candidate-only AppContainer integration passed **1/1**. Five-pair raw logs are retained in the attached ignored worktree at `build/b131runs`.

## 09.130 — isolated native optimization candidate comparison

The candidate was applied only to a hash-bound snapshot and built as a separate Windows x64 Release Editor. The fixed benchmark runner must report both `AppContainer=True` and `Job=True`; do not launch the candidate executable directly. It runs the same D3D11 scenes (1/100/500/1000 meshes), measures 48 frames per scene and captures Scene View pixels. Three matched baseline/candidate pairs were recorded under `build/b130runs` in the attached ignored worktree. All four capture hashes matched in every pair. Median of the three run-level values showed:

| Scene | `mesh_prepare_p95` baseline → candidate | `mesh_sort_keys_p95` baseline → candidate | `app_frame_wall_p95` baseline → candidate |
|---|---:|---:|---:|
| 500 meshes | 1.2472 → 1.2794 ms | 0.0135 → 0.0055 ms | 11.0380 → 11.3597 ms |
| 1000 meshes | 3.4629 → 3.5671 ms | 0.0315 → 0.0215 ms | 10.9204 → 10.4927 ms |

The total preparation regression and noisy full-frame measurements caused rejection. Candidate executable size was 9,956,864 bytes versus 9,956,352 baseline bytes. Candidate benchmark integration passed **1/1**. The baseline Release build was current; baseline focused checks passed **5/5** before the experiment. No production source changed and full CTest was not rerun.

Reproduce the candidate integration check from the repository root:

```powershell
ctest --test-dir 'C:\Users\zheka\.codex\worktrees\w130\AstroEngine\build\b\p130-45ea0dbb68a043478fe808e13f249ff7' -C Release --output-on-failure --parallel 1 -R '^editor\.native_editor_appcontainer_benchmark\.integration$'
```

For new comparisons use `tests/integration/runtime/NativeEditorBenchmarkTests.ps1` with the exact source snapshot, fixture and baseline/candidate executable paths. Preserve the AppContainer + Job wrapper and record every run; never execute untrusted native candidates directly.

## 09.129 — Codex CLI → local MCP → Editor

Run the C++ Release build from a Visual Studio 2022 x64 developer environment and the focused regressions:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.codex_mcp_stdio\.integration|ai\.codex_plan_dry_run\.integration|editor\.ai_change_review\.smoke|editor\.ai_codex_plan_review\.smoke)$"
```

For the manual routing trace, use Codex CLI `codex exec --ephemeral` with per-command MCP config that points only at the local bridge, allow only `create_change_plan`, set a read-only shell sandbox, and use an ignored scratch project. Verify the JSON event stream contains a completed `mcp_tool_call` with the exact server/tool, then check the draft hash. In Editor, preview the draft, explicitly Apply, verify Undo removes it and Redo restores it, Undo once more, close without saving, and confirm there is no `.scene` file. Do not pass user project data to the synthetic prompt or change persistent trust/global config. 09.129 result: build current (`ninja: no work to do`), focused tests **4/4 passed**. The first call was canceled by noninteractive human-approval policy; the successful retry used a one-run `approvals_reviewer="auto_review"` override and required the format-mandated newline after `END`. The first draft request also omitted that newline and was rejected by the MCP validator. Full CTest was not rerun because product code was unchanged; latest recorded full-suite evidence remains in 09.125.

## 09.126 — Stage 09 audit refresh

Documentation-only review. No build or CTest was rerun. The reviewed baseline is the preserved 09.125 Windows x64 Release run: **182 passed, 0 failed, 1 conditional equal-scale mixed-DPI skip of 183 in 341.40 s** (`build/07.2d-release-clean/09.125-full-ctest.log`). Check documentation whitespace with:

```powershell
git diff --check
```

The gap list and evidence boundaries are in [09.126 report](reports/09.126-stage09-gap-review.md) and the [Stage 09 audit](reports/09-stage-completion-audit.md).

## 09.125 — C# capability status

From an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_csharp_capability_status_tests astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.csharp_capability_status\.unit|editor\.localization\.unit|editor\.smoke|editor\.ai_csharp_change_review\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The pure unit test covers all 16 combinations of SDK, metadata-validator, runtime, and worker configuration flags, including diagnostic precedence. The Editor smoke asserts the capability panel is drawn, and localization checks Russian text coverage. These tests verify reporting/configuration logic only. Full-suite result for this change is recorded in [09.125 report](reports/09.125-csharp-capability-status.md).

## 09.124 — metadata worker Win32 process boundary

From an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_csharp_metadata_diagnostics_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.csharp_metadata_diagnostics\.unit|runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration|editor\.native_editor_appcontainer_benchmark\.integration)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The focused set verifies the existing sentinel-handle boundary through the extracted process service, real metadata validator integration, sandbox game-test integration and AppContainer benchmark. The fake child does not load a user assembly. Full-suite results are recorded in [09.124 report](reports/09.124-metadata-worker-win32-boundary.md).

## 09.123 — metadata worker restricted-handle regression

From an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_csharp_metadata_diagnostics_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^editor\.csharp_metadata_diagnostics\.unit$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The test copies its own executable into a unique temporary directory as `dotnet.exe`, starts it through the production metadata validator path, and confirms UTF-8/Unicode arguments, `NUL` stdin EOF, captured output, and denial of a separately created inheritable Event handle. It does not execute user assemblies or actual .NET. The final full-suite result is in [09.123 report](reports/09.123-metadata-worker-handle-inheritance.md).

## 09.122 — Editor C# project-build process service

From an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_csharp_project_build_process_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(runtime\.csharp_project_build\.integration|editor\.csharp_code_workspace\.unit|editor\.executable_path\.unit|editor\.csharp_project_build_process\.unit|editor\.native_editor_appcontainer_benchmark\.integration)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The process unit test stages itself as `pwsh.exe` in a unique temporary directory, restricts child lookup to that fake, then checks the real `CreateProcessW`/handle/output path without invoking PowerShell or compiling user project code. It covers Unicode and spaces in project/script/SDK paths, non-interactive stdin, captured arguments/output, success and nonzero exit codes, and the unchanged missing-SDK diagnostic. The full suite result and log path are recorded in [09.122 report](reports/09.122-csharp-project-build-process-service.md). The unit does not wait five minutes to exercise timeout termination; the implementation retains the prior 300-second timeout and 124 code. The project-build action is not a sandbox.

## 09.121 — Editor executable-path service

Build in the Visual Studio 2022 x64 developer environment and run the focused set:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_executable_path_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.executable_path\.unit|editor\.scene_view3d\.benchmark\.smoke|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Observed: build succeeded and refreshed Editor provenance. Focused set passed **4/4**. Full CTest passed **180/181**, 0 failed, in **339.25 s**; `editor.window_mixed_dpi.sdl.smoke` was skipped because a differently scaled monitor pair was unavailable. The new unit verifies absolute path resolution and that the path identifies the running executable. Full log: `build/07.2d-release-clean/09.121-full-ctest.log`; report: [09.121](reports/09.121-editor-executable-path-service.md). This test does not validate general process launch or Linux Editor support.

## 09.120 — Editor native-service portability audit

Read-only source/CMake checks:

```powershell
rg -n "windows\.h|CreateProcessW|AppContainer|GetModuleFileNameW" editor/main.cpp editor/CSharpMetadataDiagnostics.cpp editor/CSharpSandboxGameTest.cpp
rg -n "ASTRO_BUILD_CSHARP_RUNTIME|astro_runtime_csharp|windowscodecs|d3d11|find_program\(ASTRO_PWSH" editor/CMakeLists.txt engine/runtime/CMakeLists.txt
```

Findings: the main Editor source directly uses Windows process and AppContainer services; the C# metadata and sandbox game-test worker files include/use Win32 process APIs; C# runtime CMake is Windows-only. `ProjectFile.cpp`, SaveStore/campaign paths and C# source workspace contain POSIX implementations. No build/test was run for this documentation-only audit; the immediately preceding 09.119 baseline on the same source revision passed Linux portable CTest **67/67** and Windows focused CTest **4/4**. See [09.120 report](reports/09.120-editor-native-service-portability.md).

## 09.119 — opt-in Linux SDL/BGFX/Vulkan/X11 integration smoke

Run from the repository root in WSL2 Ubuntu 24.04 with the local `build/spike-deps` cache and WSLg X11 display. No network fetch or package installation is used:

```bash
cmake -S . -B build/09.119-linux-graphics -G Ninja -DASTRO_BUILD_LINUX_GRAPHICS_SMOKE=ON -DASTRO_BUILD_EDITOR=OFF -DASTRO_BUILD_STACK_SPIKE=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/09.119-linux-graphics --parallel 8
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 8
```

Observed: build completed **225/225 targets**; full CTest passed **67/67 in 1.32 s**, including `editor.sdl_bgfx_window.x11_vulkan.integration` (**1/1**, 0.22 s). The smoke creates a hidden SDL Vulkan X11 window, validates SDL native handles, initializes BGFX Vulkan, submits two frames, and queries the selected device's Vulkan surface formats. Setting both Linux smoke and `ASTRO_BUILD_EDITOR=ON`, or selecting Debug with Release-only archives, was rejected at the dependency profile guard as expected. Windows Editor/spike/AppContainer focused CTest passed **4/4** after rebuilding through the x64 MSVC developer environment. Linux Editor and Wayland were not tested as supported targets. Log: `build/09.119-linux-graphics/09.119-linux-full-ctest.log`; report: [09.119](reports/09.119-linux-graphics-smoke-cmake.md).

## 09.118 — stack-spike CMake separation

Windows x64 MSVC configure/build of `astro_editor`, `astro_stack_spike`, and `astro_appcontainer_graphics_probe`:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_stack_spike astro_appcontainer_graphics_probe --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "^(stack_spike\.smoke|editor\.sdl_bgfx_window_context\.unit|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$"
```

Observed: build/reconfigure succeeded; focused checks passed **4/4** after relinking refreshed Editor provenance. Full Windows Release CTest passed **179 passed, 0 failed, 1 conditional equal-scale mixed-DPI skip (180 total) in 353.20 s**. The disconnected WSL configure with `ASTRO_BUILD_EDITOR=ON` fails at the explicit Windows x64 MSVC gate in `cmake/AstroStackGraphicsDependencies.cmake`; this is an expected platform restriction, not a Linux Editor build. Full log: `build/07.2d-release-clean/09.118-full-ctest.log`; details in [the 09.118 report](reports/09.118-stack-spike-cmake-separation.md).

## 09.117 — Editor platform CMake policy

Run the isolated fixture on Windows/MSVC or WSL/Linux/GCC:

```powershell
cmake -S tests/platform/editor_platform_cmake -B build/09.117-editor-platform -G Ninja -DBUILD_TESTING=ON
cmake --build build/09.117-editor-platform --parallel 8
ctest --test-dir build/09.117-editor-platform --output-on-failure
```

Observed: configure/build and CTest passed **1/1** on Windows/MSVC and **1/1** on WSL/GCC. Windows `astro_editor` relinked successfully. Full Windows Release CTest passed **179, failed 0, skipped 1 of 180 in 388.81 s**. A Linux Editor configure probe remains blocked at the existing `samples/stack_spike/CMakeLists.txt:2` platform guard; the fixture does not test Editor source compilation or startup. Full log: `build/07.2d-release-clean/09.117-full-ctest.log`.

## 09.116 — Linux Vulkan Editor shader generation

Run the isolated CMake/CTest fixture inside WSL with the locally prepared BGFX Linux cache:

```bash
cmake -S tests/platform/editor_shader_cmake -B build/09.116-editor-shader-cmake -G Ninja -DBUILD_TESTING=ON
cmake --build build/09.116-editor-shader-cmake --parallel 4
ctest --test-dir build/09.116-editor-shader-cmake --output-on-failure
```

Observed: **10 shader binaries generated; CTest 1/1 passed**. SHA-256 values for all ten outputs matched `build/09.110-bgfx-vulkan-smoke/shaders/vulkan`. The test validates the generator and files only, not a Linux Editor build/render.

Windows Release regression of the unchanged shader branch:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.bgfx\.backend\.default\.smoke|editor\.bgfx\.backend\.vulkan\.smoke|editor\.bgfx\.vulkan\.scene_view\.material\.smoke)$"
```

Observed: CMake/Ninja found no Windows Editor work to rebuild; focused checks passed **3/3**. Full Windows x64 Release CTest passed **179, failed 0, skipped 1 of 180 in 332.86 s**. The mixed-DPI smoke skipped because available displays shared the same scale. Full log: `build/07.2d-release-clean/09.116-full-ctest.log`.

## 09.115 — SDL Vulkan surface-format diagnostic

Rebuild the Windows Editor and run its Vulkan/default renderer checks from an x64 Visual Studio Developer shell:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.bgfx\.backend\.default\.smoke|editor\.bgfx\.backend\.vulkan\.smoke|editor\.bgfx\.vulkan\.scene_view\.material\.smoke)$"
```

Observed: **3/3 passed**. In the existing WSLg setup, the standalone integration builds the production adapter and diagnostic and queries SDL's X11 Vulkan surface on the BGFX-selected device:

```bash
cmake --build build/09.114-sdl-bgfx-window --parallel 4
ctest --test-dir build/09.114-sdl-bgfx-window --output-on-failure --verbose
```

Observed: **1/1 passed**, `renderer=Vulkan`, `device=llvmpipe (LLVM 20.1.2, 256 bits)`, selected format `VK_FORMAT_B8G8R8A8_UNORM`. This exercises SDL's surface creation and query-instance extension path; it is not a Linux Editor build. Full Windows Release regression: **179 passed, 0 failed, 1 conditional mixed-DPI skip of 180 in 344.21 s**. The mixed-DPI smoke skips when available displays use the same scale.

## 09.114 — SDL/BGFX native window bridge

Windows x64 Release build and focused regression (run from an x64 Visual Studio Developer shell):

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_sdl_bgfx_window_context_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.sdl_bgfx_window_context\.unit|editor\.bgfx\.backend\.default\.smoke|editor\.bgfx\.backend\.vulkan\.smoke|editor\.window_geometry\.sdl\.smoke)$"
```

Observed: build succeeded; focused CTest **4/4 passed**. Full Release command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Observed on 2026-12-06: **179 passed, 0 failed, 1 conditional mixed-DPI skip of 180 in 346.98 s**. A prior full run had three transient UI/render failures; each was individually repeated twice successfully before the final clean full run.

WSLg X11/Vulkan integration, using already built local SDL3/BGFX dependencies:

```bash
cmake -S tests/platform/sdl_bgfx_window -B build/09.114-sdl-bgfx-window -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/09.114-sdl-bgfx-window --parallel 4
ctest --test-dir build/09.114-sdl-bgfx-window --output-on-failure
```

Observed: **1/1 passed**; output reported `renderer=Vulkan`, a positive X11 window ID, and `frames=2`. This compiles and exercises the production adapter in a standalone target; it does not build the Editor on Linux. Unsupported video drivers and invalid Win32/X11 handles are covered by the Windows unit test. Linux uses the active WSLg X11 display; Wayland is intentionally rejected.

## 09.113 — SDL/BGFX Editor bootstrap portability audit

This was a read-only portability audit. Baseline Windows Release build:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
```

Result: `ninja: no work to do`.

Repeated focused Windows Editor checks:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.bgfx\.backend\.default\.smoke|editor\.bgfx\.backend\.vulkan\.smoke|editor\.window_geometry\.sdl\.smoke)$"
```

Result: **3/3 passed in 3.31 s**.

Reused the already built WSLg SDL and BGFX standalone probes:

```bash
./build/09.109-linux-sdl-window-smoke/out/astro_sdl_window_smoke
./build/09.110-bgfx-vulkan-smoke/out/astro_bgfx_vulkan_smoke
```

Results: SDL `video=x11 display=present x11-window=6291503`; BGFX `renderer=Vulkan x11-window=6291503 frames=2`; both exited 0. These are isolated dependency/window probes; they do not compile or launch `astro_editor`. Full CTest was not repeated because product code did not change.

## 09.112 — POSIX C# source workspace writes

WSL Ubuntu 24.04 / GCC 13.3 focused check:

```bash
cmake --build build/09.111-linux-project-file-wsl --target astro_csharp_code_workspace_tests --parallel 4
ctest --test-dir build/09.111-linux-project-file-wsl --output-on-failure -R '^editor\.csharp_code_workspace\.unit$'
```

Result: target compiled and passed **1/1**, including UTF-8 script edit/reopen, stale external edit protection, mode preservation, and temp cleanup.

Windows x64/MSVC Release:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_csharp_code_workspace_tests astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^editor\.csharp_code_workspace\.unit$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 8
```

Result: Editor/test targets built; focused test passed **1/1**. Full CTest passed **178, 0 failed, 1 skipped of 179 in 315.25 s**. The mixed-DPI smoke skipped because attached displays do not have different scales. macOS and full Linux CTest were not run.

## 09.111 — POSIX project-file persistence

Windows x64 Release build:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.project_file\.integration|editor\.project_path\.unit)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 8
```

Result: Editor rebuilt; focused project tests **2/2 passed**. Full CTest **178 passed, 0 failed, 1 skipped of 179 in 309.94 s**. `editor.window_mixed_dpi.sdl.smoke` skipped because connected displays do not provide distinct scales.

WSL Ubuntu 24.04 targeted build/test:

```bash
cmake -S . -B build/09.111-linux-project-file-wsl -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=OFF -DASTRO_BUILD_RENDER3D=OFF -DASTRO_BUILD_GLTF_IMPORTER=OFF -DASTRO_BUILD_STACK_SPIKE=OFF -DASTRO_BUILD_AI_EDITOR_API=OFF -DASTRO_BUILD_AI_TESTER_CLI=OFF
cmake --build build/09.111-linux-project-file-wsl --target astro_editor_project_file_tests --parallel 4
ctest --test-dir build/09.111-linux-project-file-wsl --output-on-failure -R '^editor\.project_file\.integration$'
```

Result: target compiled with GCC 13.3 and the POSIX project-file integration passed **1/1**. The Linux run was deliberately focused; it was not a full Linux suite or Editor launch. The separate `build/09.111-linux-project-file` directory was accidentally configured from the Windows shell and contains an invalid compiler cache; use the `-wsl` directory for Linux. Both are ignored build output and were left in place.

## 09.110 — Linux SDL/BGFX/Vulkan dependency and smoke result

In WSL Ubuntu 24.04, apt simulated the selected package set as 24 new packages, 0 upgrades; install completed (3,329 kB archives, 34.3 MB additional disk). Configured existing SDL3 source for static X11 + Vulkan, then built **290/290** Release actions. An isolated X11 window smoke passed and returned a non-null display plus X11 window ID. Local GENie 1203 generated Linux GCC targets. `make -C build/spike-deps/bgfx/.build/projects/gmake-linux-gcc -j6 config=release64 bgfx shaderc` and the same `... bimg` target succeeded. A temporary CMake-linked SDL/BGFX probe passed Vulkan initialization, two frames and shutdown: `renderer=Vulkan x11-window=6291503 frames=2`. Linux BGFX `shadercRelease` 1.19.168 compiled all ten Editor Scene View/ImGui SPIR-V shaders to nonempty `.bin` files.

No Editor target or product source was built/changed. WSL CTest for Editor remains unavailable. Windows Release build baseline was `ninja: no work to do`; focused AI/Editor tests passed **3/3 in 4.04 s** before the dependency work. Full Windows CTest was not rerun. Vendor GCC warnings occurred in glslang/spirv-cross/Tint and d3d4linux shaderc compatibility code; no dependency build failed.

## 09.109 — SDL3 desktop dependency probe

WSLg runtime environment reported `DISPLAY=:0` and `WAYLAND_DISPLAY=wayland-0`. CMake/Ninja/GCC are present; `pkg-config`, Vulkan/X11/Wayland development headers, and local Linux BGFX artifacts/tooling are absent. Configured the existing `build/spike-deps/SDL` source into ignored `build/09.109-linux-sdl-probe` with shared library off, static library on, and SDL tests/examples off. CMake detected `dummy/offscreen` as the only video drivers and stopped at SDL's check requiring X11 or Wayland development libraries. No SDL compile, Linux Editor build, or Linux CTest ran. A broad SDL/X11/Wayland/Vulkan/Mesa graphics package set was simulated: **51 new packages, 18 upgrades**; it was not applied. No dependency install/download or source edit. Windows Release build stayed `ninja: no work to do`; focused AI/Editor CTest passed **3/3 in 4.04 s** before this probe.

## 09.108 — Linux Editor portability audit

Static inspection only; no code or build configuration changed. The 09.107 WSL configure probe still fails before generation at the Windows x64 MSVC guard. The dependency cache has SDL3/BGFX/ImGui source, but only Win64 BGFX `.lib` outputs and `shaderc.exe`; no Linux BGFX archive or shader compiler was found. Inspected Editor startup, CMake linkage/shader rules and directly referenced Win32 service files. This is a blocker inventory, not evidence of Linux compilation. Acceptance for a future Linux port must include clean configure/build, launch/window creation, Vulkan Scene and Game View renders, resize/DPI, Unicode project open/save, smoke tests, and explicit exclusion or equivalent isolation for C# workers. No CTest was rerun for this documentation-only audit; current Windows focused AI/Editor tests passed **3/3 in 4.04 s** and the Release build reported no work to do.

## 09.101 — текущие границы проверки Stage 09

Это review существующих отчётов и конфигураций, новый код/тесты не добавлялись. Последние проверенные Release результаты: Windows CTest в 09.98 — **177 passed, 0 failed, 1 условный equal-scale mixed-DPI skip из 178 за 337,17 s**; WSL portable — **65/65**; WSL с опциональным glTF importer — **66/66**. Последние два не собирают Editor; точные ограничения записаны в [09.99](reports/09.99-linux-backend-neutral-regression.md) и [09.100](reports/09.100-linux-gltf-importer-regression.md).

Per-case visual test artifacts — это ограниченные диагностические preview (Puzzle/Campaign/Save board, Physics2D body diagram, Input action chart, C# Transform chart), не полный rendered frame всей игры. Предыдущие записи об отсутствии любых per-case visuals устарели после 09.66–09.68.

Открытые критерии: live model-generated proposal через текущий desktop bridge с Editor preview и отдельным подтверждением; end-to-end optimization proposal provenance/authorship и измерение без необоснованного apply; готовность Stage 08 template prerequisites; gameplay frame capture/visual assertions шире текущих provider diagnostics; Linux Editor, macOS, iOS и Android. Stage 09 остаётся открытым.

## 09.100 — Linux glTF importer Release regression

Свежая WSL Ubuntu 24.04 конфигурация без Editor, но с importer и ранее staged зависимостями:

```powershell
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && cmake -S . -B build/09.100-linux-gltf -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_GLTF_DEPS_ROOT=/mnt/c/Users/zheka/Desktop/gpt/AstroEngine/build/07.1b-deps'
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && cmake --build build/09.100-linux-gltf -j4'
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && ctest --test-dir build/09.100-linux-gltf --output-on-failure --parallel 4 --output-log build/09.100-linux-gltf-full-ctest.log'
```

Configure, full build (202 actions) and CTest succeeded; full regression **66/66 passed, 0 failed in 1.00 s**. Focused `runtime.render3d.gltf.import.integration` passed **1/1 in 0.25 s**. Environment: WSL Ubuntu 24.04, GCC 13.3.0, CMake 3.28.3, Release. Build emitted GCC warnings from aggregate initializers and vendored simdjson/simdutf headers; no compiler errors. `ASTRO_BUILD_EDITOR=OFF`, so no Linux desktop Editor/UI claim is made. macOS/mobile were not tested. See [09.100 report](reports/09.100-linux-gltf-importer-regression.md).

## 09.99 — Linux backend-neutral Release regression

Повторная сборка текущего checkout в WSL Ubuntu 24.04:

```powershell
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && cmake --build build/09.64-linux-release -j4'
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/Users/zheka/Desktop/gpt/AstroEngine && ctest --test-dir build/09.64-linux-release --output-on-failure --parallel 4 --output-log build/09.99-linux-full-ctest.log'
```

Build завершился с кодом **0** (51 Ninja actions), CTest — **65/65 passed за 1,59 s**. Environment: Ubuntu 24.04, GCC 13.3.0, CMake 3.28.3, Release. Это конфигурация с `ASTRO_BUILD_EDITOR=OFF` и `ASTRO_BUILD_GLTF_IMPORTER=OFF`, поэтому результаты не подтверждают Editor UI, bgfx/SDL platform rendering или glTF import на Linux. macOS/iOS/Android не проверены. См. [09.99 report](reports/09.99-linux-backend-neutral-regression.md).

## 09.98 — сквозной тест явного переимпорта модели

Release пересборка Editor:

```powershell
cmake --build build/07.2d-release-clean --target astro_editor --parallel 8
```

Focused smoke:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^editor\.asset_model_preview\.smoke$'
```

Результат **1/1 passed**. В режиме smoke Editor меняет только `source-base-color.png` во временном проекте и автоматически активирует тот же обработчик кнопки переимпорта, что используется вручную. Проверка требует прежний AssetId и отличный import digest; существующие тесты preview, 3D камеры, drag, alpha визуальный эталон и draw submissions тоже остаются обязательными.

Полный Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Результат: **177 passed, 0 failed, 1 условный skip из 178 за 337,17 s**. Единственный skip — `editor.window_mixed_dpi.sdl.smoke`, потому что подключённые дисплеи имеют одинаковый scale. Лог: `build/09.98-stage09-full-ctest.log`.

## 09.97 — явный переимпорт glTF модели из Project

Сборка Release (Visual Studio 2022 x64 Developer environment):

```powershell
cmake --build build/07.2d-release-clean --target astro_editor astro_gltf_importer_tests --parallel 8
cmake --build build/07.2d-release-clean --target astro_editor_localization_tests --parallel 8
```

Focused Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(runtime\.render3d\.gltf\.import\.integration|editor\.asset_model_preview\.smoke|editor\.localization\.unit)$'
```

Результат **3/3 passed**. Smoke подтверждает присутствие кнопки в Project Model Preview; importer integration проверяет изменение external buffer, явный reimport, сохранение AssetId и обновление digest; localization unit проверяет русские подписи и покрытие ImGui.

Полный Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Результат: **177 passed, 0 failed, 1 условный skip из 178 за 333,96 s**. `editor.window_mixed_dpi.sdl.smoke` пропущен, потому что обнаруженные дисплеи имеют одинаковый scale. Лог CTest сохранён в `build/07.2d-release-clean/Testing/Temporary/LastTest.log`.

Примечание: текущий Editor smoke проверяет, что кнопка показана в реальном окне; автоматизированный тест не нажимает её, а успешную операцию покрывает importer integration через тот же `importAndRegister`. Само действие выполняется только по нажатию. Изменённые glTF sidecar files автоматически не отслеживаются.

## 09.96 — свежесть Scene View mesh cache после reimport

Сборка в Visual Studio 2022 x64 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --target astro_editor astro_gltf_importer_tests astro_editor_scene_view_render_policy_tests --parallel 8
```

Focused Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(runtime\.render3d\.gltf\.import\.integration|editor\.scene_view_render_policy\.unit|editor\.scene_view3d\.benchmark\.smoke|editor\.native_editor_appcontainer_benchmark\.integration|editor\.game_view_mesh_diagnostic_entity\.smoke)$'
```

Результат: **5/5 passed**. Policy unit проверяет cache identity по AssetId/import digest; существующая importer integration проверяет смену digest при сохранении стабильного ID и отказ использовать старый resolved geometry; benchmark и Editor smoke не выявили регрессии.

Полный Release CTest: `ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1` — **177 passed, 0 failed, 1 условный skip из 178 за 331,21 s**. `editor.window_mixed_dpi.sdl.smoke` пропущен, поскольку доступные дисплеи имеют одинаковый scale. Лог: `build/09.96-stage09-full-ctest.log`.

Финальный бинарник прошёл текущий D3D11 benchmark harness в self-pair режиме: четыре сцены, 48 измеряемых кадров каждая, захваты побайтно одинаковы. Это проверяет повторяемость финальной сцены/пикселей, а не baseline/candidate speedup и не выполняет интерактивный reimport. Отчёт self-pair digest: `3fe61b93b1a386fc119f42f3d8372dc9402c3ec4b19969ea6f9b8bb547d5ea36`. Явный reimport и новая import identity покрыты importer integration вместе с чистой проверкой cache-key policy. Изменения внешнего файла без reimport не обнаруживаются watcher-ом.

## 09.95 — live read-only Codex MCP

В текущей desktop-сессии напрямую вызваны `mcp__astroengine__list_project_files` и `mcp__astroengine__read_project_files({ paths: ["README.md"] })`. Оба вызова вернули результат; список ограничен configured project roots, а чтение прошло UTF-8 проверку/секретный фильтр. Это ручное operational evidence, а не CTest и не автоматический тест модели. MCP create tool, AI-generated output, Editor preview/confirmation/Apply и sandbox/network policy не проверялись. См. [09.95 report](reports/09.95-live-mcp-read-check.md).

## 09.94 — frame-local повторное разрешение импортированной модели

Focused Release набор:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(runtime\.render3d\.gltf\.import\.integration|editor\.game_view_mesh_diagnostic_entity\.smoke|editor\.scene_view3d\.benchmark\.smoke|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$'
```

Результат: **4/4 passed**. Integration тест проверяет повторное разрешение модели без потребления импортированных данных, отказ на несовпадающий ID и устаревший import digest. Benchmark smoke и AppContainer worker требуют на переходе к 1000-мешевой сцене 500 entity cache hit/500 miss и frame-local context 499 hit/1 miss. Исправленный diagnostic smoke проверяет выбор и раскрытие связанной entity при том, что незарегистрированный asset не получает перехода в Project.

Полный Release набор:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Результат: **177 passed, 0 failed, 1 условный skip из 178 за 327,58 s**; `editor.window_mixed_dpi.sdl.smoke` пропущен, поскольку доступные дисплеи имеют одинаковый scale. Лог: `build/09.94-stage09-full-ctest-final.log`. Итоговый exe SHA-256: `1596033ce4e7ab1b4a88eb0a00c211df3fd405a3fcbea893404ed222e2bed2ba`. `git diff --check` чистый; Git сообщил только предупреждения о нормализации LF/CRLF.

Финальный Release executable прошёл self-pair harness из `scripts/run-optimization-pair.ps1`: 4 сцены × 48 кадров, D3D11, pixel payload byte-identical во всех четырёх сравнениях; отчёт находится в ignored `build/09.94-final-selfpair/optimization-pair-20261205T173612518Z-842ded6012734433bc63d0f11297f96e/`, digest `309b8b940c2e496e890e5db1528e7ff048004f9d46ae7defb66bd5ee4bfbcb70`. Это self-pair, а не baseline/candidate performance comparison. Сохранённый P92 exe не имеет рядом CMakeCache и build provenance; строгий harness отказался измерять его, поэтому старую P92/P94 paired performance таблицу нельзя выдавать за повтор финального exe. Сам harness предыдущей парой показывал `mesh_prepare_p50` 3,0933/2,7939 мс, полный frame 9,4355/9,8430 мс, а переходный `mesh_asset_resolve` у candidate — 1,4208 мс. Профиль перехода является одним sample, не cold start и сравнивает разные версии instrumentation.

## 09.93 — cache/geometry профилирование Scene View

`editor.scene_view3d.benchmark.smoke` проверяет steady-state p50/p95 для шести фаз и шести cache-счётчиков, а также все значения первого кадра после переключения сцены. Режим `--benchmark-3d` требует 48 измеряемых кадров; каждый обязан показывать точное количество mesh-cache hit и ноль miss/refresh после прогрева. Первый кадр сохраняется отдельно: он может содержать cache reuse, поэтому не трактуется как гарантированно пустой cold-start. AppContainer интеграция проверяет схему этих полей, четыре фиксированные сцены, D3D11, Job/AppContainer, временную очистку и совпадение pixel SHA-256.

Focused Release command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(editor\.scene_view3d\.benchmark\.smoke|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$'
```

Result: **2/2 passed** (smoke 5.12 s, AppContainer integration 10.32 s). Three additional AppContainer Release pairs matched exact pixel hashes for mesh-grid-1/100/500/1000. Full Windows x64 Release CTest: **177 passed, 0 failed, 1 conditional mixed-DPI skip of 178 in 344.12 s**; log `build/09.93-stage09-full-ctest.log`. The mixed-DPI smoke skipped because available displays shared one scale. First-transition samples and warm-cache metrics are documented in [09.93 report](reports/09.93-scene-view-cache-profile.md). This profile does not validate macOS/Android/iOS graphics paths or prove a speedup.

## 09.92 — покрытие фаз Scene View benchmark

`editor.scene_view3d.benchmark.smoke` проверяет наличие p50/p95 для общей подготовки, `mesh_collect`, `mesh_camera_setup`, `mesh_sort_keys`, `mesh_sort`, submission и полного frame. В 3D benchmark Editor проверяет, что per-frame сумма четырёх фаз равна `mesh_prepare` в пределах 0,01 мс; неполный набор из 48 значений завершает прогон ошибкой. `editor.native_editor_appcontainer_benchmark.integration` дополнительно требует новые четыре пары p50/p95 внутри no-capability AppContainer/Job.

Focused Release CTest: **3/3 passed in 20.58 s** (`editor.scene_view3d.benchmark.smoke`, `editor.native_editor_appcontainer_benchmark.integration`, `editor.scene_view_render_policy.unit`). Full Windows x64 Release CTest: **177 passed, 0 failed, 1 conditional mixed-DPI skip of 178 in 356.15 s**. Log: `build/09.92-stage09-verified-ctest.log`. Three fixed baseline/instrumented pairs preserve exact pixel payload hashes in all four test scenes. Preparation phase timings and their limits are documented in [09.92 report](reports/09.92-scene-view-preparation-profile.md).

## 09.91 — индекс draw item переносится через Scene View sort

Unit: `editor.scene_view_render_policy.unit` проверяет штатный порядок opaque → mask → blended, прозрачную сортировку и соответствие `drawItemIndex` исходной сущности после сортировки. Release performance/visual integration: `editor.native_editor_appcontainer_benchmark.integration` запускает только фиксированный `astro_editor.exe --benchmark-3d` в no-capability AppContainer и Job Object, оставляя входы в read/execute-only input-root, а снимки — в отдельном writable output-root. Сравнение baseline/candidate SHA-256 pixel payload для сцен `mesh-grid-1/100/500/1000` должно быть точным; любой mismatch отклоняет результат.

Три Release-пары по 48 измеряемых кадров на каждую сцену дали для 1000 мешей median baseline/candidate: preparation p50 **3,0267/2,9273 мс**, submit p50 **0,0810/0,0737 мс**, полный frame p50 **9,5700/9,6141 мс**. Разница полного кадра меньше устойчивого измерительного сигнала. Полная команда регрессии:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -j 8
```

Результат: **177 passed, 0 failed, 1 conditional mixed-DPI skip of 178 in 325.07 s**. Skip ожидаем, если доступные дисплеи имеют одинаковый scale. Лог: `build/09.91-stage09-verified-ctest.log`. См. [09.91 report](reports/09.91-scene-view-draw-index.md).

## 09.90 — fixed native Editor benchmark safety and pairing

Windows-only integration is `editor.native_editor_appcontainer_benchmark.integration`. It stages one Editor executable, bounded shader binaries and the repository triangle fixture, then invokes only `--benchmark-3d` under the no-capability AppContainer and Job Object. It requires the Editor self-check, Direct3D 11, exactly four known scene names with 48 frames, validated timing/count fields, temporary-root cleanup, and unchanged executable/fixture hashes. To repeat against another Release Editor binary, run `tests/integration/runtime/NativeEditorBenchmarkTests.ps1` with explicit `-EditorExecutable`, `-WorkParent`, the local `.NET SDK`, validator project, and the fixed fixture. Do not run proposal binaries outside this route. Measurements are unsigned local evidence; gameplay behavior and visual comparison are not part of this harness. Latest full Windows Release CTest: **177/178**, zero failures, one conditional mixed-DPI skip; log `build/07.2d-release-clean/09.90-stage09-full-ctest.log`.

## 09.89 — native Editor patch proposal checks

The focused set is `ai.native_optimization_proposal.integration`, `ai.codex_mcp_stdio.integration`, `ai.native_candidate_snapshot.integration`, the native proposal Editor smoke, and `editor.localization.unit`. Coverage includes v1 compatibility, v2 UTF-8/byte framing, a source larger than the normal MCP cap, exact-path policy, stale SHA, missing/duplicate anchor, read-only Editor cancel, snapshot-only patching and unchanged live source/Git status. MCP uses the repository-local .NET SDK and configured offline NuGet source. Run exact CTest names from `build/07.2d-release-clean` in Release, then run the full suite. These tests validate proposal authoring and copying, not native candidate execution or performance. Latest verification: Windows Release **176/177**, zero failures and one conditional equal-scale mixed-DPI skip; WSL Ubuntu 24.04 backend-neutral Release **65/65**. The Linux profile does not cover SDL/Windows AppContainer or Apple/mobile toolchains.

## 09.88 — benchmark evidence and candidate feasibility

Ran the Release Editor directly three times with `--benchmark-3d`; each run produced 48 samples for mesh-grid-1/100/500/1000 on Direct3D 11. The 1000-mesh scene consistently chose `mesh-preparation`. Across runs, preparation p50 was **12.5228 / 12.0620 / 13.0531 ms**, preparation p95 **19.6096 / 12.9609 / 22.3046 ms**, submission p50 **0.2579 / 0.2119 / 0.2447 ms**, and full-frame wall p50/p95 were **31.4582/49.4440**, **29.8695/31.9310**, and **34.4777/57.4110 ms**. Logs are `build/07.2d-release-clean/09.88-scene-benchmark*.log`.

Source review found that `editor/main.cpp` creates a sorted list plus a per-frame `unordered_map<EntityId, size_t>`, then performs a hash lookup for each sorted item. Candidate design: add a draw-item index payload to the stable sort record, populate it before sorting, use it for the submit loop, and extend `SceneViewRenderPolicyTests` to verify the payload follows items without changing opaque/masked/blended ordering. This is a hypothesis from source inspection, not yet a profiler-confirmed allocation count or a measured speedup. The current proposal writer rejects `editor/` paths, and no candidate was authored or run.

The current checkout was already built in the Visual Studio Developer environment (exit 0). The recent full Release CTest from 09.87 passed **176/177**, with one conditional equal-scale mixed-DPI skip; no code changed in this assessment. A plain-PowerShell build attempt failed at link because that shell lacked Windows SDK library paths; rerunning through `VsDevCmd.bat` succeeded. Stage 09.88 produced no source change, so no additional tests were introduced.

## 09.87 — fixed native child AppContainer/Job probe

`runtime.csharp_metadata_validator.integration` passes the built native test executable with an outside-file sentinel and a local listener. The AppContainer worker stages it under one fixed filename, starts only its fixed `--probe` and `--hang` modes, and checks the child's JSON for AppContainer/Job inheritance plus file/network denial. The hang mode writes a readiness marker, then the worker's bounded watchdog kills and reaps it; the outer supervisor must confirm temporary-root cleanup. Loopback uses nonblocking Winsock with a 500 ms wait to avoid a stalled test. This is coverage for the controlled test binary only; there is no proposal-supplied executable/path/arguments and no generic launch operation.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Focused result: **1/1 passed in 44.72 s**. Full Windows x64 Release result: **176 passed, 0 failed, 1 conditional same-scale mixed-DPI skip of 177 in 401.95 s**. Full log: `build/07.2d-release-clean/09.87-stage09-full-ctest.log`. The first full run rejected stale build provenance after CMake rules changed; rebuilding Editor/dependencies refreshed the snapshot, after which the pair integration and full suite passed. See [09.87 report](reports/09.87-native-child-appcontainer-boundary.md).

## 09.86 — isolated manifest-backed native candidate build

`ai.native_candidate_snapshot.integration` now builds a minimal tracked CMake fixture through the production candidate runner. It checks unique output under `build/`, fixed Ninja/MSVC Release cache values, manifest validation, post-build provenance and executable hash/result fields; asserts the result says `built-not-executed`; and never launches the generated fixture executable. The runner also has bounded configure/build timeouts and streams each process output directly to a log capped at 4 MiB. This does not run a real project proposal or prove OS network/process isolation.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^ai\.native_candidate_snapshot\.integration$"
```

Result: **1/1 passed in 14.09 s**. Full Windows Release CTest: **176 passed, 0 failed, 1 conditional mixed-DPI skip of 177 in 407.74 s**. The skip is expected when available displays have equal scale. Full log: `build/07.2d-release-clean/09.86-stage09-full-ctest.log`. See [09.86 report](reports/09.86-isolated-native-candidate-build.md).

## 09.85 — explicit candidate-manifest provenance

`ai.native_candidate_snapshot.integration` now invokes the production provenance writer on the generated fixture snapshot. The fixture sits under a temporary parent Git repository but passes a deliberately nonexistent Git executable; success confirms candidate mode does not query or fall back to Git. It checks full-tree and manifest digests, proposal/source binding, output provenance fields, and rejection after a copied source file is modified. Synthetic CMakeCache/compiler metadata/executable are used; this test is not a candidate compile or execution. Focused set: **5/5 passed in 31.57 s**. Full Windows Release CTest: **176/177 passed**, zero failures, one conditional mixed-DPI skip in **409.21 s**. Log: `build/07.2d-release-clean/09.85-stage09-full-ctest.log`.

## 09.84 — native candidate snapshot integration

On Windows, when `pwsh` and Git are discoverable, CTest runs `ai.native_candidate_snapshot.integration`. It creates and deletes only its own temporary Git fixture. Coverage includes UTF-8 header byte offsets and filenames, dirty tracked plus untracked files, generated/local exclusions, input immutability and Git status, candidate replacement/tree manifest, `-WhatIf` no-write preview, and stale base rejection. It does not snapshot, build or run the real checkout. Command: `ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^ai\\.native_candidate_snapshot\\.integration$"`.

Verification for 09.84: Release build completed successfully (CMake regenerated; Ninja then reported no work), focused native proposal/review tests passed **4/4**, and full Windows Release CTest passed **176/177** with zero failures and one conditional mixed-DPI skip in **365.34 s**. The optimization-pair test initially rejected an out-of-date post-build provenance file after CMake regeneration; the existing provenance script was rerun for the unchanged Editor binary, the pair test passed **1/1**, and the subsequent full suite passed.

## 09.83 — AppContainer graphics worker timeout and cleanup

The fixed test DLL hangs only after SDL/BGFX D3D11 initialization. The parent supervisor must terminate the Job Object within its configured 10-second worker timeout and confirm removal of the worker's temporary root. The test accepts only the explicit `terminated` result with `temporaryArtifactsRemoved=true`; a normal return, unrelated worker error, or leftover files fails.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

Result: **1/1 passed in 36.48 s**. The report includes the exact post-init marker, timeout termination and temporary-root cleanup. Full Release CTest: **175 passed, 0 failed, 1 skipped of 176 in 366.41 s**; the same-scale mixed-DPI test was conditionally skipped. Log: `build/07.2d-release-clean/09.83-stage09-full-ctest.log`. See [09.83 report](reports/09.83-appcontainer-graphics-timeout.md).

Backend-neutral Linux regression is available through local WSL Ubuntu 24.04. `cmake --build build/09.64-linux-release -j4` exited 0 and CTest passed **65/65 in 1.14 s**. This excludes the Windows-only AppContainer worker and does not establish macOS/mobile support; see the [09.83 report](reports/09.83-appcontainer-graphics-timeout.md).

## 09.82 — explicit BGFX readback mismatch diagnostic

The integration calls the trusted probe once for a correct fixed-pixel readback and once with a test-only intentionally incorrect expected channel. It asserts the second result is exactly `error` at `bgfx-readback-pixel-mismatch` and that the readback is not marked verified. An initialization/device-loss failure does not satisfy the negative test.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

Result: **1/1 passed in 26.05 s**, zero C# warnings. Full Windows x64 Release CTest passed **175/176**, 0 failures, 1 conditional same-scale mixed-DPI skip, in **376.08 s**. Full log: `build/07.2d-release-clean/09.82-stage09-full-ctest.log`.

## 09.81 — BGFX offscreen readback in AppContainer

The fixed trusted DLL creates a 2×2 BGFX D3D11 offscreen framebuffer, clears it to `0x5a5a5aff`, blits the attachment to a `BGFX_TEXTURE_READ_BACK` texture and calls `bgfx::read`. Completion is bounded to eight frame submissions; the test checks all 16 returned RGBA bytes and destroys both textures/framebuffer before renderer shutdown. It remains separate from Editor Scene/Game View.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

Result: **1/1 passed in 30.01 s**, zero C# warnings. Full Release CTest passed **175/176**, with one display-dependent skip and no failures, in **374.88 s**. See the [09.81 report](reports/09.81-bgfx-appcontainer-readback.md).

## 09.80 — D3D11 staging readback and worker cleanup

The trusted AppContainer graphics integration uploads a fixed 2×2 RGBA byte pattern to a default D3D11 texture, copies it into a CPU-readable staging texture, maps it, and asserts exact row-by-row equality while respecting `RowPitch`. The same test asserts SDL/BGFX completion, outside-file and loopback denial, and supervisor confirmation that its unique temporary worker root no longer exists.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

Result: **1/1 passed in 26.65 s**, zero C# warnings. Full Release CTest passed **175/176**, with one display-dependent skip and no failures, in **393.76 s**. This tests D3D11 staging transfer, not BGFX backbuffer/scene capture. See the [09.80 report](reports/09.80-appcontainer-readback-cleanup.md).

## 09.79 — trusted SDL/BGFX lifecycle inside AppContainer

`runtime.csharp_metadata_validator.integration` stages a bounded build-local probe DLL and loads it only inside the no-capability AppContainer worker. It creates a hidden SDL3 window, starts BGFX with `Direct3D11` and fallback disabled, submits one empty frame, shuts BGFX down, and destroys the window. The same run checks outside-file/loopback denial. Observed: `stage=complete`, renderer `Direct3D 11`. The C# worker remains under its existing 512 MiB Job Object limit and timeout.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^(runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration|editor\.bgfx\.backend\.default\.smoke)$"
```

Result: **3/3 passed in 32.48 s**. Full Release CTest passed **175/176**, with one display-dependent skip and no failures, in **374.60 s**. This does not exercise SDL input, visible UI, scene rendering/readback inside the sandbox, Editor startup, or untrusted native candidates. See [09.79 report](reports/09.79-sdl-bgfx-appcontainer-smoke.md).

## 09.78 — trusted D3D11 device creation in AppContainer

`runtime.csharp_metadata_validator.integration` now reports a hardware-only `D3D11CreateDevice` result from the isolated worker, and separately asserts outside-file denial, loopback denial and redirected profile environment. No WARP fallback is permitted. On the current Windows machine: device created, HRESULT `0x00000000`, feature level `0xB000` (11.0).

Focused command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --verbose --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

Result: **1/1 passed in 26.94 s**, zero C# warnings. This confirms only D3D11 device creation, not SDL/BGFX Editor startup, renderer output, or sandboxed native proposal execution. See [09.78 report](reports/09.78-d3d11-appcontainer-probe.md).

## 09.77 — boundary evidence for native candidate execution

The existing Windows checks establish only the current .NET worker boundary. `runtime.csharp_metadata_validator.integration` probes outside-file and loopback denial, temporary worker profile variables and timeout handling; `ai.csharp_game_test_suite.integration` proves the bounded worker's AppContainer/Job path for the supported C# game-test fixture; `editor.bgfx.backend.default.smoke` verifies the ordinary D3D11 Editor path outside a sandbox. These are separate tests and do not prove D3D11/BGFX inside AppContainer.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration|editor\.bgfx\.backend\.default\.smoke)$"
```

Result: **3/3 passed in 30.17 s**. No native optimization candidate was launched. A dedicated trusted graphics probe must precede any claim that native candidate execution is sandboxed. See [09.77](reports/09.77-native-execution-sandbox-assessment.md).

## 09.76 — MCP native proposal creation

`ai.codex_mcp_stdio.integration` discovers the new tool and creates a UTF-8 native proposal in an isolated temporary project. It checks generated version/header/hash/exact replacement byte count, unchanged source, C++ reader compatibility, stale expected hash, traversal and subsystem allowlist rejection, no-op/missing-source rejection, and duplicate-ID non-overwrite.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^ai\.codex_mcp_stdio\.integration$"
```

Result: **1/1 passed in 4.25 s**. The C# bridge is built offline by this integration using the repository-local .NET SDK; no network dependency was added. Full Windows Release CTest: **175 passed, 0 failed, 1 skipped of 176 in 368.26 s**. This checks inert draft generation only; no source is applied/built/run. See [09.76](reports/09.76-mcp-native-proposal-writer.md).

## 09.75 — read-only native proposal Editor review

`editor.ai_native_optimization_proposal_review.smoke` создаёт временный проект с UTF-8 native исходником и hash-bound proposal, открывает review UI, проверяет отображение точной базы и замены, отменяет preview и убеждается, что исходник остался byte-identical. `ai.native_optimization_proposal.integration` также проверяет, что project reader возвращает base source после совпадения SHA.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.native_optimization_proposal\.integration|editor\.ai_native_optimization_proposal_review\.smoke|editor\.ai_change_review\.smoke|editor\.ai_csharp_change_review\.smoke)$"
```

Профильный набор включает localization, native proposal parser/reader, новый Editor smoke, базовый Scene change review и регрессии C# proposal/sprite visibility; результат — **6/6 passed**. Полный Windows Release CTest: **175 passed, 0 failed, 1 skipped из 176 за 376.19 s**. WSL/Linux Release: **65/65 passed in 1.29 s**. Это тестирует предпросмотр/отмену, а не применение, candidate build или запуск native кода. Точный отчёт: [09.75](reports/09.75-native-proposal-diff-preview.md).

## 09.74 — native optimization proposal parser/reader

`ai.native_optimization_proposal.integration` проверяет сериализацию/разбор UTF-8, project-local read, точный Unicode source hash, отсутствие записи, stale-source refusal, safe-root/extension allowlist, invalid version/trailing data/UTF-8, no-op и размер. Команда:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.native_optimization_proposal\.integration|ai\.codex_code_change_file\.integration|ai\.codex_project_files\.integration|ai\.optimization_review\.unit|editor\.ai_optimization_pair\.integration)$"
```

Фокус: **5/5 passed**. Полный Windows Release: **174 passed, 0 failed, 1 skipped из 175 за 372.03 s**; WSL/Linux backend-neutral: **65/65 passed in 1.36 s**. Build/run candidate, C++ MCP draft creation и Editor diff UI тесты пока не существуют. См. [09.74 report](reports/09.74-native-optimization-proposal-format.md).

## 09.73 — baseline optimization-pair gates

Для оценки текущего acceptance/report слоя перед native candidate pipeline выполнено:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.optimization_review\.unit|editor\.ai_optimization_pair\.integration)$"
```

Результат: **2/2 passed**. Интеграция проверяет текущий bounded self-pair/report path и не является тестом настоящего улучшенного candidate. Точный предел и требования к будущим regression tests — [09.73 report](reports/09.73-native-candidate-safety-contract.md).

## 09.72 — WSL2 Linux Release portability run

Наличие WSL-профиля проверяется без установки: `wsl.exe --list --quiet`, затем `wsl.exe -d Ubuntu-24.04 -- bash -lc 'uname -a; cmake --version; c++ --version; ninja --version'`. Для текущей рабочей копии использован существующий `build/09.64-linux-release`:

```powershell
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cmake --build /mnt/c/Users/zheka/Desktop/gpt/AstroEngine/build/09.64-linux-release -j4'
wsl.exe -d Ubuntu-24.04 -- bash -lc 'ctest --test-dir /mnt/c/Users/zheka/Desktop/gpt/AstroEngine/build/09.64-linux-release -R "csharp_code_change|codex_code_change|csharp_code_workspace|csharp_build_manifest" --output-on-failure --parallel 1'
wsl.exe -d Ubuntu-24.04 -- bash -lc 'ctest --test-dir /mnt/c/Users/zheka/Desktop/gpt/AstroEngine/build/09.64-linux-release --output-on-failure --parallel 4 --output-log /mnt/c/Users/zheka/Desktop/gpt/AstroEngine/build/09.64-linux-release/09.72-wsl-full-ctest.log'
```

Результат: Release build exit 0; focused set **4/4**; full CTest **64/64**. Этот набор backend-neutral и не содержит Windows-only Editor/render smokes; WSL/Linux результат не является macOS проверкой. Подробности: [09.72 report](reports/09.72-linux-release-verification.md).

## 09.71 — подтверждение и receipt C# proposal

`editor.csharp_code_change_review.integration` проверяет no-write preview, подтверждение, хэши receipt/исходников, чтение проектного receipt, защиту существующего receipt от перезаписи, отказ по изменённому исходнику и недопустимому пути. `ai.codex_code_change_file.integration` проверяет строгий round-trip/reader/UTF-8 и отказ на повреждённые записи. Editor smoke `editor.ai_csharp_change_review.smoke` подтверждает через настоящую кнопку наличие receipt рядом с proposal. Команды и фактические результаты текущего запуска — в [отчёте 09.71](reports/09.71-csharp-application-receipts.md).

## 09.70 — source/build provenance для optimization pair

После Windows Release сборки, сконфигурированной при наличии Git и PowerShell 7, `astro_editor.exe.provenance.json` должен существовать рядом с executable и совпадать по hash с бинарником, `CMakeCache.txt` и, для Ninja, `build.ninja`. Команда `ctest --test-dir build/07.2d-release-clean --output-on-failure -R "^editor\.ai_optimization_pair\.integration$"` повторно запускает benchmark, проверяет report v2, оба embedded source snapshots и отказ при отсутствующем provenance и tampered report/snapshot; также подтверждает чтение старого report v1. `scripts/verify-optimization-pair.ps1 -ReportPath <report.json>` принимает v1 без provenance для старых отчётов и требует структуру/канонический digest для v2. Это не криптографическое подтверждение сборщика или AI approval. Полный результат текущего подэтапа — в [09.70 report](reports/09.70-optimization-build-provenance.md).

## 09.69 — ограниченные managed dependencies в C# Game Tester

`editor.csharp_build_manifest.unit` проверяет сериализацию и отказ на traversal/дубликаты. `runtime.csharp_project_build.integration` компилирует тестовый проект с настоящей отдельной DLL-ссылкой, проверяет sidecar в неизменяемом generation и хэш. `runtime.csharp_metadata_validator.integration` запускает эту зависимость через sandbox worker. `runtime.csharp_host.integration` покрывает обычную загрузку sample с рядом размещённой зависимостью; `ai.csharp_game_test_suite.integration` исполняет скрипт через Editor executor и проверяет stale-refusal при изменённой DLL, C# результат и неизменность источника/Scene. `assets.registry.integration` проверяет состояние build handoff. `editor.ai_game_tester.csharp_case_visual.smoke` прогоняет настоящие Preview/Compare UI и managed DLL sidecar в одноразовом тестовом проекте. Профильные проверки: **7/7**, Windows x64, MSVC Release, .NET SDK 10.0.404. Команды: `cmake --build build/07.2d-release-clean --target astro_csharp_build_manifest_tests astro_asset_registry_tests astro_csharp_runtime_integration_tests astro_csharp_game_test_runner_tests astro_editor --parallel 8`; `ctest --test-dir build/07.2d-release-clean --output-on-failure -R "runtime\.csharp_(host|project_build|metadata_validator)\.integration|editor\.csharp_build_manifest\.unit|ai\.csharp_game_test_suite\.integration|^assets\.registry\.integration$|^editor\.ai_game_tester\.csharp_case_visual\.smoke$"`. Полный Windows x64 Release CTest прошёл **173, 0 failed, 1 same-scale mixed-DPI skip из 174 за 410.56 s**. Лог: `build/07.2d-release-clean/09.69-stage09-full-ctest-retry.log`. Проверка не доказывает общую изоляцию вредоносного CLR кода и не покрывает POSIX/macOS/mobile.

## 09.68 — C# per-case visual preview

`ai.csharp_game_test_suite.integration` executes the real sample assembly in the isolated worker, verifies AppContainer/Job membership, expected Transform output, transient start/result state and source/Scene preservation. Position checks use a numeric tolerance rather than exact floating-point equality. `editor.ai_game_tester.csharp_case_visual.smoke` stages only the built-in sample into its unique temporary project, performs the real Preview/Compare UI path, requires an intentionally altered baseline to fail, checks evidence association and confirms the baseline remains byte-for-byte unchanged. `ai.game_test_suite_runner.integration`, `ai.game_test_evidence.integration` and `editor.localization.unit` cover provider association, evidence bounds and Russian UI labels. Focused Windows Release checks passed **5/5**. Full Release CTest results are in [09.68 report](reports/09.68-csharp-case-visual-state.md).

## 09.67 — Runtime Input per-case visual preview

`ai.game_test_suite_runner.integration` verifies that the input case retains its real two-frame action state (pressed then released), and that visual metrics serialize with `INPUT` case identity without serializing frame snapshots. The runner omits visual state above 128 frames or 32 actions per frame. `editor.ai_game_tester.input_case_visual.smoke` drives the real chart Preview/Compare path, rejects an intentionally altered temporary TGA baseline and checks that its bytes remain unchanged. `editor.localization.unit` covers the new Russian labels. Focused checks passed **4/4**. Full Windows x64 Release CTest passed **168, 0 failed, 1 skipped of 169 in 351.92 s**. The only skip was `editor.window_mixed_dpi.sdl.smoke`, since connected displays reported the same scale. Log: `build/07.2d-release-clean/09.67-stage09-final-ctest.log`.

## 09.66 — Physics2D per-case visual preview

`ai.game_test_suite_runner.integration` checks deterministic Physics2D cases retain the exact test body IDs, authored start positions, replayed final positions and collider extents, and verifies visual result recording accepts only cases with such state. Evidence v2 preserves Physics provider identity and pixel metrics without serializing the transient snapshot. `editor.ai_game_tester.physics_case_visual.smoke` drives the real Preview/Compare UI, rejects an intentionally altered temporary TGA baseline, saves the metrics, and confirms the baseline bytes remain unchanged. The new Russian UI labels are covered by `editor.localization.unit`. Focused Windows checks passed **4/4**. Full Windows Release CTest passed **167, 0 failed, 1 skipped of 168 in 336.12 s**; only the same-scale mixed-DPI smoke skipped. The first run exposed one missing Russian label; it was fixed and the rerun passed. Logs: `build/07.2d-release-clean/09.66-stage09-final-ctest.log` (initial localization failure), `build/07.2d-release-clean/09.66-stage09-final-ctest-retry.log` (final passing run).

## 09.65 — Campaign/Save per-case visual result recording

`ai.game_test_suite_runner.integration` attaches a passing comparison to Puzzle, Campaign and restored Save cases, verifies aggregate totals/evidence-v2 provider identity, and confirms Physics without a renderer-backed snapshot is rejected. `editor.ai_game_tester.case_visual.smoke`, `.campaign_case_visual.smoke`, and `.save_case_visual.smoke` each drive actual Preview/Compare UI, use an intentionally changed baseline in the isolated temp project, verify the expected failure and saved metrics, and confirm the baseline bytes remain unchanged. Focused Windows checks passed **4/4** (integration plus three UI smokes); Linux suite integration passed **1/1**; full Linux backend-neutral CTest passed **64/64 in 1.08 s**. Full Windows Release CTest passed **166, 0 failed, 1 skipped of 167 in 322.84 s**; only the equal-scale mixed-DPI test skipped. Logs: `build/07.2d-release-clean/09.65-stage09-final-ctest.log`, `build/09.64-linux-release/09.65-linux-final-ctest.log`.

## 09.62–09.64 — Puzzle/Campaign/Save case visual-state association and evidence

`ai.puzzle_campaign_game_test_runner.integration` checks that campaign visits retain their final bounded snapshot. `ai.game_test_suite_runner.integration` verifies Puzzle and final Campaign snapshots plus the exact restored Save/Load snapshot; Physics/input remain empty. `ai.game_test_evidence.integration` verifies Puzzle, Campaign, and Save visual metrics retain their provider identity in evidence v2. The Editor uses its existing Puzzle Preview/Compare controls for cases with a Puzzle snapshot. These integrations do not generate or modify project baselines. Intermediate campaign visits are not separate cases; dedicated Campaign/Save UI capture smokes have not been validated.

## 09.64 — Linux headless and integration regression

Configure the backend-neutral/test build in WSL Ubuntu with CMake/Ninja/GCC and keep SDL3/bgfx Editor targets disabled by the project's platform guards:

```bash
cmake -S . -B build/09.64-linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/09.64-linux-release --parallel 8
ctest --test-dir build/09.64-linux-release --output-on-failure --parallel 4 --output-log build/09.64-linux-release/09.64-linux-ctest.log
```

Linux build succeeded; CTest passed **64/64**. This verifies the active Linux-guarded core/runtime/AI test set; it does not verify macOS, mobile, or Windows Editor render paths. Some existing GCC `-Wmissing-field-initializers`/`-Wunused-parameter` warnings remain.

## 09.51 — полная Windows Release-проверка Stage 09

Команды выполнялись из Windows x64 Release tree `build/07.2d-release-clean` после обновления только generated CMake cache на установленный `git.exe`:

```powershell
cmake -S . -B build/07.2d-release-clean "-DGIT_EXECUTABLE=$((Get-Command git).Source)"
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cmake --build build/07.2d-release-clean --config Release --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2d-release-clean/09.51-stage09-full-ctest.log
```

Результат сборки: `ninja: no work to do` при финальной проверке. CTest: **163 passed, 0 failed, 1 skipped из 164 за 255.48 s**. `editor.window_mixed_dpi.sdl.smoke` штатно пропущен, потому что доступные дисплеи имеют одинаковый scale. Этот прогон проверяет текущий Windows host; он не доказывает live desktop MCP tool call, AI candidate optimization/application, per-case gameplay visual assertions, Stage 08 templates или другие платформы.

## 09.36 — bounded provider-log aggregation

`ai.game_test_suite_runner.integration` asserts that aggregate case diagnostics retain multiple Puzzle step/replay lines, Physics2D event summaries and Save/Load cleanup evidence. A 240-action fixture verifies the 4 KiB cap and visible truncation marker. Focused Release checks passed **4/4**; full CTest passed **161/162**, with the mixed-DPI test skipped and no failures (**168.61 s**). Log: `build/07.2d7-isolated/09.36-suite-provider-log-full-ctest.log`. This covers provider-produced report logs only, not a global Runtime Logger or arbitrary gameplay logging.

## 09.35 — Runtime input and Save/Load regression suite cases

The updated `ai.game_test_suite_runner.integration` now executes five provider kinds across Puzzle, campaign, Physics2D, Runtime input-map and isolated Puzzle Save/Load cases. It verifies input transitions, SaveStore round-trip, accurate `REPLAY_NOT_CHECKED` evidence for providers without double replay, case aggregation, ordinary-failure continuation and cancellation. Focused Release checks passed **4/4**; full CTest passed **161/162**, with the mixed-DPI test skipped and no failures (**169.21 s**). Log: `build/07.2d7-isolated/09.35-suite-input-save-full-ctest.log`. The input scenario still uses the trusted no-op game callback; this does not prove gameplay.

## 09.34 — Project-local regression suites

`ai.game_test_suite_runner.integration` проверяет строгий формат и чтение набора, запуск Puzzle/campaign/Physics2D, совпадение replay, aggregate evidence, сохранность пользовательских уровней/кампании/Scene, продолжение после ошибки и отмену. `editor.ai_game_tester.smoke` нажимает кнопку suite в редакторе и проверяет project-bound результат. Focused набор **4/4 passed**; полный Release CTest — **161/162 passed**, 0 failures, 1 mixed-DPI skip за **170.09 s**. Лог: `build/07.2d7-isolated/09.34-game-test-regression-full-ctest.log`. Эта функция объединяет существующие providers, но не исполняет произвольный gameplay/C#.

## 09.33 — Codex project-read credential screening

`ai.codex_project_files.integration` checks that requested UTF-8 files containing a credential-like assignment, PEM private-key marker, or selected provider token are denied; an obvious placeholder remains readable and the generic diagnostic does not echo rejected content. Focused Release test passed **1/1**. Full Release CTest passed **160/161**, zero failed in **170.67 s**; `editor.window_mixed_dpi.sdl.smoke` skipped because available displays had equal content scale. Log: `build/07.2d7-isolated/09.33-codex-secret-screen-full-ctest.log`. This heuristic is not exhaustive and can miss secrets or false-positive on ordinary text.

## 09.27 — Game View evidence capture

`ai.game_test_evidence.integration` validates the screenshot attachment kind/name, bounded BGRA8-to-TGA conversion, top-left row orientation for either source origin, and malformed/incomplete pixel buffers. The Editor Game View evidence smoke requests a real BGFX framebuffer readback, waits for completion, saves the image only through the explicit report action, and verifies the `game-view.tga` reference and artifact. The existing full-window evidence smoke remains separate. Focused Release checks passed **4/4**; full Windows x64 Release CTest passed **160/161** in **228.42 s**, with only `editor.window_mixed_dpi.sdl.smoke` skipped because no differently scaled display pair was available. Log: `build/07.2d7-isolated/09.27-game-view-evidence-full-ctest.log`. Screenshot attachment is not a gameplay assertion, visual golden comparison, or Runtime log capture.

## 09.28 — Runtime callback log capture

`ai.runtime_frame_test_runner.integration` runs the logger-aware fixed-step callback and verifies UTF-8 `Logger` messages, severity filtering, entry-count overflow, byte-budget overflow and explicit truncation reporting. `ai.game_test_evidence.integration` checks that Runtime report log lines are serialized with the versioned report. Focused Release checks passed **2/2**; the full Windows x64 Release CTest passed **160/161** in **230.82 s**, with only the mixed-DPI test skipped. Log: `build/07.2d7-isolated/09.28-runtime-test-log-capture-full-ctest.log`. The project-file Editor input scenario has no runtime callback, so it still does not collect gameplay logs.

## 09.22 — Runtime fixed-step input replay

The Windows x64 Release build used the repository's Visual Studio environment wrapper. `ai.runtime_frame_test_runner.integration`, `ai.game_test_evidence.integration` and `ai.game_test_runner.integration` passed **3/3**. The runtime input integration checks a host-configured `InputMapping` over three fixed steps: press, hold and release are delivered to the real `RuntimeSession` callback; the Scene copy changes while the authored Scene stays unchanged; action-state evidence, invalid digital/control samples and pre-start cancellation are checked. Full Release CTest passed **155/156** in 223.60 s; `editor.window_mixed_dpi.sdl.smoke` was skipped because no differently scaled display pair was available. Log: `build/07.2d7-isolated/09.22-stage09-full-ctest.log`. This backend test does not automate Editor Play/Game View or capture general runtime screenshots/logs.

## 09.23–09.24 — Runtime input-map scenarios in Editor

The v1 `.astro-runtime-input-test` parser/writer and fixed `Tests/AI` reader passed `ai.runtime_input_test_file.integration`; `runRuntimeInputTest` checks assertions and the `editor.ai_game_tester.smoke` verifies its project scenario/panel path. Focused Release CTest passed **5/5**; full Windows x64 Release CTest passed **156/157** in **222.99 s**, with only the expected mixed-DPI skip. `build/09.15-no-puzzle` also compiled `astro_ai_runtime_tester` with Puzzle and CTest disabled. Log: `build/07.2d7-isolated/09.24-stage09-full-ctest.log`. The project scenario callback is intentionally empty: this validates action mapping, not game scripts or gameplay.

## 09.25 — Editor screenshot report attachment

The Game Tester evidence smoke requests a real BGFX full-window screenshot, waits until its temporary TGA size stabilizes, attaches it to the report as `editor-window.tga` with a format/size/dimension check, and verifies both the report reference and image file before its isolated temporary project is removed. `ai.game_test_evidence.integration` validates accepted 1×1 TGA bytes and rejects unsupported compression and over-budget dimensions; `editor.localization.unit` checks new labels. Focused Release checks passed **3/3**. Full Windows x64 Release CTest passed **156/157** in **223.06 s**, with only `editor.window_mixed_dpi.sdl.smoke` skipped because no differently scaled display pair was available. Log: `build/07.2d7-isolated/09.26-stage09-full-ctest.log`. The button captures the entire Editor window, including visible panels; it does not crop Game View or collect general Runtime logs.

## 07.2ce — sRGB attachment and linear-light blend prototype

Windows x64 / MSVC Release / BGFX D3D11. Production shader GPU readback `runtime.render3d.color_contract.bgfx.smoke`: unlit texture **93**, lit texture **66**, unlit vertex **128**, lit vertex **66**, half-alpha sRGB-attachment blend **92**; 14,336 pixels matched each case at ±3. The screenshot is build-local at `build/07.2d-release-clean/samples/3d_prototype/color-contract.tga`. Focused color/Scene/Game/MASK/mip/cutoff group passed after adjusting the output-space classifiers; the six cutoff-transition profiles passed **6/6**, and the focused 36-test group had one intermittent Asset Browser synthetic drag-capture failure. The same model-preview smoke passed separately twice.

The first full Release CTest log is `build/07.2ce-full-ctest.log`; it recorded **109 passed, 1 skipped, 1 failed of 111 in 260.98 s**. `editor.asset_model_preview.smoke` failed once during serial CTest because synthetic mouse drags were not captured (`right-drag=0`, `middle-drag=0`, visible preview pixels 0); it passed in focused/isolated reruns. A second full suite invocation with `--repeat until-pass:3` passed **110 tests with 1 skip and 0 final failures in 318.11 s**; log `build/07.2ce-full-ctest-retry.log`. `editor.window_mixed_dpi.sdl.smoke` skipped because no suitable monitor pair exists. The first-run flake remains a known test stability issue. No macOS/POSIX or second GPU backend verification, and the planned exact Editor viewport crop-vs-attachment comparison is still outstanding.

The sample smoke uses a mutable sRGB BGRA8 render target and reads the composed backbuffer screenshot; it executes production fragment shader binaries but does not numerically compare a real Editor Scene/Game crop to the final ImGui composition. Logs from the failed discovery run are `build/07.2ce-color-contract-debug.log`; current full-suite evidence is `build/07.2ce-full-ctest.log`.

## 07.2cd — alpha blend and Scene/Game composition assessment

Before assessment, the Release build reported `ninja: no work to do`. Focused BGFX color-contract, Scene/Game render, MASK cutoff, mip/fallback and Scene View render-policy tests passed **14/14 in 39.48 s**. Full Release CTest was not rerun because this was documentation/source assessment only; latest complete result remains 07.2cc (**110 passed, 0 failed, 1 skipped of 111**). The mixed-DPI display-pair test was skipped. No test was added in 07.2cd. Logs: `build/07.2cd-prechange-build.log`, `build/07.2cd-prechange-focused-ctest.log`. The proposed 07.2ce numeric alpha/color and composition checks are specified in [the assessment](reports/07.2cd-alpha-blend-target-assessment.md).

## 07.2cc — BGFX color transfer

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`. Added `runtime.render3d.color_contract.bgfx.smoke`, which creates a build-local TGA screenshot from the production Scene View fragment shaders, samples four viewport interiors and checks RGB within ±3: unlit texture **93** (`sRGB 128 × linear 0.5`), lit texture **66** (same base color × 0.5 diffuse), unlit vertex color **128** (linear 55), lit vertex color **66** (linear 55 × 0.5 factor × 0.5 diffuse). Each viewport produced **14,336** matching pixels. Screenshot: `build/07.2d-release-clean/samples/3d_prototype/color-contract.tga`.

The CPU unit now also pins sRGB 128 × 0.5 to linear UNORM8 28. Focused color, texture, light, mask, alpha and all four sampler/mip regressions: **10/10 passed** in `build/07.2cc-focused-ctest.log`; the additional blend/mask/cutoff-transition subset passed **8/8** and all six cutoff-transition layouts passed **6/6**. Full CTest: **110 passed, 0 failed, 1 skipped of 111 in 178.19 s**; `editor.window_mixed_dpi.sdl.smoke` skipped because the host lacks a suitable display pair. Logs: `build/07.2cc-focused-build.log`, `build/07.2cc-focused-ctest.log`, `build/07.2cc-alpha-regression.log`, `build/07.2cc-transition-ctest.log`, `build/07.2cc-full-ctest.log`.

Known limit: the screenshot test exercises the production fragment shaders on a BGRA8 D3D11 target; it does not establish linear-light alpha blending, pixel-exact Editor offscreen-to-ImGui composition, or cross-backend output. Alpha/MASK/mipmap smoke classifiers verify visible coverage and layout behavior, not colorimetric blend correctness. Initial shell invocation without `VsDevCmd.bat` could not find MSVC standard headers; build succeeds in the Visual Studio x64 Developer environment.

## 07.2cb — material color-space contract assessment

Assessment-only, no executable behavior changed and no new test was added. Pre-change Windows x64/MSVC Release build reported `ninja: no work to do`. Focused existing color/lighting regressions passed **4/4**: `runtime.base_color_texture.unit`, `runtime.render3d.base_color_texture.bgfx.smoke`, `runtime.render3d.base_color_factor.bgfx.smoke`, `editor.runtime_bgfx_directional_light.smoke` (**13.60 s** total). Full CTest was not repeated; the latest complete 07.2ca baseline is **109 passed, 0 failed, 1 skipped of 110**. The current tests cover CPU transfer/mip preparation and coarse pixel presence, but do not assert GPU output for an sRGB mid-gray texture multiplied by a non-white linear factor across both lit and unlit paths, nor verify offscreen composition/output encoding. Assessment and proposed 07.2cc matrix: [report](reports/07.2cb-material-color-space-contract.md). Logs: `build/07.2cb-build.log`, `build/07.2cb-focused-ctest.log`.

## 07.2ca — Scene View lighting equivalence

`editor.runtime_bgfx_directional_light.smoke` запускает три одинаковые изолированные Editor scenes на BGFX/D3D11: красный направленный свет, legacy Scene View unlit shaders без света и Lambert shader с нулём источников. Приложение сохраняет top-down raw BGRA crop только из Scene View viewport; CMake сравнивает SHA-256 двух no-light captures. Ожидаемое значение: `486a34701d3ad1cf3216a5b134d3074455e6efccb3d2d5ccc00995692435cd92`. Освещённая сцена требует передний region > 0 red pixels и обратный region = 0. Focused Release результат: front **6 724**, back **0**, Game View **2 304**, raw SHA совпадает. См. [отчёт](reports/07.2ca-scene-view-lighting-equivalence.md).

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "editor\.runtime_bgfx_directional_light\.smoke"
```

## 07.2bz — Scene View directional diffuse

Windows x64/MSVC Release smoke `editor.runtime_bgfx_directional_light.smoke` authors a red `DirectionalLight3D` and a normal-bearing cube in the editor Scene plus the existing Runtime/Game View light fixture. The test places Game View in a separate right-side window so it cannot cover the Scene View crop. It captures one Editor frame and requires at least 16 pure-red pixels in each view rectangle; observed counts: Scene View **2,740**, Game View **2,304**. The nine lighting/Game View tests all passed in the full suite, including no-light Runtime Game View, fallback, project/source textures, MASK and all four glTF mip min-filters. Full Release CTest: **109/110 passed, 0 failed, 1 skipped**, 313.41 s; only `editor.window_mixed_dpi.sdl.smoke` was skipped because no suitable display pair was available. Scene View follows its original unlit program path when no enabled directional light exists, but there is no captured-image equality assertion against the pre-light shader and no isolated front/back normal pixel pair. Pixel counts are smoke thresholds for this Windows D3D11 fixture, not portable visual goldens. Report: [07.2bz](reports/07.2bz-scene-view-directional-diffuse.md).

## 07.2by — Runtime BGFX directional diffuse

Release acceptance adds `runtime.render3d.scene_packet.unit` checks for five-light stable EntityId ordering, hierarchical non-uniform-scale inverse-transpose normals, and singular/non-finite rejection. `editor.runtime_bgfx_directional_light.smoke` launches a disposable Editor/Game View fixture with a red directional light, captures the window image, and requires a minimum of visible red pixels. The regression filter reruns Runtime BGFX no-light Game View, unsupported-material fallback, project/source texture, MASK and all four mip min-filter smoke cases. These validate this Windows D3D11 path; the directional smoke does not compare exact color values, compare lit and opposite-facing pixels, or establish parity across drivers.

Final full Release CTest in this substage ran 110 tests: **109 passed, 0 failed, 1 skipped**. The mixed-DPI smoke was skipped because no suitable display pair was available. Focused lighting/Game View regressions passed 11/11. The directional-light smoke measures the Game View image rectangle and detected 2,304 red pixels in the captured 1100x720 image. Exact details and commands: [07.2by report](reports/07.2by-bgfx-directional-diffuse.md).

## 07.2bx BGFX directional-light visual slice assessment

Оценочный шаг, без изменения source/behavior; проверки реализации не запускались. Текущий Release baseline build актуален (`ninja: no work to do`). Ранее в 07.2bw полный Release CTest завершился **108 passed, 1 skipped из 109**. Для будущего shader этапа нужны: CPU unit test inverse-transpose normal matrix с rotation + non-uniform scale; shader/build smoke для обоих собственных shader programs; Editor Game View pixel test с no-light legacy output, lighting-facing и обратными поверхностями; regression исходных `OPAQUE`, `MASK`, текстурированных mip и fallback сценариев. Это baseline-план, тесты не созданы и визуальная функция ещё не реализована.

## 07.2bv Lighting assessment baseline

Это оценочный подэтап: code/API/Scene schema не менялись, поэтому новые тесты не запускались. Перед оценкой Release build был актуален (`ninja: no work to do`); последний полный CTest Stage 07.2bu: **108 passed, 1 skipped из 109 за 156,52 с**; mixed-DPI test skipped без пары подходящих дисплеев. Рекомендуемая acceptance suite для будущего directional-light contract: finite/range validation; transform direction under hierarchy/rotation and non-uniform scale; disabled/no-light behavior; stable entity ordering; v11 read without write migration; v12 round-trip and malformed/unknown component diagnostics; typed add/set/remove command and Undo/Redo; packet integration with fallback to unlit when no light exists. GPU pixel smoke отдельного следующего vertical slice должен проверять переднюю/обратную нормаль и сохранение старых unlit scenes.

## 07.2bu Runtime BGFX MASK Game View

`editor.runtime_bgfx_game_view_mask.smoke` запускает Play с source glTF MASK material, alpha cutoff 0.5 и checker PNG, где чередующиеся 2×2 texels полностью прозрачны. Smoke требует два Runtime BGFX mesh submissions, два textured submissions, два texture cache entries, mip cache entry, отсутствие Editor fallback и **64–400** видимых cyan source pixels в Game View crop; observed **83** (OPAQUE 9985/9987 checker baseline 512). Project red control — 4050 pixels. Проверяются mipmodes 9984–9987 и opaque positive/fallback в том же focused наборе: **7/7 passed**. Full Windows x64/MSVC Release/D3D11 CTest: **108 passed, 1 skipped из 109 за 156,52 с**; смешанный DPI smoke skipped без двух подходящих дисплеев. Лог: `build/07.2bu-full-ctest.log`. Цифры pixel thresholds привязаны к текущему smoke/host и не являются GPU-independent goldens.

# 07.2bs Runtime BGFX opaque mip texture

## 07.2bt Runtime BGFX mip min-filter comparison

`editor.runtime_bgfx_game_view_mipmap.9984.smoke` … `.9987.smoke` запускают Play Game View на checker glTF texture и проверяют transfer выбранного filter enum в BGFX adapter, mip texture cache и видимые source/project color pixels. Windows x64 Release/D3D11 наблюдалось: 9984=256, 9985=512, 9986=256, 9987=512 source pixels и 4050 project pixels. Это границы для текущего тестового устройства, не универсальные визуальные эталоны. Все четыре focused smoke прошли. Первый полный CTest: **106 passed, 1 failed, 1 skipped из 108**; затем `editor.asset_model_preview.smoke` прошёл 10/10 повторов, а повторный полный CTest — **107 passed, 1 skipped из 108 за 171,24 с**. Первый отказ не воспроизвёлся, причина не установлена и код не менялся. Mixed-DPI skipped без двух подходящих дисплеев. Логи: `build/07.2bt-full-ctest.log` и `build/07.2bt-diagnosis-full-ctest.log`.

`editor.runtime_bgfx_game_view_texture.smoke` сохраняет предыдущую project-material текстуру и добавляет source glTF opaque base-color texture с `LINEAR_MIPMAP_LINEAR`. Smoke проверяет 2 adapter submissions, 2 texture cache entries, ровно 1 entry с mip chain, не менее 64 красных и 64 голубых Game View pixels. `runtime.base_color_texture.unit` покрывает четыре filter-selection mappings; `runtime.render3d.base_color_texture.bgfx.smoke` сохраняет предыдущую no-mip positive path. Полный Windows Release CTest **103 passed, 1 skipped из 104 за 166,40 с**; mixed-DPI test skipped из-за отсутствия пары дисплеев. `build/07.2bs-full-ctest.log` содержит полный лог. Per-level BGFX API не возвращает upload status; визуально сравнивается один mip mode, а не четыре отдельные sampler goldens.

# 07.2br Runtime BGFX mip assessment

Assessment-only. Release baseline build был актуален (`ninja: no work to do`). Выбранный CTest набор — **7/7 passed**: `runtime.base_color_texture.unit`, `runtime.render3d.base_color_texture.bgfx.smoke`, `editor.runtime_bgfx_game_view_texture.smoke`, два базовых Editor MASK mip smoke и два частичных alpha/cutoff mip smoke. Full suite не повторяли, так как production code не менялся. Следующая implementation acceptance suite должна проверять mip-chain offsets/dimensions/byte budget, upload всех уровней в BGFX, отсутствие cache entry после частичного upload failure, фактическое minification каждого из четырёх mip modes, предыдущие no-mip project/source texture paths и fallback для alpha/PBR/UV неподдерживаемых материалов.

# 07.2bq Runtime BGFX external glTF base-color texture

`editor.runtime_bgfx_game_view_texture.smoke` запускает Play copy с двумя видимыми meshes: один использует зарегистрированный project MaterialAsset, второй — локальную внешнюю картинку из glTF source material без override. Smoke требует Runtime BGFX adapter selection, 2 submissions, 2 textured submissions/cache entries и как минимум 64 красных и 64 голубых пикселя в Game View; снимок и полный лог лежат в `build/07.2d-release-clean/tests/runtime-bgfx-game-view-texture/` и `build/07.2bq-full-ctest.log`. `runtime.scene.render3d.integration` проверяет путь, SHA и sampler metadata render packet; отдельный fallback smoke защищает предыдущий путь Editor renderer.

Поддерживается только opaque, UV0, identity transform, nearest/linear non-mip, nearest/linear magnification, repeat/mirror/clamp. Source image должен быть local external file и проходить canonical containment внутри `Assets`. Не поддерживаются embedded/data URI, UV1/transforms, mipmaps, alpha и прочие PBR maps; при отказе используется весь Editor renderer. Windows x64 MSVC Release: focused **5/5**; полный CTest **103 passed, 1 skipped из 104 за 141,61 с**. Пропуск: mixed-DPI тесту не хватило пары подходящих дисплеев.

# 07.2bp Runtime BGFX Game View base-color texture

`editor.runtime_bgfx_game_view_texture.smoke` запускает Editor Play с тестовой Scene, проектным MaterialAsset и зарегистрированной PNG base-color image. Проверяет adapter selection, один mesh submission, один textured submission/cache entry и минимум 64 пикселя цвета texture в прямоугольнике Game View скриншота (текущий результат — **4050**). Screenshot сохраняется как build-local TGA; PNG review copy есть в `docs/reports/07.2bp-runtime-bgfx-textured-game-view.png`. Положительный opaque без texture path и fallback на текущий Editor renderer остаются отдельными smoke.

Поддержанный поднабор — opaque project base-color binding, UV0 и UV0-геометрия, identity UV transform, nearest/linear non-mip minification, nearest/linear magnification и repeat/mirrored/clamp wrap. Source glTF image без project override, mip фильтры, UV1/transform, другие PBR maps и alpha mask/blend ожидаемо отклоняются adapter и рендерятся текущим Editor path.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "editor\\.runtime_bgfx_game_view_texture\\.smoke|editor\\.runtime_bgfx_game_view(_fallback)?\\.smoke|runtime\\.render3d\\.(material|base_color_texture|scene_packet)\\.bgfx\\.smoke"
```

Windows x64 MSVC Release result: **7/7 passed**. Latest full Release CTest: **103 passed, 1 skipped out of 104**; `editor.window_mixed_dpi.sdl.smoke` skipped because no suitable monitor pair was present. BGFX Game View view ordering is covered visually because the smoke asserts non-background base-color pixels after ImGui composites the render target.

# 07.2bo Runtime BGFX Game View fallback

`editor.runtime_bgfx_game_view_fallback.smoke` запускает Editor на тестовой Scene с registered glTF/project texture material и начинает Play. Он проверяет `runtimeBgfxGameViewAdapter=0`, `runtimeBgfxGameViewSubmissions=0` и ненулевое `runtimeBgfxGameViewFallbackTexturedMeshes`, то есть adapter не принял неподдерживаемый packet, а существующий Editor renderer продолжил текстурный draw. Положительный opaque adapter path отдельно проверяется тестом `editor.runtime_bgfx_game_view.smoke`.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "editor\\.runtime_bgfx_game_view(_fallback)?\\.smoke"
```

Текущий Windows x64 MSVC Release прогон: **2/2 passed**. Screenshot fallback отдельно не является pixel golden; проверяются фактические renderer submission counters.

## 07.2bn Runtime BGFX в Editor Play Game View

`editor.runtime_bgfx_game_view.smoke` доступен только когда target `astro_runtime_bgfx_scene3d` включён. Он запускает отдельную authoring Scene с Camera3D и PrimitiveRenderer, стартует RuntimeSession, затем требует `runtimeBgfxGameViewAdapter=1`, ровно 1 submission/cache entry и сохранённый полноэкранный TGA. Это проверяет передачу runtime-копии через настоящий `SceneViewTarget` Game View; screenshot — диагностический, не golden image. Недопустимые packet’ы используют legacy Editor renderer. Focused Release CTest: **7/7 passed за 15,47 с**; full Release CTest: **101 passed, 1 skipped из 102 за 132,86 с**; пропущенный тест — mixed-DPI smoke без подходящей пары дисплеев.

## 07.2bm RuntimeSession → BGFX Play smoke

`runtime.render3d.scene_packet.bgfx.smoke` запускает оконный D3D11 host и `RuntimeSession` с копией тестовой Scene. На каждом кадре выполняется fixed tick и новая сборка render packet из runtime Scene. CTest проверяет два item без diagnostics, две GPU submissions/cache entries, активную Play-сессию, runtime Scene-копию, ненулевые fixed steps, неизменность исходного Transform и сохранённый TGA. Это sample integration smoke, не Editor/Game View и не golden-image тест. Focused Release CTest: **1/1 passed** за 0,95 с; full Release CTest: **100 passed, 1 skipped из 101 за 124,02 с**; mixed-DPI test пропущен, так как система не предоставляет пару подходящих дисплеев.

## 07.2bl Optional Runtime BGFX packet consumer

`runtime.render3d.scene_packet.bgfx.smoke` запускает Windows x64 BGFX D3D11, собирает packet для сцены с активной камерой и двумя MeshRenderer children, затем проверяет screenshot, `2` items, `0` diagnostics, `2` submissions и `2` cache entries. CTest требует файл `build/<preset>/samples/3d_prototype/runtime-scene-packet.tga`; это scene smoke screenshot, не golden-image pixel equality. `runtime.render3d.camera_mesh.unit` покрывает детерминированный MeshData content hash, используемый GPU cache key. Full Release CTest: **100 passed, 1 skipped из 101 за 126,36 с**.

## 07.2bk Backend-neutral Scene render packet

`runtime.render3d.scene_packet.unit` проверяет активную камеру, иерархическое положение/поворот/scale, стабильный component/entity identity, shared геометрию одинаковых примитивов, отсутствие камеры с отказом и mesh resolver missing/failure/empty diagnostics. `runtime.scene.render3d.integration` сохраняет и загружает Unicode Scene fixture, открывает отдельный AssetRegistry и проверяет Camera3D, PrimitiveRenderer, MeshRenderer callback, material override precedence и missing material diagnostics. Editor regression `editor.scene_camera_pose.unit` проверяет, что Editor и packet используют общий helper. Ни один тест не загружает geometry на GPU; BGFX Scene/Game View smokes отдельно остаются Editor/sample path.

## 07.2bj Runtime 3D readiness assessment

Это архитектурная оценка без нового runnable feature. Проверены существующие `scene.file.integration`, `runtime.render3d.scene.bgfx.smoke`, `runtime.render3d.material.bgfx.smoke` и `editor.primitive_material.smoke`: все четыре прошли в Windows Release. Эти тесты не доказывают standalone Play: BGFX sample fixture покрывает один `MeshRenderer`, Editor smoke использует Editor-owned renderer, а `engine/runtime` не имеет 3D scene submission API. Для следующей реализации сначала нужны unit-тесты render-item builder (component resolution, parent transforms, invalid hierarchy/camera/material), integration round-trip serialized Scene → render items и затем BGFX runtime pixel smoke.

## 07.2bi Материал примитива в Scene и Game View

`editor.primitive_material.smoke` требует для одного видимого `PrimitiveRenderer` с зарегистрированным project material не менее 128 пикселей уникального жёлтого оттенка внутри Scene View, минимум один material draw submission в Scene View и минимум один такой submission в Game View. Второй viewport должен подтвердить путь активной Camera3D. Уникальный оттенок не совпадает с красным/зелёным/синим 2D fixture-маркерами. Скриншот full-editor TGA: `build/<preset>/tests/editor-primitive-material/primitive-material-gameview.tga`; сохранённый PNG: `docs/reports/07.2bi-primitive-material-game-view.png`. Threshold не является точным pixel golden.

## 07.2bh Материал примитива в Scene View

Историческая версия `editor.primitive_material.smoke` использовала красный pixel threshold, который мог совпасть с красным 2D smoke marker. С 07.2bi она проверяет уникальный жёлтый цвет и отдельно считает material submission примитива в Scene View и Game View. Старые сырые результаты описаны в [07.2bh report](reports/07.2bh-visible-primitive-material.md); текущий критерий — в разделе 07.2bi выше.

## 07.2bg Материал для встроенных примитивов

`scene.command.integration` проверяет dry-run, assign, зарезервированный AssetId, Undo и Redo. `scene.file.integration` проверяет round-trip PrimitiveRenderer v2 и migration Scene v10 → v11; load не переписывает legacy файл. `editor.localization.unit` требует русский перевод новых Inspector labels. `editor.smoke` назначает зарегистрированный временный project material скрытому primitive через команду, проверяет Undo/Redo и наличие material-панели/списка в Inspector. Этот smoke проверяет авторинг и подключение панели, не pixel output отдельного видимого materialized primitive. Release сборка MSVC должна запускаться из Developer Command Prompt для доступности стандартных C++ заголовков.

## 07.2bf Параметры PrimitiveRenderer в Inspector

`scene.command.integration` проверяет, что `entity.set_primitive_renderer` изменяет Cube/visible на Sphere/hidden; Undo возвращает исходные поля, Redo повторяет изменение, ComponentId сохраняется. `editor.localization.unit` проверяет русские подписи панели. `editor.smoke` рисует PrimitiveRenderer контролы на тестовой скрытой сущности, не меняя основную выбранную MeshRenderer-сущность; проверяются тип формы и видимость, а отдельный command smoke покрывает Undo/Redo. Combo и Checkbox не нажимаются автоматизированным вводом.

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_scene_tests astro_scene_command_tests astro_scene_file_tests astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^(scene\.unit|scene\.command\.integration|scene\.file\.integration|editor\.localization\.unit|editor\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Windows x64 Release, MSVC 14.44, BGFX D3D11: сборка прошла; focused CTest **5/5 passed** за 3,51 с; полный CTest **96 passed, 1 skipped из 97** за 132,46 с. Единственный пропуск — `editor.window_mixed_dpi.sdl.smoke`, потому что текущая система не обнаружила подходящей пары дисплеев с разными scale. Рендер pixel golden и другие backend этим шагом не проверялись. [Отчёт](reports/07.2bf-primitive-inspector-authoring.md).

## 07.2bd — примитивы в 3D-сцене

Windows 11 x64, MSVC 14.44, Release tree `build/07.2d-release-clean`, BGFX D3D11. Сборка из обычного PowerShell сначала остановилась, потому что переменные среды MSVC не содержали стандартные include paths; повтор из окружения `VsDevCmd.bat -arch=x64` собрал все цели. `ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^(scene\\.unit|scene\\.file\\.integration|runtime\\.render3d\\.camera_mesh\\.unit|editor\\.smoke)$"` — **4/4 passed за 7,45 с**. Unit-тесты проверяют четыре mesh factory, индексы и конечность vertex attributes; Scene integration проверяет stable ID, kind и round-trip v10, существующие v1/v7/v8 migration checks продолжают проходить. Полный прогон `ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure`: **95/97 passed**, `editor.asset_model_preview.smoke` failed с `scene-view-hover=0` и right/middle drag flags 0; `editor.window_mixed_dpi.sdl.smoke` skipped штатным кодом 77, так как проверка не обнаружила подходящую конфигурацию дисплеев. Это то же известное событие-путь failure, наблюдавшееся до текущего изменения; отдельный визуальный smoke/golden для новых примитивов не добавлен. [Отчёт](reports/07.2bd-scene-primitives.md).

## 07.2bc — выбор пути проекта

Проверено в Windows x64 Release, MSVC 2022, SDL3 3.5.0 с включённым dialog subsystem. Сборка целевого Editor: `cmake --build build/07.2bc-project-browser --config Release --target astro_editor astro_editor_localization_tests astro_editor_project_path_tests -j 8` — успешно. Regression: `ctest --test-dir build/07.2bc-project-browser -C Release --parallel 1 --output-on-failure -R "^(editor\\.localization\\.unit|editor\\.project_path\\.unit|editor\\.smoke)$"` — **3/3 passed**. Unit-тест проверяет UTF-8 имя, соединение с родительским каталогом и отказ от `.`/`..`/разделителей. File dialog `.astro` и folder dialog вручную открывались и отменялись; реальное создание через native picker не выполнялось. Полный CTest, POSIX/macOS и DPI варианты не проверены. [Отчёт](reports/07.2bc-project-path-browse.md).

## 07.2bb — захват drag в Scene View

Существующий `editor.asset_model_preview.smoke` вместе с Project preview проверяет Rendered Scene View. Тест подаёт SDL right/middle press внутри Scene viewport, перемещает удерживаемый drag за viewport и требует изменения yaw/focus при внешнем курсоре, затем проверяет release. Отдельно нажимает правую и среднюю кнопки снаружи и перемещает их внутрь; smoke требует, чтобы эти события действительно пришли в GUI и камера не изменилась. Окно теста 864×608, UI scale 1,25; renderer BGFX D3D11. Synthetic input проходит обычный SDL/ImGui event path, но не является OS-level/physical mouse.

Release verbose target: **1/1 passed за 3,13 с** (`build/07.2bb-scene-view-drag-smoke.log`). Вывод содержит `sceneViewRightDrag=1`, `sceneViewMiddleDrag=1`, `sceneViewOutsidePressIgnored=1`, `sceneViewDragReleased=1`. Focused regression (localization, layout/camera policy и editor smokes) — **5/5 за 6,24 с** (`build/07.2bb-focused-ctest.log`); полный набор — **96/96 за 129,49 с** (`build/07.2bb-full-ctest.log`). Release build прошёл с предупреждением MSVC C4530 и тремя существующими C4189 в C# metadata diagnostics locals. Это не visual golden и не проверка физической мыши. Команды и платформенные ограничения: [отчёт](reports/07.2bb-scene-view-drag-capture.md).

## 07.2ba — захват drag в Project model preview

`editor.asset_model_preview.smoke` начинает правый и средний drag у границы изображения, перемещает курсор за image rect пока кнопка down и проверяет, что GUI handlers продолжают менять yaw/focus при `!previewHovered`. После каждого release test убеждается, что capture снят. Затем отдельно нажимает обе кнопки снаружи viewport, перемещает курсор внутрь с удержанием и требует, чтобы yaw/focus не изменились. Критерии: `sdlRightDrag=1`, `sdlMiddleDrag=1`, `outsidePressIgnored=1`, `dragReleased=1`, `viewportFullyVisible=1`; screenshot crop — не менее 32 model pixels, измерено 2 234.

Verbose target run: **1/1 за 3,02 с**, лог `build/07.2ba-preview-drag-capture-smoke.log`. Focused Release regression — **5/5 за 9,39 с** (`build/07.2ba-focused-ctest.log`); полный CTest — **96/96 за 129,06 с** (`build/07.2ba-full-ctest.log`). Release build прошёл с существующими предупреждениями C4530 и тремя C4189 C# diagnostics locals. SDL события синтетические; это не физическое устройство и не `SendInput`. Проверка относится только к Project preview, не к Scene View.

## 07.2az — SDL-события мыши Project preview

`editor.asset_model_preview.smoke` после компактного resize подаёт по кадрам SDL mouse motion, right-button down/motion/up, затем middle-button down/motion/up в SDL window ID редактора. Штатная очередь передаёт события в `ImGui_ImplSDL3_ProcessEvent`; активный GUI handler должен изменить camera yaw и затем focus. Smoke проверяет, что обе кнопки освобождены, фазы закончились, экранный preview остаётся полностью видимым, а screenshot crop содержит не менее 32 модельных пикселей. Результат: `windowLogical=864x608`, `sdlRightDrag=1`, `sdlMiddleDrag=1`, `viewportFullyVisible=1`, 2 313 видимых пикселей. Это не physical input, OS-level `SendInput` или визуальный golden.

Подробный запуск:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --verbose --output-log build/07.2az-input-smoke.log -R "^editor\.asset_model_preview\.smoke$"
```

Target smoke прошёл **1/1 за 3,15 с**. Focused regression **5/5 за 9,22 с** (`build/07.2az-focused-ctest.log`); полный Release CTest **96/96 за 128,57 с** (`build/07.2az-full-ctest.log`). Release build прошёл; присутствуют прежние предупреждения MSVC C4530 и три C4189 C# diagnostics locals.

## 07.2ay — Project model preview после resize

`editor.asset_model_preview.smoke` запускает Editor на Windows D3D11, меняет окно на 1280×800, затем оставляет его в компактном размере 864×608. На каждом успешном кадре тест сверяет ImGui image rect model preview с clip rect Project panel; smoke завершается ошибкой, если viewport не виден целиком. Screenshot crop требует не менее 32 пикселей модели; в проверенном запуске — 2 202. Фактически выведено `windowLogical=864x608`, `viewportFullyVisible=1`, `displayScale=1.25`. Проверка геометрии видимости не является visual golden и не проверяет физический right/middle mouse input.

Release build:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake --build build/07.2d-release-clean --config Release --parallel 8'
```

Focused regression **5/5 за 9,44 с** (`build/07.2ay-focused-ctest.log`); подробный preview вывод сохранён в `build/07.2ay-preview-verbose.log`. Полный Release CTest **96/96 за 129,11 с** (`build/07.2ay-full-ctest.log`). Build выдал предупреждения C4530 и три C4189 (неиспользуемые локальные C# diagnostics); ошибок компиляции/линковки нет.

## 07.2ax — manual Project preview review

Before review: Windows Release build reported `ninja: no work to do`; focused editor, asset browser, model preview and localization CTest passed **4/4 in 9.15 s** (`build/07.2ax-baseline-ctest.log`). The UI review used a copy in ignored `build/07.2ax-manual-project`; importer registration helper and modified glTF were also build-local. It showed two separated primitives and accepted real wheel zoom input. No source/user project assets were changed. Orbit/pan were not exercised with OS right/middle mouse events because the available UI automation supports only left drag. Aspect/color observations are qualitative and are not visual goldens. Post-review build was up to date; focused CTest **4/4 in 8.65 s**, full Release CTest **96/96 in 122.80 s**. See [report](reports/07.2ax-manual-model-preview-review.md).

## 07.2aw — orbit/pan/zoom и модель с несколькими primitives

`editor.asset_model_preview.smoke` подготавливает отдельный временный проект, в тестовой копии glTF добавляет вторую primitive и требует геометрическую сводку 1 mesh / 2 primitives / 6 vertices / 6 indices, два BGFX submissions, применённый Frame All и отсутствие mesh diagnostics. Затем те же `SceneViewTarget` методы, подключённые к GUI, получают тестовые orbit/pan/zoom delta values. Smoke проверяет изменение yaw, фокуса и расстояния камеры. После рендера screenshot crop должен содержать не менее 32 foreground pixels; измерено 2 202. Это проверяет wiring камеры и несколько submissions на Windows D3D11, но не ввод физической мыши и не visual golden.

Focused:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --verbose --output-log build/07.2aw-focused-ctest.log -R "^(editor\.asset_model_preview\.smoke|editor\.asset_browser\.smoke|editor\.smoke|editor\.scene_view3d\.benchmark\.smoke|editor\.localization\.unit)$"
```

Полная регрессия:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2aw-full-ctest.log
```

Release сборка прошла. Windows x64 / MSVC 2022 / BGFX D3D11 focused CTest: **5/5 за 16,76 с**; полный CTest: **96/96 за 123,28 с**. Сборочная команда и ограничения в [отчёте 07.2aw](reports/07.2aw-model-preview-controls.md). Существуют compiler warnings C4530 и C4189.

## 07.2av — 3D preview модели в Project

Preview smoke запускает Editor с зарегистрированной glTF fixture во временном проекте. Он подтверждает состав геометрии (1 mesh/primitive, 3 vertices/indices), выделенный BGFX target (не менее 1 mesh submission), успешный Frame All, отсутствие per-mesh diagnostics и как минимум 32 видимых пикселя модели в crop реального screenshot. Crop извлекается из screenshot TGA по координатам ImGui viewport; размер окна и пользовательский project не меняются. Это проверяет визуально ненулевой framebuffer на текущем Windows D3D11 backend, но не заменяет visual goldens на GPU/OS matrix и не имитирует мышь.

Focused:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2av-focused-ctest.log -R "^(editor\.asset_model_preview\.smoke|editor\.asset_browser\.smoke|editor\.smoke|editor\.scene_view3d\.benchmark\.smoke|editor\.localization\.unit)$"
```

Полный Release regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2av-full-ctest.log
```

Windows x64 Release focused: **5/5 за 17,49 с**; полный CTest: **96/96 за 123,80 с**. Verbose model-preview smoke зафиксировал **2 178 видимых пикселей** в screenshot viewport crop, 1 mesh draw submission, Frame All и 0 mesh diagnostics. Сборка в MSVC 2022 Developer environment успешна; остались предупреждения компилятора C4530 и C4189, не останавливающие сборку. Точные команды и compile environment указаны в [отчёте 07.2av](reports/07.2av-project-model-viewport.md). Не протестированы ручное вращение/панорамирование/zoom, другие backends, другие OS и пределы 128 primitives/64 MiB на стресс-наборе.

## 07.2au — предпросмотр зарегистрированных ресурсов

До изменений полный Windows x64 Release baseline: **95/95 за 122,40 с** (`build/07.2au-prechange-ctest.log`). После реализации сборка `astro_editor` выполнена в VS 2022 x64 Developer environment; focused прогон `editor.localization.unit`, `editor.asset_browser.model.unit`, `editor.smoke`, `editor.asset_browser.smoke`, `editor.asset_model_preview.smoke` прошёл **5/5 за 10,47 с** (`build/07.2au-focused-ctest.log`). Model smoke выбирает зарегистрированную glTF модель во временном проекте и проверяет ожидаемую сводку 1 mesh, 1 primitive, 3 vertices, 3 indices. Image smoke подтверждает миниатюру через WIC/BGFX. Ни исходные пользовательские ресурсы, ни Scene не изменяются. Итоговый полный Release CTest прошёл **96/96 за 131,11 с** (`build/07.2au-full-ctest.log`).

Полный Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2au-full-ctest.log
```

Платформенное покрытие — Windows x64, MSVC 2022, BGFX D3D11. Непроверенными остаются ручное взаимодействие мышью, другие backend/OS и визуальный 3D viewport для модели.

## 07.2at — read-only Asset Browser

Unit тест создаёт отдельный временный проект, регистрирует image/model/material/script и проверяет объединение по ID, стабильный порядок, фильтр типа, поиск по decimal AssetId, отсутствие результата и UTF-8 кириллические source paths. Временные копии ограничены каталогом `AstroEngine-AssetBrowser-*` в системном temp. Editor smoke импортирует тестовые изображения только во временный проект, устанавливает поисковый запрос, проверяет один результат, выполняет selection action harness-ом и проверяет Project card. Ни один project fixture или пользовательский source не изменяется.

Focused Release:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2at-focused-ctest.log -R "^(editor\.asset_browser\.model\.unit|editor\.asset_browser\.smoke|editor\.localization\.unit|editor\.smoke)$"
```

Результат: **4/4 за 6,32 с**. Полный Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2at-full-ctest.log
```

Результат: **95/95 за 122,06 с**. Перед изменениями Release baseline: **93/93 за 128,05 с** (`build/07.2at-prechange-ctest.log`). Проверены Windows x64/MSVC 2022/BGFX D3D11. Не проверялись 100k-entry стресс-профиль, графические backends кроме D3D11, реальные mouse/keyboard interaction и синхронизация внешнего Asset index.

## 07.2as — переход к зарегистрированному ресурсу

Проверяется, что зарегистрированный material AssetId из диагностики Game View показывает действие выбора, а Project подтверждает выбранный ID, kind и registry-relative source path. Для unresolved model сохраняется Entity-навигация без asset-ссылки. Предусловия для действия — совпадение project root и повторное разрешение ID через текущий AssetRegistry; smoke запускается на Windows x64/D3D11 и имитирует UI-действие harness-ом.

Focused Release CTest (6 тестов):

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2as-focused-ctest.log -R "^(editor\.localization\.unit|editor\.smoke|editor\.game_view_camera_no_active\.smoke|editor\.game_view_camera_invalid\.smoke|editor\.game_view_mesh_diagnostic_entity\.smoke|editor\.game_view_registered_asset_diagnostic\.smoke)$"
```

Результат: **6/6, 15,54 с**. Полный Release регресс:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2as-full-ctest.log
```

Результат: **93/93, 127,16 с**. До изменений полный baseline был **92/92, 115,40 с** (`build/07.2as-prechange-ctest.log`). Это smoke навигации, не физического mouse input, полного Asset Browser или тест других графических backend.

## 07.2ar — переход от Game View diagnostics к MeshRenderer

Критерии: snapshot содержит per-entry message и только достоверный related EntityId; Diagnostics выбирает связанную сущность через общий selection, раскрывает родителя и прокручивает строку; отсутствующий объект и глобальная ошибка не дают ложный link; mesh error не останавливает корректные draw submissions. Проверки:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2ar-focused-ctest-final.log -R "^(editor\.localization\.unit|editor\.smoke|editor\.game_view_camera_no_active\.smoke|editor\.game_view_camera_invalid\.smoke|editor\.game_view_mesh_diagnostic_entity\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2ar-full-ctest.log
```

Baseline до изменений: Release build `ninja: no work to do`, полный CTest **91/91 за 112,62 с**. После изменений build прошёл (MSVC сообщил существующие C4530/C4189 warnings), focused — **5/5 за 13,00 с**, окончательный полный CTest — **92/92 за 115,27 с**. Логи baseline/focused/full: `build/07.2ar-prechange-ctest.log`, `build/07.2ar-focused-ctest-final.log`, `build/07.2ar-full-ctest.log`. Smoke покрывает nested unresolved model AssetId через временный Editor project и тестовый вызов link handler; это не физический mouse click, не файл-открытие ассета и не проверка других платформ/render backends. Подробности: [отчёт 07.2ar](reports/07.2ar-game-view-mesh-diagnostic-navigation.md).

## 07.2aq — Game View diagnostics в Console и переход к Camera3D

Критерии: общий Diagnostics показывает Game View renderer snapshot; invalid active camera предлагает выбрать связанную сущность; отсутствие active camera предлагает имеющиеся Camera3D; выбор раскрывает предков и делает строку выбранной видимой в Hierarchy; команда не активирует candidate и не меняет Scene; прежний обычный Game View 3D smoke проходит. Фокусированный набор:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R '^(editor\.localization\.unit|editor\.smoke|editor\.game_view_camera_no_active\.smoke|editor\.game_view_camera_invalid\.smoke)$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2aq-full-ctest-repeat.log
```

Windows 11 x64 / MSVC 14.44 / CMake 4.4.4 / Ninja 1.13.2: Release build прошёл; focused набор **4/4 за 9,31 с**; повторный полный CTest **91/91 за 119,77 с**. Первый полный запуск прошёл 90/91: `editor.window_mixed_dpi.sdl.smoke` не обновил ожидаемый SDL display/UI scale при переносе между дисплеями. Изолированный повтор прошёл **1/1**, после чего повторный полный набор прошёл **91/91**. Логи: `build/07.2aq-full-ctest.log` (первый прогон с временным сбоем) и `build/07.2aq-full-ctest-repeat.log` (успешный итог). Smoke запускает одноразовый проект и проверяет Console UI/selection path; это не автоматизация реального мышиного клика и не GUI-проверка на других платформах. Полный отчёт: [07.2aq](reports/07.2aq-game-view-diagnostics-console-navigation.md).

## 07.2ap — диагностики активной Camera3D в Game View

Критерии: сообщение 3D target видно в Game View как overlay; отсутствующая и невалидная активная Camera3D дают ожидаемые русские причины; 3D submissions пропускаются, camera-driven остаётся false, 2D Game View продолжает рисоваться; обычный active-camera smoke сохраняет 3D draw. Команды:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R '^(editor\.localization\.unit|editor\.smoke|editor\.game_view_camera_no_active\.smoke|editor\.game_view_camera_invalid\.smoke)$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2ap-full-ctest.log
```

На Windows 11 x64/MSVC 14.44/CMake 4.4.4/Ninja 1.13.2 focused набор прошёл **4/4 за 10,06 с**, полный Release CTest — **91/91 за 115,74 с**. Лог: `build/07.2ap-full-ctest.log`. Smoke использует отдельный временный fixture project; пользовательские сцены и assets не изменяются. Полный отчёт: [07.2ap](reports/07.2ap-game-view-diagnostics.md).

## 07.2ao — активная Camera3D в Game View

Критерии: родительские и дочерние Transform влияют на позицию и локальные оси камеры; FOV/near/far преобразуются в render camera, view/projection валидны; неактивная/отсутствующая камера и вырожденная иерархия отклоняются; Editor smoke выполняет реальный BGFX 3D mesh draw в Game View и сохраняет предыдущую Scene View проверку. Полная Release команда:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure --output-log build/07.2ao-full-ctest.log
```

Unit и focused набор после реализации прошли **6/6 за 3,92 с**. Полный Windows 11 x64/MSVC Release CTest прошёл **89/89 за 116,02 с**; лог сохранён в игнорируемом `build/07.2ao-full-ctest.log`. BGFX визуальный путь и smoke проверены на текущей Windows x64/D3D11 машине; тест не означает runtime/Play интеграцию или междрайверное pixel parity.

## 07.2an — активная Camera3D и Inspector

Критерии: только одна активная Camera3D; typed add/remove/lens/selection commands валидируют предусловия и сохраняют стабильный ComponentId и прежнюю активную камеру при Undo/Redo; Scene v9 round-trip сохраняет lens и active; Scene v8 Camera3D v1 мигрирует как inactive и обновляется только явным save; Editor smoke действительно рисует lens и active controls. Проверено командами:

```powershell
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R '^(scene\.unit|scene\.command\.integration|scene\.file\.integration|editor\.localization\.unit|editor\.smoke)$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Windows 11 x64, MSVC 14.44, CMake 4.4.4, Ninja 1.13.2: focused suite прошёл **5/5 за 7,09 с**, полный Release CTest — **88/88 за 117,40 с**. Сборка Release после последней правки прошла; полный лог тестов сохранён в `build/07.2an-full-ctest.log`. Эти проверки не подтверждают вывод изображения активной Camera3D в Game View; детали и точные команды — в [отчёте](reports/07.2an-active-camera-inspector.md).

## 07.2am — Scene Camera3D и Scene v8

Критерии: round-trip сохраняет Camera3D значения и stable ComponentId; invalid FOV/clip ranges отклоняются без изменения предыдущего значения; Scene v7 читается без автоматически созданной камеры; явное сохранение выдаёт v8. `scene.file.integration` прошёл **1/1**. На Windows 11 x64/MSVC 14.44 CMake 4.4.4/Ninja 1.13.2 выполнена чистая Release сборка **490/490 actions** с локализованным prefix:

```powershell
cmake -S . -B build/07.2d-release-clean '-DASTRO_MSVC_SHOWINCLUDES_PREFIX=Примечание: включение файла:'
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake --build build\07.2d-release-clean --clean-first --config Release --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -V -R '^(scene\.unit|scene\.file\.integration|editor\.window_mixed_dpi\.sdl\.smoke)$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Focused tests прошли **3/3 за 6,05 с**, полный CTest — **88/88 за 114,98 с**. Ninja теперь считывает include dependencies из русскоязычного `/showIncludes`; проверено 8 зависимостей для `SceneTests.cpp.obj`, включая `Scene.hpp`. Первый полный запуск до чистой пересборки падал в старых зависимых бинарниках; после отслеживания причины и clean build focused повтор и полный регресс прошли. Подробности и ограничения в [отчёте](reports/07.2am-scene-camera-component.md).

## 07.2al — переход окна между displays с разным DPI

В Windows x64 Release текущая сборка `build/07.2d-release-clean` содержит `editor.window_mixed_dpi.sdl.smoke`. Он использует реальные SDL display content scale и SDL окно Editor; на этой машине тест выбрал дисплеи `1@1.25` и `2@1.0`, переместил окно туда и обратно и сверил window/UI scale.

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -V -R '^editor\.window_mixed_dpi\.sdl\.smoke$'
ctest --test-dir build/07.2d-release-clean -C Release --repeat until-fail:3 --output-on-failure -V -R '^editor\.window_mixed_dpi\.sdl\.smoke$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Сборка Release выполнена командой из Visual Studio x64 Developer environment:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake --build build\07.2d-release-clean --config Release --parallel 8'
```

Результаты: Release сборка актуальна (`ninja: no work to do`); профильные unit/window проверки **4/4**; mixed-DPI smoke ранее повторён **3/3 за 9,86 с**; полный CTest после свежей проверки Settings повторно прошёл **88/88 за 113,63 с**. При переносе `1@1.25 → 2@1.0` SDL event mask равнялся 0, но per-frame polling изменил ImGui scale до 1.0. Обратно пришли display и scale события (mask 3), ImGui scale восстановился в 1.25. Smoke возвращает skip-код 77, если подключённые SDL дисплеи не имеют разных scale. Эти проверки не заменяют полный прогон при другом системном scale. В Settings активный дисплей 1 имел недоступные Scale/resolution/orientation; выбор дисплея 2 предлагал включить его как дополнительный. Выбор возвращён к 1, параметры не менялись; Custom scaling не применялся, 100% не подтверждён. Логи: `build/07.2al-release-build.log`, `build/07.2al-mixed-dpi-repeat.log`, `build/07.2al-final-ctest-mixed-dpi.log`, `build/07.2al-resume-baseline-focused-ctest.log`, `build/07.2al-resume-final-ctest-mixed-dpi.log`.

## 07.2ak — compact visual smoke и SDL геометрия окна

Release build: `cmake --build build/07.2d-release-clean --config Release --parallel 8` из Visual Studio x64 Developer environment — успешно. Профильные проверки на Windows x64/MSVC, SDL 3.5, BGFX D3D11 при фактическом `displayScale=1.25`:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -V -R '^(editor\.workspace_layout_policy\.unit|editor\.window_geometry\.sdl\.smoke|editor\.scene_view_mask_mips\.cutoff_transition\.compact\.(near|far)\.smoke)$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Profile: **4/4 passed за 9,92 с**; полный Release CTest: **87/87 за 108,06 с**. Compact near/far сообщили `windowLogical=900x650`, `pixelDensity=1`, `displayScale=1.25`, `uiScale=1.25`, `workspaceMode=compact`; оба достигли 3D пространственных alpha-проверок и прошли. SDL geometry smoke сообщил `windowLogical=1080x720`, `workArea=1080x1860`, `displayScale=1.25`, `windowGeometryEvent=passed`. Изображения скриншота compact smoke на 900×650 имели 0 красных, 0 синих и 171 blend-green пиксель: визуальный осмотр показал 3D геометрию поверх части 2D слоя. Поэтому generic marker assertion оставлен для `editor.smoke`, а compact 3D alpha-ramp использует собственные проверки белой mesh-площади, base color, MASK coverage и пространственного чередования. 2D composition дополнительно проверяется `runtime.scene.render2d.integration`.

Windows Scale после прогона не удалось проверить/вернуть штатным dropdown: Settings открывал страницу Custom scaling, где поле было пустым. Глобальное custom значение не задавалось. Значит полный тест при 100% остаётся непроверенным; приведённые результаты действуют при 125%. Логи: `build/07.2ak-release-build.log`, `build/07.2ak-focused-ctest.log`, `build/07.2ak-final-ctest-125dpi.log`.

## 07.2aj — адаптивная раскладка Editor

Unit `editor.workspace_layout_policy.unit` проверяет wide/compact dock-фракции, ограничение окна по work area и минимальные границы. Windows Release (`build/07.2d-release-clean`): сборка через Visual Studio Developer environment прошла. Focused tests до финальной настройки компактных фракций: при 100% unit + `editor.smoke` **2/2**; при 125% `editor.smoke` **1/1**, вывод `windowLogical=1080x720`, `workArea=1080x1860`, `workspaceMode=wide`, `displayScale=1.25`, `uiScale=1.25`. Финальный полный прогон включал текущие исходники.

Полный `ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure` на 125%: **84/86 passed, 103.89 s**. Два падения: `editor.scene_view_mask_mips.cutoff_transition.compact.near.smoke`, `editor.scene_view_mask_mips.cutoff_transition.compact.far.smoke`; оба вывели `Scene/Game visual regression failed: screenshot lacks sprite colors`. Оба теста отдельно повторены с тем же результатом; причина не локализована, success не заявляется. Финальный лог: `build/07.2aj-final-ctest-125dpi.log`; полный предыдущий лог: `build/07.2aj-full-ctest-125dpi.log`. Focused logs: `build/07.2aj-focused-ctest-100dpi.log`, `build/07.2aj-editor-smoke-125dpi.log`, `build/07.2aj-compact-ctest-125dpi.log`; build log: `build/07.2aj-release-build.log`.

Follow-up [07.2ak](#072ak-compact-visual-smoke-и-sdl-геометрия-окна) показал, что в компактном окне красно-синие 2D маркеры закрываются 3D геометрией и общий assertion не подходит для этих двух alpha cases. После уточнения criteria оба compact smoke прошли, а новый SDL display-change geometry smoke тоже прошёл. Итоговый полный тест: **87/87** при 125%; 100%-ный полный прогон всё ещё не выполнен.

В ходе ручной проверки live окно перемещено между видимыми дисплеями через Windows shortcut. Это была визуальная проверка, она не подтверждает автоматическим assert фактическую конечную позицию окна или новую SDL scale. В Windows Settings после 125%-ного прогона поле `Scale` показывало пустое значение и открывало страницу `Custom scaling`; менять глобальный custom scale не стали. Восстановление 100% не подтверждено. Повторить полный Release CTest при подтверждённых 100%; отдельно расследовать compact screenshot failures на 125%.

## 07.2ai — DPI-масштабирование Editor UI

Unit `editor.ui_scale_policy.unit` проверяет применение шкал 1.0/1.25/1.5, повторный вызов без накопления, восстановление базового style, fallback некорректного scale и clamp верхней границы. `editor.smoke` дополнительно сверяет настоящий SDL window display scale с `FontScaleMain` и scaled `WindowPadding`, выводя обе метрики. На текущем Windows 11 x64:

- Release сборка MSVC 14.44 успешна; лог `build/07.2ai-build.log`.
- На 100% focused unit + Editor smoke: **2/2**, `displayScale=1`, `uiScale=1`, font=1, paddingX=8.
- На реальных Windows 125% focused unit + Editor smoke: **2/2**, Win32 HWND DPI=120 и output `displayScale=1.25`, `uiScale=1.25`, font=1.25, paddingX=10.
- Живое окно было запущено на 100%; смена основного дисплея на 125% и возврат на 100% обновили его без перезапуска. HWND DPI: 96→120→96. Второй активный дисплей оставался 100%.
- После возврата к 100% полный Release CTest прошёл **85/85 за 109,00 с**; полный лог: `build/07.2ai-final-ctest-100dpi.log`.

Системный scale временно изменялся с подтверждением пользователя и восстановлен. Компоновка живого окна просмотрена при обоих значениях; на 125% в узкой логической рабочей области могут обрезаться фиксированные панели редактора. Scale ниже 1 ограничен политикой fallback/clamp до 1.0; адаптивный layout, 150%/200%, macOS и POSIX не проверены. Следующая оценка должна рассмотреть компоновку при узкой рабочей области и реальный перенос окна между мониторами с разными scale. См. [D168](DECISIONS.md#d168--масштабировать-editor-ui-от-sdl-display-scale-072ai) и [отчёт](reports/07.2ai-editor-dpi-scaling.md).

## 07.2ah — оценка DPI-масштабирования Editor UI

Read-only проверка исходников: `editor/main.cpp` загружает системный шрифт 16 px и не устанавливает `io.ConfigDpiScaleFonts` или `io.ConfigDpiScaleViewports`. Локальный `imgui_impl_sdl3.cpp` строит список ImGui мониторов с `SDL_GetDisplayContentScale`; Dear ImGui header указывает, что `ConfigDpiScaleFonts` выключен по умолчанию и сам по себе не масштабирует style spacing/padding. Поэтому при подтверждённом `displayScale=1.25` нет доказательства, что Editor UI fonts/layout уже адаптированы. Screenshot/визуальная оценка при 125% в этом подэтапе не выполнялась; системный scale не изменялся.

Проверка среды Windows 11 x64/MSVC Release (`build/07.2d-release-clean`):

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build\07.2d-release-clean --config Release --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Сборка сообщила `ninja: no work to do`; CTest прошёл **84/84 за 90,72 с**. Это baseline/regression run; новых тестов или production-кода данный assessment не добавлял. Следующее изменение должно включить visual smoke при 100% и 125%, проверить font и style scaling, и отдельно контролировать display-scale event/monitor transition без постоянной смены настроек дисплея. См. [D167](DECISIONS.md#d167--не-смешивать-dpi-масштабирование-imgui-и-framebuffer-координаты-072ah) и [отчёт](reports/07.2ah-editor-imgui-dpi-scaling-assessment.md).

## 07.2ag — диагностика Windows DPI metrics SDL

Проверка 125% различает `SDL_GetWindowDisplayScale` (масштаб content/UI) и `SDL_GetWindowPixelDensity` (ratio window-pixels/window-size). Живой HWND тестового процесса имел awareness `PerMonitorV2` и DPI120. Smoke лог при системных 125% показал `displayScale=1.25`, `pixelDensity=1.0` во всех шести near/far профилях; `windowLogical` и `windowPixels` равны. Следовательно, SDL получил scale 1.25, а отдельного HiDPI pixel ratio у этого Win32 окна нет. Release сборка прошла; focused tests — **6/6 за 17,80 с**. Полный CTest при 125% прошёл **83/84 за 95,24 с**, один `runtime.render3d.base_color_texture.bgfx.smoke` завершился временным Windows error 5 при публикации временного asset cache/index, затем отдельный повтор прошёл **1/1 за 0,87 с**. Полный CTest после восстановления дисплеев на 100% прошёл **84/84 за 94,67 с**. Подробности: [D166](DECISIONS.md#d166--разделять-sdl-display-scale-и-pixel-density-072ag) и [отчёт](reports/07.2ag-sdl-windows-dpi-metrics.md).

## 07.2af — проверка на реальном Windows DPI

По явному разрешению пользователя оба дисплея временно выставлялись на 125%; Windows logical bounds изменились с 1080×1920/2560×1440 на 864×1536/2048×1152. Smoke прошли **6/6 за 17,94 с**. Последующая диагностика 07.2ag показала HWND PerMonitorV2/DPI120 и `SDL_GetWindowDisplayScale=1.25`; `pixelDensity=1.0` — отдельная величина и не означает, что масштаб Windows не распознан. Оба дисплея восстановлены на 100%. См. [D165](DECISIONS.md#d165--временное-изменение-масштаба-только-для-проверки-072af), [D166](DECISIONS.md#d166--разделять-sdl-display-scale-и-pixel-density-072ag) и [отчёт](reports/07.2af-active-windows-dpi-assessment.md).

## 07.2ae — пространственные MASK smoke при разных размерах окна

Шесть serial smoke проверяют cutoff alpha-рампу на near/far UV-scale в трех окнах: default 1100×720, compact 900×650 и крупном 1440×900 с запросом SDL high-pixel-density. Команды:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.cutoff_transition\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Проверка нормализует occupancy каждого вертикального bin по количеству sampled pixels, требует не менее двух mask-rich и двух blend-rich bins и минимум три перехода между ними. Порядок первого класса не фиксируется: far-scale корректно может начинаться с MASK. Результат текущей Windows x64/MSVC Release конфигурации: focused **6/6**, полный CTest **84/84 за 90,51 с**. В логах доступны `windowLogical`, `windowPixels`, `pixelDensity` и `highPixelDensityRequested`. Текущая машина сообщила density 1.0 и размеры пикселей равные логическим, включая high-density request: физический DPI >1 не проверен. Это count-based smoke текущего D3D11 адаптера, а не golden image, точный LOD check или покрытие других GPU/backend. См. [D163](DECISIONS.md#d163--пространственные-mask-smoke-при-разных-размерах-окна-072ae) и [отчёт](reports/07.2ae-window-density-spatial-smoke.md).

### 07.2ad — пространственная проверка MASK alpha-рампы

`editor.scene_view_mask_mips.cutoff_transition.{near,far}.smoke` по-прежнему проверяют ramp alpha 112–143 при MASK/cutoff 0,5, Repeat и `LinearMipmapLinear`. В этих двух smoke камера получает дополнительный wheel zoom +5 после Frame All, только чтобы увеличить проекцию тестового меша. Normalized Scene View crop делится на 64 равные вертикальные колонки, классификаторы считают magenta MASK и cyan blend-through. Mask-rich: >=120 magenta и >=2× cyan; blend-rich: >=100 cyan и >=2× magenta. Требуются первый выраженный участок blend-rich, минимум две колонки каждого класса и минимум три смены доминирующего результата; смешанные/нейтральные колонки допустимы. Это ловит пространственное смещение/потерю перехода, сохраняя допуск для rasterization.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused tests passed **2/2 in 6.03 s**; полный CTest прошёл **80/80 за 79,71 с**. Два существующих transition tests усилены, CTest count не изменился. Baseline до правок был **80/80 за 79,24 с**. Логи: `build/07.2ad-focused-build.log`, `build/07.2ad-focused-ctest.log`, `build/07.2ad-final-ctest.log`. Команды:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.cutoff_transition\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Наблюдаемые Scene View totals: near **1152 MASK / 1037 blend**; far **1212 / 899**. Dominant band order: B→M→B→M в обоих случаях. Test-only увеличение камеры меняет общую композицию относительно других smoke; только cutoff-transition path использует его. 64-bin counts остаются приблизительной spatial assertion на данном Windows D3D11 окне, не pixel-perfect oracle, точный LOD test или гарантия для других размеров окна/драйверов/backend.

### 07.2ac — локальная alpha-рампа вокруг MASK cutoff

`editor.scene_view_mask_mips.cutoff_transition.{near,far}.smoke` создаёт disposable 64×64 RGBA PNG с горизонтальной гладкой alpha-рампой от byte 112 до 143 включительно. Текстура визуализируется как MASK с cutoff 0,5, Repeat и `LinearMipmapLinear` при UV-scale 2/4. Каждый тест требует одну mipmapped MASK подачу, 100–650 magenta MASK пикселей и не менее 32 blend-through пикселей. Наблюдалось: near **351 MASK / 297 blend**, far **378 / 249**; оба smoke прошли.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: Release-сборка успешна; сфокусированные smoke прошли **2/2 за 5,95 с**; полный CTest прошёл **80/80 за 79,46 с**. До изменений: no-op Release build; полный CTest **78/78 за 73,17 с**. Логи: `build/07.2ac-focused-build.log`, `build/07.2ac-focused-ctest.log`, `build/07.2ac-final-ctest.log`. Команды:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.cutoff_transition\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Это широкие проверки пикселей текущего Windows D3D11 адаптера. Они не сохраняют golden image, не измеряют аппаратный mip LOD и не устанавливают междрайверную/backend переносимость. Исходная ramp PNG создаётся только во временном smoke-проекте.

### 07.2ab — смешанные alpha-полосы MASK cutoff

`editor.scene_view_mask_mips.mixed_boundary.{near,far}.smoke` записывает временную 64×64 RGBA PNG с четырьмя вертикальными полосами alpha 127, 128, 129 и 127. Сцена использует MASK/cutoff 0,5, Repeat, `LinearMipmapLinear` и UV-scale 2/4. Каждый запуск требует mipmapped MASK подачи, 100–650 magenta MASK пикселей и не менее 32 blend-through пикселей. Наблюдалось: near = **358 MASK / 303 blend**, far = **378 / 252**; тесты 2/2 прошли.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: полная сборка успешна; сфокусированные D3D11 smoke прошли **2/2 за 5,94 с**; полный CTest прошёл **78/78 за 73,35 с**. Baseline перед изменениями — no-op Release build и **76/76 за 67,61 с**. Логи: `build/07.2ab-focused-build.log`, `build/07.2ab-focused-ctest.log`, `build/07.2ab-final-ctest.log`. Команды из x64 Developer Prompt:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.mixed_boundary\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Это широкий пиксельный smoke текущего Windows D3D11 адаптера, не golden-image тест и не измерение точного LOD; он не устанавливает корректность на других драйверах/backend. Alpha 127/255 ниже cutoff 0,5, а 128/255 и 129/255 — выше него. Сгенерированный PNG хранится только в disposable smoke-проекте.

### 07.2aa — MASK cutoff-edge UNORM8 mip smoke

`editor.scene_view_mask_mips.boundary.{below,first-pass,above}.{near,far}.smoke` create a disposable 64×64 PNG with constant RGBA alpha byte 127, 128 or 129. The Editor applies MASK/cutoff 0.5 with Repeat sampling and `LinearMipmapLinear` at UV scales 2 and 4. Each run asserts a mipmapped MASK submission. The below case requires fewer than 8 magenta pixels and at least 32 blend-through pixels; first-pass and above require at least 32 magenta pixels. Observed both scales: 127 yielded **0 mask / 550 blend pixels**; 128 and 129 each yielded **702 mask pixels**. An 8-bit UNORM channel cannot encode exact 0.5; byte 128 is 128/255 and is the first representable passing value.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused D3D11 smokes passed **6/6 in 17.48 s**; full CTest passed **76/76 in 67.72 s**. Baseline was **70/70 in 50.36 s**. Logs: `build/07.2aa-prechange-ctest.log`, `build/07.2aa-focused-build.log`, `build/07.2aa-focused-ctest.log`, `build/07.2aa-final-ctest.log`. Commands from VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.boundary\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

These tests cover the current Windows D3D11 adapter and a constant alpha texture at two minification scales. They do not validate an arbitrary pattern, exact 0.5 alpha encoding, other GPU drivers, backends or platforms.

### 07.2z — partial-alpha MASK cutoff minification sweep

`editor.scene_view_mask_mips.partial.cutoff25.near/far.smoke` and `editor.scene_view_mask_mips.partial.cutoff75.near/far.smoke` render the same disposable 64×64 horizontal partial-alpha PNG as 07.2y, with MASK cutoffs 0.25 / 0.75 and UV scales 2 / 4. They use Repeat and `LinearMipmapLinear`; each requires one mipmapped MASK submission, 100–650 visible magenta pixels in the normalized Scene View crop, and at least 32 pixels from the underlying translucent mesh. Observed near/far mask/blend counts: cutoff 0.25 = **486/174**, **486/123**; cutoff 0.75 = **182/396**, **162/421**.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused cases passed **4/4 in 11.65 s**; full CTest passed **70/70 in 50.90 s**. Baseline before changes: **68/68 in 44.48 s**. Logs: `build/07.2z-prechange-build.log`, `build/07.2z-prechange-ctest.log`, `build/07.2z-focused-build.log`, `build/07.2z-focused-ctest.log`, `build/07.2z-final-build.log`, `build/07.2z-final-ctest.log`. Commands from VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.partial\.cutoff'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

These are broad screenshot assertions for one D3D11 configuration. They do not measure exact selected LOD, test all alpha patterns, or assert visual parity on other drivers/backends. The 0.5 partial-alpha cases remain as a regression from 07.2y.

### 07.2y — partial-alpha MASK minification smoke

`editor.scene_view_mask_mips.partial.near/far.smoke` launch the Windows Editor with a disposable copy of the render fixture. The Editor generates a 64×64 magenta PNG with a horizontal 8-bit alpha ramp (0…255), registers it in that temporary project, and uses MASK/cutoff 0.5, Repeat and `LinearMipmapLinear` at UV scales 2 and 4. Each smoke requires a mipmapped MASK submission, 100–650 magenta pixels in the normalized Scene View crop, and at least 32 visible underlying BLEND pixels. The observed counts were near **351 mask / 297 blend**, far **331 mask / 286 blend**. The CMake smoke wrapper removes only its unique temporary project after the Editor exits.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused D3D11 smokes passed **2/2 in 6.00 s**; full CTest passed **68/68 in 44.62 s**. Baseline was **66/66 in 38.81 s**. Build/test logs: `build/07.2y-prechange-build.log`, `build/07.2y-prechange-ctest.log`, `build/07.2y-focused-build.log`, `build/07.2y-focused-ctest.log`, `build/07.2y-final-ctest.log`. Commands from VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R '^editor\.scene_view_mask_mips\.partial\.'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

The screenshot pixel checks are broad and local to this adapter/device. They do not query the selected hardware LOD, validate every texture pattern/cutoff, or establish other GPU-driver and backend behavior. The unit sweep in 07.2x covers additional CPU combinations.

### 07.2x — fractional MASK alpha and cutoffs

`runtime.base_color_texture.unit` now includes alpha-step and horizontal alpha-ramp images with partially transparent 8-bit values. It tests cutoffs 0.25, 0.50 and 0.75 at 64×64 and odd 31×17 dimensions. For every mip, the measured coverage is compared with an independent threshold enumeration for the nearest reachable coverage; the input bytes must remain unchanged. Binary split/checker/hole coverage cases remain in the same unit test. This is CPU-side selection validation; existing D3D11 visual smokes do not cover all partial-alpha/cutoff combinations.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused test `runtime.base_color_texture.unit` passed **1/1 in 0.98 s**; full CTest passed **66/66 in 39.27 s**. Direct fixture metrics: `build/07.2x-unit-metrics.log`. Baseline CTest was **66/66 in 38.27 s**. Build and test logs: `build/07.2x-prechange-build.log`, `build/07.2x-prechange-ctest.log`, `build/07.2x-focused-build.log`, `build/07.2x-focused-ctest.log`, `build/07.2x-final-ctest.log`. Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R '^runtime\.base_color_texture\.unit$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

The tested partial-alpha mips chose the nearest attainable result. Very small mips still cannot express arbitrary coverage ratios; these tests do not validate GPU LOD selection, pixel output for every cutoff, or other backends.

### 07.2w — MASK mip coverage accuracy

`runtime.base_color_texture.unit` generates unmodified-source MASK and raw mip chains for split, checker and center-hole alpha patterns at 64×64 and odd 31×17 dimensions. For every level after mip 0, it measures cutoff coverage and compares it to an independent enumeration of the nearest achievable result under 8-bit alpha quantization. The fixture also asserts source pixels remain byte-identical. It checks the CPU preparation policy; GPU LOD selection and visual output are covered only by the existing bounded Windows D3D11 smoke fixtures from earlier MASK substeps.

Windows 11 x64/MSVC Release, `build/07.2d-release-clean`: focused CTest passed **1/1 in 0.43 s**; full CTest passed **66/66 in 39.38 s**. The direct unit report showed the former 31×17 checker mip 3×2 now at 3/6 (50%) vs target 50.2846%, the nearest attainable result. Worst absolute target delta across all fixtures is 0.5 at unrepresentable tiny levels. Build and test logs: `build/07.2w-focused-build.log`, `build/07.2w-focused-ctest.log`, `build/07.2w-final-ctest.log`; detailed level metrics are available by running `build/07.2d-release-clean/tests/astro_base_color_texture_tests.exe`. Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R '^runtime\.base_color_texture\.unit$'
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

### 07.2v — MASK alpha pattern smoke
### 07.2v — MASK alpha pattern smoke

Retain `editor.scene_view_mask_mips.near/far.smoke` as split-pattern regression. `editor.scene_view_mask_mips.checker.smoke` uses 16×16 opaque/transparent checker blocks at UV U scale 2; `editor.scene_view_mask_mips.hole.smoke` uses a 32×32 transparent center surrounded by opaque texels at U scale 4. All are generated PNGs registered in disposable Editor smoke projects; the material uses MASK/cutoff 0.5 and mipmapped filtering. Require a MASK mip submission and partial magenta coverage in the cropped Scene View plus visible blend pixels beneath discarded texels. The initial 4×4 checker at scale 4 collapsed to a uniform alpha mip and failed coverage; choosing coarser blocks and lower scale keeps partial coverage representable.

Final Windows 11 x64/MSVC Release build succeeded; focused mip tests passed **4/4 in 11.28 s**, and full CTest passed **66/66 in 37.95 s**. Baseline before this substage: build reported no work and full CTest passed **64/64 in 34.53 s**. Logs: `build/07.2v-prechange-build.log`, `build/07.2v-prechange-ctest.log`, `build/07.2v-pattern-build.log`, `build/07.2v-pattern-focused-ctest.log`, `build/07.2v-final-ctest.log`. Commands:

```powershell
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -V -R '^editor\.scene_view_mask_mips\.'
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

### 07.2u — MASK alpha mip smoke

`editor.scene_view_mask_mips.near/far.smoke` launch the disposable Editor D3D11 project with a generated 64×64 RGBA PNG: magenta RGB is constant and alpha is 255 on the left half, 0 on the right. The project material uses MASK/cutoff 0.5, Repeat wrapping, trilinear mip filtering and UV U scales 2 and 4. Tests require the actual MASK material to submit a texture containing mips, 100–650 magenta pixels in the normalized Scene View crop, and retain the existing underlying blend visibility check. Final verbose metrics were scale 2: **297 magenta / 296 blend**, scale 4: **270 magenta / 343 blend**. Both runs recorded one mipmapped MASK texture submission. This checks two minification settings on the current D3D11 path; it does not read exact hardware LOD, prove arbitrary image alpha patterns, or compare other GPU drivers/platforms.

Final Windows x64/MSVC Release build succeeded. The focused mip tests passed **2/2 in 5.80 s**; full CTest passed **64/64 in 32.32 s**. Baseline before this substage: build reported `ninja: no work to do` and CTest passed **62/62 in 27.13 s**. Logs: `build/07.2u-prechange-build.log`, `build/07.2u-prechange-ctest.log`, `build/07.2u-mip-build.log`, `build/07.2u-mip-focused-ctest.log`, and `build/07.2u-final-ctest.log`. Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -V -R '^editor\.scene_view_mask_mips\.'
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

### 07.2t — MASK cutoff pixel smoke

`editor.scene_view_mask_cutoff.below/equal/above.smoke` starts the Windows Editor with its disposable temporary smoke project and D3D11 Scene View. Each case renders the test material over the existing scene and analyzes only the normalized Scene View crop from the captured TGA. The material is diagnostic magenta so the expected MASK result is separable from the underlying/translucent objects. Alpha 0.49 / cutoff 0.50 must produce fewer than 8 magenta pixels; alpha 0.50 and 0.51 must each produce at least 32. The below-cutoff case also keeps the existing cyan overlap assertion for discard/depth behavior. The TGA classifier accepts the current swapchain's sRGB output around RGB (149,19,149); this is a coarse, localized pixel assertion, not a full-image baseline.

Final Windows 11 x64/MSVC Release validation: all three cutoff smoke tests passed **3/3 in 8.46 s**. Full CTest passed **62/62 in 27.45 s**. Pre-change validation used the same Release tree: build reported no work and all 59 existing tests passed **59/59 in 18.16 s**. Logs: `build/07.2t-prechange-build.log`, `build/07.2t-prechange-ctest.log`, `build/07.2t-boundary-build.log`, `build/07.2t-boundary-ctest.log` (verbose crop metrics), and `build/07.2t-final-ctest.log`. Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^editor\.scene_view_mask_cutoff\.' --output-on-failure
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

Tests validate the current Windows D3D11 shader, 1×1 factor-only texture and material cutoff. They do not cover arbitrary texture alpha distributions or other GPU drivers/backends. See [D152](DECISIONS.md#d152--rendered-mask-cutoff-boundary-validation-072t) and the [report](reports/07.2t-mask-cutoff-pixel-smoke.md).

### 07.2s — alpha-aware base-color mips

`runtime.base_color_texture.unit` checks BLEND premultiplied-color filtering with a transparent red texel beside opaque blue, MASK per-mip alpha rescaling for a representable 25% source coverage, and below/equal/above cutoff comparison semantics. The D3D11 Editor Scene View smoke retains the material with alpha 0.25 and cutoff 0.5 in front of a BLEND mesh and checks that the blend remains visible, exercising shader discard/depth-write interaction. Equality and above-cutoff are unit contract tests, not separate screenshot pixel assertions. Existing BGFX texture and Editor tests cover upload and renderer regression. The source image is not modified; input is decoded into a CPU copy before mip generation. Coverage is approximate when target alpha coverage is not representable, particularly on the smallest mips. This remains Windows x64/D3D11 Scene View validation, not cross-platform pixel parity.

Windows 11 x64/MSVC Release validation used `build/07.2d-release-clean`. Before code edits, the build reported no work and full CTest passed **59/59 in 19.61 s**. The final build succeeded; the focused mip unit passed **1/1 in 0.17 s**, and full CTest passed **59/59 in 19.28 s**, including the 3D BGFX and Editor Scene View smokes. Logs: `build/07.2s-prechange-build.log`, `build/07.2s-prechange-ctest.log`, `build/07.2s-final-build.log`, and `build/07.2s-final-ctest.log`. Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^runtime\.base_color_texture\.unit$' --output-on-failure
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The CTest unit exercises cutoff equality in CPU policy; the Editor screenshot smoke explicitly exercises below-cutoff shader discard. There is no separate image assertion for exact-equality or above-cutoff shader pixels, and no visual golden/cross-platform run was performed. See [D151](DECISIONS.md#d151--alpha-aware-base-color-mips-072s), [3D Rendering](3D_RENDERING.md#alpha-aware-base-color-mips-072s), and [report](reports/07.2s-alpha-aware-base-color-mips.md).

### 07.2q — alpha mode and depth-order assessment

This was a documentation-only assessment. Before 07.2r, Windows x64 Release `build/07.2d-release-clean` rebuilt with no work and full CTest passed **58/58 in 27.78 s**. The material/glTF schema already stored `alphaMode`, `alphaCutoff` and `doubleSided`. Findings and recommended pass policy: [D149](DECISIONS.md#d149--scene-view-alpha-mode-and-depth-order-assessment-072q) and [assessment report](reports/07.2q-alpha-blending-depth-assessment.md).

### 07.2r — bounded Scene View alpha pass

The Editor Scene View now uses project-owned fragment shader sources compiled to D3D11 DXBC by the local BGFX `shaderc`. It explicitly submits OPAQUE, MASK, then BLEND items through the existing sequential BGFX view. OPAQUE forces output alpha to 1 and depth-writes; MASK discards below the authored cutoff and depth-writes surviving fragments; BLEND uses straight-alpha Porter-Duff over, tests depth without writing it, and sorts back-to-front by camera-space object-center Z with stable EntityId ties. `doubleSided` controls whether clockwise-face culling is enabled. MASK/BLEND omit generated mip levels because the current independent RGB/alpha downsampler can shift coverage or fringe transparent texels; they use base-level sampling until an alpha-aware mip policy is implemented.

Unit tests check queue order, blend depth order, deterministic same-depth EntityId ties, and finite/non-finite depth handling. Existing material and glTF integration tests remain regressions. The Windows D3D11 Editor smoke renders an OPAQUE project material with a sub-one alpha factor, a MASK material at alpha 0.25/cutoff 0.5 placed in front of a BLEND mesh, and a half-alpha double-sided source material. It verifies all three queues and visible translucent pixels after the mask pass; this catches a failed discard/depth-write interaction. It is a broad color-band smoke, not a fixed full-image golden; exact cutoff equality/above cases are not separately image-asserted. Whole-mesh sorting cannot resolve intersecting or self-overlapping transparent triangles. Game View, other backends, PBR lighting/shadows, OIT and cross-driver parity remain unsupported.

Windows x64/MSVC Release: full build succeeded; focused alpha/material/import/Editor CTest passed **6/6 in 3.72 s**; full CTest passed **59/59 in 18.96 s**. Build, focused-test and full-test logs are `build/07.2r-final-build.log`, `build/07.2r-focused-ctest.log` and `build/07.2r-full-ctest.log`. Run in a Visual Studio 2022 x64 Developer PowerShell:

```powershell
cmake -S . -B build/07.2d-release-clean
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean -R 'editor.scene_view_render_policy.unit|editor.smoke|runtime.base_color_texture.unit|runtime.render3d.gltf.import.integration|assets.material.unit|assets.material.registry.integration' --output-on-failure
ctest --test-dir build/07.2d-release-clean --output-on-failure
```

The 3D shader build uses a local `shadercRelease.exe` from the staged BGFX cache. If missing, follow the no-download local tool-build commands in [BUILD_GUIDE.md](BUILD_GUIDE.md#editor-scene-view-alpha-shader-tools-072r). Windows D3D11 was validated; macOS/iOS/Android and other backends were not. See [D150](DECISIONS.md#d150--bounded-scene-view-alpha-pass-072r), [3D Rendering](3D_RENDERING.md#scene-view-alpha-pass-072r), and [report](reports/07.2r-scene-view-alpha-pass.md).

### 07.2p — bounded base-color mip chains and shared cache

Windows x64/MSVC Release, Visual Studio 2022 x64 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --clean-first --parallel 8
ctest --test-dir build/07.2d-release-clean -R 'runtime\.base_color_texture\.unit|editor\.localization\.unit|assets\.material\.unit|assets\.material\.registry\.integration|runtime\.render3d\.gltf\.import\.integration|runtime\.render3d\.scene\.bgfx\.smoke|runtime\.render3d\.material\.bgfx\.smoke|editor\.smoke' --output-on-failure
ctest --test-dir build/07.2d-release-clean --output-on-failure
```

The transfer unit test checks linear-space 2×2 downsampling, odd-sized coverage, one-level uploads, source immutability, dimension rejection and the six exact texel/mip policies. Editor smoke uses two instances of one project material, checks a mipmapped texture was submitted twice and the cache reused the shared GPU texture, and verifies existing source/project wrap, UV and sampler flags. The shared cache is bounded to 256 MiB; each chain is bounded to 96 MiB and source images to 16 Mi pixels. Clean Release rebuild succeeded; focused tests passed **8/8 in 7.16 s**, full CTest passed **58/58 in 31.86 s**. Logs: `build/07.2p-release-build.log`, `build/07.2p-editor-rebuild.log`, `build/07.2p-focused-ctest.log`, `build/07.2p-full-ctest.log`. BGFX verification is local Windows D3D11; no cross-platform image baseline was run. See [report](reports/07.2p-bounded-mip-chains.md), [D148](DECISIONS.md#d148--bounded-base-color-mips-and-shared-texture-cache-072p), and [3D Rendering](3D_RENDERING.md#bounded-base-color-mip-chain-preview-072p).

### 07.2o — project material sampler and UV authoring

Windows x64/MSVC Release, Visual Studio 2022 x64 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --target astro_material_asset_tests astro_material_registry_tests astro_gltf_importer_tests astro_editor astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^(assets\.material\.unit|assets\.material\.registry\.integration|runtime\.render3d\.gltf\.import\.integration|editor\.localization\.unit|editor\.smoke|runtime\.render3d\.material\.bgfx\.smoke)$' --parallel 1 --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

Material unit coverage checks v2 round-trip of wrap/filter/UV settings, v1 legacy defaults, unsupported enums, non-finite transforms and other schema validation. Registry integration checks explicit v2 save, stable AssetId, v1-to-v2 upgrade, index refresh, and refusal to overwrite source bytes changed outside the registry. Editor smoke checks the localized Inspector controls, project override BGFX sampler flags and transformed UV submission, alongside the prior source-glTF smoke. The implementation build needed a full generated-artifact rebuild because this Release Ninja configuration uses unscanned dependency rules; no source or user asset was removed. Final focused tests passed **6/6 in 4.60 s**; full Release CTest passed **58/58 in 18.98 s**. Logs: `build/07.2o-clean-build.log`, `build/07.2o-target-build.log`, `build/07.2o-final-focused-ctest.log`, and `build/07.2o-final-ctest.log`. See [report](reports/07.2o-project-material-sampler-authoring.md), [D147](DECISIONS.md#d147--project-material-sampler-and-uv-authoring-072o) and [file format](FILE_FORMATS.md#material-asset-v1-and-v2-072b-072o).

### 07.2n — source glTF base-color sampler and UV transform

Windows x64/MSVC Release, optional glTF Editor and BGFX D3D11 smoke:

```powershell
cmake --build build/07.2d-release-clean --target astro_gltf_importer_tests astro_base_color_texture_tests astro_editor astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^(runtime\.render3d\.gltf\.import\.integration|runtime\.base_color_texture\.unit|editor\.localization\.unit|editor\.smoke)$' --parallel 1 --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The import integration fixture covers explicit mirrored/clamp wrap, nearest/linear filters, transform offset/rotation/scale, transform `texCoord` override precedence, cache reconstruction, and omitted filter/wrap defaults. UV unit tests cover identity, scale/rotation/offset order, finite validation, and overflow rejection. Editor smoke uses a generated source glTF with mirrored U, clamp V, nearest filters and a non-identity UV0 transform; it checks submitted BGFX flags/transform plus existing screenshot and fallback regressions. Mipmapped `minFilter` deliberately stays on the vertex-color fallback; v1 project material overrides preserve legacy Clamp + Nearest/no-transform defaults, while v2 settings are covered by [07.2o](#072o-project-material-sampler-and-uv-authoring). The smoke runs on Windows D3D11 and is not an exact pixel golden.

Verified 2026-11-17, Windows x64 Release: final focused tests **4/4 in 4.27 s**. First full CTest had **4 failed/58**: all four standalone BGFX sample tests exited with Access violation because their generated sample object still used the prior resolver struct layout. Rebuilt only that generated object with Ninja's target-scoped clean, rebuilt `astro_render3d_bgfx_smoke`, and the four sample smokes passed **4/4 in 4.16 s**. The final full build reported `ninja: no work to do`; final full CTest passed **58/58 in 19.92 s**. Logs: `build/07.2n-prechange-build.log`, `build/07.2n-prechange-ctest.log`, `build/07.2n-final-focused-build.log`, `build/07.2n-final-focused-ctest.log`, `build/07.2n-sample-rebuild.log`, `build/07.2n-sample-smokes.log`, `build/07.2n-final-build.log`, and `build/07.2n-final-ctest.log`. See [report](reports/07.2n-source-gltf-sampler-uv-transform.md), [D146](DECISIONS.md#d146--source-gltf-base-color-sampler-and-uv-transform-072n) and [3D Rendering](3D_RENDERING.md#source-gltf-base-color-sampler-and-uv-transform-072n).

### 07.2m — glTF sampler and texture-coordinate transform assessment

Documentation-only stage. No executable behavior or fixtures changed, so no new test was added. The pre-change Windows x64 Release baseline was built in `build/07.2d-release-clean` using the VS 2022 x64 Developer environment: `cmake --build build/07.2d-release-clean --parallel 8` succeeded (`ninja: no work to do`), and `ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure` passed **58/58 in 20.52 s**. Logs: `build/07.2m-prechange-build.log` and `build/07.2m-prechange-ctest.log`. The assessment report contains the importer/renderer inspection, official glTF references and proposed follow-up test matrix. See [report](reports/07.2m-gltf-sampler-and-uv-transform-assessment.md) and [D145](DECISIONS.md#d145--gltf-base-color-sampler-and-uv-transform-assessment-072m).

### 07.2l — Editor Inspector material preview authoring

Windows x64/MSVC Release, optional glTF Editor and BGFX D3D11 smoke:

```powershell
cmake --build build/07.2d-release-clean --target astro_editor astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^(editor\.localization\.unit|editor\.smoke)$' --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The Editor smoke uses a dedicated test-owned MeshRenderer whose primitive has a glTF source material. Through `CommandRegistry`, it applies a registered project override, checks the resulting AssetId, clears the override through the same command and checks AssetId zero. It then clears that temporary command history so the smoke's separate keyboard Undo/Redo regression stays isolated. Inspector state is checked for the active project override label, the instruction that clearing returns to the source material, and the current preview capability/limitation notes. `editor.localization.unit` checks Russian translations for all three possible source labels, the clear-to-source hint, fallback and feature limits. The actual UI mouse selection is not automated; no Scene or command schema changes are made.

Verified 2026-11-17 on Windows x64 Release/D3D11. Focused `editor.localization.unit` + `editor.smoke`: **2/2 in 3.43 s**. Full build: `ninja: no work to do`. Full CTest: **58/58 in 18.94 s**. Logs: `build/07.2l-prechange-build.log`, `build/07.2l-prechange-ctest.log`, `build/07.2l-focused-build.log`, `build/07.2l-final-build.log`, `build/07.2l-final-ctest.log`. See [report](reports/07.2l-inspector-material-preview-authoring.md), [D144](DECISIONS.md#d144--inspector-preview-source-and-material-feature-limits-072l), and [3D rendering](3D_RENDERING.md#inspector-preview-source-and-feature-limits-072l).

### 07.2k — Editor Scene View source material and override policy

Windows x64/MSVC Release with optional glTF Editor and D3D11 smoke enabled:

```powershell
cmake --build build/07.2d-release-clean --target astro_editor astro_gltf_importer_tests astro_editor_localization_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^(runtime\.render3d\.gltf\.import\.integration|editor\.localization\.unit|editor\.smoke)$' --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The integration test resolves the glTF source material index, factor, UV0 binding and confined external image path separately from a registered project override. The Editor smoke draws a no-override source material with a test-generated local PNG, an explicit project override, UV1 fallback, a non-resolving explicit override fallback and a missing-model diagnostic. It verifies visible submissions, texture/fallback/diagnostic counts and broad Scene View pixel coverage. It does not assert a portable exact screenshot or test clicks to change the Inspector selection.

Verified 2026-11-17, Windows x64 Release/D3D11: focused checks passed **3/3 in 3.53 s**; all CTest passed **58/58 in 18.72 s**. Full build succeeded. First full CTest run had four BGFX sample failures because MSVC Ninja include scanning left a sample object stale after the resolver header layout changed; rebuilding that sample translation unit fixed it, then all four BGFX sample smoke tests passed. Use a VS 2022 x64 Developer PowerShell (not x86) for this Ninja tree. Logs: `build/07.2k-build.log`, `build/07.2k-full-build.log`, `build/07.2k-sample-rebuild.log`, `build/07.2k-full-ctest.log`. See [report](reports/07.2k-scene-view-source-material-policy.md), [D143](DECISIONS.md#d143--editor-scene-view-source-material-override-priority-072k) and [3D rendering](3D_RENDERING.md#scene-view-source-material-and-project-override-policy-072k).

### 07.2j — Editor Scene View base-color preview

Windows x64/MSVC Release with the optional glTF Editor build. Configure/update the existing Ninja tree, build the Editor, run its focused smoke, then all CTest regressions:

```powershell
cmake -S . -B build/07.2d-release-clean -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/07.2d-release-clean --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -R '^editor\.smoke$' --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The Editor smoke imports a temporary PNG into the test project's asset cache and creates one supported UV0 material override with a non-white linear factor. A second mesh uses UV1 deliberately; it must remain visible through the vertex-color fallback and report a material diagnostic. The smoke checks texture draw/fallback counts and counts base-color pixels only inside the cropped Scene View screenshot. Existing white mesh pixels, unresolved mesh AssetId diagnostic, hierarchy transform and Frame All checks remain active. The pixel assertion is a broad color-presence guard, not an exact screenshot golden.

Verified 2026-11-17 on Windows x64 Release / D3D11. The final Editor target build succeeded; the final full-build command reported `ninja: no work to do`. Focused `editor.localization.unit` plus `editor.smoke` passed **2/2 in 3.63 s**; full CTest passed **58/58 in 19.38 s**. Verbose smoke, final build and full-test logs: `build/07.2j-editor-smoke-verbose-20261117.log`, `build/07.2j-final-build-20261117.log`, and `build/07.2j-final-ctest-20261117.log`. See [07.2j report](reports/07.2j-editor-scene-view-base-color.md), [D142](DECISIONS.md#d142--editor-scene-view-base-color-material-preview-072j), and [the 3D rendering guide](3D_RENDERING.md#editor-scene-view-base-color-material-preview-072j).

Limits: only explicit project material overrides and `baseColorTexture`/linear `baseColorFactor` are consumed. UV0 only; factor-only materials use a 1×1 white texture. No imported glTF source-material selection, other material roles, alpha modes, sampler/texture transforms, mipmaps, lighting, shadows, Game View or non-Windows renderer are covered. Texture conversion remains CPU-side and the upload stays 8-bit linear BGRA8.

### 07.2i — base-color color space and factor

Windows x64 Developer PowerShell, existing Release configuration with local SDL3/BGFX, bounded glTF importer and BGFX smoke enabled:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
cmake -S . -B build/07.2d-release-clean
cmake --build build/07.2d-release-clean --target astro_base_color_texture_tests astro_render3d_bgfx_smoke --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "runtime\.(base_color_texture\.unit|image\.wic\.integration|render3d\.(scene|material|base_color_texture|base_color_factor)\.bgfx\.smoke)" --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

Pre-change Release baseline: build `ninja: no work to do`; full CTest **56/56 in 17.85 s**. After implementation, focused unit/WIC plus scene/material/texture/factor smokes passed **6/6 in 3.75 s**. The new factor smoke ran on Direct3D 11 and reported **24,642** foreground pixels, expected encoded color targets `(212, 203, 232)` matched in all **4** fixture color families, and `baseColorFactor=(0.65, 0.60, 0.80, 1.0)`. The old texture-only BGFX smoke also passed as a separate regression. The full Release build succeeded, and full CTest passed **58/58 in 19.58 s**. Full build and test logs: `build/07.2i-final-build-20261117.log`, `build/07.2i-final-ctest-20261117.log`; other logs: `build/07.2i-prechange-build-20261117.log`, `build/07.2i-prechange-ctest-20261117.log`, `build/07.2i-configure-20261117.log`, `build/07.2i-release-build-20261117.log`, `build/07.2i-focused-ctest-20261117.log`, `build/07.2i-factor-smoke-verbose-20261117.log`.

`runtime.base_color_texture.unit` checks sRGB-to-linear mid-gray, channel-wise linear multiplication, linear alpha multiplication, zero factor, malformed BGRA input and factor range/finite validation. `runtime.render3d.base_color_factor.bgfx.smoke` verifies the result survives temporary linear BGRA8 quantization and sRGB backbuffer output; 07.2h's white-factor texture sampling remains separate. This is CPU preprocessing with 8-bit intermediate precision, Windows D3D11 only. It does not verify native sRGB texture views, other backends, filtering/mips, alpha blending, Editor/Game View, PBR or performance. The fixture source/cache remain immutable.

### 07.2h — base-color texture smoke

Windows x64 Developer PowerShell, Release build tree with the local SDL3/BGFX stack, bounded importer and optional BGFX smoke enabled:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
cmake -S . -B build/07.2d-release-clean
cmake --build build/07.2d-release-clean --target astro_render3d_bgfx_smoke astro_wic_image_decoder_tests --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "runtime\.(image\.wic\.integration|render3d\.(scene|material|base_color_texture)\.bgfx\.smoke)" --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

The pre-change baseline was the already verified full Windows Release CTest **54/54 in 16.85 s** and an up-to-date build. After 07.2h, the WIC integration and three BGFX scene/material/texture smoke tests passed **4/4 in 2.79 s**. The detailed texture smoke completed on Direct3D 11 with **24,642** foreground screenshot pixels, **4** broad sampled color families, and the UV0-bound 4×4 AssetId 2 texture; WIC integration reported 0 failures. The final Release build completed successfully (the full build had one remaining link action after the target build); full CTest passed **56/56 in 18.09 s**. The importer-off BGFX configuration also built and its existing procedural cube `--smoke` passed with 85,155 foreground pixels. Logs: `build/07.2h-configure-20261117.log`, `build/07.2h-release-build-20261117.log`, `build/07.2h-focused-ctest-20261117.log`, `build/07.2h-texture-smoke-verbose-20261117.log`, `build/07.2h-final-build-20261117.log`, `build/07.2h-final-ctest-20261117.log`, `build/07.2h-importer-off-configure-20261117.log`, `build/07.2h-importer-off-build-20261117.log`, and `build/07.2h-importer-off-smoke-20261117.log`.

WIC tests import the checked-in 4×4 PNG into a unique temporary project, decode the content-addressed cache and validate dimensions, allocation and BGRA colors; corrupt/missing inputs fail. The D3D11 smoke checks source role -> registered image AssetId -> UV0 and validates broad color families and bounds, not exact output. No PBR/gamma/color-space correctness, sampling quality, Editor/Game View, or non-Windows backend is covered. Windows x64/MSVC/D3D11 only.

### 07.2g — normals and UV0 mesh import

Windows x64 Release с bounded glTF importer:

```powershell
cmake --build build/07.2d-release-clean --target astro_camera_mesh3d_tests astro_gltf_importer_tests --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "runtime\.render3d\.(camera_mesh\.unit|gltf\.import\.integration)" --output-on-failure
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

Pre-change baseline: Release build `ninja: no work to do`, full CTest **54/54 in 16,71 s**. After ABI-visible MeshVertex expansion, the existing Ninja/MSVC tree did not automatically recompile all header consumers; early focused runs exposed stale-object assertions. All C++ translation units including `MeshData`, `GltfImporter`, or `SceneMeshResolver` were force-recompiled without changing their source contents; the full Release build completed **15/15 actions**. Focused unit/integration passed **2/2 in 0,61 s**. Final full Release CTest passed **54/54 in 17,15 s**. Logs: `build/07.2g-prechange-build-20261117.log`, `build/07.2g-prechange-ctest-20261117.log`, `build/07.2g-dev-build.log`, `build/07.2g-focused-ctest-20261117.log`, `build/07.2g-final-ctest-20261117.log`.

Unit coverage checks channel flags and rejects non-finite normal/UV values. Import integration covers POSITION-only regressions (channel absence remains explicit), FLOAT NORMAL/UV values, optional UV-only normalized UNSIGNED_BYTE conversion, exact accessor count matching, zero normal rejection, and cache v2 round-trip of flags/data. Existing hostile/unsupported-attribute checks remain. Cache v1 files are not loaded or deleted; the `.v2.astro-mesh-cache` path naturally causes regeneration. No image decode/upload, texture sampling, shader changes, Editor integration or non-Windows compilation is covered.

### 07.2f — первый BGFX material draw path

Windows x64 Release с `ASTRO_BUILD_GLTF_IMPORTER=ON` и `ASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON`:

```powershell
cmake --build build/07.2d-release-clean --target astro_render3d_bgfx_smoke --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "runtime\.render3d\.(scene|material)\.bgfx\.smoke" --output-on-failure
ctest --test-dir build/07.2d-release-clean --parallel 1 --output-on-failure
```

Перед изменениями Release build сообщал `ninja: no work to do`, полный CTest прошёл **53/53 за 15,91 с**. После изменений BGFX target собрался успешно. Первый focused запуск выявил устаревшее ожидание старой строки smoke и слишком узкий цветовой regex; после исправления wrapper оба smoke прошли **2/2 за 1,90 с**. Material screenshot readback зарегистрировал **24 642** краснодоминантных пикселя (`R > 2G` и `R > 2B` в BGRA readback) при общем foreground coverage 24 642 пикселя; это широкая проверка применения тестового tint, не pixel golden и не переносимая графическая метрика. Финальная полная сборка сообщила `ninja: no work to do`; полный Release CTest прошёл **54/54 за 16,85 с**. Логи: `build/07.2f-final-build-20261117.log`, `build/07.2f-focused-ctest-20261117.log`, `build/07.2f-final-ctest-20261117.log`.

Scene/material smoke копируют fixture в уникальный временный каталог внутри build tree и удаляют только собственную копию. Fixture имеет material override AssetId 2 и `baseColorFactor=(0.8, 0.12, 0.04, 1)`. Проверяется разрешение AssetRegistry и screenshot оттенка. Этот эксперимент использует существующий BGFX vertex-color shader и CPU умножение factor на vertex bytes. Он не проверяет PBR, normals/UV, texture sampling, цветокоррекцию, Editor viewport или платформы кроме Windows D3D11.

### 07.2e — MeshRenderer material Inspector

Выполнять из Windows 11 x64 Developer PowerShell в существующей Release-конфигурации с `ASTRO_BUILD_GLTF_IMPORTER=ON` и project-local dependency caches:

```powershell
cmake --build build/07.2d-release-clean --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "^(editor\.localization\.unit|editor\.smoke|scene\.command\.integration|scene\.file\.integration|runtime\.render3d\.gltf\.import\.integration)$" --output-on-failure
ctest --test-dir build/07.2d-release-clean --output-on-failure
```

Focused Release checks passed **5/5 in 3.37 s**; complete CTest passed **53/53 in 16.60 s**. The Editor smoke builds an isolated temporary glTF with a source material and a registered project material, then checks Inspector panel visibility, source slot and registered choices. Existing graphics checks still require both baseline mesh submissions and the existing missing-model diagnostic. Scene command integration covers transactional assignment/clear/Undo/Redo, and the glTF resolver integration verifies a missing Material AssetId diagnostic. Localization unit verifies new English/Russian labels and its source scan catches untranslated direct ImGui text. Build log: `build/07.2e-build-5-20261117.log`; CTest logs: `build/07.2e-focused-ctest-20261117.log`, `build/07.2e-final-ctest-20261117.log`. Build warnings remain MSVC C4530 and existing C4189 Editor smoke locals. The material slot/source state is inspected when the component is selected and can be rechecked with **Refresh material slot**; this prevents asset I/O each GUI frame. No PBR draw path or material-parameter editor was tested. Windows x64 only.

### 07.2d — Scene material-slot bindings

Windows x64 Release clean build использует локальные зависимости и отдельный build tree:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
cmake -S . -B build/07.2d-release-clean -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=ON -DASTRO_BUILD_STACK_SPIKE=ON `
  -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps" `
  -DASTRO_SPIKE_DEPS="$((Get-Location).Path)/build/spike-deps" `
  -DASTRO_DOTNET_ROOT="$((Get-Location).Path)/build/04.5-dotnet-sdk"
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean `
  -R "^(scene\.unit|scene\.command\.integration|scene\.file\.integration|runtime\.render3d\.gltf\.import\.integration|runtime\.scene\.render2d\.integration|editor\.smoke)$" --output-on-failure
ctest --test-dir build/07.2d-release-clean --output-on-failure
```

The new integration coverage verifies typed command dry-run, assignment, clearing, Undo/Redo; Scene v7 override round-trip and v6 read/upgrade; malformed v7 records; and resolver behavior for a registered versus missing Material AssetId while retaining source/override separation. Focused clean Release checks passed **6/6 in 3.28 s**. The full clean Release suite passed **53/53 in 31.16 s**. The separate clean configure/build completed **472/472 actions** using existing local dependency caches; it emitted C4530 and C4189 warnings in existing Editor/dependency code. Logs: `build/07.2d-clean-build-20261117.log`, `build/07.2d-final-focused-ctest-20261117.log`, `build/07.2d-clean-ctest-20261117.log`. An initial incremental full-suite run on `build/07.1f-editor3d-release` had unrelated access violations after the public Scene layout changed; rebuilding in the fresh tree and rerunning all 53 tests passed. The root cause of the older tree's inconsistent binaries was not isolated. No macOS/mobile validation was performed. This is Scene data authoring/resolution only; Editor material selection and PBR rendering are not tested or implemented.

### 07.1h — Scene View visual smoke and multi-mesh diagnostics

Run from VS 2022 x64 Developer PowerShell with the existing importer-enabled configuration and local dependency caches:

```powershell
cmake --build build/07.1f-editor3d-release --target astro_editor --parallel 8
& build/07.1f-editor3d-release/editor/astro_editor.exe --smoke
ctest --test-dir build/07.1f-editor3d-release `
  -R "^(editor\.scene_view_camera3d\.unit|editor\.localization\.unit|editor\.smoke|runtime\.render3d\.(bgfx|scene\.bgfx)\.smoke)$" --output-on-failure
ctest --test-dir build/07.1f-editor3d-release --output-on-failure
```

The smoke uses only its generated temporary project and the checked-in triangle fixture. It contains two registered/drawn meshes plus one nonzero but unregistered model AssetId. Assertions require exactly two 3D submissions in the last frame, one mesh diagnostic with the expected missing-registration text, Frame All center `x=4`, and at least 32 near-white pixels in a normalized crop of the actual Scene View viewport. The observed run measured 11,900 pixels. The criterion detects missing/blank geometry but allows driver rasterization variation; it is not a visual golden. CTest focused passed **5/5 in 4.85 s**; full Release suite passed **50/50 in 9.47 s**. Pre-change baseline for this substage: full CTest **50/50 in 14.44 s**. Logs: `build/07.1h-prechange-build-20261117.log`, `build/07.1h-prechange-ctest-20261117.log`, `build/07.1h-final-build-20261117.log`, `build/07.1h-editor-smoke-20261117.log`, `build/07.1h-focused-ctest-20261117.log`, `build/07.1h-final-ctest-20261117.log`. Windows x64/D3D11 only; this does not validate other GPU drivers or platforms.

### 07.1g — Scene View camera and framing

Run in VS 2022 x64 Developer PowerShell. The importer/dependency caches are local build inputs; configure does not download them:

```powershell
cmake -S . -B build/07.1f-editor3d-release -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=ON -DASTRO_BUILD_STACK_SPIKE=ON `
  -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps" `
  -DASTRO_SPIKE_DEPS="$((Get-Location).Path)/build/spike-deps" `
  -DASTRO_DOTNET_ROOT="$((Get-Location).Path)/build/04.5-dotnet-sdk"
cmake --build build/07.1f-editor3d-release --parallel 8
ctest --test-dir build/07.1f-editor3d-release `
  -R "^(editor\.scene_view_camera3d\.unit|editor\.localization\.unit|editor\.smoke|runtime\.render3d\.(bgfx|scene\.bgfx)\.smoke)$" --output-on-failure
ctest --test-dir build/07.1f-editor3d-release --output-on-failure
```

The focused selection passed **5/5 in 5.02 s**; the final complete Release suite passed **50/50 in 9.82 s**. The Editor smoke reported 139 3D mesh submissions, transformed child world origin `(2.75,0,0)`, and successful `frameAll=1` at camera distance `5.36656`; raw output is in `build/07.1g-editor-smoke-20261117.log`. The Editor smoke requires mesh submission, a transformed child origin, and successful Frame All. Unit coverage exercises default pose, orbit, pan, zoom limits, valid/invalid bounds and aspect ratio, extreme values, and preservation of camera state on rejected input. Logs: `build/07.1g-final-build-20261117.log` and `build/07.1g-final-ctest-20261117.log`. The smoke is not an image-golden test; macOS/iOS/Android and importer-off rebuild were not run in this substage. Build output has three existing MSVC C4189 unused-local warnings in C# metadata smoke code.

### 07.1f — Editor Scene View Mesh preview

From VS 2022 x64 Developer PowerShell with existing `build/spike-deps`, `build/07.1b-deps`, and local `build/04.5-dotnet-sdk` caches:

```powershell
cmake -S . -B build/07.1f-editor3d-release -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_EDITOR=ON -DASTRO_BUILD_STACK_SPIKE=ON `
  -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps" `
  -DASTRO_SPIKE_DEPS="$((Get-Location).Path)/build/spike-deps" `
  -DASTRO_DOTNET_ROOT="$((Get-Location).Path)/build/04.5-dotnet-sdk"
cmake --build build/07.1f-editor3d-release --parallel 8
ctest --test-dir build/07.1f-editor3d-release `
  -R "^(editor\.smoke|runtime\.render3d\.(bgfx|scene\.bgfx)\.smoke)$" --output-on-failure
ctest --test-dir build/07.1f-editor3d-release --output-on-failure
```

Windows x64/MSVC Release configure and build succeeded. Focused BGFX/Editor smoke passed **3/3**; full CTest passed **49/49 in 9.90 s**. A direct Editor smoke reported D3D11, 140 frames, 139 Scene View render frames, **139 3D mesh submissions**, and transformed child origin `(2.75,0,0)` after parent scale/local offset. The importer-off `build/06.53-editor-release` was rebuilt; focused `editor.localization.unit` + `editor.smoke` passed **2/2 in 3.45 s**. Logs: `build/07.1f-reconfigure-20261117.log`, `build/07.1f-build-20261117.log`, `build/07.1f-final-build-20261117.log`, `build/07.1f-final-ctest-20261117.log`, `build/07.1f-importer-off-build-20261117.log`.

The smoke uses the checked-in triangle fixture copied into an isolated temporary project; it does not open or edit the user's project. It checks hierarchy-transform composition and BGFX submission, not pixel goldens or performance. Camera controls/framing, mesh diagnostics for multiple simultaneous failures, materials, normals, lighting, picking, Game View/runtime, and non-Windows backends remain outside this slice. Editor build emitted three C4189 warnings for existing metadata diagnostic smoke locals; no new build error remained.

### 07.1e — Standalone Scene Mesh BGFX smoke

From VS 2022 x64 Developer PowerShell with the existing local `build/spike-deps` and `build/07.1b-deps` caches:

```powershell
cmake -S . -B build/07.1e-scene-release -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_STACK_SPIKE=ON `
  -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps" `
  -DASTRO_SPIKE_DEPS="$((Get-Location).Path)/build/spike-deps"
cmake --build build/07.1e-scene-release --parallel 8
ctest --test-dir build/07.1e-scene-release `
  -R "^runtime\.render3d\.(bgfx|scene\.bgfx)\.smoke$" --output-on-failure
ctest --test-dir build/07.1e-scene-release --output-on-failure
```

Windows x64 Release: clean configure succeeded; after fixing a compile-time vector iteration error, the sample rebuilt successfully. Focused procedural+Scene BGFX smoke passed **2/2**. Verbose Scene smoke reported D3D11, 32 frames, foreground pixels **24,642**, color buckets **1**, bounds `(369,210)–(590,430)`, and `scene_mesh=1 model_asset=1 mesh_index=0 primitive_index=0 visible=1`. The full configured suite passed **45/45** (initial full run 12.96 s; final post-regeneration run **6.10 s**). A separate importer-off BGFX sample build/test passed **1/1**; headless build remained up to date and contained no 3D/import/sample target. Logs: `build/07.1e-configure-20261117.log`, `build/07.1e-build-20261117.log`, `build/07.1e-rebuild-20261117.log`, `build/07.1e-focused-ctest-20261117.log`, `build/07.1e-scene-visual-output-20261117.log`, `build/07.1e-full-ctest-20261117.log`, `build/07.1e-final-configure-20261117.log`, `build/07.1e-final-build-20261117.log`, `build/07.1e-final-ctest-20261117.log`, `build/07.1e-importer-off-build-20261117.log`, `build/07.1e-importer-off-ctest-20261117.log`, and `build/07.1e-headless-build-20261117.log`.

This smoke is Windows x64 D3D11 only and uses an isolated fixture. Pixel coverage/bounds are coarse thresholds, not a golden image. The shader is the existing BGFX cube sample shader; preview geometry is capped at 65,536 vertices/196,608 indices and drawn without back-face culling, at origin without Scene transforms. Editor/Game View, runtime, multiple objects and real project resource integration are not verified.

### 07.1d — Scene MeshRenderer resolution

The opt-in Windows x64 Release configuration reuses the verified 07.1b local dependency cache:

```powershell
cmake --build build/07.1c-release-clean --parallel 8
ctest --test-dir build/07.1c-release-clean `
  -R "^runtime\.render3d\.gltf\.import\.integration$" --output-on-failure
ctest --test-dir build/07.1c-release-clean --output-on-failure
```

The glTF integration test covers successful resolution of a persisted Scene component; unknown/zero AssetId; unsupported component schema; out-of-range mesh and primitive selectors; changed model source; and changed external buffer while the top-level glTF file remains unchanged. Explicit reimport/register restores successful resolution without changing the model AssetId. It also checks selected triangle geometry, name and visibility state. Clean Windows x64 Release build passed **159/159** actions; final focused test passed **1/1 in 0.29 s** and full CTest passed **42/42 in 2.51 s**. The headless Release tree was reconfigured and built with importer/testing disabled; it reported no work and target help contained neither `astro_gltf` nor `astro_runtime_render3d`. Logs: `build/07.1d-clean-configure-20261117.log`, `build/07.1d-clean-build-20261117.log`, `build/07.1d-final-build-20261117.log`, `build/07.1d-final-focused-ctest-20261117.log`, `build/07.1d-final-full-ctest-20261117.log`, `build/07.1d-headless-configure-20261117.log`, `build/07.1d-headless-build-20261117.log`. Cross-platform, sanitizer, visual-renderer and persistent-cache behavior are not covered; the resolver validates current import inputs on demand and does not submit rendering work.

### 07.1c — Scene model asset references

From VS 2022 x64 Developer PowerShell with the locally prepared 07.1b dependency cache:

```powershell
cmake -S . -B build/07.1c-release-clean -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_GLTF_IMPORTER=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps"
cmake --build build/07.1c-release-clean --parallel 8
ctest --test-dir build/07.1c-release-clean `
  -R "^(assets\.registry\.integration|scene\.file\.integration|scene\.command\.integration|prefab\.integration|runtime\.render3d\.gltf\.import\.integration)$" `
  --output-on-failure
ctest --test-dir build/07.1c-release-clean --output-on-failure
```

Windows x64/MSVC Release clean build completed **158/158** actions. Focused asset/Scene/prefab/import integration passed **5/5** in 2.22 s; after removing temporary failure-location diagnostics, the final full suite passed **42/42 in 7.94 s**. A fresh default headless Release build with `BUILD_TESTING=OFF` and `ASTRO_BUILD_GLTF_IMPORTER=OFF` completed **32/32** actions. Tests cover Asset index v1/v2 read and v3 write/reopen, stable model AssetId, source modification/missing diagnostics, Scene v5→v6 read and v6 round-trip, MeshRenderer command validation and undo/redo, prefab-capture rejection, and glTF import-to-registry flow. Logs: `build/07.1c-clean-configure-20261117.log`, `build/07.1c-clean-build-20261117.log`, `build/07.1c-clean-focused-ctest-20261117.log`, `build/07.1c-final-build-20261117.log`, `build/07.1c-final-ctest-20261117.log`, `build/07.1c-headless-configure-20261117.log`, `build/07.1c-headless-build-20261117.log`.

No macOS/mobile build, fuzzing or sanitizer run was performed. The integration verifies model external-buffer changes via explicit reimport; AssetRegistry does not yet keep normalized dependency records for each buffer. The checks do not test visual 3D rendering or prefab persistence of MeshRenderer.

### 07.1b — bounded glTF/GLB importer

The opt-in Windows x64 Release configuration uses pinned local sources only; configure fails if the expected fastgltf commit or simdjson/simdutf hashes differ. The CMake integration explicitly sets fastgltf's automatic dependency download options OFF. From VS 2022 x64 Developer PowerShell, after the approved local staging step:

```powershell
cmake -S . -B build/07.1b-release -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON -DASTRO_BUILD_GLTF_IMPORTER=ON `
  -DASTRO_GLTF_DEPS_ROOT="$((Get-Location).Path)/build/07.1b-deps"
cmake --build build/07.1b-release --parallel 8
ctest --test-dir build/07.1b-release -R "runtime.render3d.gltf.import.integration" --output-on-failure
ctest --test-dir build/07.1b-release --output-on-failure
```

Integration tests cover embedded data, GLB, external Unicode/percent-encoded buffer paths, preserved source data, repeat import/cache hit, cache corruption rebuild, traversal (literal and encoded), remote URIs, required unsupported extensions, invalid indices/attributes, malformed JSON, out-of-budget source/buffer sizes, and cache link rejection/preservation where supported. Windows x64 Release build completed 95/95 Ninja actions; focused test passed 1/1 (0.25 s); full CTest passed 42/42 (8.92 s), then passed 42/42 again in 2.41 s. A separate default headless Release configure/build passed with `ASTRO_BUILD_GLTF_IMPORTER=OFF`; target help contained no `astro_gltf`. Logs are `build/07.1b-release-full-build-20261117.log`, `build/07.1b-release-full-ctest-20261117.log`, `build/07.1b-release-full-ctest-final-20261117.log`, `build/07.1b-focused-build-final-20261117.log`, `build/07.1b-headless-configure-20261117.log` and `build/07.1b-headless-build-20261117.log`. The earlier baseline was a different configuration with 46/46 tests; test counts should not be compared as though the target sets were identical.

No fuzz/sanitizer campaign or non-Windows build was run. Path validation is not race-safe against hostile concurrent path replacement. Scope/remaining limits: [3D guide](3D_RENDERING.md#bounded-gltfglb-geometry-import-071b), [report](reports/07.1b-bounded-gltf-importer.md).

### 07.1a — 3D camera/mesh and bgfx smoke

Windows x64 Release configuration uses the existing `build/06.53-editor-release` tree. Configure from the VS 2022 x64 Developer Command Prompt:

```powershell
cmake -S . -B build/06.53-editor-release -DASTRO_BUILD_RENDER3D=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON
cmake --build build/06.53-editor-release --parallel 8
ctest --test-dir build/06.53-editor-release -R "runtime.render3d.(camera_mesh.unit|bgfx.smoke)" --output-on-failure
ctest --test-dir build/06.53-editor-release --output-on-failure
```

The camera/mesh unit test has no platform or window dependency. The bgfx smoke is opt-in, Windows x64/MSVC/D3D11 only, and requires the prepared `build/spike-deps` SDL/bgfx tree and its `vs_cubes.bin`/`fs_cubes.bin`; CMake copies only those runtime shader files into the build tree. It requests a backbuffer readback and verifies foreground pixel count, color-bucket diversity and bounded image region. It does not save an image or compare exact pixels against a golden reference. It reports bgfx CPU frame-interval p50/p95; the isolated VSync cube result is not a budget. Three runs each found 85,155 foreground pixels, 169 color buckets and bounds 280,135–658,498. Median p50 was 16.735 ms (range 16.701–16.764 ms); median p95 was 32.824 ms (range 32.055–34.120 ms). After readback, Windows Release build completed 161/161 Ninja actions and full CTest passed 46/46 in 13.94 s. Earlier WSL Release source state passed 40/40 in 0.77 s; WSL was not rerun after the Windows-only sample change.

## 04.15 — C# Code workspace

Unit test `editor.csharp_code_workspace.unit` checks UTF-8 Cyrillic round-trip, dirty/save state, nested file creation, extension/path traversal rejection and parsing of error/warning file+line locations. `editor.smoke` uses its own temporary project to create, save and reopen a UTF-8 script and checks that the Code workspace window renders. `editor.localization.unit` verifies the new UI labels. The existing `runtime.csharp_project_build.integration` still performs the actual offline .NET build and invalid-C# compiler case; Editor smoke does not synthesize clicks or execute a project build. No test claims sandbox isolation.

Текущие полные результаты Windows x64: Debug build successful, CTest **44/44** (9.66 с); Release + C# host build successful, CTest **46/46** (38.29 с), включая offline C# build integration (29.28 с). Логи: `build/04.15-{debug,release}-{build,ctest}.log`; команды и ограничения: [отчёт 04.15](reports/04.15-csharp-code-workspace.md).

## 04.16 — C# build manifest settings

`editor.csharp_build_manifest.unit` checks schema/types, UTF-8 round-trip, unsupported versions/framework, unknown/duplicate keys, path traversal, missing source bindings and preservation of the previous manifest when validation fails. `editor.smoke` writes and rereads settings inside its isolated temporary project. Release `runtime.csharp_project_build.integration` exercises the same manifest through the offline .NET build pipeline. UI clicks/typing are not synthesized. Full Debug/Release results and logs: [04.16 report](reports/04.16-csharp-build-manifest-editor.md).

## 04.17 — C# build-to-registry diagnostics

`assets.registry.integration` checks a current manifest/build handoff with an unregistered type, a registered type that differs from the handoff, explicit repair through `registerScriptsFromBuild()`, and stable AssetId preservation. Existing checks cover stale handoff hashes. `editor.localization.unit` covers the Russian mismatch diagnostic; `editor.smoke` confirms the Project C# panel renders. Refreshing diagnostics does not load a C# assembly; CLR type/entrypoint existence is checked only during explicit approved Play loading. Full Debug/Release results and logs: [04.17 report](reports/04.17-csharp-binding-diagnostics.md).

## Запланированная приёмка встроенного редактора C# (P15)

Это критерии будущей функции, не фактические проверки текущей сборки. Unit/integration tests должны покрыть UTF-8 сохранение и повторное открытие `.cs`, compiler diagnostics и ошибки bindings; Editor smoke — открытие/редактирование файла, несохранённые правки и переход от ошибки к строке; runtime smoke — запуск назначенного скрипта в Play Mode и изоляцию редактируемой сцены после Stop. Build/export regression должен подтвердить, что Editor не попадает в игру и проекты без скриптов не тянут необязательный scripting host. Тесты безопасности должны подтвердить, что AI не собирает и не исполняет изменённый код без необходимых разрешений/подтверждения; наличие .NET runtime само по себе не является sandbox.

## 04.5 — C# native host prototype

До изменений C++ baseline `build/stack-spike`: build successful; полный CTest **42/42**, 7.80 s. После реализации та же конфигурация: build successful; **42/42**, 7.53 s. Отдельная Release-конфигурация с `ASTRO_BUILD_CSHARP_RUNTIME=ON`, `BUILD_TESTING=ON`: C++ и C# sample build successful; полный CTest **36/36**, финальный повтор 0.87 s (первый полный запуск после сборки 12.88 s), включая `runtime.csharp_host.integration` (0.19 s). Тест проверяет загрузку `UnmanagedCallersOnly`, validation timestep, три fixed steps, обновление runtime Transform, неизменность authoring Scene после Play/Stop и отклонение неверного payload.

SDK 10.0.404 был распакован локально по разрешению пользователя. Для воспроизведения команды и ограничения см. [отчёт 04.5](reports/04.5-csharp-runtime-prototype.md). C# host доступен только Windows x64 MSVC и остаётся выключенным по умолчанию. Тест не проверяет произвольный пользовательский API, редакторскую UX, sandbox, hot reload, package/export или мобильные цели.

## 04.9 — C# project build pipeline

The C# Release configuration adds `runtime.csharp_project_build.integration` when PowerShell 7 is available. It compiles two isolated project copies with the pinned local SDK and cleared NuGet sources; assembly bytes match across different project paths. It also checks CLI exit codes for fresh/stale output, source-change rebuilds, immutable prior generations, preservation of the last successful build-state after invalid C#, and output hash tampering. Test fixtures use a Cyrillic project path and are removed only from their own unique CMake build test directory after each run.

Before changes in this turn: Debug **42/42** (8.44 s), Release+C# host **36/36** (1.84 s). After implementation: Debug **42/42** (9.09 s); Release+C# host **37/37** (22.99 s), including `runtime.csharp_project_build.integration` (20.98 s). The focused build test performs real offline .NET builds including a deliberate compiler failure. It needs the local SDK and PowerShell 7; if `pwsh` is not found, CMake does not register this integration test. It does not test Editor commands/UI, AssetRegistry registration of produced assemblies, runtime lifecycle, sandboxing, or package/export. Logs are recorded under `build/04.9-{debug,release}-{build,ctest}.log`.

## 04.10 — C# build handoff and project diagnostics

Baseline before edits: Debug build/tests **42/42** (8.23 s); Release with C# host **37/37** (24.14 s). Final Windows x64/MSVC x64 checks: Debug build succeeded and CTest **42/42** passed (8.28 s); Release + C# host build succeeded and CTest **37/37** passed (20.83 s). No tests were skipped. `assets.registry.integration` validates current handoff hashes, explicit registration, digest tampering detection, and stable IDs; `runtime.csharp_host.integration` consumes a handoff before loading the real sample assembly; the PowerShell build integration exercises generated schema v2 state; `editor.smoke` verifies the Project panel/status path. `editor.localization.unit` verifies all new UI labels have Russian text.

Builds used the installed Visual Studio x64 environment via `VsDevCmd.bat`. Logs are saved at `build/04.8-debug-clean/04.10-build.log`, `build/04.8-debug-clean/04.10-ctest.log`, `build/04.8-release-clean/04.10-build.log`, and `build/04.8-release-clean/04.10-ctest.log`. The test verifies project/build consistency, not trust against a malicious user who can replace both the builder's state and its digest. The selected CLR type is not reflected until the explicit host-load call. No lifecycle/sandbox security is claimed.

## 04.11 — C# Play approval policy (design-only)

No runtime behavior or tests were added in this substage. Before documentation edits, the Debug and Release builds completed and the baseline suites passed: Debug **42/42** (7.90 s) and Release+C# **37/37** (22.34 s). CMake/CTest 4.4.4, Ninja 1.13.2, PowerShell 7 were available; MSVC requires the installed Visual Studio x64 developer environment. After the documentation-only edits, `git diff --check` is the applicable validation. The decision's future test acceptance is specified in `CSHARP_SCRIPTING_API.md`; it is not evidence that an approval dialog, permission gate, runtime lifecycle, or sandbox exists. Logs: `build/04.11-baseline-{debug,release}-{build,ctest}.log`.

## 04.6 — versioned C# Scene bridge

Baseline до изменений: `build/stack-spike` — build up to date и CTest **42/42** (7.35 s); `build/04.5-csharp-host` — build up to date и CTest **36/36** (1.12 s). `runtime.csharp_host.integration` теперь выполняет C# fixed update с ABI v1 и проверяет callbacks чтения/записи Transform на runtime Scene copy. Дополнительно проверяются native rejection неверной ABI version и размера, неизвестный EntityId, нулевой timestep, отказ записи переполненного (infinite) Transform без изменения предыдущего состояния и Play/Stop isolation. Focused integration после изменений: **1/1 passed** (0.18 s); полный C# Release CTest **36/36** (1.10 s); исходная `stack-spike` сборка и CTest **42/42** (7.08 s). См. [отчёт 04.6](reports/04.6-versioned-csharp-runtime-api.md).

## 04.7 — persistent ScriptBehavior

`scene.unit` покрывает выдачу/обновление/удаление ScriptBehavior, устойчивый ComponentId, allocator, обязательный Script AssetId и managed type name. `scene.file.integration` проверяет UTF-8 v5 round-trip нескольких привязок (включая disabled), продолжение allocator, миграцию v4 prefab metadata и отказ неизвестной версии компонента/нулевого AssetId. `prefab.integration` подтверждает, что capture поддерева с ScriptBehavior отклоняется вместо молчаливой потери данных. Runtime lifecycle, ScriptBehavior editor commands/UI, asset resolver, sandbox, API compatibility across releases, package/export и Android/iOS этим набором не проверяются.

Перед изменениями baseline: `build/stack-spike` — Debug build successful, **42/42**; `build/04.5-csharp-host` — Release build successful, **36/36**. Incremental каталоги после изменения публичного `Entity` layout показали повторяемые heap corruption/segfault в несвязанных тестах. Это устранилось полной пересборкой в новых каталогах без очистки старых: Debug `build/04.7-debug-clean` — build successful, **42/42** (35.55 s); Release + C# host `build/04.7-release-clean` — build successful, **36/36** (7.01 s). Логи сохранены в `build/04.7-debug-clean-{configure,build,ctest}.log` и `build/04.7-release-clean-{configure,build,ctest}.log`. Команды воспроизведения приведены в [отчёте 04.7](reports/04.7-persistent-script-behavior.md). Отдельная полная чистая сборка важна при изменении публичного Scene/Entity layout.

## 04.8 — script asset resolution

`assets.registry.integration` проверяет общий image/script AssetId counter, чтение v1 без записи и явную миграцию на v2, Unicode source/type, stale hash после правки `.cs`, отсутствующий assembly, traversal paths, стабильный ID при обновлении type mapping. `runtime.csharp_host.integration` создаёт временный Unicode project, регистрирует и повторно открывает Script AssetId, разрешает его в настоящую C# sample assembly, загружает type и `FixedUpdate` через hostfxr, а затем проверяет прежний Transform/RuntimeSession контракт. Host test запускается дочерним процессом для освобождения загруженной CLR assembly перед очисткой временного каталога.

До изменений: Debug **42/42** (8.23 s), Release+C# host **36/36** (1.72 s). После изменений чистая Debug-сборка/CTest: **42/42** (39.32 s); чистая Release+C# host: **36/36** (8.18 s). После финального изменения управления test process focused C# integration снова прошёл **1/1**. Логи и точные команды: [отчёт 04.8](reports/04.8-project-script-asset-registry.md).

## Фактические проверки 01.1

Добавлены unit-проверки `core.unit`: `Result<T>/void`, уровни Logger, фильтрация и sink, конфигурация UTF-8/BOM/CRLF, ошибки отсутствующего ключа/синтаксиса/дубликатов, сохранение старого состояния после неудачного load, round-trip, валидация и EngineContext. Результаты этого подэтапа: [отчёт 01.1](reports/01.1.md).

## Фактические проверки 01.2

`core.unit` дополнен проверками детерминированного топологического порядка, reverse shutdown, запрета повторного lifecycle, отсутствующей/циклической/дублирующей зависимости, rollback после ошибки initialize и продолжения shutdown после ошибки одного модуля. Полный CTest после изменений: 5/5, включая headless smoke и регрессию stack spike; подробности — [отчёт 01.2](reports/01.2.md).

## Фактические проверки 01.3

`core.unit` проверяет typed dispatch, изоляцию типов событий, subscribe/unsubscribe во время dispatch, исключения callbacks, fixed-step count/interpolation, catch-up cap и dropped-time accounting, clamp большого delta, паузу, неверные значения и порядок/error пути module tick. Полный CTest после изменений: 5/5; headless и stack-spike smoke сохранились. Подробности: [отчёт 01.3](reports/01.3.md).

## Фактические проверки 01.4

`core.unit` проверяет регистрацию, ID/schema version, точные payload/result типы, validation-only без execute, отклонение до выполнения, типизированный результат, void-команду, отсутствующий ID, дублирование, ошибки и исключения validator/executor, audit entries. Полный CTest после изменений: 5/5; headless и stack-spike smoke сохранились. Подробности: [отчёт 01.4](reports/01.4.md).

## Фактические проверки 01.5

`core.unit` проверяет атомарное применение списка шагов, rollback префикса при ошибке, очистку истории при ошибке rollback, Undo в обратном и Redo в прямом порядке, redo branch invalidation, восстановление состояния при ошибках Undo/Redo, transactional command через CommandRegistry и undo barrier non-transactional команды. Полный CTest: 5/5; подробности: [отчёт 01.5](reports/01.5.md).

## Фактические проверки 00.2

## Фактические проверки 00.3

- Чистая baseline Windows x64 Debug сборка MSVC: успешна; CTest 3/3.
- Spike SDL3/bgfx/ImGui: сборка успешна; CTest 4/4. `stack_spike.smoke` автоматически проверяет 90 кадров, активный docking, клавиатурное событие, resize окна и наличие draw calls.
- Ручной запуск: SDL 3.5.0, Dear ImGui 1.93.1 WIP, bgfx Direct3D 11; процесс рендерил 18 409 кадров, UI зарегистрировал клавиши и клики. Скриншот/ручное перетаскивание docking не подтверждены.
- Подробные команды, конфигурация инструментов, ревизии и ограничения: [reports/00.3.md](reports/00.3.md).

- `pwsh -NoProfile -File tests/scripts/process_runner.tests.ps1`: 5/5 проверок — stdout/stderr, ненулевой код, отсутствующая программа, тайм-аут, Unicode-аргумент с пробелами. Эти тесты проверяют инфраструктуру процессов, а не сборку движка.
- `pwsh -NoProfile -File scripts/verify.ps1`: JSON и логи созданы, exit 2 / incomplete. Конфигурация, сборка, CTest и форматирование blocked из-за отсутствия инструментов; статический анализ skipped.
- `pwsh -NoProfile -File tests/scripts/report.tests.ps1 -ReportPath <путь-к-report.json>`: 9/9 проверок схемы, исходных хэшей, этапов, итогового статуса и наличия логов прошли на реальном отчёте.
- Добавлены CTest-сценарии headless.help и headless.invalid, сохранён headless.startup. Выполненных C++/CTest-тестов: 0; компилятор и CMake/CTest недоступны. Обработка сбоев вывода/исключений приложения ещё не проверена исполнением.

См. [reports/00.2.md](reports/00.2.md). Сценарии успешной C++-сборки и запуска clang-format/clang-tidy пока не подтверждены. Подмены build-инструментов для заявления об успешной сборке не используются.

Исторически, при выполнении 00.1, CTest smoke-тест `headless.startup` ещё не был запущен из-за отсутствия toolchain. Сейчас он исполняется в регрессионном наборе. Тест проверяет запуск приложения, нулевой код завершения, отсутствие stderr и обязательную информацию о запуске; проверки не зависят от assert/NDEBUG.

Команда: `ctest --preset windows-debug` после конфигурации и сборки по [BUILD_GUIDE.md](BUILD_GUIDE.md). Результаты первоначальной проверки среды: [reports/00.1.md](reports/00.1.md). Теперь unit-тесты ядра и Scene Model, integration-команд и smoke-тесты редактора/runtime выполняются; сохранение сцен и игровые системы ещё не реализованы.

## Проверки каждого этапа

| Уровень | Область |
| --- | --- |
| Unit | Ядро и Scene Model |
| Integration | Команды; сериализация сцен появится после реализации |
| Smoke | Редактор и runtime |
| Regression | Ранее готовые функции |

Для каждого этапа указывать результаты этих групп проверок. Если соответствующая подсистема ещё отсутствует или проверку выполнить невозможно, явно записывать причину; отсутствие теста не считать успехом. Новые функции покрываются подходящими тестами, ранее готовые проверяются на регрессии.

Проверки дополняют критерии приёмки из [ROADMAP.md](ROADMAP.md). Учитывать чистую сборку, Windows-пути, Unicode, UTF-8 и отсутствие сети. В текущей среде CMake/CTest/Ninja/MSVC доступны из Visual Studio 2022 Developer PowerShell x64. Чистые сборки и другие платформы проверяются отдельно и не считаются покрытыми инкрементальным тестовым каталогом.

## Графика

Использовать визуальные эталонные снимки с допустимыми отклонениями. Метрика сравнения и численные допуски пока не определены. Для воспроизводимости фиксировать тестовую сцену, настройки и окружение захвата; сохранять результат сравнения и выявленные отличия. Изменение эталона не должно скрывать необъяснённую регрессию.

## Производительность

Использовать фиксированные тестовые сцены и измерять FPS/frame time, память, загрузку и размер сборки. Фиксировать окружение, настройки и метод измерения, чтобы сравнения были воспроизводимыми.

Целевые бюджеты утверждаются отдельно. Пока бюджет не утверждён, измерение является наблюдением, а не подтверждением достижения целевой производительности.

## Сохранения

Обязательны round-trip сохранения/загрузки, миграции, прерывание записи, неверная версия, отсутствующие объекты, повторная загрузка и проверка checkpoint.

Проверки дополняют [SAVE_SYSTEM.md](SAVE_SYSTEM.md): выборочная запись, повреждённые файлы, резервное восстановление, смерть/respawn, перезапуск игры и стабильные runtime-ID динамических объектов. Проверять сохранность выбранных данных и отсутствие исключённых полей в сохранении.

## Безопасность и зависимости

Проверять валидацию путей, границы памяти, обработку недоверенных ассетов и скриптов, права AI и лицензии сторонних библиотек. Конкретные средства анализа и тестирования выбираются при реализации соответствующего подэтапа; они пока не установлены и не настроены.

Для AI учитывать ограничения из [AI_INTEGRATION.md](AI_INTEGRATION.md). Проверка лицензий документируется отдельно от результатов исполняемых тестов. Наличие проверок не гарантирует отсутствие ошибок или уязвимостей.

## Обязательная документация

Целевой комплект документов:

- README.md в корне проекта.
- docs/ARCHITECTURE.md.
- docs/ROADMAP.md.
- docs/STATUS.md.
- docs/DECISIONS.md.
- docs/TESTING.md.
- docs/COMMAND_API.md.
- docs/FILE_FORMATS.md.
- docs/SAVE_SYSTEM.md.
- docs/TEMPLATE_GUIDE.md.
- docs/BUILD_GUIDE.md.

Это перечень обязательных документов, а не утверждение об их полноте. COMMAND_API создан в подэтапе 01.4; FILE_FORMATS и TEMPLATE_GUIDE пока отсутствуют. Остальные документы также должны получать содержательное наполнение по мере реализации соответствующих функций.

## Готовность функции и отчёт

Каждая готовая функция должна иметь документацию пользователя, пример, тест и известные ограничения. Одного описания запланированной функции недостаточно.

В отчёте подэтапа указывать изменённые файлы, работающее поведение, команды и окружение проверки, результаты тестов, пропущенные проверки с причинами, известные проблемы и следующий рекомендуемый подэтап. После отчёта остановиться до ручного подтверждения пользователя.

## Подэтап 02.1
Добавлен optional astro_editor: окно, docking, меню и project.astro. CTest 6/6 на момент завершения 02.1. Команды и ограничения: [отчёт 02.1](reports/02.1.md).

### Проверка безопасности project.astro (исправление 02.1)

`editor.smoke` проверяет round-trip UTF-8 имени с Ω, отказ создавать проект в существующем каталоге с контрольным файлом без изменения его содержимого и сохранение текущего проекта после открытия файла с неподдерживаемой версией. Это интеграционная smoke-проверка редактора, а не отдельный unit-тест формата.

## Подэтап 02.2

`scene.unit` проверяет UTF-8 имена, создание сущностей и parent links, отклонение пустых имён, неизвестных родителей, циклов и удаления родителя без явного recursive-флага, а также удаление поддерева без висячих ссылок. `editor.smoke` проверяет модель с root/child entity, окно редактора, docking Scene View/Hierarchy и графический вывод. Полный CTest после изменений: 7/7. Сохранение сцены и визуальный image-diff пока не реализованы.

## Подэтап 02.3

`scene.unit` проверяет предел длины и invalid UTF-8 при создании сущностей. `scene.command.integration` проверяет схему Name/ID, default/required/read-only metadata, validation-only без изменения модели, command execution, UTF-8 round-trip, неверный тип/ID/версию, пустое/слишком длинное/некорректное значение и отсутствие частичного изменения при отказе. `editor.smoke` проверяет регистрацию команды и применение тестового редактирования через `CommandRegistry`, а также docking и рендеринг Inspector. Регрессия полного CTest: 8/8. Ручное редактирование мышью и image-diff не выполнялись.

## Подэтап 02.4 — сцены и редактор

Интеграционный тест `scene.file.integration` проверяет UTF-8 round-trip, иерархию, продолжение ID после удаления, атомарную замену существующего файла, неверную версию, отсутствующего родителя, цикл, лишние данные, повреждённый UTF-8 и отсутствующий файл. `editor.smoke` проверяет сохранение/открытие, Undo/Redo и то, что открытие файла с неподдерживаемой версией не заменяет активную сцену. Это автоматический smoke, не ручная проверка визуального поведения GUI.

Проверенная Windows x64 конфигурация: Visual Studio 2022 MSVC, Debug, локальные SDL3/bgfx/ImGui. Команды из Developer PowerShell:

```powershell
cmake --build build/stack-spike --parallel 4
ctest --test-dir build/stack-spike --output-on-failure
```

Последний прогон: сборка успешна (`ninja: no work to do`), CTest 9/9 passed. Сериализация не проверяет принудительное прерывание записи и не содержит миграций/резервной копии.

## Подэтап 03.2 — Asset Registry и импорт

`assets.hash.unit` проверяет SHA-256 по эталонным векторам пустой строки и `abc`. `assets.registry.integration` создаёт отдельный временный project и проверяет PNG/JPEG metadata, UTF-8 source path, stable ID и индекс после reopen, CRLF, dedup повторного импорта, явный reimport при смене содержимого, missing source report, восстановление повреждённого cache entry, rejection traversal/unsupported/corrupt PNG, missing ID и неизменность исходного файла/повреждённого индекса. Symlink cache проверяется, если ОС разрешает создать ссылку без дополнительной привилегии. Полный CTest после реализации: 11/11.

## Подэтап 03.1 — Transform и миграция схемы

`scene.unit` проверяет обязательный Transform, default scale, Component ID lookup, принятие конечных значений и отклонение бесконечности. `scene.file.integration` проверяет точный round-trip Transform и Component ID, чтение Astro Scene v1 с default Transform, запись мигрированного документа как v2 с сохранением нового ID, и диагностику неизвестного компонента. Полный регрессионный CTest: 9/9.

## 03.3 результаты

Windows x64, MSVC 14.44, Debug, BGFX D3D11: `cmake --build build/stack-spike --parallel 4` успешно; CTest 11/11 успешно (`build/03.3-build.log`, `build/03.3-ctest.log`). Покрыты SpriteRenderer command validation/Undo/Redo и Scene v3 serialization. `editor.smoke` импортирует собственный PNG, проверяет WIC decode/BGFX texture upload и scene round-trip, плюс запуск UI и project/scene regression. Визуальный pixel-diff эталон не снимается.

## 03.4 результаты

Полная Windows x64/MSVC Debug сборка успешна; CTest 13/13. `prefab.unit` покрывает локальные ID, parent, root и hierarchy cycle validation. `prefab.integration` проверяет file round-trip, nested instantiate, graph cycle rejection без изменения Scene, Scene v4 persistence, command Undo/Redo, prefab source update, сохранение EntityId и override, повторное update после загрузки. См. `build/03.4-build.log` и `build/03.4-ctest.log`. Нет отдельного editor smoke для prefab authoring, так как UI в 03.4 не добавлялся.

## 03.5 результаты

`assets.registry.integration` теперь проверяет graph save/load, cycle rejection, closure, упаковку reachable assets, повторное использование cache, ремонт повреждённого артефакта и различие target tag. Полная MSVC Debug сборка прошла; CTest 13/13. `build/03.5-build.log` и `build/03.5-ctest.log`. Не проверялись межплатформенная сборка, декодирование/перекодирование текстур и визуальные golden images: код сохраняет байты исходных image payload.



## 04.1 результаты

`core.unit` покрывает fixed-step TimeService и paused manual step. `runtime.session.unit` проверяет копирование Scene, неизменность authoring state, переходы, число шагов, Pause/Resume/Step/Stop, ошибки Result и исключения callback. Windows x64/MSVC Debug сборка успешна; полный CTest: 14/14. `editor.smoke` прошёл регрессионно, но Play UI не реализован.

## 04.2 результаты

`input.mapping.unit` проверяет bindings, alternative sources, signed axes, deadzone, digital edge transitions, frame reset, transient mouse delta, invalid controls and device clearing. `input.sdl.adapter.smoke` injects SDL3 key, mouse, wheel, gamepad button/axis, removal, and window-focus-loss events without physical hardware. Windows x64/MSVC Debug build successful; full CTest **16/16**. `editor.smoke` passed regression. Physical keyboard/mouse/controller interaction and non-Windows adapters were not tested.

## 04.3 результаты

`camera.rig.unit` проверяет Custom pose, mode presets, target follow, frame-delta smoothing, zero/invalid delta, bounds, zoom clamp, rotation inheritance, missing target and invalid settings without changing pose. Полный CTest — 17/17; `editor.smoke`/graphics regression прошли, но camera image output отсутствует, так как renderer ещё не подключён.

## 04.4 результаты

`runtime.interaction.integration` проверяет Requested/Activated/Rejected event order/sequence, registered/duplicate/missing behaviors, enabled-state, in/out-of-range activation, callback mutation isolation on Runtime Scene, Result error and thrown exception diagnostics. Полный Windows x64/MSVC CTest — 18/18; editor/graphics smoke прошли regression, но визуальный interaction test не выполнялся.

## 05.1 результаты

`runtime.physics2d.integration` проверяет gravity/fixed-step movement, solid floor correction, velocity stop, Enter/Stay/Exit sequence, trigger overlap without correction, invalid values, static velocity rejection, one-SceneId binding, wrong-scene rejection and authoring/runtime Scene isolation. Полный Windows x64/MSVC CTest — 19/19; editor/graphics smoke regressions passed. Нагрузочное масштабирование, CCD/tunneling scenarios and visual collision rendering are not tested or implemented. Logs: `build/05.1-build.log`, `build/05.1-ctest.log`.

## 05.2 результаты

`runtime.game_ui.unit` проверяет экранные действия, UTF-8/ID validation, HUD CRUD, bool/number/choice settings, диапазоны, choices и typed setting event. `runtime.game_ui.integration` проверяет запуск/пауза/возобновление RuntimeSession через UI model, fixed-step suppression, переходы Settings и возврат в меню без изменения authoring Scene. `runtime.game_ui.visual.smoke` создаёт скрытое SDL3 окно, рисует шесть экранных кадров, проверяет ImGui vertices и сравнивает main-menu BMP с эталоном: MAE ≤1.5/255; не более 1% пикселей могут отличаться более чем на 12/255 по каналу. Полный Windows x64/MSVC CTest с `ASTRO_BUILD_GAME_UI_DEMO=ON` и включёнными graphics smoke: **22/22**. Отдельная чистая headless-конфигурация (без Editor/SDL3/ImGui) собралась с нуля и прошла **18/18** тестов; в ней работают два новых теста backend-neutral модели, а graphics smoke отсутствуют. Другие экраны не имеют pixel-golden эталонов; ручной UX review не выполнялся. Логи: `build/05.2-baseline-build.log`, `build/05.2-baseline-ctest.log`, `build/05.2-configure.log`, `build/05.2-build.log`, `build/05.2-ctest.log`, `build/05.2-headless-configure.log`, `build/05.2-headless-build.log`, `build/05.2-headless-ctest.log`.

## 05.3 результаты

`runtime.puzzle.unit` проверяет границы размера/палитры, детерминированный board, invalid moves без мутации, legal match resolution, cascades, refill, points/level thresholds; также проверяет animation keyframe validation, endpoint clamping и linear interpolation. `runtime.audio.sdl.smoke` открывает SDL3 dummy playback stream и отправляет синтезированный cue. Полная Windows x64/MSVC Debug сборка `build/stack-spike` успешна; CTest **24/24** прошёл (включая `stack_spike.smoke`, `runtime.game_ui.visual.smoke`, `runtime.audio.sdl.smoke`, `editor.smoke`). Чистый headless configure/build без SDL/ImGui прошёл; CTest **19/19**. Базовая проверка перед изменением: 22/22. Физические speakers, visual puzzle interaction, другие audio backends и pixel-golden для игровой доски не проверялись. Логи: `build/05.3-build.log`, `build/05.3-ctest.log`, `build/05.3-headless-configure.log`, `build/05.3-headless-build.log`, `build/05.3-headless-ctest.log`.

## 05.4 результаты

`runtime.save.integration` проверяет explicit field selection/исключения, UTF-8 round-trip, numeric/bool values, slot bounds/metadata, reopen store, repeated load idempotence, profile fingerprint/version и game version rejection without Scene mutation, missing entities/components, bad checksum, unsupported format version, backup fallback and orphan temporary file. Windows test additionally blocks destination replacement by a handle without delete-sharing, then confirms the prior committed slot remains loadable. Baseline MSVC x64 Debug was clean: optional profile CTest **24/24**, headless **19/19**. After implementation, optional profile build and full CTest **25/25**; headless build and CTest **20/20**. No process was killed during actual disk I/O; interruption was simulated by a blocked atomic replacement and an abandoned partial temp artifact. Schema migrations remain deferred; v1 rejects unsupported versions. Checkpoint/respawn behavior is covered by 05.5 below. Logs: `build/05.4-baseline-build.log`, `build/05.4-baseline-ctest.log`, `build/05.4-baseline-headless-build.log`, `build/05.4-baseline-headless-ctest.log`, `build/05.4-build.log`, `build/05.4-ctest.log`, `build/05.4-headless-build.log`, `build/05.4-headless-ctest.log`.

## 05.5 результаты

`runtime.checkpoint.integration` проверяет XY AABB boundary, actor entry/exit, edge-triggering, one-shot consumption, condition rejection/retry after re-entry, duplicate/missing registrations, active checkpoint selection/unregister, fallback respawn, and authoring/runtime Scene isolation. It also verifies SaveSelectedProfile activation requires a valid context, saves only that profile's fields, restores selected values to the Play Scene before assigning the spawn point, and distinguishes PositionOnly from SelectedProfile respawn. Baseline MSVC x64 Debug: optional **25/25**, headless **20/20**. Final Windows x64/MSVC build and CTest: optional **26/26**, headless **21/21**. A separate production configuration with `BUILD_TESTING=OFF` and `ASTRO_BUILD_CHECKPOINT_RUNTIME=ON` compiled `astro_runtime_checkpoint` successfully without SDL/ImGui. No rendered checkpoint area, physical collision trigger, health/inventory component, process death detection, sound, or editor workflow was tested or implemented. Logs: `build/05.5-baseline-build.log`, `build/05.5-baseline-ctest.log`, `build/05.5-baseline-headless-build.log`, `build/05.5-baseline-headless-ctest.log`, `build/05.5-build.log`, `build/05.5-ctest.log`, `build/05.5-headless-build.log`, `build/05.5-headless-ctest.log`, `build/05.5-runtime-only-configure.log`, `build/05.5-runtime-only-build.log`.

## 05.6 результаты

Baseline before changes, Windows x64/MSVC Debug: optional profile CTest **26/26**; headless **21/21**. `ASTRO_BUILD_WINDOWS_RUNTIME_PACKAGE` requires Windows x64/MSVC and `ASTRO_BUILD_GAME_UI_DEMO=ON`; it packages only `astro_game_ui_demo.exe`, `README-runtime.txt`, and SDL3/Dear ImGui license texts. `runtime.windows.package.clean_start` creates a ZIP, extracts it to a fresh unique directory, checks these files and launches the extracted executable with `--smoke` from that directory. Post-change Debug package profile CTest: **24/24**, including archive smoke. Post-change headless CTest: **21/21**. A separate Release configuration with `BUILD_TESTING=OFF` generated the ZIP, and the same clean-start script passed against it. Release archive size is 1,652,875 bytes and it contains no DLL entries. Logs: `build/05.6-package-configure.log`, `build/05.6-package-build.log`, `build/05.6-package-smoke.log`, `build/05.6-package-ctest.log`, `build/05.6-package-final.log`, `build/05.6-headless-regression.log`, `build/05.6-headless-final.log`, `build/05.6-release-configure.log`, `build/05.6-release-package.log`, `build/05.6-release-final.log`, `build/05.6-release-smoke.log`.

## 06.1 результаты

Windows x64/MSVC Debug baseline перед изменениями был чистым: optional/editor CTest **26/26**, headless **21/21**. После изменений `cmake --build build/stack-spike --parallel 4` прошёл; полный optional/editor CTest — **28/28** (`build/06.1-editor-ctest.log`). Headless build прошёл, CTest — **23/23** (`build/06.1-headless-final.log`). Отдельная Release-конфигурация с `BUILD_TESTING=OFF`, Editor/SDL выключенными и `ASTRO_BUILD_VISUAL_LOGIC=ON` собрала `astro_visual_logic` (`build/06.1-logic-runtime-build.log`). Unit-тесты проверяют типы, валидацию, лимиты, циклы и удаление узлов; integration — детерминированное исполнение, пошаговый trace, ошибку деления на ноль и неполные графы. `editor.smoke` проверяет отображение панели и вычисление встроенного графа; ручная работа мышью по меню не автоматизирована. Граф не сохраняется, поэтому persistence/regression-тестов формата пока нет. Логи baseline: `build/06.1-baseline-editor.log`, `build/06.1-baseline-headless.log`; итоговая сборка: `build/06.1-build.log`.

## 06.2 результаты

Windows x64/MSVC Debug baseline после локальной фиксации 06.1: editor CTest **28/28**, headless **23/23**. После добавления UI document/editor: editor build успешен, полный CTest **30/30** (`build/06.2-editor-ctest.log`); headless build успешен, полный CTest **25/25** (`build/06.2-headless-ctest.log`). `ui.document.unit` проверяет темы, responsive resolution на разных viewports, bounds/UTF-8/element deletion; `ui.binding.integration` проверяет текстовые и видимые Scene bindings, обновление значения, несовместимые ссылки и отсутствие частичных обновлений при stale reference. `editor.smoke` проверяет создание preview model, responsive coordinates, binding refresh и наличие UI Editor panel в отрисованном окне. Pixel-golden для UI Editor и ручная мышиная UX проверка не выполнялись. Нет save/load тестов, так как UI document file persistence не реализована. Logs: `build/06.2-build.log`, `build/06.2-editor-ctest.log`, `build/06.2-headless-build.log`, `build/06.2-headless-ctest.log`.

## 06.3 результаты

Baseline Windows x64/MSVC Debug до изменений: optional/editor CTest **30/30**, headless **25/25**. После изменений Editor build successful, full CTest **31/31**; headless build successful, full CTest **26/26**. `runtime.animation.unit` checks scalar track editing, strict time ordering, finite/magnitude/count bounds, rejected-edit preservation, sample/seek/play/pause/end-stop. Existing `camera.rig.unit` tests cover preset configuration/follow behavior; `editor.smoke` also verifies Timeline panel rendering and ThirdPerson target/pose setup. A separate Release configuration with `BUILD_TESTING=OFF`, `ASTRO_BUILD_ANIMATION_RUNTIME=ON`, and Editor/game UI disabled built `astro_runtime_animation` without SDL/bgfx/ImGui. On the first full CTest invocation, the existing `stack_spike.smoke` did not receive its synthetic key event (`keys=0`); the isolated retry passed, followed by the full 31/31 pass. No pixel-golden or manual camera-view comparison exists because the renderer is not connected. Timeline-to-Scene binding, persistence and game export are not implemented. Logs: `build/06.3-baseline-editor-ctest.log`, `build/06.3-baseline-headless-ctest.log`, `build/06.3-editor-build.log`, `build/06.3-editor-ctest-first.log`, `build/06.3-stack-spike-retry.log`, `build/06.3-editor-ctest.log`, `build/06.3-headless-build.log`, `build/06.3-headless-ctest.log`, `build/06.3-animation-only-configure.log`, `build/06.3-animation-only-build.log`.

## 06.4 результаты

Windows x64/MSVC Debug baseline before edits: editor CTest **31/31**, headless **26/26**. Rebuilt `build/stack-spike`; final editor CTest **33/33** including `save.editor.unit`, `save.editor.integration`, and the Editor smoke; rebuilt `build/05.3-headless`; final headless CTest **28/28**. Unit coverage checks explicit group membership/rules, field flattening, unsupported properties, missing groups, and checkpoint validation. Integration uses actual `SaveStore` and `CheckpointSystem` in a uniquely created OS temp directory, exercises checkpoint entry and selected-profile restore on a Scene copy, then removes only its owned directory. Editor smoke creates a profile/group/checkpoint, runs the restore preview, and confirms that the Save System panel is rendered. A `BUILD_TESTING=OFF` Release configuration successfully built `astro_save_editor` and its runtime dependencies; full `astro_editor` linking could not run because this dependency cache lacks `bgfxRelease.lib`. A manual mouse-driven walkthrough and visual golden comparison were not performed. Profile/group/checkpoint authoring is not persisted; the restore preview supports a profile-backed test only when `entity.name` is selected for the chosen test actor. The initial integration run caught that Scene property commands use a different property key than Save v1's storage key; the isolated test harness was corrected to mutate the copied Play Scene directly, and both final suites passed. Final logs: `build/06.4-editor-build-final.log`, `build/06.4-editor-ctest-final.log`, `build/06.4-headless-build-final.log`, `build/06.4-headless-ctest-final.log`; production configure/build: `build/06.4-editor-production-build.log`, `build/06.4-save-editor-production-build.log`.

## 2D Play foundation before 06.5

Windows 11 x64/MSVC Debug: `build/stack-spike` rebuilt; Editor CTest **35/35**, including `runtime.render2d.unit` and `runtime.2d.playground.smoke`. The smoke uses SDL3's software renderer, reads back a player-color pixel, synthesizes movement through `InputMapping`, checks one fixed update, pause/no-update, one manual step, and Scene-copy isolation. `build/05.3-headless` rebuilt without the SDL Playground; CTest **29/29**. A separate Release configuration with `BUILD_TESTING=OFF` and `ASTRO_BUILD_RENDER2D=ON` built `astro_runtime_render2d` without SDL/bgfx/ImGui. Pixel verification is a single-color smoke check; no scene asset rendering, text/glyph rendering, GPU performance, full visual golden, or non-Windows backend was tested. Logs: `build/06.5-foundation-editor-build-final.log`, `build/06.5-foundation-editor-ctest-final.log`, `build/06.5-foundation-headless-build-final.log`, `build/06.5-foundation-headless-ctest-final.log`, `build/06.5-foundation-render2d-only-build.log`.

## Hierarchical transforms and project preview follow-up

`runtime.scene.render2d.integration` checks multi-level XY transform composition, including rotated non-uniform parent scale (affine/shear output), negative determinant, local child offset, hidden components, missing assets, invalid pixels-per-unit, and atomic draw-list failure. `runtime.2d.project.preview.smoke` creates an isolated serialized project, invokes the normal Windows-Unicode CLI against a Unicode project path, renders its cached PNG through WIC/SDL, checks path traversal rejection, and verifies SHA-256 stability for its scene, asset source, cache, and registry index. Windows x64/MSVC Debug: Editor/optional CTest **37/37**, headless regression **30/30**. Release production targets `astro_runtime_render2d` and `astro_scene_render2d` build with SDL disabled. Logs: `build/06.7-hierarchy-preview-build.log`, `build/06.7-hierarchy-preview-editor-ctest.log`, `build/06.7-hierarchy-preview-headless-build.log`, `build/06.7-hierarchy-preview-headless-ctest.log`, `build/06.7-hierarchy-preview-renderer-only-build.log`, and `build/06.7-project-preview-security-ctest.log`. WIC rendering was tested on Windows only; no non-Windows decoder or GPU visual golden is covered.

## Editor Scene/Game View renderer integration

Before changes, `build/stack-spike` build succeeded without work and CTest passed **37/37**. After changes, `astro_editor` rebuilt successfully and the full CTest suite passed **37/37**, including `editor.smoke`. The smoke creates an isolated project with a cached PNG SpriteRenderer, exercises a copied RuntimeSession scene, and requires successful Scene View and Game View render frames. In a separate `BUILD_TESTING=OFF` Release configuration, `astro_scene_render2d`, `astro_runtime_sdl_render2d`, and `astro_runtime_sdl_wic_image` all built successfully. View rendering uses an SDL software surface uploaded each frame to bgfx; no visual golden, performance measurement, or full production Release Editor link was run. Logs: `build/06.8-editor-build.log`, `build/06.8-editor-ctest.log`, `build/06.8-production-renderer-targets.log`.

## Scene/Game View CPU baseline

Run `build/stack-spike/editor/astro_editor.exe --benchmark`. It creates an isolated temporary project and synthetic scenes with 1, 100 and 1000 visible SpriteRenderer components sharing the same cached 1x1 PNG. Each view is 960x540; each scenario has 8 warm-up and 40 measured frames. Times are CPU elapsed time for Canvas preparation, SDL software draw, and bgfx texture upload submission (`bgfx::copy` + `updateTexture2D`); they do **not** include GPU completion or full UI composition. 1000 sprites: Scene 7.995 ms p50 / 9.122 ms p95; Game 7.378 / 9.148 ms. Two full view uploads represent 4,147,200 bytes/frame or 237.305 MiB/s at 60 FPS. This synthetic baseline is not a final performance target. CTest after benchmark addition: **37/37**. Logs: `build/06.9-renderer-benchmark-build.log`, `build/06.9-renderer-benchmark-results.log`, `build/06.9-renderer-benchmark-ctest.log`.

## Direct bgfx Scene/Game View path

The same command now benchmarks transient geometry submission into both bgfx framebuffer views. It reports Canvas/vertex preparation and API submission CPU time separately, and reads asynchronous bgfx GPU frame timer samples when the driver exposes them. In the final 1000-sprite run, Scene p50/p95 is **4.809/5.789 ms**; Game is **4.782/5.618 ms**. Paired GPU frame timing is **0.074/0.135 ms p50/p95** (40 samples in this run). No full-frame host upload occurs; transient sprite vertex/index data for two 1000-sprite views is 184,000 bytes/frame. The paired p50 CPU sums to 9.591 ms versus the previous 15.373 ms baseline. This excludes UI composition and vsync, and uses one repeated 1x1 texture on D3D11 Debug. Full CTest: **37/37**. Log: `build/06.10-gpu-renderer-benchmark.log`.

## 06.11 visual and dense-scene checks

`editor.smoke` creates an isolated three-sprite scene with distinct PNG AssetIds: opaque red, half-alpha green and opaque blue. It requests two window sizes during the 90-frame run, then requests a bgfx backbuffer TGA. The test reads the capture and requires at least 8 pixels in each expected color class (BGRA opaque red/blue and green blended over the `#121822` view clear color). Capture and project are deleted from their unique temporary directory after validation. This is a color-predicate regression, not a fixed full-frame golden or per-view diff.

Run `build/stack-spike/editor/astro_editor.exe --benchmark` for 1, 100, 1000, 5000 and 10000 SpriteRenderer entities at 960x540. Runs through 1000 use 8 warm-up + 40 measured frames; 5000/10000 use 4 + 12 to keep stress checks bounded. Result log: `build/06.11-dense-benchmark.log`. Windows x64/MSVC Debug D3D11 at 10k: Scene p50/p95 **132.871/144.285 ms**, Game **130.929/137.712 ms**, paired GPU timer **0.108/0.113 ms**. CPU geometry preparation dominates and misses a 60 FPS budget at that load; results are hardware/build-specific, not approved performance targets.

Release check: `cmake --build build/06.4-editor-production --target astro_scene_render2d astro_runtime_render2d --parallel 4` passed. Full `astro_editor` link was attempted but cannot complete until the local bgfx cache provides `bgfxRelease.lib`; it currently contains only `bgfxDebug.lib`. Logs: `build/06.11-release-build.log` (Editor link blocked), `build/06.11-release-renderer-build.log` (renderer targets passed).

## 06.12 dense-scene transform profiling and Release benchmark

The benchmark prints p50 stage times for Scene composition, camera bounds, vertex/index geometry generation, transient allocation/copy and bgfx submission. Before optimization, 10k Debug Scene composition was 136.750 ms of 142.218 ms total; Game composition was 135.800 ms of 141.326 ms. `Scene::transform()` performed a linear `Scene::find()` for every sprite, creating O(N²) work. After replacing this with a per-call EntityId index and vector-backed cached parent world matrices, and adding exact zero-rotation/axis-aligned math fast paths, the same Debug benchmark reported Scene/Game totals 26.086/24.348 ms p50 at 10k. Existing hierarchy/affine integration tests plus full CTest passed **37/37** (`build/06.12-optimized-debug-ctest.log`).

For a complete local Release build, use an MSVC Developer Command Prompt and first build the already checked-out bgfx dependency solution:

```powershell
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" build\spike-deps\bgfx\.build\projects\vs2022\bgfx.sln /t:Build /p:Configuration=Release /p:Platform=x64 /m
cmake --build build\06.4-editor-production --target astro_editor --parallel 4
build\06.4-editor-production\editor\astro_editor.exe --smoke
build\06.4-editor-production\editor\astro_editor.exe --benchmark
```

This produces `bgfxRelease.lib`, `bimgRelease.lib`, `bimg_decodeRelease.lib` and `bxRelease.lib` in the local dependency cache. The final optimized Release D3D11 run at 10k measured Scene **4.913/7.184 ms p50/p95**, Game **4.682/7.240 ms**, paired GPU frame **0.114/0.195 ms**. The sum of view CPU p50 is 9.596 ms; it excludes ImGui composition and vsync. Release Editor smoke passed, but Release CTest was configured off. Results/logs: `build/06.12-baseline-debug-benchmark.log`, `build/06.12-profile-stages.log`, `build/06.12-optimized-debug-benchmark.log`, `build/06.12-final-release-benchmark.log`, `build/06.12-final-release-smoke.log`, and `build/06.12-bgfx-release-dependencies.log`.

## 06.13 representative full-frame Release profile

Run `build\06.4-editor-production\editor\astro_editor.exe --benchmark`. In addition to 1/100/1000/5000/10000 sprite stress profiles, the command creates an isolated temporary project with chunked tiles, alpha overlays and mixed world/effects. Each representative scene uses 24 warm-up and 48 measured editor frames. The full host frame includes SDL event polling, Editor UI construction, Scene and Game framebuffer views, and `bgfx::frame()`; the report also separates Editor CPU before bgfx, Scene/Game CPU, bgfx frame call, BGFX frame interval and host wall time. VSync remains on, so total wall time estimates the observed interactive frame cadence and must not be read as uncapped throughput. BGFX latency counters can be unavailable on the active driver; the BGFX frame timer alone is not a pure GPU execution measurement.

Recorded Windows x64/MSVC Release D3D11 values: host wall p50/p95 **16.672/17.518 ms** chunked tile world, **16.634/17.319 ms** alpha overdraw, **16.652/17.551 ms** mixed world/effects. `editor_cpu_before_bgfx_frame` p50 is **1.89–1.98 ms**, and the combined two-view CPU p50 is **0.26–0.41 ms**. The difference is primarily `bgfx::frame()` waiting under VSync (**14.61–14.76 ms p50**). These generated scenarios have 328–384 sprites and 8 textures; there are no tracked real project scenes in this checkout. Full command output: `build/06.13-release-representative-full-frame.log`.

Post-change Debug validation: Editor target builds, but the all-target build failed while linking `astro_2d_playground` (`LNK1104 astro_runtime_sdl_render2d.lib`; the archive exists under `engine\runtime` while the emitted link command searches relative to the build root). CTest then reported **35/37 passed**: playground smoke could not start because its executable was not produced, and project-preview smoke failed for the same missing executable. The other 35 tests, including Editor smoke, passed. This generated link-path issue blocks a clean all-target Debug regression result; do not count it as a successful 37/37 run. Release Editor build and the complete benchmark command succeeded. Logs: `build/06.13-release-profile-build-final.log`, `build/06.13-release-representative-full-frame.log`.

## 06.14 Debug link fix and real-scene profile availability

The 06.13 CTest issue was corrected in `engine/runtime/CMakeLists.txt`: SDL runtime renderer and WIC adapter targets now build when Editor tests enable the 2D playground fixture, even if standalone `ASTRO_BUILD_2D_PLAYGROUND` remains off. This makes CMake emit the actual target paths under `engine\runtime` instead of bare unresolved library names.

```powershell
cmake -S . -B build/stack-spike
cmake --build build/stack-spike --parallel 4
ctest --test-dir build/stack-spike --output-on-failure -j 4
```

On Windows x64/MSVC Debug, configure and all-target build passed; CTest passed **37/37** in **6.23 seconds**. Logs: `build/06.14-debug-full-build.log`, `build/06.14-debug-full-ctest.log`.

No serialized project scene or project file (`*.scene`, `*.astro-scene`, `*.astroproj`, `*.astro-project`) was found in the checkout or under `C:\Users\zheka\Desktop\gpt`. Consequently, this step did not claim a real-project profile and did not substitute the generated benchmark scenes. To measure real content, make the project directory or scene file available in the workspace and identify the entry scene.

## 06.5 Puzzle snapshot unit and regression

`runtime.puzzle.unit` now round-trips a `PuzzleGame` snapshot, checks board metadata and progress, resumes a second copy and compares legal/rejected move outcomes and resulting random refills, and rejects an incomplete snapshot. The snapshot includes the `std::mt19937` state so restore does not restart the refill sequence from the initial seed. On Windows x64/MSVC Debug, target build and focused unit passed; full build and CTest passed **37/37** in **9.05 seconds**. Logs: `build/06.5-puzzle-snapshot-build.log`, `build/06.5-full-build.log`.

This verifies only in-memory runtime snapshot/restore. Project serialization, SaveStore slots/profile selection, Editor template creation and playable GUI smoke remain future T01 work.

## 06.6 SaveStore custom-field compatibility

`runtime.save.integration` checks that explicit `string`/`double`/`bool` custom profile keys serialize to `ASTRO_SAVE 2`, round-trip (including UTF-8), and contribute to slot preview counts. It rejects unsafe/duplicate profile keys, missing/extra keys, type mismatch and non-finite values. It verifies a changed custom selection is rejected without changing the Scene or caller map, and the existing Scene-only save/load coverage continues to exercise v1. On Windows x64/MSVC Debug, focused save integration passed **1/1**; full build/CTest for this slice: **37/37**. Logs: `build/06.6-save-custom-fields-focused.log`, `build/06.6-save-custom-fields-build.log`, `build/06.6-save-custom-fields-ctest.log`.

The 06.6 test did not cover PuzzleSnapshot serialization, schema migration, editor authoring, or process-restart smoke. PuzzleSnapshot-to-slot coverage is recorded below for 06.7.

## 06.7 PuzzleSnapshot SaveStore integration

`runtime.puzzle.save.integration` uses the optional `astro_runtime_puzzle_save` adapter. It saves and restores a progressed board including score, level, dimensions, tile palette and RNG stream through the explicitly selected `puzzle.snapshot` field. It also round-trips a selected Scene property and another custom value, compares the deterministic next move/refill, rejects an unselected key, wrong selected type, unsupported snapshot version and malformed tile payload, and verifies payload failure does not publish the candidate Scene. Windows x64/MSVC Debug focused result: **1/1 passed**; baseline before changes was **37/37**. Full post-change build/CTest results are recorded in [report 06.7](reports/06.7-puzzle-save-adapter.md).

The payload is version 1 with no migration path yet. This does not test app process restart/export packaging or editor authoring.

## 06.15 Puzzle Game View smoke

`editor.smoke` first captures the existing Scene/Game sprite visual regression, then starts the optional Puzzle mode in Game View. It verifies that the board is drawable, queues a deterministic legal neighboring-cell swap, advances it through a fixed runtime step, pauses and confirms queued input does not mutate Puzzle state, executes exactly one `Step`, resumes, and checks that the editor's authored Scene remains unchanged. The graphical test runs against bgfx/D3D11 on the Windows test machine; it does not verify other render backends or physical mouse input.

On Windows x64/MSVC Debug, the focused Editor smoke passed **1/1** in **3.28 seconds**; full CTest passed **38/38** in **7.98 seconds**. Build and test logs: `build/06.15-puzzle-game-view-build.log`, `build/06.15-puzzle-game-view-focused.log`, `build/06.15-puzzle-game-view-full-ctest.log`. Commands are recorded in [report 06.15](reports/06.15-puzzle-game-view.md).

## 06.16 Puzzle SaveStore Game View smoke

The same `editor.smoke` opens a SaveStore in its temporary smoke project, uses the Editor's explicitly selected `puzzle.snapshot` profile, saves the current progressed board, changes it with a legal move, loads the selected slot and checks exact PuzzleSnapshot equality before continuing the Pause/Step test. This exercises the same manual save/load handlers used by the UI. The test directory is removed with the smoke-owned temporary project; it never accesses the user's SDL preference directory.

On Windows x64/MSVC Debug, full build passed; focused `editor.smoke` passed **1/1** in **3.61 seconds**; full CTest passed **38/38** in **7.95 seconds**. Logs: `build/06.16-puzzle-save-view-build.log`, `build/06.16-puzzle-save-view-focused.log`, `build/06.16-puzzle-save-view-full-build.log`, `build/06.16-puzzle-save-view-full-ctest.log`. See [report 06.16](reports/06.16-puzzle-save-game-view.md).

## 06.17 Project-scoped Puzzle save settings smoke

`editor.smoke` checks that a missing sidecar produces stable project-specific defaults, two project roots resolve to distinct subdirectories, UTF-8 profile/path settings round-trip through `.astro/puzzle-save.settings`, and a `../outside` update is rejected without replacing the previously valid settings. The Game View's Puzzle Save Settings section is opened and asserted during smoke. The following save/load check uses the project profile and the isolated smoke-owned slot directory, then verifies PuzzleSnapshot restore and existing Pause/Step behavior. The user SDL preference directory is never touched by smoke.

Baseline on Windows x64/MSVC Debug before changes: build passed, CTest **38/38** in **7.88 s**. After changes: Editor build and full build passed; focused `editor.smoke` **1/1** in **3.43 s**; full CTest **38/38** in **8.01 s**. Logs: `build/06.17-project-puzzle-settings-baseline-build.log`, `build/06.17-project-puzzle-settings-baseline-ctest.log`, `build/06.17-project-puzzle-settings-build.log`, `build/06.17-project-puzzle-settings-focused.log`, `build/06.17-project-puzzle-settings-full-build.log`, `build/06.17-project-puzzle-settings-full-ctest.log`. See [report 06.17](reports/06.17-project-puzzle-save-settings.md).

## 06.18 Puzzle authored level tests

`runtime.puzzle.unit` checks exact initial-board creation and invalid tile rejection. `runtime.puzzle.level.integration` writes/reads a versioned project level with UTF-8 name and exact board equality; it rejects traversal IDs, invalid UTF-8, incomplete boards, malformed files and unknown versions. `editor.smoke` keeps existing SaveStore/Pause/Step coverage, opens the authoring panel, round-trips an isolated project level and launches its exact board. Authored-level progress Save/Load is intentionally disabled while its level ID is not part of the slot profile.

Baseline Windows x64/MSVC Debug build was already current and CTest passed **38/38** in **72.75 s**. After changes, full build passed, focused Puzzle unit/file integration/Editor smoke passed **3/3** in **3.15 s**, and full CTest passed **39/39** in **6.13 s**. Logs: `build/06.18-puzzle-level-build.log`, `build/06.18-puzzle-level-focused-ctest.log`, `build/06.18-puzzle-level-full-ctest.log`. See [report 06.18](reports/06.18-puzzle-level-authoring.md).
## 06.19 Authored-level progress isolation

`runtime.puzzle.save.integration` verifies the selected identity key and snapshot can be saved; a wrong expected level ID returns `VersionMismatch` without changing the caller Scene; matching load restores the snapshot and does not expose the internal identity field as arbitrary custom state; unsafe IDs are rejected. `editor.smoke` saves an authored level, verifies the level-specific `PuzzleLevels/<ID>` namespace, rejects a different active ID without changing the board, and restores the matching slot. These tests use only a unique smoke-owned temporary directory; the user's SDL preference directory is not touched. On Windows x64/MSVC Debug, focused tests passed **2/2** and full CTest passed **39/39** in **5.35 s**. See [06.19 report](reports/06.19-level-scoped-progress.md) for exact commands and logs.
## 06.20 Puzzle level catalog

`runtime.puzzle.level.integration` covers deterministic catalog order, valid/malformed entries, create-only collision behavior, duplicate content and source preservation, ID rename, removal of the old path only after publication, and rename collision preservation. `editor.smoke` uses a temporary project to exercise catalog refresh/open plus duplicate and rename before launching the level and continuing the existing per-level save/load smoke. No user project is modified. Windows x64/MSVC Debug focused result: **3/3** in **3.36 s**; full CTest: **39/39** in **6.99 s**. Commands and logs are recorded in [06.20 report](reports/06.20-puzzle-level-catalog.md).

## 06.22 Puzzle campaign parser and project-file API

`runtime.puzzle.campaign.integration` validates UTF-8 parse/serialize round-trip, explicit presentation order and rule order, version/condition/record/count/index strictness, malformed UTF-8, file-size bound, invalid and duplicate IDs, start membership, threshold validity/order, defaults and reachability/cycle rules. Project integration creates real temporary Puzzle levels and verifies campaign read/write, missing-reference rejection, ID/filename match, traversal rejection, and replacement. Related regression tests: `runtime.puzzle.unit`, `runtime.puzzle.level.integration`, and `runtime.puzzle.save.integration`.

Atomic-write failure injection, level-rename reference protection, and a v1 migration (none is defined) remain untested. The test owns and removes a unique temporary directory. See [06.22 report](reports/06.22-puzzle-campaign-parser.md).

## 06.23 Puzzle campaign runtime transition resolver

The campaign integration test covers score resolution at the highest and next lower threshold, DEFAULT fallback for a score below all thresholds, terminal END, rejection of a completed ID outside the campaign, and one-edge semantics (resolving a destination requires a separate call). Resolver tests are pure data checks; they do not launch/load levels. Editor authoring and automatic progression orchestration remain unimplemented. Windows x64/MSVC Debug focused Puzzle tests passed **4/4**; full CTest passed **40/40** in **9.00 s**. Exact commands: [06.23 report](reports/06.23-puzzle-campaign-resolver.md).

## 06.24 Puzzle campaign runtime session

`runtime.puzzle.campaign.integration` creates real authored level files and a campaign in a unique temporary project. It checks START loading, invalid early completion, move forwarding and target completion, score-threshold transition into the selected level, DEFAULT loading, and END behavior (retain final board/score, reject more moves/completion). It also removes the next-level test asset after session start and verifies a failed load preserves the current completed game; after restoring the fixture, retry loads the target. A new session explicitly starts at START after END. This does not load engine Scenes, write progress, or exercise Editor UI. Exact focused/full commands and results: [06.24 report](reports/06.24-puzzle-campaign-session.md).

## 06.25 Puzzle campaign Game View smoke

`editor.smoke` creates two authored levels and a campaign under its unique temporary project, launches it through the same campaign-start handler used by the Game View button, queues legal tile input, and advances it through the `RuntimeSession` fixed-step callback. The smoke invokes the shared Continue handler to verify next-level loading, then verifies `DEFAULT END`, final-board retention, and rejection of further moves. Campaign board rendering must occur in the view. The smoke is programmatic and does not synthesize physical mouse clicks on ImGui buttons. Campaign file authoring and progress persistence were added in later substages 06.27 and 06.31.

Windows x64/MSVC Debug: `astro_editor` build passed; focused `editor.smoke` passed **1/1** in **3.12 s**; all-target build reported `ninja: no work to do`; full CTest passed **40/40** in **5.79 s**. Exact report and commands: [06.25](reports/06.25-puzzle-campaign-game-view.md).

## 06.26 Campaign browser and link diagnostics

`runtime.puzzle.campaign.integration` verifies sorted catalog enumeration of valid and malformed campaign files, per-reference valid/missing status, and retention of a structurally valid campaign definition when a referenced level asset is absent. Existing strict `PuzzleCampaignFile::read`/runtime start behavior continues to reject missing references. `editor.smoke` opens the browser against a temporary project and renders a selected broken link diagnostic; it also exercises campaign launch/progression independently. No project content is modified by enumeration.

Windows x64/MSVC Debug: focused `runtime.puzzle.campaign.integration` and `editor.smoke` passed **2/2** in **3.04 s**; all-target build reported `ninja: no work to do`; full CTest passed **40/40** in **7.94 s**. Exact commands: [06.26 report](reports/06.26-puzzle-campaign-browser.md).

## 06.27 Campaign authoring and level rename links

`runtime.puzzle.level.integration` creates a valid campaign referencing an authored level and verifies rename refusal names the campaign and preserves source/destination files. After the test-owned campaign is updated away, rename succeeds. A malformed campaign also blocks rename, and the source stays intact. `runtime.puzzle.campaign.integration` remains the strict campaign parser/file regression. `editor.smoke` checks the campaign browser and authoring section are drawn and retains the earlier missing-link and Game View progression checks. This smoke is programmatic and does not synthesize ImGui clicks; UI save interaction is not end-to-end click tested.

Focused Debug tests passed **3/3** in **6.40 s**; the final full Debug CTest passed **40/40** in **5.35 s** after the last UI adjustment. Build and exact commands are recorded in [06.27 report](reports/06.27-puzzle-campaign-authoring-rename.md). Tests use an isolated temporary project; no user campaign or level files are changed.
# 06.28 Локализация Windows Editor

`editor.localization.unit` проверяет English fallback, наличие русских переводов у прямых видимых строк ImGui, стабильный ID окна, чтение/запись обоих языков и отказ на неизвестной версии/языке. `editor.smoke` запускает Editor на русском и проверяет, что окно настроек отрисовано. Smoke не изменяет реальный SDL user preference. Windows x64/MSVC Debug полный CTest: **41/41** за **6.31 s**; полный лог: `build/localization-full-ctest.log`. Это не проверка перевода сообщений движка, драйвера, SDL Game UI demo или текста пользователя. Руководство: [LOCALIZATION.md](LOCALIZATION.md), подробности: [отчёт](reports/06.28-editor-russian-localization.md).

# 06.29 Runtime UI и диагностики

`runtime.game_ui.localization.unit` проверяет стабильные `en`/`ru`, переводы меню/настроек, известные ошибки GameUiModel/adapter, безопасное копирование произвольного UTF-8 string_view и сохранение неизвестного текста с русской меткой. Изменённый `runtime.game_ui.visual.smoke` запускает прежний английский эталон и программно переключает экран Settings на русский и обратно. `editor.localization.unit` проверяет русскую метку неизвестной диагностики, кириллический путь и отсутствие повторной метки на уже русской строке. Focused Debug CTest: **4/4** за **5.41 s** до последней Unicode-path проверки; итоговый полный Debug CTest: **42/42** за **8.66 s**. Точный лог и детали: [отчёт 06.29](reports/06.29-runtime-and-diagnostics-localization.md).

# 06.30 Runtime language preference

`runtime.game_ui.localization.unit` round-trips English/Russian preferences under a Unicode directory, defaults a missing file to English, rejects malformed versions and unsupported language enum values, and checks translated diagnostic templates retain system details. `runtime.game_ui.visual.smoke` exercises the actual setting-change event writer in a unique temporary directory, reads back both language selections and removes only the directory it created. The smoke must not read or overwrite the real SDL user preference. Full results are in [report 06.30](reports/06.30-runtime-language-persistence.md).

## 05.7 — Puzzle в runtime Game UI

`runtime.game_ui.puzzle.smoke` starts the actual SDL/ImGui demo with a hidden window, starts `RuntimeSession`, rejects a non-adjacent selection without changing score, finds a legal move deterministically on copied board state, and submits that pair through the demo's tile selection handler. It checks the Gameplay render generated draw vertices, the existing HUD score matches PuzzleGame, Pause/Resume/return-to-menu transition correctly, and the authoring Scene remains unchanged. `runtime.game_ui.localization.unit` checks the Russian board instruction; the previous `runtime.game_ui.visual.smoke` remains a regression for the menu golden. The smoke does not synthesize OS mouse events or verify a puzzle-board image golden. Windows x64/MSVC Debug full build succeeded; final CTest **47/47** in **7.17 s**. Logs: `build/05.7-debug-full-build.log`, `build/05.7-debug-full-ctest.log`; implementation details: [report 05.7](reports/05.7-puzzle-game-ui.md).

## 05.8 — Authored campaign in standalone Game UI

`runtime.game_ui.campaign.smoke` launches the checked-in project at `samples/ПазлКампания` through the Unicode command-line path, starts a `PuzzleCampaignSession`, queues accepted tile selections and advances them through `RuntimeSession::tick`. It reaches the first target, verifies the explicit continuation loads the authored `finale` level, reaches the second target, follows `END`, and checks the final level and score remain available. The existing `runtime.puzzle.campaign.integration` remains the deeper test for threshold/default resolution and failed-file-load preservation. The smoke does not synthesize OS mouse clicks or persist campaign progress. Baseline before changes: Debug CTest **47/47** (6.12 s). Final Windows x64/MSVC Debug full build succeeded; CTest **48/48** (7.68 s). Focused Puzzle/campaign/Game UI/localization tests: **4/4**. Direct smoke output: `[game-ui-campaign-smoke] start=intro next=finale end=retained score=180 ok`. Logs: `build/05.8-baseline-build.log`, `build/05.8-baseline-ctest.log`, `build/05.8-debug-full-build.log`, `build/05.8-debug-full-ctest.log`; details: [report 05.8](reports/05.8-runtime-puzzle-campaign.md).

## 05.9 — Manual standalone campaign progress slots

`runtime.puzzle.campaign.save.integration` uses isolated Unicode project and user-data directories. It checks explicit profile selection, midlevel deterministic snapshot round-trip, selected Scene field restoration, wrong campaign/profile-schema rejection without partial Scene publication, pending Continue restoration, transition to a second authored level, terminal END round-trip, and changed authored board-rule rejection. `runtime.game_ui.campaign.smoke` exercises the standalone host's actual SaveStore path with the checked-in read-only sample: save/restore a target-complete first level, continue, reach END, then save/restore END. Both tests remove only their own temporary directories. The smoke does not synthesize OS mouse clicks or run a separately launched restart process. Profile migration is not implemented.

## 06.31 — Editor Game View campaign progress slots

`editor.smoke` drives the Game View campaign handlers against a unique smoke project: it starts a campaign, manually saves slot 4, changes progress through a legal fixed-step move, verifies that loading an empty slot fails without changing progress, then loads slot 4 and compares the restored Puzzle snapshot and campaign level. It also checks the expected project-specific user-data path. `runtime.puzzle.campaign.save.integration` remains the deeper adapter/format test for campaign identity, level, END, authored-rule validation and non-mutating failure behavior. The smoke exercises the same handlers as the UI but does not synthesize physical ImGui clicks.

Windows x64/MSVC Release baseline before changes: complete build succeeded; CTest **52/52** in **54.99 s**. After changes, `astro_editor`, `astro_editor_localization_tests`, and `astro_puzzle_campaign_save_tests` built successfully; focused `editor.smoke`, `editor.localization.unit`, and `runtime.puzzle.campaign.save.integration` passed **3/3** in **3.64 s**. Full post-change Release build succeeded and full CTest passed **52/52** in **31.42 s**. Logs: `build/06.31-baseline-release-build.log`, `build/06.31-baseline-release-ctest.log`, `build/06.31-release-build.log`, `build/06.31-final-release-build.log`, and `build/06.31-final-release-ctest.log`.

## 06.33 — Campaign save namespace identity

The `editor.smoke` fixture verifies `resolvePuzzleCampaignSaveDirectory` without creating save files: a campaign ID change resolves to a separate path, an unsafe ID is rejected, and a copied Unicode `.astro/puzzle-save.settings` sidecar resolves to the same namespace as its source. The fixture deletes only its own relocation directory and never touches SDL user data. `runtime.puzzle.campaign.save.integration` remains the adapter regression; this substage adds no migration/copy operation.

Pre-change Release baseline: `astro_editor`/campaign save test targets were up to date, and `editor.smoke` plus `runtime.puzzle.campaign.save.integration` passed **2/2**, **3.92 s**. Final focused Release tests passed **2/2**, **3.37 s**. The full Release build succeeded (`ninja: no work to do` after target rebuild); full CTest passed **52/52**, **53.64 s**. Logs: `build/06.33-baseline-build.log`, `build/06.33-baseline-ctest.log`, `build/06.33-release-build.log`, `build/06.33-release-ctest.log`, `build/06.33-final-release-build.log`, `build/06.33-final-release-ctest.log`.

## 06.32 — Live campaign save/load controls in Editor

Manual Windows x64/MSVC Release UI verification used a unique copied sample project under `%TEMP%`, leaving `samples/ПазлКампания` untouched. The actual Editor window started `starter`, saved slot 0, accepted a legal adjacent swap (score **0→180**), and loaded slot 0; the UI returned to `intro`, score 0, and the original tile arrangement. The `slot-0.astro-save` file was confirmed under the project's hashed SDL user-data path, outside project files. The first UI observation found the default Game View too small, with campaign Save/Load controls clipped. The interactive default was increased and the action row reflowed. The first post-edit smoke run failed its pixel-color check after the unconditional size override changed capture geometry; size override is now omitted for `--smoke` and `--benchmark`.

Before edits, Release target build was current and the three focused tests passed **3/3** in **3.46 s**. After the final layout fix, Release build succeeded and focused `editor.smoke`, `editor.localization.unit`, and `runtime.puzzle.campaign.save.integration` passed **3/3** in **3.48 s**. The complete Release build succeeded (`ninja: no work to do` after target rebuild); full CTest passed **52/52** in **50.85 s**. Logs: `build/06.32-baseline-build.log`, `build/06.32-baseline-ctest.log`, `build/06.32-release-build.log`, `build/06.32-release-ctest.log`, `build/06.32-final-release-build.log`, and `build/06.32-final-release-ctest.log`.

Baseline before edits: Windows x64/MSVC Debug build succeeded and CTest **48/48** (6.42 s), logs `build/05.9-baseline-build.log` and `build/05.9-baseline-ctest.log`. Final commands and full regression results are recorded in [report 05.9](reports/05.9-campaign-progress-save.md).

## 05.6 package refresh after 05.9

This earlier refresh packaged the executable, README and SDL3/Dear ImGui license texts without project files. Its results are retained in [report 05.6 refresh](reports/05.6-package-refresh-after-05.9.md); the later 05.10 package is self-contained for the checked-in example campaign.

## 05.10 — Self-contained Windows runtime campaign package

Baseline before changes: Release build was up to date; package-profile CTest **45/45** in **3.47 s**. The new Release package-profile CTest passed **45/45** in **8.22 s**; focused `runtime.windows.package.clean_start` passed **1/1** in **1.24 s**. Its clean extraction checked executable, relative launcher, README, license texts, and the campaign plus both level files, then ran menu smoke and the bundled campaign save/restore smoke. The exact produced ZIP was also extracted to a separate clean directory; its campaign run reported `save=restore-pending end=save-restore`, and the `.cmd` launcher passed manually when invoked with a different current working directory. The source sample was not modified by test runs. CTest invokes the packaged executable directly for reliable process argument handling; the launcher behavior has a separate manual check. Full commands, artifact SHA-256, paths and logs are in [report 05.10](reports/05.10-self-contained-campaign-package.md).

## 09.1 Local AI Editor API

`scene.command.integration` now checks API version 1.0, deterministic catalog ordering, exact registered Scene command count and metadata fields, plus typed validate/execute through the API facade and the existing Undo/Redo/audit path. Before changes, Debug build was up to date and full CTest passed **42/42** in **7.45 s**. After changes, `cmake --build build\stack-spike --target astro_scene_command_tests --parallel 4` passed and focused CTest `-R "^scene\.command\.integration$"` passed **1/1**. Full regression CTest is run after documentation updates; final result appears in [report 09.1](reports/09.1.md). The test exercises the in-process typed API only; there is no JSON/network transport or security-boundary test.

# 04.12 C# Editor approval gate

The Editor-only `CSharpPlayApproval` captures the current project, Scene, enabled script components, registered AssetIds/types/source SHA-256, C# build fingerprint, and output file paths/SHA-256 values. A prompt is shown before starting ordinary isolated Play. Allow recaptures through AssetRegistry and accepts only an identical snapshot; Cancel and invalid/missing/stale bindings do not grant. Unit coverage verifies disabled scripts are excluded, enabled scripts fail closed when no build exists, empty snapshots are rejected, source/output changes invalidate approval, and revoke clears state. `assets.registry.integration` also captures and approves a valid Scene binding against the test's fresh registered build and verified output hashes. `editor.smoke` and `editor.localization.unit` cover Editor startup/visible translation catalog, but do not synthesize a click through the modal. No C# host load/callback occurs in this stage.

Windows x64/MSVC Debug and Release CTest results are recorded in [04.12 report](reports/04.12-csharp-editor-approval.md).

## 04.13 — C# RuntimeSession lifecycle

`runtime.session.unit` verifies lifecycle order, authored Scene isolation, failed-OnCreate rollback, and reported OnDestroy failures. `runtime.csharp_host.integration` compiles and loads the real sample project binding, verifies the per-unique-asset approval recheck, enabled/disabled component scheduling, OnCreate/FixedUpdate/OnDestroy effects, startup refusal and isolation. `editor.smoke` exercises the standard Editor startup with the optional C# runtime built; it does not synthesize clicks through the approval modal.

Verified on Windows x64/MSVC Release with Editor, Game UI demo, Stack Spike and `ASTRO_BUILD_CSHARP_RUNTIME=ON`: full CTest **45/45** in **39.51 s**; focused lifecycle/approval/localization/Game UI/Editor smoke **7/7** in **4.72 s**. Full Release command (from VS x64 Developer environment):

```powershell
ctest --test-dir build/04.8-release-clean -C Release --output-on-failure
```

Debug with `ASTRO_BUILD_CSHARP_RUNTIME=OFF`, Editor/Game UI/Stack Spike ON: full CTest **43/43** in **15.62 s**. A Debug build with the optional C# host enabled fails to link the SDK-pack `libnethost.lib` because MSVC reports `_ITERATOR_DEBUG_LEVEL` 0 versus 2. Thus the C# host integration is verified in Release only; other platforms and sandboxing are not verified. Build/test logs: `build/04.13-release-rebuild.log`, `build/04.13-release-focused-ctest.log`, `build/04.13-release-ctest.log`, `build/04.13-debug-build.log`, `build/04.13-debug-ctest.log`.

## 04.14 — ScriptBehavior Editor authoring

`scene.command.integration` covers the three typed script component commands, zero/malformed payload rejection, multiple bindings, disabled-by-default, enable/disable, and add/remove Undo/Redo preserving ComponentId and exact component-list order. `editor.smoke` checks the Inspector authoring section is rendered, creates an isolated disabled test binding through `script_behavior.add`, saves and reloads Scene v5, and checks the binding. `editor.localization.unit` checks all new visible strings have Russian translations. `runtime.csharp_host.integration` remains in the Release focused regression to confirm the adjacent lifecycle still passes.

Baseline before edits: Debug full CTest **43/43** (13.95 s); Release+C# full CTest **45/45** (43.76 s). After edits, MSVC x64 Debug build passed; focused tests **3/3** (7.26 s); full CTest **43/43** (27.06 s). Release Editor+C# host build passed; focused tests **4/4** (4.27 s); full CTest **45/45** (46.57 s).

Commands from Visual Studio 2022 x64 Developer environment:

```powershell
cmake --build build/04.8-debug-clean --config Debug
ctest --test-dir build/04.8-debug-clean -C Debug --output-on-failure `
  -R 'scene\.command\.integration|editor\.localization\.unit|editor\.smoke'
ctest --test-dir build/04.8-debug-clean -C Debug --output-on-failure
cmake --build build/04.8-release-clean --config Release
ctest --test-dir build/04.8-release-clean -C Release --output-on-failure `
  -R 'runtime\.csharp_host\.integration|scene\.command\.integration|editor\.localization\.unit|editor\.smoke'
ctest --test-dir build/04.8-release-clean -C Release --output-on-failure
```

The Editor smoke does not automate mouse clicks or exercise a live-project registered-script combo. It verifies the same command path used by the UI, visible Inspector section, and Scene v5 persistence. Adding a disabled reference is allowed for repair/authoring diagnostics; enabling from Inspector requires an exact current registry/build match. The command layer itself has no project Registry dependency, and Play approval remains the runtime execution boundary. Logs: `build/04.14-{baseline-debug-build,baseline-debug-ctest,baseline-release-build,baseline-release-ctest,debug-build,debug-focused-ctest,debug-ctest,release-build,release-focused-ctest,release-ctest}.log`.

## 04.18 — C# metadata and isolation design assessment

Documentation-only assessment; no code or tests were added. Before changes, Windows x64 Debug and Release builds succeeded and the full CTest suites passed: Debug **45/45** (9.67 s), Release **47/47** (37.74 s). Logs: `build/04.18-debug-before-{build,ctest}.log` and `build/04.18-release-before-{build,ctest}.log`. These are baseline results, not tests of a new validator or sandbox. Future worker acceptance tests are listed in [report 04.18](reports/04.18-csharp-metadata-isolation-assessment.md).

## 04.19 — C# metadata-validator worker prototype

Standalone command used for the focused test (offline NuGet sources):

```powershell
$repo = (Get-Location).Path
pwsh -NoProfile -File tests/integration/runtime/CSharpMetadataValidatorTests.ps1 `
  -RepositoryRoot $repo `
  -DotnetRoot (Join-Path $repo 'build/04.5-dotnet-sdk') `
  -ValidatorProject (Join-Path $repo 'tools/csharp/metadata-validator/AstroEngine.CSharpMetadataValidator.csproj') `
  -WorkParent (Join-Path $repo 'build/04.19-focused-tests')
```

The script builds a fixture and worker using local .NET SDK 10.0.404, then tests valid and invalid ABI bindings, Unicode type lookup, unknown type, malformed and >64 MiB PE rejection, absence of module initializer execution, AppContainer denial of an outside sentinel and loopback connection, and Job Object timeout termination. The final focused run passed. Full Windows x64 regression commands:

```powershell
cmake --build build/04.8-debug-clean
ctest --test-dir build/04.8-debug-clean --output-on-failure
cmake --build build/04.8-release-clean
ctest --test-dir build/04.8-release-clean --output-on-failure
```

Results after implementation: Debug **45/45** (7.76 s); Release+C# **48/48** (47.51 s), including `runtime.csharp_metadata_validator.integration` (20.18 s). The full CTest logs are `build/04.19-debug-{build,ctest}.log` and `build/04.19-release-{build,ctest}.log`. This checks the prototype on this Windows x64 host; it is not a general AppContainer/hostile-PE security certification. More details: [report 04.19](reports/04.19-csharp-metadata-validator-worker.md).

## 04.20 — Project-panel C# metadata diagnostics

The Windows-only Editor path test covers canonical project assembly path, Unicode project/type names, stale builds, traversal, unregistered bindings, and rejection of a DLL symlink when the host permits creating one. The validator integration additionally calls `inspect-many` with valid, ABI-invalid and absent types in one worker session. Release Editor smoke asserts that the metadata diagnostics panel is present when the validator is built. It does not click the button or inspect a real project binding interactively.

Run from a PowerShell session with Visual Studio Build Tools installed; the Developer Command Prompt initializes the MSVC and Windows SDK include paths:

```powershell
$vsDevCmd = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat'
cmd /s /c "`"$vsDevCmd`" -arch=x64 && cmake --build build/04.8-debug-clean -j 8"
ctest --test-dir build/04.8-debug-clean --output-on-failure
cmd /s /c "`"$vsDevCmd`" -arch=x64 && cmake --build build/04.8-release-clean -j 8"
ctest --test-dir build/04.8-release-clean --output-on-failure
```

On this Windows x64 host, after the final 04.20 code: Debug build succeeded and full CTest **46/46** passed (13.25 s); Release+C# build succeeded and full CTest **49/49** passed (62.68 s). Release included `runtime.csharp_metadata_validator.integration` (26.53 s), the new path-policy unit test, and Editor smoke. Before this substage the same build trees had Debug **45/45** and Release **48/48** passing. Captured logs: `build/04.20-debug-{build,ctest}.log` and `build/04.20-release-{build,ctest}.log`. Results are specific to this Windows host; UI click automation, non-Windows behavior, adversarial PE security certification, and large-project latency are not covered. See [report 04.20](reports/04.20-csharp-project-metadata-diagnostics.md).

## 04.21 — C# metadata batch profile

The metadata integration test builds a temporary Unicode fixture with 64 ABI-compatible managed types, verifies all 64 in one isolated request, checks the response remains below 32 KiB, and verifies that a 65-type request is rejected before worker staging. The Editor unit test covers splitting a 256-type plan into 64-type batches and the 8 KiB UTF-8 name budget.

To reproduce the Release benchmark (generates a dependency-free temporary 256-type ABI fixture under `build`, then measures full CLI/worker wall time including runtime staging):

```powershell
pwsh -NoProfile -File tools/csharp/metadata-validator/Benchmark.ps1 `
  -DotnetRoot build/04.5-dotnet-sdk `
  -ValidatorAssembly build/04.8-release-clean/tools/csharp/metadata-validator/publish/AstroEngine.CSharpMetadataValidator.dll `
  -WorkParent build/04.21-benchmark-final `
  -Repetitions 3
```

The synthetic fixture isolates validator overhead and resembles the managed binding ABI; it is not a full game project and excludes project dependencies. A one-type check of the actual `AstroEngine.CSharpSample.SceneMotion` assembly was also measured separately. Benchmark output and workspaces are under `build/04.21-*`.

Results on this Windows x64 host: pre-change Debug **46/46** (10.77 s), Release+C# **49/49** (61.30 s); final Debug **46/46** (10.24 s), Release+C# **49/49** (65.63 s). Release metadata integration passed in 29.06 s and Editor smoke passed in 2.99 s. The generated 64-type Unicode fixture passed with every type valid; 65 types were rejected before worker creation. The release benchmark medians for 1/16/64/128/256 types were **1.214/1.365/1.346/2.568/5.525 s** across 1/1/1/2/4 worker batches. The actual one-type sample check median was **1.016 s** over three runs. Detailed logs and limits: [report 04.21](reports/04.21-csharp-metadata-batch-performance.md).

Captured CTest logs: `build/04.21-debug-before-ctest.log`, `build/04.21-release-before-ctest.log`, `build/04.21-debug-ctest.log`, `build/04.21-release-ctest.log`. Build logs: `build/04.21-debug-before-build.log`, `build/04.21-release-before-build.log`, `build/04.21-debug-build.log`, and `build/04.21-release-build.log`.

## 04.22 — Доступный C# sample и отчёт 128 KiB

Фактический доступный project assembly содержит один тип. Команда для пяти Release-замеров:

```powershell
$dotnet = 'build/04.5-dotnet-sdk/dotnet.exe'
$validator = 'build/04.8-release-clean/tools/csharp/metadata-validator/publish/AstroEngine.CSharpMetadataValidator.dll'
$assembly = 'build/04.8-release-clean/engine/runtime/csharp_sample/managed/AstroEngine.CSharpSample.dll'
1..5 | ForEach-Object {
  $timer = [Diagnostics.Stopwatch]::StartNew()
  & $dotnet $validator inspect --dotnet-root 'build/04.5-dotnet-sdk' `
    --assembly $assembly --type 'AstroEngine.CSharpSample.SceneMotion'
  $timer.Stop()
  "elapsedMs=$([Math]::Round($timer.Elapsed.TotalMilliseconds, 1))"
}
```

Large-report UX smoke (Release):

```powershell
build/04.8-release-clean/editor/astro_editor.exe --smoke
```

The smoke-only fixture is exactly 131,072 bytes. It asserts a scrollable report area and a maximum measured wrapped-text draw below 250 ms. The run on this Windows x64 host reported 3.2743 ms. It does not automate clicks, judge visual readability, or simulate real validator diagnostics. The sample profile returned 282 bytes; five wall times were 2068.5, 1456.1, 1373.7, 1465.1 and 1450.9 ms (median 1456.1 ms). Since this is only a one-type sample, obtain a representative user project before drawing large-project performance conclusions.

Read-only search also found a separate local Unity 6.5.2 project. Its 13,824-byte cached `Assembly-CSharp.dll` is dated 2026-08-18 22:41; `IsometricCameraController.cs` is newer (23:11 that day), so the assembly is stale for that source. Five `inspect-many` attempts for `IsometricCameraController` and `IsoTerrainBootstrap` took 1192.0, 1130.2, 1121.1, 1170.3, and 1356.5 ms (median 1170.3 ms), but all exited 1: one type was absent from the stale assembly; the other lacks AstroEngine ABI methods. These are rejected-assembly diagnostics, not successful binding validation or a large-project benchmark. No Unity build was run, to avoid changing that project's generated Library state. Log: `build/04.22-unity-profile.log`. The 04.22 measurement is closed with these caveats; Unity compatibility needs its own approved scope.

Before implementation, Debug CTest was **46/46** (9.82 s) and Release+C# **49/49** (64.94 s). After implementation: Debug build passed and CTest **46/46** (9.48 s); Release+C# build passed and CTest **49/49** (66.31 s). Logs: `build/04.22-debug-{build,ctest}.log`, `build/04.22-release-{build,ctest}.log`, `build/04.22-csharp-sample-profile.log`, `build/04.22-ui-smoke.log`. See [report 04.22](reports/04.22-csharp-metadata-project-ux.md), [D087](DECISIONS.md#d087--04-22-c-metadata-profile-and-large-report-ux).
# 06.34 — Campaign save transfer boundary assessment

This is a documentation-only design assessment. Source inspection confirmed that `PuzzleCampaignSaveAdapter` stores and strictly checks campaign identity, while the existing project namespace resolver does not perform file I/O. No user save directories were enumerated or changed. Before implementation, tests should use an isolated temporary Unicode source/target fixture and cover read-only preview, absent slots, valid and backup-recovered slots, corrupt/unsupported records, target conflicts, path traversal/reparse-point rejection, unchanged source hashes, and stale-preview revalidation. No migration behavior is claimed or tested here.

Pre-change check: `ctest --test-dir build/04.8-release-clean --output-on-failure -R '^(runtime\.puzzle\.campaign\.save\.integration|editor\.smoke)$'` passed **2/2** in **3.04 s**. This existing configured Release tree was used only for read-only tests; no source or build reconfiguration was done. Test logs from the prior 06.33 implementation remain recorded in [06.33 report](reports/06.33-campaign-save-identity.md).

## 06.35 — Read-only campaign save transfer preview

`runtime.puzzle.campaign.save.integration` uses only its isolated Unicode fixture. It checks that read-only slot inspection does not create a missing directory; the preview covers slots 0–9 and reports empty, valid, primary-corrupt/backup-recovered, corrupt and unsupported slots, a foreign campaign ID, destination conflicts, source bytes and unexpected artifacts. It rejects `..` paths and unsafe campaign IDs, conditionally exercises symlink rejection if the host permits creating a symlink, does not create an absent target directory, and compares primary/backup bytes before and after repeated preview calls. No user save directory is used. The preview does not validate Puzzle snapshot semantics against the live campaign project, and no copy operation exists.

Windows x64/MSVC Release build used the VS 2022 Developer Environment; final full CTest passed **52/52** in **57.08 s**. The fixture reported that directory symlink creation was unavailable, so symlink rejection was not exercised on this host. Logs: `build/06.35-release-build.log`, `build/06.35-release-ctest.log`.

## 06.36 — Editor read-only campaign save transfer preview

The Editor smoke creates an isolated project/user-data fixture, presents the same-ID transfer preview through the `Puzzle Save Settings` UI path, verifies the valid slot result, confirms that the proposed target folder remains absent, and compares the source slot size before and after preview. Localization coverage checks the new English/Russian UI strings and hidden ImGui IDs. No user's AppData directory is used by smoke.

Pre-change Release baseline: full Release build completed with `ninja: no work to do`; `runtime.puzzle.campaign.save.integration` and `editor.smoke` passed **2/2** in **3.38 s**. The focused post-change run (`runtime.puzzle.campaign.save.integration`, `editor.localization.unit`, `editor.smoke`) passed **3/3** in **3.67 s**. Final full Release build completed successfully (`ninja: no work to do`) and full CTest passed **52/52** in **78.53 s**. Logs: `build/06.36-baseline-build.log`, `build/06.36-release-build.log`, `build/06.36-release-ctest.log`.

## 06.37 — Campaign save transfer preflight

The campaign save integration fixture uses isolated Unicode temporary folders. It covers an unchanged preview returning `Ready` without file/directory writes; a same-size change to a still-valid source slot returning `StaleSource`; a destination directory appearing after preview returning `StaleDestination`; an unchanged target collision returning `DestinationConflict`; and invalid slots/unexpected artifacts returning `SourceNotTransferable`. A zero-byte target file and a directory at an expected slot path both count as collisions. Tests compare source primary/backup bytes before and after read-only preflight operations. No user's AppData or project saves are used.

Baseline Release build completed (`ninja: no work to do`); focused baseline CTest passed **3/3** in **3.30 s**. Final post-change campaign integration, Editor smoke and localization passed **3/3** in **3.58 s**. First full build exposed a locked Editor executable from the prior UI inspection; after closing that exact process, linking exposed a stale Editor object because the existing Ninja dependency database had no header dependencies for `editor/main.cpp`. Touching that source file (without changing contents) forced compilation/relink. Refreshed Editor smoke passed **1/1** in **3.16 s**. Final full Release build passed and linked the changed targets; full CTest passed **52/52** in **54.46 s**. Logs: `build/06.37-focused-build.log`, `build/06.37-editor-rebuild.log`, `build/06.37-release-build.log`, `build/06.37-release-ctest.log`.

## 06.38 — Campaign save copy transaction

The integration fixture verifies that no confirmation creates no target; a confirmed copy writes primary and backup bytes exactly; revalidation rejects stale input and static conflicts; an exclusive-create conflict introduced by the progress callback is not overwritten; cancellation after one file rolls back created files and empty directories; rollback reports a competing file/directory that cannot be removed; and the source primary/backup bytes remain unchanged after success and failures. All writes target isolated Unicode temporary directories. No real project or user AppData save was read or modified.

Pre-change Release build completed (`ninja: no work to do`); focused campaign save, Editor smoke and localization passed **3/3** in **3.15 s**. Final focused run passed **3/3** in **3.47 s**. Full Release build completed successfully; initial full CTest exposed the known stale `editor/main.cpp` object after a public header change. After touching only its timestamp, relinking Editor and confirming `editor.smoke` **1/1** in **3.06 s**, the final full CTest passed **52/52** in **59.88 s**. Logs: `build/06.38-baseline-build.log`, `build/06.38-focused-build.log`, `build/06.38-editor-rebuild.log`, `build/06.38-release-build.log`, `build/06.38-release-ctest.log`.

## 06.39 — Editor confirmation and copy result

Editor smoke now opens the campaign copy confirmation dialog on a unique temporary fixture, verifies source/target and summary are rendered, invokes the same explicit-confirm handler used by the button, and checks the copied slot bytes against the still-present source. The runtime integration test continues to cover stale previews, conflicts, cancellation, rollback and incomplete-rollback artifact reporting. Localization unit checks all new Editor labels. No real project saves or AppData directories are read or written by these tests.

Release baseline before editing: full Editor target build up to date; focused campaign integration, Editor smoke and localization passed **3/3** in **3.64 s**. Initial implementation run exposed a missing translation-coverage wrapper for a `%s` diagnostic and smoke cleanup that did not yet include its new target fixture; both were corrected. Final focused build succeeded and focused tests passed **3/3** in **3.43 s**. Full Release build succeeded (`ninja: no work to do` after focused relink); full CTest passed **52/52** in **57.97 s**. Logs: `build/06.39-focused-build.log`, `build/06.39-release-build.log`, `build/06.39-release-ctest.log`.

## 06.40 — Campaign save transfer interruption journal

The integration test starts a child copy process with a Unicode source/target path. The child creates the real journal, publishes the first slot artifact, and exits immediately from the progress callback without running destructors or rollback. The parent then previews the same target and checks the journal identifies the first target as `Complete` and the second as `Missing`. A fresh copy is rejected as `RecoveryRequired`; acknowledgement without confirmation is refused. Confirmed acknowledgement removes only the journal, preserves all slot files, and a subsequent preview still reports a target conflict. A separate handled-cancellation case verifies ordinary rollback removes the journal and created target directory. Editor smoke renders the recovery state using an isolated temporary journal and verifies it is visible in the UI; no save slot is cleaned by smoke. All fixtures use isolated temporary folders; no user save data is read or modified.

Release baseline before edits: full build was up to date; full CTest passed **52/52** in **49.91 s**. Focused final CTest (`runtime.puzzle.campaign.save.integration`, `editor.localization.unit`, `editor.smoke`) passed **3/3** in **3.40 s**. Final full Release build completed (`ninja: no work to do` after focused relink); CTest passed **52/52** in **64.97 s**. Logs: `build/06.40-baseline-build.log`, `build/06.40-baseline-ctest.log`, `build/06.40-focused-build.log`, `build/06.40-focused-ctest.log`, `build/06.40-release-build.log`, `build/06.40-release-ctest.log`.

## 06.41 — Resume interrupted campaign save transfer

Integration coverage uses process interruption in isolated Unicode temp directories. It verifies resume refusal without explicit confirmation; successful resume skips one complete primary and copies only the missing backup; source changes after preview return `StaleSource`; a target modified after preview returns `RecoveryRequired`, preserves those changed bytes, leaves the other target missing, and retains the journal. Existing journal acknowledgement and no-overwrite behavior remain covered. Editor smoke renders the recovery state and the enabled resume action; it does not press the action against real user data. No real project or AppData save path is accessed.

Baseline: Release build up to date; focused CTest passed **3/3** in **3.67 s**; full previous substage passed **52/52**. An initial rebuild from plain PowerShell could not locate MSVC standard headers because the shell lacked the Visual Studio developer environment; retry in the VS x64 developer environment succeeded. Focused final build and tests passed **3/3** in **3.78 s**. Full Release build succeeded and CTest passed **52/52** in **53.14 s**. `git diff --check` reported no whitespace errors (Git printed existing LF-to-CRLF working-copy notices). Logs: `build/06.41-baseline-build.log`, `build/06.41-baseline-focused-ctest.log`, `build/06.41-focused-build.log`, `build/06.41-focused-ctest.log`, `build/06.41-release-build.log`, `build/06.41-release-ctest.log`.

## 06.42 — Non-destructive partial target handling

The recovery integration test starts with an actual child-process interruption, then substitutes a shorter file whose bytes match a prefix of the approved source. A fresh recovery preview must classify it as `Partial`. Confirmed resume returns `DestinationConflict` and preserves the exact partial bytes, the missing companion artifact, and the journal. The Editor smoke uses an isolated three-byte partial file and verifies the recovery panel reports the partial condition and disables resume. No cleanup/repair method is called and no user project/save directories are accessed.

Baseline Release build was up to date and CTest passed **52/52** in **53.30 s**. Focused Release build/tests passed **3/3** in **4.09 s**. Final Release build completed (`ninja: no work to do` after focused relink); full CTest passed **52/52** in **50.62 s**. Final `git diff --check` exited 0 with no whitespace errors; Git printed LF-to-CRLF working-copy notices. Logs: `build/06.42-baseline-build.log`, `build/06.42-baseline-ctest.log`, `build/06.42-focused-build.log`, `build/06.42-focused-ctest.log`, `build/06.42-release-build.log`, `build/06.42-release-ctest.log`, `build/06.42-diff-check.log`.

## 06.43 — Invalid recovery journal diagnostics

Runtime integration tests check four isolated journal cases: unsupported version, truncated v1, over-limit journal size, and a directory occupying the journal path. Each case returns its typed status (`Malformed`, `Oversized`, or `Unsafe`), gives a diagnostic, yields no guessed artifact list, and blocks copy, resume and acknowledgement. A slot-looking candidate file and the journal/path occupant remain byte-for-byte intact. Editor smoke renders a malformed record and candidate file, verifies they remain unchanged and confirms the UI receives an invalid record with no inferred artifacts. Localization unit coverage checks all new status and explanation labels. No recovery or cleanup is invoked and no user data path is read.

Baseline Release build was up to date; full CTest passed **52/52** in **53.30 s**. Focused Release build/tests passed **3/3** in **4.24 s**. Final Release build succeeded (`ninja: no work to do` after the focused build compiled changed targets); full CTest passed **52/52** in **52.83 s**. Final `git diff --check` exited 0 with no whitespace errors; Git printed LF-to-CRLF working-copy notices. Logs: `build/06.43-baseline-build.log`, `build/06.43-baseline-ctest.log`, `build/06.43-focused-build.log`, `build/06.43-focused-ctest.log`, `build/06.43-release-build.log`, `build/06.43-release-ctest.log`, and `build/06.43-diff-check.log`.

## 06.44 — Explicit archive of malformed transfer journal (historical behavior, superseded by 06.45)

Integration tests verify refusal without confirmation, exact-byte archive plus retirement of a supported malformed journal, refusal when a different file occupies the derived archive path, and refusal when the source journal changed after preview. Slot-looking candidate save files remain byte-for-byte intact in every case. Editor smoke opens the archive confirmation for an isolated malformed journal, uses the same archive action, verifies the original journal was retired only after an exact archive appeared, and checks candidate save bytes remain unchanged. Unsafe, oversized, unreadable and valid journals are ineligible for this action.

Baseline Release build was up to date; full CTest passed **52/52** in **50.28 s**. Focused Release build/tests passed **3/3** in **4.22 s**. Final Release build succeeded and full CTest passed **52/52** in **53.55 s**. Final `git diff --check` exited 0 without whitespace errors; Git printed LF-to-CRLF working-copy notices. Logs: `build/06.44-baseline-build.log`, `build/06.44-baseline-ctest.log`, `build/06.44-focused-build.log`, `build/06.44-focused-ctest.log`, `build/06.44-release-build.log`, `build/06.44-release-ctest.log`, and `build/06.44-diff-check.log`.

## 06.45 — Archive copy preserves malformed source journal

Integration tests verify refusal without confirmation, exact-byte archive creation while retaining the exact original and candidate save, idempotent repeat using the displayed recovery preview, refusal to replace an archive collision, and refusal when the source changed after review. Editor smoke opens the confirmation for an isolated malformed journal and verifies both archive and original bytes remain exact while the candidate save is untouched. The invalid journal remains present, so transfers stay blocked. Tests do not exercise simultaneous processes or prove cross-platform locking; no lock/retirement mechanism was added. All fixtures are isolated; user/project save directories are not used.

Baseline Release build was up to date and CTest passed **52/52 in 57.57 s**. Focused Release build/tests passed **3/3 in 4.85 s**. After the final runtime diagnostic text edit, Release rebuilt the affected runtime and dependent targets successfully; full CTest passed **52/52 in 56.39 s**. `git diff --check` exited 0; Git printed existing LF-to-CRLF working-copy notices. Logs: `build/06.45-baseline-build.log`, `build/06.45-baseline-ctest.log`, `build/06.45-focused-build.log`, `build/06.45-focused-ctest.log`, `build/06.45-release-build.log`, `build/06.45-release-ctest.log`, and `build/06.45-diff-check.log`.

## 06.46 — Safe acknowledgement of a valid recovery journal

The valid-journal integration case now checks explicit confirmation, stale exact bytes, and—on Windows—a competing open writer handle. While that handle is held, acknowledgement must fail closed and preserve the journal; after release, the same reviewed journal is removed by the handle that supplied the verified bytes. Candidate slot artifacts remain unchanged, and an existing partial slot remains a conflict. On non-Windows builds the API is expected to fail closed; that path was not run in this Windows environment. No POSIX lock/unlink implementation is enabled.

Baseline Release build was up to date and full CTest passed **52/52 in 52.12 s**. Final focused Release CTest passed **2/2 in 3.94 s** (`runtime.puzzle.campaign.save.integration`, `editor.smoke`); final Release build succeeded and full CTest passed **52/52 in 55.72 s**. `git diff --check` exited 0 with existing LF-to-CRLF working-copy notices. The first focused run exposed an incremental-build ABI mismatch after a temporary public struct layout addition; that field was removed to preserve layout, the affected runtime/test targets were rebuilt, and the focused plus full suites then passed. Logs: `build/06.46-baseline-build.log`, `build/06.46-baseline-ctest.log`, `build/06.46-focused-build.log`, `build/06.46-focused-ctest.log`, `build/06.46-release-build.log`, `build/06.46-release-ctest.log`, and `build/06.46-diff-check.log`.

## 06.47 — Cross-platform campaign journal acknowledgement

Integration coverage verifies that acknowledgement during an active copy cannot acquire the journal lease; a separate POSIX process holds `flock` while acknowledgement is attempted and proves refusal/preservation; Windows uses a competing `LockFileEx` range lock and proves refusal/preservation. After contention ends, acknowledgement removes the valid journal while preserving all slot artifacts. Existing tests also cover explicit confirmation, stale journal bytes, interrupted copy/resume, partial destination preservation, and cancellation rollback. Tests use isolated temporary paths; no project or user save data is accessed.

Windows x64 Release build succeeded; focused campaign-save integration passed **1/1**; full CTest passed **52/52 in 50.71 s**. A first full invocation after Windows restart used a stale `ASTRO_PWSH_EXECUTABLE` in the ignored CMake cache and marked two PowerShell tests Not Run; the cache was pointed at the currently available `pwsh.exe` and the final full suite passed. POSIX Release build succeeded in `/root/astroengine-06.47-posix-release`; focused campaign-save integration passed **1/1**; full CTest passed **39/39 in 0.56 s**. The POSIX race test uses a real separate process. Logs: `build/06.47-win-focused-build.log`, `build/06.47-win-release-build.log`, `build/06.47-win-release-ctest.log`, `build/06.47-posix-release-build.log`, and `build/06.47-posix-release-ctest.log`.

Limit: POSIX `flock` is advisory and protects only against other participants that honor the same lock protocol. Path replacement by hostile local processes and durability across sudden power loss are outside this guarantee.

## 06.48 — Malformed journal archive lock

The archive integration case holds a competing lock on the malformed source journal. Windows uses a second handle with `LockFileEx`; POSIX uses a separate child process with `flock`. Archive confirmation must fail while that lock is held, create no archive, and preserve the exact malformed source plus a candidate slot file. After releasing the lock, the existing archive-copy, exact verification, repeated-copy, and collision behavior must still pass. No source journal is deleted and no save slot is changed.

Baseline focused campaign-save integration passed **1/1** on Windows x64 Release and WSL Ubuntu 24.04 Release before changes. After changes, focused integration passed **1/1** on each target. Full Release CTest passed **52/52 in 72.12 s** on Windows and **39/39 in 1.08 s** on WSL Ubuntu. Logs: `build/06.48-win-release-build.log`, `build/06.48-win-release-ctest.log`, `build/06.48-posix-baseline-build.log`, `build/06.48-posix-baseline-ctest.log`, `build/06.48-posix-release-build.log`, and `build/06.48-posix-release-ctest.log`. Windows focused baseline passed directly before changes; its result was captured in the tool output, not a saved log file.

## 06.49 — Partial archive residue assessment

The integration case first creates a valid archive in its isolated temp fixture, truncates that archive to model the final-path residue of an interrupted write, then retries. Expected behavior: retry fails closed, leaves the truncated archive and malformed source bytes unchanged, and does not touch the candidate save. The test restores the exact archive bytes in the temporary fixture and confirms the existing idempotent archive path still works. This simulates a persisted partial file; it does not kill a process during an actual write or simulate power loss.

Baseline focused campaign-save integration passed **1/1** on Windows and **1/1** on WSL Ubuntu before edits. After adding the fixture check, focused integration passed **1/1** on both. Full Release CTest passed **52/52 in 62.87 s** on Windows and **39/39 in 0.96 s** on WSL Ubuntu. Logs: `build/06.49-win-release-build.log`, `build/06.49-win-release-ctest.log`, `build/06.49-posix-release-build.log`, and `build/06.49-posix-release-ctest.log`.
### 06.50 staged journal archive publication

The `PuzzleCampaignSaveAdapterTests` integration fixture verifies exact-byte staging before publication, successful no-replace archive retry while an unrelated stale staging-looking file is preserved, refusal to replace a pre-existing partial or conflicting final archive, and preservation of the malformed source journal plus candidate slot bytes. Existing platform-specific active-lease contention checks remain in the same executable. This is deterministic filesystem-state coverage, not process-kill or power-loss durability testing. Windows and POSIX full CTest results are recorded in [the 06.50 report](reports/06.50-staged-journal-archive.md).

### 06.51 archive process-interruption coverage

`runtime.puzzle.campaign.save.integration` launches its own executable as a child with a private in-process hook, waits for a marker at the selected archive boundary, then terminates the child (`TerminateProcess` on Windows, `SIGKILL` on POSIX). Cases stop after a partial staging write, after the staged bytes have been flushed and verified but before publication, and after publication but before staging cleanup. The parent verifies final-path absence/presence, exact content, platform-specific staging residue, successful retry, and byte-for-byte preservation of the malformed source and candidate slot file. The test seam is in a private runtime header and adds no public API/environment control. The child wait is bounded at ten seconds and the CTest timeout is 60 seconds. This checks process termination only; it does not simulate a kernel crash, power failure or storage-controller cache loss. Results: [06.51 report](reports/06.51-archive-interruption-tests.md).

### 06.52 legacy final-archive conflict policy (assessment)

The policy assessment is read-only: final-path reuse requires exact bounded journal bytes. A different occupant—including a regular truncated file, a matching prefix, an unreadable file, directory or reparse point—cannot be attributed safely to an interrupted archive. Future diagnostics should be tested with each class, show the exact path/type/size/access/comparison result, avoid following links and preserve all bytes. “Prefix match” is evidence about contents only, not provenance. No new runtime behavior or test was added in 06.52; the pre-assessment Release baseline passed 40/40 on Windows and 39/39 on WSL Ubuntu. See [06.52 report](reports/06.52-legacy-archive-conflict-assessment.md).

### 06.53 read-only archive conflict diagnostics

`runtime.puzzle.campaign.save.integration` covers a missing final path, an exact archive, a different occupant, a shorter matching prefix, a 4097-byte oversized occupant, a directory and (where symlink creation is permitted) a symbolic link. It checks exact byte size/comparison categories and proves the source journal, candidate slot and link referent are unchanged. The Editor smoke runs the archive action on an isolated fixture, verifies exact journal bytes, then changes only that temporary archive fixture into a sentinel conflict and checks that Editor inspection reports it without changing the journal or slot. No smoke touches project/player data. Comparison results do not establish file ownership.

Windows Release: `cmake --build build/06.53-editor-release --parallel 8` from the VS 2022 x64 Developer Command Prompt; `ctest --test-dir build/06.53-editor-release --output-on-failure` passed **44/44 in 7.54 s**. WSL Ubuntu Release: `cmake --build ~/astroengine-build-06.50 --parallel 8`; `ctest --test-dir ~/astroengine-build-06.50 --output-on-failure` passed **39/39 in 1.03 s**. Focused runtime integration and Editor smoke passed **2/2 in 4.19 s** on Windows; POSIX focused integration passed **1/1 in 0.29 s**. Logs: `build/06.53-editor-build.log`, `build/06.53-runtime-test-build.log`, `build/06.53-windows-ctest.log`, and `~/astroengine-build-06.50/06.53-ctest.log`. See [06.53 report](reports/06.53-archive-conflict-diagnostics.md).

### 06.54 copy-aside assessment

This substage changes policy documentation only; no implementation or test was added. Before edits, the Windows Release Editor build completed successfully (**154/154 Ninja tasks**, existing C4189 unused-local warnings, no errors) and full CTest passed **44/44 in 14.95 s**. WSL Ubuntu Release build reported `ninja: no work to do` and full CTest passed **39/39 in 0.80 s**. Logs: `build/06.54-preflight-windows-build.log`, `build/06.54-preflight-windows-ctest.log`, and `~/astroengine-build-06.50/06.54-preflight-ctest.log`.

06.54 documented the candidate policy; 06.55 implements it. Integration tests prove cancel/no-confirm creates no output, only a bounded readable regular file is eligible, output is byte-exact and adjacent, no-replace collisions fail, links/reparse points are not followed, and source/journal/slot remain unchanged. They also cover stale source and child-process termination before/after publication with expected staging/final artifacts. Editor smoke uses only an isolated fixture and exercises the confirmation operation. The copied data remains unverified and does not clear the original conflict. These tests do not establish provenance, kernel-crash/power-loss durability or safety against arbitrary hostile writers. See [06.55 report](reports/06.55-conflict-copy.md) and [D118](DECISIONS.md#d118--explicit-bounded-copy-aside-for-archive-conflicts-0655).

### 06.56 Unicode path and manual confirmation-dialog review

`runtime.puzzle.campaign.save.integration` additionally uses `std::filesystem::path` with the Unicode parent directory `Проверка копии Ω`; on success it verifies that generated source/destination share that parent and that copy, conflicting occupant, malformed journal, and candidate slot retain their expected exact bytes. Windows and WSL/POSIX focused tests both pass.

For visual inspection, launch `build/06.53-editor-release/editor/astro_editor.exe --smoke-inspect-copy-dialog`. This test-only mode creates an isolated temporary Editor project, opens the copy confirmation and waits after the smoke reaches it. Inspect source/destination, byte count and warning, then click **Cancel separate copy**. Cancellation validates that no destination was created and the fixture source/journal/slot remain unchanged; the process then exits successfully and removes only its own smoke directory. It does not touch the user's project or player saves. Windows manual UI inspection completed with exit code 0. The actual Editor was visually reviewed only on this Windows host; WSL coverage is automated integration, not visual.


### 06.57 macOS/POSIX portability assessment

The assessment inspected the current POSIX copy-aside code and Apple primary API documentation; it did not compile or execute on macOS, and adds no tests. Existing verification is the pre-edit baseline only: Windows Release Editor build completed 154/154 Ninja actions (three existing C4189 warnings), CTest 44/44 in 14.36 s; WSL Ubuntu Release build reported no work, CTest 39/39 in 1.07 s. Before claiming macOS support, run the campaign-save integration on a macOS host and APFS. Record `fsync(file)` and `fsync(directory)` outcomes separately, exercise hard-link no-replace publish, Unicode names, symlink rejection, lock contention, collisions and child-process interruption. These tests do not prove kernel-crash or power-loss durability. See [06.57 assessment](reports/06.57-posix-macos-portability-assessment.md).

### 06.58 C# unit-test clock formatting portability

The user reported that the Mac build stopped because `std::to_string` was ambiguous for `file_time_type::duration::rep` in `CSharpCodeWorkspaceTests.cpp` and `CSharpBuildManifestTests.cpp`. The count is now explicitly converted to `long long` before formatting. Windows Release build completed; focused tests passed 2/2 in 0.44 s and full CTest passed 44/44 in 13.33 s. WSL Ubuntu Release build recompiled and linked both changed tests; focused tests passed 2/2 in 0.07 s and full CTest passed 39/39 in 3.92 s. A subsequent logged rerun reported no build work, focused 2/2 in 0.03 s and full 39/39 in 0.92 s. Logs: `build/06.58-windows-focused-ctest.log`, `build/06.58-windows-full-ctest.log`, `build/06.58-macos-fix-windows-build.log`, `~/astroengine-build-06.50/06.58-build.log`, `~/astroengine-build-06.50/06.58-focused-ctest.log`, `~/astroengine-build-06.50/06.58-full-ctest.log`. The Mac must rebuild and rerun CTest to confirm Apple Clang/libc++ specifically; no such run is available from this host. See [06.58 report](reports/06.58-macos-test-portability-fix.md).

### 07.1 3D foundation assessment

This is a documentation/dependency assessment, not a code feature. Windows Release build succeeded after Ninja recovered its local log; CTest passed 44/44 in 14.56 s. WSL Ubuntu Release build reported no work; CTest passed 39/39 in 5.51 s. No new tests were needed because no implementation changed. The next code prototype must add unit tests for camera/projection and mesh validation plus an optional-renderer visual smoke; glTF URI/path safety and physics integration need separate tests before those adapters are enabled. See [07.1 report](reports/07.1-3d-foundation-assessment.md).

### 07.1b glTF/GLB parser and dependency assessment

Documentation-only assessment; no parser or fixtures were downloaded and no importer/test code was added. Local `build/spike-deps` contains cgltf only as part of bgfx's third-party tree; it is not approved for untrusted project assets given the current public memory-safety reports against cgltf 1.15. fastgltf v1.0.1 is C++20/MIT and is the recommended candidate for a guarded optional prototype. Its default CMake flags can download simdjson 5.1.0 and simdutf 9.3.3; any trial must disable implicit downloads or explicitly pre-stage exact sources/hashes in ignored build storage. The importer needs byte/element limits, project-root URI confinement, unsupported-required-extension rejection, cache integrity/atomicity checks, hostile fixtures and fuzz/sanitizer coverage where available. Existing Windows Release build/CTest are unchanged from 07.1a: 161/161 actions and 46/46 tests in 13.94 s. See [assessment](reports/07.1b-gltf-importer-dependency-assessment.md) and [D124](DECISIONS.md#d124--bounded-gltf-parser-candidate-and-dependency-gate-071b).

### 07.1i Editor 3D frame profile

Windows x64 Release only; `astro_gltf` and the Editor Scene View 3D pass must be enabled. In a Visual Studio Developer PowerShell:

```powershell
& '.\build\07.1f-editor3d-release\editor\astro_editor.exe' --benchmark-3d
ctest --test-dir 'build/07.1f-editor3d-release' -R '^editor\.scene_view3d\.benchmark\.smoke$' --output-on-failure
ctest --test-dir 'build/07.1f-editor3d-release' --output-on-failure
```

The Editor creates a temporary project from the checked-in render3d fixture, builds four grid scenes with 1/100/500/1000 visible meshes, discards 24 warm-up frames, then reports 48 measured frames per scene. Metrics include CPU mesh preparation and submission, Scene 3D CPU phase, complete Editor wall frame, Editor CPU before `bgfx::frame`, CPU time in that call, BGFX GPU full-frame timer, derived frame rate, fixture import/setup, process working/private memory, EXE size and draw counts. The BGFX GPU timer is the full window frame, includes VSync effects, and does not isolate the Scene View 3D pass. `frame_rate_from_wall_p50` is derived from wall p50 and is not uncapped throughput. No numeric performance threshold is asserted.

Verified 2026-11-17 on Windows x64 Release / D3D11: final build reported no pending work; profile produced all four scenarios across three direct runs; focused profile smoke passed **1/1 in 5.90 s**; full CTest passed **51/51 in 15.60 s**. Across runs, 1000-mesh Scene 3D CPU p50 was 1.4192–1.6042 ms and complete Editor wall-frame p50 was 16.6509–16.6791 ms. Logs: `build/07.1i-final-build-20261117.log`, `build/07.1i-benchmark-run1-20261117.log`, `build/07.1i-benchmark-run2-20261117.log`, `build/07.1i-benchmark-run3-20261117.log`, `build/07.1i-benchmark-smoke-ctest-20261117.log`, `build/07.1i-final-ctest-20261117.log`. See [07.1i report](reports/07.1i-editor-3d-frame-profile.md).
### 07.2c glTF material metadata import

Windows x64/MSVC Release validation used `build/07.1f-editor3d-release`; existing dependencies were reused, with no installation or network fetch. Baseline before implementation: build reported `ninja: no work to do`; full CTest passed **53/53 in 15.57 s**. Focused `runtime.render3d.gltf.import.integration` passed **1/1 in 0.24 s**. The implementation build succeeded; the final repeat build reported `ninja: no work to do`. MSVC emitted warnings from the existing fastgltf/simdjson headers during compilation; no compile errors occurred. Final full CTest passed **53/53 in 15.87 s**. `git diff --check` passed; Git only reported configured LF-to-CRLF normalization warnings.

Commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.1f-editor3d-release --target astro_gltf_importer_tests --parallel 8
ctest --test-dir build/07.1f-editor3d-release -R '^runtime\.render3d\.gltf\.import\.integration$' --output-on-failure
cmake --build build/07.1f-editor3d-release --parallel 8
ctest --test-dir build/07.1f-editor3d-release --parallel 1 --output-on-failure
```

Integration coverage checks supported metallic-roughness factors, alpha mode/cutoff, double-sided, normal scale and occlusion strength; five texture roles and texCoord indices (including default texCoord 0); primitive material indices; external, embedded, missing and remote image references; content hash changes when external image bytes change; reappearance of a missing image; path traversal rejection; unsupported extension diagnostics; cache-hit reconstruction; existing geometry and Scene resolution regressions. It does not decode images or validate rendered material appearance, image samplers at runtime, arbitrary extensions, normals/UV vertex attributes or other platforms. Logs: `build/07.2c-prechange-build-20261117.log`, `build/07.2c-prechange-ctest-20261117.log`, `build/07.2c-focused-ctest-20261117.log`, `build/07.2c-final-build-20261117.log`, `build/07.2c-final-ctest-20261117.log`. See [07.2c report](reports/07.2c-gltf-material-metadata.md).

### 07.2b Material asset format and registry

Windows x64 MSVC Release validation used the existing `build/07.1f-editor3d-release` Ninja tree. Baseline before source changes: build reported no work; full CTest passed **51/51 in 15.59 s**. Focused tests after implementation passed **3/3 in 0.38 s**: `assets.registry.integration`, `assets.material.registry.integration`, and `assets.material.unit`. The first focused run exposed an old AssetRegistry integration assertion expecting v3 on explicit legacy-index mutation; the assertion was updated to v4, after which the test passed, including corrupt-index preservation. The final full Release build and complete CTest results are recorded in [07.2b report](reports/07.2b-material-asset-and-registry.md).

Exact focused commands from a VS 2022 x64 Developer PowerShell:

```powershell
cmake --build build/07.1f-editor3d-release --target astro_asset_registry_tests astro_material_asset_tests astro_material_registry_tests --parallel 8
ctest --test-dir build/07.1f-editor3d-release -R '^assets\.(material\.(unit|registry\.integration)|registry\.integration)$' --output-on-failure
```

`astro_material_asset_tests` checks defaults and full value/texture-role round trips, invalid ranges and non-finite numbers, unsupported schema, unknown/duplicate texture roles, and the 64 KiB limit. `astro_material_registry_tests` checks image/material registration, shared stable IDs, resolve, v4 serialization, missing image references, unsupported material schema, stale source detection, re-registration without source edits or ID replacement, reopen, and v3 read/explicit-write migration. The legacy registry integration also checks v1 no-write-on-open, explicit v4 migration, script resolution, rejection of malformed index, and preservation of its bytes. These tests do not prove PBR draw correctness, image decode/upload, importer compatibility, or any cross-platform path.

### 07.2a Material authoring contract assessment

Documentation-only assessment. No code, dependency, shader, asset format or public API changed. Windows x64 Release pre- and post-documentation builds both reported `ninja: no work to do`; the final full CTest passed **51/51 in 15.55 s**. Commands: `cmake --build build/07.1f-editor3d-release --parallel 8` and `ctest --test-dir build/07.1f-editor3d-release --output-on-failure`. Logs: `build/07.2-prechange-build-20261117.log`, `build/07.2-prechange-ctest-20261117.log`, `build/07.2-final-build-20261117.log`, `build/07.2-final-ctest-20261117.log`. The assessment is [07.2a report](reports/07.2a-material-authoring-contract.md); it adds no behavioral tests because no executable behavior changed.
### 07.2be Транзакционные примитивы и Scene View smoke

Команда `astro_scene_command_tests` проверяет dry-run без мутации, создание примитива, Undo/Redo со стабильными EntityId и ComponentId, удаление и восстановление поддерева с parent link, а также повторное удаление через Redo. `astro_editor --smoke` дополнительно рендерит Cube, Plane, Sphere и Cylinder через BGFX Scene View target, требует 4 mesh submissions и 0 mesh diagnostics, затем возвращает обычную smoke-сцену.

Команды Windows Release:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_scene_tests astro_scene_command_tests astro_scene_file_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^(scene\.unit|scene\.command\.integration|scene\.file\.integration|editor\.smoke)$"
```

Фактически: targeted build завершился успешно; целевой CTest **4/4 passed** за 6,12 с. Полный Release CTest завершился **96 passed, 1 skipped из 97 за 126,89 с**, ошибок нет; `editor.window_mixed_dpi.sdl.smoke` пропущен штатно, так как на системе не обнаружена подходящая пара дисплеев с разным масштабом. Проверка не включает pixel golden. BGFX smoke относится к доступному Windows D3D11 окружению; прочие графические backends не проверялись. [Отчёт](reports/07.2be-primitive-transactions-render-smoke.md).
# 07.2bw — DirectionalLight3D data contract

Release checks on Windows x64 use the existing `build/07.2d-release-clean` tree and a Visual Studio 2022 x64 Developer Command Prompt:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_scene_tests astro_scene_command_tests astro_scene_file_tests astro_scene_render3d_tests astro_scene_render3d_integration_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "scene.unit|scene.command.integration|scene.file.integration|runtime.render3d.scene_packet.unit|runtime.scene.render3d.integration"
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Coverage includes light defaults/range checks, typed add/set/remove with Undo/Redo and stable IDs, Scene v11 read/no-write plus explicit v12 upgrade, v12 data round-trip, and packet direction through parent rotation while ignoring translation/non-uniform scale. Packet testing does not validate shader response or rendered image; disabled lights are omitted. No lighting visual baseline exists yet.

### 07.2cf — BGFX framebuffer readback and Editor smoke stability

The Windows D3D11 no-light capture cases blit Scene/Game BGRA8 sRGB framebuffer attachments into separate BGFX read-back textures. CPU copies are compared to a 32×24 interior sample grid from the final Editor TGA viewport crops; acceptance is at least 99.5% of 768 samples within 8/255 per RGB channel. Legacy and zero-light cases each measured **768/768, maxDelta=0** for both views. This validates framebuffer-to-ImGui-to-window composition for these fixtures and backend only.

The Asset Browser orbit/pan smoke schedules ImGui mouse position/button events after `ImGui_ImplSDL3_NewFrame` and before `ImGui::NewFrame`; app SDL input and the SDL adapter test are unchanged. Release repeated test passed **5/5**. Commands (run from the repository root in a VS 2022 x64 environment):

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release -V -R "^editor\.runtime_bgfx_directional_light\.smoke$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --repeat until-fail:5 --output-on-failure -R "^editor\.asset_model_preview\.smoke$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Release build succeeded. Focused readback test passed **1/1** and printed the exact sample counts above; drag smoke passed **5/5**; full suite passed **110/110 runnable tests**, with one expected mixed-DPI skip, total **308.63 s**. Test `editor.window_mixed_dpi.sdl.smoke` skipped because this host lacks a suitable differently scaled display pair. See [report](reports/07.2cf-framebuffer-readback-and-smoke-input.md).

### 07.2cg — material and alpha framebuffer matrix

The BGFX/D3D11 readback matrix tests only the target relevant to each fixture. General `editor.smoke` exercises a Scene View BLEND fixture; `editor.scene_view_mask_cutoff.equal.smoke` checks Scene View MASK; Runtime Game View texture/MASK and mip-filter smokes check their Game View output. Readback compares a 32×24 interior sample grid against final-window TGA pixels. Tolerance is 8/255 per RGB channel. Current fixture thresholds and observations:

| Scenario | Match threshold | Observed | Max channel delta |
|---|---:|---:|---:|
| No-light Scene/Game | 99.5% | 768/768 each | 0 |
| Runtime Game texture and four mip filters | 99.5% | 768/768 each | 0 |
| Runtime Game MASK | 99.5% | 767/768 | 56 |
| Scene BLEND | 98.5% | 762/768 | 39 |
| Scene MASK | 98.5% | 758/768 | 108 |

The low-count alpha outliers are included in the reported metrics; their exact source (overlay/raster edge or color conversion) has not been classified. Scene alpha acceptance is therefore an empirical fixture threshold, not a color-accuracy guarantee or cross-backend contract.

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 -V -R "^(runtime\.render3d\.color_contract\.bgfx\.smoke|editor\.runtime_bgfx_directional_light\.smoke|editor\.runtime_bgfx_game_view_texture\.smoke|editor\.runtime_bgfx_game_view_mask\.smoke|editor\.runtime_bgfx_game_view_mipmap\.(9984|9985|9986|9987)\.smoke|editor\.smoke|editor\.scene_view_mask_cutoff\.equal\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Focused matrix: **10/10 passed**. Full Release CTest: **110 passed, 0 failed, 1 skipped of 111**, 304.97 s; mixed-DPI smoke was skipped because this host has no differently scaled display pair. Build completed; existing C4189 warnings remain in Editor C# metadata smoke locals. Evidence is Windows x64 / VS 2022 / D3D11 only. See [report](reports/07.2cg-framebuffer-material-alpha-matrix.md).

### 07.2ch — alternate BGFX backend readiness assessment

Read-only local inventory found Vulkan loader 1.4.357 and AMD Radeon Graphics reporting API 1.4.359. BGFX's `src/config.h` defaults `BGFX_CONFIG_RENDERER_VULKAN` on for Windows unless overridden, but that does not prove the linked Editor library can select it. The Editor sets `bgfx::RendererType::Direct3D11` and `fallback=false`; its Scene View build rules emit only `--platform windows -p s_5_0` binaries. No Vulkan backend launch was attempted because it would require source/shader changes outside this assessment.

Commands/results: `vulkaninfo --summary` — loader/device present (with a non-fatal Vulkan layer-manifest registry warning); `cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8` — `ninja: no work to do`; focused baseline `ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^(runtime\.render3d\.color_contract\.bgfx\.smoke|editor\.runtime_bgfx_directional_light\.smoke|editor\.runtime_bgfx_game_view_texture\.smoke)$"` — **3/3 passed** on D3D11. Full CTest was not repeated because executable behavior did not change. See [assessment report](reports/07.2ch-alternate-bgfx-backend-assessment.md).

### 07.2ci — BGFX backend startup smoke

The default smoke asserts that an unqualified Editor renderer remains Direct3D 11. The opt-in Vulkan smoke starts BGFX with fallback disabled, loads the SPIR-V shader programs and draws the ImGui Editor surface; CTest uses skip code 77 only when the linked BGFX build does not list Vulkan at all. A Vulkan initialization failure or invalid shader program is a failure. The smoke does not render a 3D scene or compare Vulkan pixels with D3D11.

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^editor\.bgfx\.backend\.(default|vulkan)\.smoke$"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure
```

Windows x64 / VS 2022 Release: shader generation and Editor build succeeded; focused backend tests **2/2 passed**. Verbose result: default `actual=Direct3D 11`, Vulkan `actual=Vulkan`, each with 14 draw calls. Full CTest: **112 passed, 0 failed, 1 skipped of 113 in 309.65 s**; mixed-DPI smoke skipped because the host does not have displays with differing content scales. Vulkan tests are opt-in smoke coverage on this AMD driver only; no 3D Vulkan draw, pixel golden or portability claim. See [07.2ci report](reports/07.2ci-bgfx-vulkan-startup-smoke.md).

## Vulkan Scene View material smoke (07.2cj)

`editor.bgfx.vulkan.scene_view.material.smoke` launches the existing D3D11 primitive/material Scene View smoke and a Scene View-only Vulkan variant, each writing a TGA under the build test directory. The Editor screenshot classifier counts the localized yellow diagnostic material, reports its renderer name, and each smoke enforces its own geometry/submission and color-coverage assertions. The CMake comparison wrapper checks both renderer labels and screenshots exist, then compares pixel counts with an allowed difference of `max(8, floor(D3D11_pixels × 0.05))`. This is a bounded, fixture-specific coverage comparison, not a whole-frame pixel golden or color-space guarantee. Vulkan does not run Game View-specific assertions here.

The current Windows x64/VS 2022/AMD host reported BGRA8 supported, D24S8/D24 unsupported, and D32F/D16 supported. The capability-driven depth selection made framebuffer allocation succeed under Vulkan; Scene View reported 139 frames, 7 mesh submissions in the last frame, and 402 yellow pixels. D3D11 reported the same 402 pixels. Focused backend/material CTest passed **4/4**; the final full CTest result and exact command are in [the 07.2cj report](reports/07.2cj-vulkan-scene-view-smoke.md). This validates only the current host/driver, not other GPUs, Vulkan Game View, other operating systems, or full-screen parity.
## Vulkan Runtime Game View framebuffer readback (07.2ck)

`editor.runtime_bgfx_vulkan_game_view.texture.smoke` runs the existing deterministic Play texture fixture with Vulkan explicitly selected and BGFX fallback disabled. It requires an active Camera3D-driven Play frame, Runtime BGFX adapter use, two mesh and texture submissions, and the same framebuffer-to-final-window sample comparison used by D3D11: 32×24 points, 8/255 per-channel tolerance, at least 99.5% matches. The D3D11 control is **768/768, maxDelta=0**. Current Vulkan reports **563/768, maxDelta=145**; testing the opposite vertical orientation gives **564/768, maxDelta=185**. The tested screen mean RGB is `(89.06,77.26,70.55)` and Game attachment mean is `(101.19,86.35,77.74)`. Vulkan therefore does not meet the acceptance threshold. CTest marks this specific, reported composition mismatch as skipped so it is not counted as a passing parity test; renderer/init/runtime failures still fail. The exact transfer/composition cause is not yet established. See [07.2ck report](reports/07.2ck-vulkan-game-view-readback.md).

## Vulkan ImGui color-path experiments (07.2cl)

Release build: `cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8` (run from VS 2022 x64 Developer environment). Focused command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -V -R "^(editor\.runtime_bgfx_game_view_texture\.smoke|editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke)$"
```

Explicit `BGFX_SAMPLER_SRGB` on mutable targets caused **0/768** matches on both backends, so it was reverted. BGFX ImGui output mode 1 for Vulkan also caused **0/768** and was reverted. Final restored-baseline focused CTest: **1 passed, 1 skipped, 0 failed**. D3D11 was **768/768, maxDelta=0**; Vulkan was **563/768, maxDelta=145** and skipped for the recognized mismatch. Full Release CTest: **113 passed, 2 skipped, 0 failed of 115 in 263.39 s**; skips were Vulkan Game View mismatch and unavailable mixed-DPI display configuration. Neither experiment is accepted as a fix; actual swapchain format and transfer stage are not measured. See [07.2cl report](reports/07.2cl-vulkan-imgui-color-transfer.md) and [D224](DECISIONS.md#d224--vulkan-game-view-color-transfer-investigation-072cl).

## Vulkan swapchain format and known-color chart (07.2cm)

The opt-in `editor.runtime_bgfx_vulkan.color_path.chart.smoke` queries the actual Win32 surface on the BGFX-selected physical device and reports BGFX's matching BGRA8 format choice. It then renders a four-pixel `BGRA8_SRGB_MUTABLE` chart through the current ImGui BGFX texture path and searches the captured TGA for the four expected sample colors in order. Acceptance is all four samples within 8/255 per channel. This smoke measures final-window texture output; it does not change the existing Game View attachment-to-window test or its 99.5% threshold.

Observed on this Windows x64 AMD host: surface `VK_FORMAT_B8G8R8A8_UNORM`, `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`; chart values RGB `(3,3,3)`, `(190,126,63)`, `(32,100,198)`, `(252,253,254)` against `(0,0,0)`, `(192,128,64)`, `(30,100,200)`, `(255,255,255)`, giving **4/4**, max delta **3**. Vulkan Game View remains **563/768**, max delta **145**, and is skipped only for that recognized mismatch. Targeted CTest: **4 passed, 1 skipped, 0 failed** (D3D11 default, Vulkan startup, chart, localization; Game View parity skip). Full Release CTest: **114 passed, 2 skipped, 0 failed of 116 in 207.75 s**; second skip is unavailable mixed-DPI setup. See [report](reports/07.2cm-vulkan-surface-format-and-color-chart.md) and [D225](DECISIONS.md#d225--vulkan-surface-format-and-known-color-chart-072cm).

## Vulkan Game View target/window tap diagnostics (07.2cn)

Test: `editor.runtime_bgfx_vulkan_game_view.tap.smoke` (Release, Windows x64). Enable via `ASTRO_VULKAN_GAME_VIEW_TAP_SMOKE=1` in the existing Vulkan Game View fixture. The smoke requires target, BGFX backbuffer, screenshot and viewport dimensions, `uvFlipY`, 24 per-row match counts and five BGRA target/window probes. It also requires the existing 768-sample comparison and 99.5% threshold to remain visible; the diagnostic itself does not require parity. Current Vulkan measurement: target 624×416, backbuffer 1100×720, screenshot 1280×800, rectangle `(288,217)+726×462`, `uvFlipY=0`, 563/768 (alternate Y 564/768). The parity smoke remains a recognized skip. Full Release CTest: **115 passed, 2 skipped, 0 failed of 117 in 211.17 s** (Vulkan parity and unavailable mixed-DPI display). See [report](reports/07.2cn-game-view-target-window-taps.md).

## Controlled Vulkan screenshot coordinate scaling (07.2co)

Tests: `editor.runtime_bgfx_vulkan_game_view.tap.smoke` (requested 1100×720) and `editor.runtime_bgfx_vulkan_game_view.tap.1280x800.smoke`. `ASTRO_VULKAN_GAME_VIEW_TAP_SIZE` changes only the explicit Vulkan tap smoke's initial SDL client size. Both tests verify the requested SDL/backbuffer values at capture, read the TGA dimensions, and require the viewport rectangle, UV orientation, 24 row totals, five BGRA probes and existing 768-point/99.5% readback diagnostics to be emitted. Exact screenshot sizes, row totals and pixel values are reported measurements, not universal driver-specific constants. On the current AMD/Vulkan host, 1100×720 yields TGA 1280×800, rect 726×462 vs target 624×416 and 563/768 matches; 1280×800 yields TGA 1280×800, rect 624×416 equal to target and 768/768 matches with maxDelta 0. The second run also reports 32 matches on each of 24 rows and five exact BGRA probes. D3D11 texture control passed. Full Release CTest: **116 passed, 2 skipped, 0 failed of 118 in 188.82 s**; skips were the recognized 1100×720 Vulkan mismatch and unavailable mixed-DPI display pair. This is host-specific smoke evidence, not a portable guarantee or production resize fix. See [report](reports/07.2co-vulkan-capture-coordinate-scaling.md).

## Vulkan surface extent after resize (07.2cp)

The tap smoke also queries `VkSurfaceCapabilitiesKHR` for the selected BGFX physical device and the Editor HWND immediately before screenshot capture. It reports `currentExtent`, min/max extent, SDL drawable, dimensions passed to `bgfx::reset`, BGFX stats, and the BGFX screenshot TGA dimensions. On this host at 1100×720, the first four agree at 1100×720, but the TGA is 1280×800; at 1280×800 all agree at 1280×800. This is evidence that the stale-size discrepancy is in the BGFX screenshot target/path rather than the queried HWND surface extent. It does not identify the internal `FrameBufferVK` chosen by `BGFX_INVALID_HANDLE`, and it does not fix Vulkan Game View parity. Focused tests: **2 tap passes, 1 recognized parity skip**. Full Release CTest: **116 passed, 2 skipped, 0 failed of 118 in 189.04 s**; skips were the known Vulkan mismatch and unavailable mixed-DPI pair. See [the 07.2cp report](reports/07.2cp-vulkan-swapchain-extent-after-resize.md).

## BGFX invalid-handle screenshot target (07.2cq)

No code changed in this source-trace substage. Focused verification command:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.runtime_bgfx_vulkan_game_view\.tap(\.1280x800)?\.smoke|editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke)$"
```

The Release target was up to date. Result: **2 passed, 1 skipped, 0 failed of 3**; the skip is the already-recognized 1100×720 Vulkan parity mismatch, while tap diagnostics passed at 1100×720 and 1280×800. BGFX source trace confirms the invalid handle selects Vulkan `m_backBuffer`; its screenshot reads `m_sci.imageExtent`. Full CTest was not rerun because there were no code changes; the latest full run remains **116 passed, 2 skipped, 0 failed of 118** (07.2cp). This source trace does not determine why BGFX's stored extent remains 1280×800 in the smaller-size capture. See [the report](reports/07.2cq-bgfx-invalid-handle-screenshot-target.md).
## BGFX Vulkan resize frame capture trace (07.2cr)

The 1100×720 `editor.runtime_bgfx_vulkan_game_view.tap.smoke` enables `ASTRO_VULKAN_GAME_VIEW_RESIZE_TRACE` only for its test process. It records reset source/request dimensions, BGFX stats on the reset frame and following frames, and nine BGFX screenshots: one baseline capture plus four consecutive captures after each resize transition. The CMake smoke reads each generated TGA header and reports actual extents; files are written to a unique test-local directory under the build tree.

Observed Windows x64 / AMD Vulkan result: frame 19 baseline 1100×720; reset to 1280×800 detected at frame 21, with frames 21–24 screenshots 1280×800; reset back to 1100×720 detected at frame 46. Stats were 1280×800 at frame 46, then 1100×720 at frame 47; frames 46–49 screenshots all remained 1280×800. Tap readback remained 563/768, maxDelta 145. One interim run reported 768/768, but the next instrumented run and final suite reproduced the mismatch, which remains a recognized skip; do not treat a transient run as parity acceptance.

Build:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
```

Focused tests:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.runtime_bgfx_vulkan_game_view\.tap(\.1280x800)?\.smoke|editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke)$"
```

Result: **2 passed, 1 skipped, 0 failed of 3**. Full Release CTest:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Result: **116 passed, 2 skipped, 0 failed of 118 in 207.55 s**. Skips: known Vulkan Game View composition mismatch; mixed-DPI smoke unavailable because no distinct display scales were present. No production renderer changes were made. See [the 07.2cr report](reports/07.2cr-bgfx-resize-frame-capture-trace.md).
## Vulkan shrink swapchain recreation diagnosis (07.2cs)

Temporary instrumentation was added only to the clean ignored checkout `build/spike-deps/bgfx/src/renderer_vk.cpp`, then restored from that checkout's `HEAD` and rebuilt before final tests. The one direct Vulkan tap run exited 0 and reported:

- Initial create: descriptor/current/min/max/selected extent all 1100×720.
- Grow transition: current/min/max extent 1280×800; BGFX descriptor remained 1100×720; `presentScaling=1`; selected image extent 1280×800.
- Shrink transition: request returns to 1100×720; no swapchain `create`/`recreated` event follows. Backend logs show `m_desc=1100×720`, `m_sci.imageExtent=1280×800`, `m_needToRecreateSwapchain=0`. Stats are not a proxy for actual screenshot size.
- Post-shrink captures stay 1280×800; Game View readback remains 563/768 (maxDelta 145).

After restoring BGFX source and rebuilding:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.runtime_bgfx_vulkan_game_view\.tap(\.1280x800)?\.smoke|editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The ordinary Release target linked successfully. Focused CTest: **2 passed, 1 skipped, 0 failed**. Full CTest: **116 passed, 2 skipped, 0 failed of 118 in 194.94 s**. Skips remain the known Vulkan Game View parity mismatch and unavailable mixed-DPI display configuration. This diagnosis is from one Windows x64 AMD Vulkan host; it is not a fix or cross-driver guarantee. See [the report](reports/07.2cs-bgfx-vulkan-shrink-recreate-root-cause.md).
## Vulkan fixed-surface resize fix (07.2ct)

The pinned BGFX patch is built from the repository root with:

```powershell
pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.runtime_bgfx_vulkan_game_view\.tap(\.1280x800)?\.smoke|editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

The guarded script accepts only BGFX commit `eebf5686a8c5f1c77e1af2dad17b5746ba17da8f`, refuses unrelated local BGFX changes, applies the tracked patch once, and builds the Release library. The resize smoke requires nine TGA extents: 1100×720 baseline, four 1280×800 post-grow captures, and four 1100×720 post-shrink captures. Focused run: **3 passed, 0 failed, 0 skipped**. The 1100×720 Vulkan tap achieved **768/768** Game View/final-window sample matches with maxDelta **0**, exceeding the existing 99.5% threshold. Full Release CTest: **117 passed, 0 failed, 1 skipped of 118 in 236.55 s**; the only skip was the mixed-DPI test, unavailable because the host lacks two displays with distinct scaling. These are results for one Windows x64 AMD Vulkan driver only.

## BGFX patch clean-copy verification (07.2cu)

A fresh local staging was built without network or installation:

```powershell
$root = 'build/07.2cu-bgfx-clean'
New-Item -ItemType Directory -Path $root
git clone --no-hardlinks build/spike-deps/bgfx build/07.2cu-bgfx-clean/bgfx
git clone --no-hardlinks build/spike-deps/bx build/07.2cu-bgfx-clean/bx
git clone --no-hardlinks build/spike-deps/bimg build/07.2cu-bgfx-clean/bimg
git -C "$root/bgfx" checkout --detach eebf5686a8c5f1c77e1af2dad17b5746ba17da8f
git -C "$root/bx" checkout --detach 57548da89a07771c5b0f8a6711149be70e08a329
git -C "$root/bimg" checkout --detach 22177183239e18d7af603e6915156371cc38d18d
New-Item -ItemType Directory -Force "$root/bgfx/.build/projects"
Copy-Item build/spike-deps/bgfx/.build/projects/vs2022 "$root/bgfx/.build/projects" -Recurse
pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1 -BgfxRoot build/07.2cu-bgfx-clean/bgfx
pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1 -BgfxRoot build/07.2cu-bgfx-clean/bgfx
```

The checkouts were detached at BGFX `eebf5686a8c5f1c77e1af2dad17b5746ba17da8f`, BX `57548da89a07771c5b0f8a6711149be70e08a329`, and BIMG `22177183239e18d7af603e6915156371cc38d18d`. Generated VS 2022 projects were copied from the matching local BGFX staging because `genie` is unavailable. First patch/build and second idempotent build both succeeded; clean BGFX diff check passed. Existing Editor focused Vulkan tests again passed **3/3**. This test compiled the clean-copy library but did not link it into the Editor; only one Vulkan host was available. See [report](reports/07.2cu-bgfx-patch-clean-build.md).

## Vulkan resize repeatability on one host (07.2cv)

Repeat the fixed-size and grow/shrink smoke tests five times each:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --repeat until-fail:5 -R "^(editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke|editor\.runtime_bgfx_vulkan_game_view\.tap\.smoke|editor\.runtime_bgfx_vulkan_game_view\.tap\.1280x800\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release -V --output-on-failure --parallel 1 -R "^editor\.runtime_bgfx_vulkan_game_view\.tap\.smoke$"
```

On the current machine, all 15 executions passed in 58.76 s. The tap trace produced one 1100×720 baseline, four 1280×800 grow frames, and four 1100×720 shrink frames. Readback measured **768/768**, maxDelta **0**. `vulkaninfo --summary` reported only one physical device (AMD Radeon Graphics), so this does not validate another driver. The full suite was not rerun because no source changed; latest full Release result from 07.2ct: **117 passed, 0 failed, 1 unavailable mixed-DPI skip**. See [report](reports/07.2cv-vulkan-resize-repeatability.md).

## Two-cycle Vulkan resize smoke (07.2cw)

CTest `editor.runtime_bgfx_vulkan_game_view.tap.resize_stress.smoke` passes `STRESS_CYCLES=2` to the Vulkan tap smoke. The Editor's test-only `ASTRO_VULKAN_GAME_VIEW_RESIZE_CYCLES` accepts only 1 or 2 and defaults to the existing one-cycle behavior. For two cycles, four controlled transitions complete before the final readback; the smoke requires their order and all nine TGA extents (baseline + two captures after each transition). Run five times:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --repeat until-fail:5 -R "^editor\.runtime_bgfx_vulkan_game_view\.tap\.resize_stress\.smoke$"
```

On the current AMD Vulkan host the stress test passed **5/5**; the final Game View readback measured **768/768**, maxDelta **0**. Full Release CTest: **118 passed, 0 failed, 1 skipped of 119** (mixed-DPI display pair unavailable). This does not verify another Vulkan device/driver. See [report](reports/07.2cw-vulkan-multi-cycle-resize-smoke.md).
## 07.2cx — PointLight3D Scene/Game rendering

Focused Windows x64 Release checks cover Scene bounds/defaults, typed command dry-run/validation/Undo/Redo and catalog ordering, v12 read/no-rewrite plus v13 point-light round-trip, hierarchical packet positions, four-light deterministic cap/overflow diagnostics, and the existing directional visual regression. `editor.runtime_bgfx_point_light.smoke` launches the real D3D11 Editor, authoring a blue point light in Scene View and in the active Runtime Game View. It requires at least 16 exact-blue pixels in each viewport and a nontrivial screenshot. This checks visible light consumption, not physically calibrated intensity or cross-driver image equivalence.

Commands:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_scene_tests astro_scene_command_tests astro_scene_file_tests astro_scene_render3d_tests astro_scene_render3d_integration_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(scene\.unit|scene\.command\.integration|scene\.file\.integration|runtime\.render3d\.scene_packet\.unit|runtime\.scene\.render3d\.integration|editor\.runtime_bgfx_directional_light\.smoke|editor\.runtime_bgfx_point_light\.smoke)$"
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Results on Windows x64/MSVC Release: focused suite **7/7 passed**; full Release CTest **119 passed, 0 failed, 1 skipped of 120 in 485.39 s**. The one skip is `editor.window_mixed_dpi.sdl.smoke`, since no two displays with distinct scaling were available. Point-light GPU smoke used the current D3D11 path; it does not validate another GPU or backend.

## 07.2cy — PointLight3D Inspector authoring

Build from an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests astro_scene_tests astro_scene_command_tests astro_scene_file_tests astro_scene_render3d_tests astro_scene_render3d_integration_tests --parallel 8
```

Focused regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.localization\.unit|scene\.unit|scene\.command\.integration|scene\.file\.integration|runtime\.render3d\.scene_packet\.unit|runtime\.scene\.render3d\.integration|editor\.primitive_material\.smoke|editor\.runtime_bgfx_directional_light\.smoke|editor\.runtime_bgfx_point_light\.smoke)$"
```

`editor.runtime_bgfx_point_light.smoke` verifies that the Inspector displays enabled, linear color, intensity, range, Apply and Remove controls. Its build-local fixture checks typed Add/Set/Remove plus Set Undo/Redo and Remove Undo; the same smoke continues to require visible blue-lit pixels in Scene View and Runtime Game View. `editor.localization.unit` checks Russian strings and scans ImGui labels for missing translations. The controls send user-entered values to existing Scene validators; they do not silently clamp an out-of-range draft.

Windows x64/MSVC Release results: focused group **9/9 passed in 13.91 s**; full CTest **119 passed, 0 failed, 1 skipped of 120 in 238.35 s**. The only skip was `editor.window_mixed_dpi.sdl.smoke` because this host has no monitor pair with different scaling. The UI smoke checks rendered controls and command transactions; automated pointer-driven edits are not covered. See [07.2cy report](reports/07.2cy-point-light-inspector.md).

## 07.2cz — DirectionalLight3D Inspector authoring

Build from an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests astro_scene_tests astro_scene_command_tests --parallel 8
```

Focused regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.localization\.unit|scene\.unit|scene\.command\.integration|editor\.primitive_material\.smoke|editor\.runtime_bgfx_directional_light\.smoke|editor\.runtime_bgfx_point_light\.smoke)$"
```

The directional-light smoke verifies Inspector controls, derived direction text, and Add/Set/Remove transactions with Undo/Redo; it retains front/back Scene View orientation and Scene/Game rendered-light checks. The localization unit test checks Russian labels and the direction explanation. Pointer-driven Apply coverage is described in 07.2d0 below; testing remains on one Windows GPU/driver.

Windows x64/MSVC Release results: focused group **6/6 passed in 19.95 s**; full CTest **119 passed, 0 failed, 1 skipped of 120 in 248.87 s**. The one skip was `editor.window_mixed_dpi.sdl.smoke`; the host does not have two displays with distinct scaling. The directional-light visual smoke ran on the current D3D11 adapter. See [07.2cz report](reports/07.2cz-directional-light-inspector.md).

## 07.2d0 — pointer-driven light Inspector smoke

Build in an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Focused regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

The directional and point-light smokes inject mouse down/up at each displayed Apply button, assert the typed command's updated intensity, then Undo and verify the original fixture values. Existing Scene/Game lighting pixel assertions and Inspector command-history checks still run. On Windows x64/MSVC Release the focused group passed **3/3 in 10.27 s**. Full Release CTest passed **119 tests, 0 failed, 1 skipped of 120 in 196.27 s**; the skipped test is the mixed-DPI case, which needs two monitors with distinct scaling. This is one host/driver only. See [the report](reports/07.2d0-light-inspector-pointer-smoke.md).

## 07.2d1 — light Inspector checkbox and intensity drag

Build from an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Focused regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

Each light smoke clicks the Enabled checkbox, drags the intensity slider across its measured track, and checks that both draft values changed. Apply must update the scene through the existing typed command; Undo restores intensity and Enabled to their original fixture values. RGB input coverage is added in 07.2d2. Focused Release tests passed **3/3 in 13.70 s**. Full Release CTest passed **119 tests, 0 failed, 1 skipped of 120 in 475.32 s**; the mixed-DPI test was skipped because a differently scaled monitor pair was unavailable. Evidence is from one Windows x64/MSVC/D3D11 host. See [the report](reports/07.2d1-light-inspector-control-input.md).

## 07.2d2 — RGB light Inspector pointer input

Build in an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Focused regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

Each light smoke independently drags R, G and B, verifies the draft channels changed, applies the complete color through the current typed command, and undoes to the original component values. The point-light test covers both inspectors in sequence; the directional-light test independently covers its inspector. Focused Release tests passed **3/3 in 13.70 s**. The full Release CTest command above passed **119 tests, 0 failed, 1 skipped of 120 in 475.32 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because a pair of differently scaled displays was unavailable. The build completed with three existing MSVC C4189 unused-variable warnings in C# metadata smoke code. Evidence is limited to one Windows x64/MSVC/D3D11 host; macOS, Linux and other graphics drivers were not tested. See [the report](reports/07.2d2-light-inspector-rgb-pointer-input.md).

## 07.2d3 — Editor Inspector accessibility assessment

No implementation changed in this assessment. Release build check:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Result: successful, `ninja: no work to do`.

Focused existing regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

Result: **3/3 passed in 34.65 s**. These tests validate localized light controls, pointer edits, Apply/Undo and rendered light output; they do not test keyboard or gamepad navigation. `SDLInputAdapterTests.cpp` tests keyboard/gamepad mapping events for Runtime actions, but that is a separate input layer. Source inspection confirms the Editor enables ImGui keyboard navigation; the SDL3 ImGui backend has gamepad polling code, but the Editor only initializes `SDL_INIT_VIDEO` and omits `ImGuiConfigFlags_NavEnableGamepad`. Therefore this is not evidence of active Editor gamepad navigation. The previous full Release CTest result remains **119 passed, 0 failed, 1 skipped of 120** from 07.2d2; full CTest was not repeated because this assessment changed no runtime code.

Suggested acceptance for a future implementation: keyboard focus traversal reaches Enabled, intensity, all RGB controls and Apply; keyboard edits are reflected in the draft; Apply updates the Scene and Undo restores it. A virtual SDL gamepad should verify focus traversal, slider adjustment, activation and disconnect/reconnect without requiring physical hardware. Manual checks on a real controller and other supported operating systems remain separate evidence.

## 07.2d4 — synthetic keyboard navigation in light Inspector

Build from an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Focused Release regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

The light smoke harness sends Tab/Enter with `ImGuiIO::AddKeyEvent`. It checks that focus reaches Enabled and the intensity slider, Enter changes the checkbox draft, and the Scene component stays at its baseline before Apply. This tests ImGui navigation and draft isolation only; it bypasses SDL event delivery, does not exercise physical keyboard input, slider value adjustment, keyboard Apply/Undo or gamepad navigation.

Focused Release result: **3/3 passed in 9.80 s**. Full regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Full Release CTest result: **119 passed, 0 failed, 1 skipped of 120 in 187.25 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because a differently scaled monitor pair was not available. Build succeeded with three existing MSVC C4189 warnings in the C# metadata smoke path. Evidence is limited to Windows x64/MSVC/Release/D3D11.

## 07.2d5 — SDL keyboard route for light Inspector

Build in an x64 Visual Studio Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_localization_tests --parallel 4
```

Focused Release regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "editor\.(localization\.unit|runtime_bgfx_directional_light\.smoke|runtime_bgfx_point_light\.smoke)$"
```

The light smoke harness posts SDL key down/up events with the active window ID. The production event loop polls them and calls `ImGui_ImplSDL3_ProcessEvent`. Tests confirm Tab focus on Enabled/intensity, Enter toggling the Enabled draft, and unchanged Scene component data before Apply. This is synthetic SDL input, not OS-level or physical keyboard validation.

Focused Release result: **3/3 passed in 7.81 s**. Keyboard entry of a numeric slider value and keyboard Apply/Undo were attempted but did not change the draft/commit the command, so they are not counted as implemented or passing. No pointer fallback is used for these keyboard assertions.

Full Release regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Full Release CTest result: **119 passed, 0 failed, 1 skipped of 120 in 177.97 s**. The only skipped test was `editor.window_mixed_dpi.sdl.smoke`, which requires two displays with different scale settings unavailable on this host. Build succeeded with three existing MSVC C4189 warnings in the C# metadata smoke path. Evidence is limited to Windows x64/MSVC/Release/D3D11.
## 07.2d6 — Light Inspector keyboard edit diagnostic

Windows x64/MSVC/Release/D3D11. Build from a Visual Studio x64 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor --parallel 4
```

Focused diagnostics:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -V -R "editor\.(runtime_bgfx_directional_light|runtime_bgfx_point_light)\.smoke$"
```

Result: **2/2 passed in 7.62 s**. Both smoke outputs report `navCursorVisible=1`, `textInput=1`, `sdlTextAccepted=1`, `sliderActiveAfterEnter=0`, and `numericDraftEdited=0`; the focus/edit gap is reported as a diagnostic, not treated as a passing keyboard value edit. A normal interactive Editor check reproduced the gap using Windows UI keyboard injection: Tab focus reached PointLight intensity; Enter, Right and text `5.25` left the displayed draft at 1.00. Pointer-based Apply/Undo and rendering checks continue to pass. A trial global `ConfigNavCursorVisibleAlways` setting broke the existing pointer smoke and was removed. No physical keyboard device was tested.

Full Release regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1
```

Result: **119 passed, 0 failed, 1 skipped of 120 in 172.04 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because a suitable mixed-scale display pair was unavailable. The Release build succeeded; it emitted three existing MSVC C4189 warnings in C# metadata smoke code. No physical-keyboard, keyboard Apply/Undo, alternate OS or GPU backend verification was performed. See [07.2d6 report](reports/07.2d6-light-inspector-keyboard-edit.md).

## 07.2d7 — Light Inspector numeric keyboard editing

The normal Release tree's `astro_editor.exe` was held open by an existing Editor window and was left untouched. The full build and tests ran in the isolated ignored tree `build/07.2d7-isolated` with local SDL3/bgfx/ImGui dependencies and the cached .NET SDK. The full Release build completed; MSVC still reports three existing C4189 warnings in C# metadata smoke code.

Focused tests:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "editor\.runtime_bgfx_(point|directional)_light\.smoke$|editor\.localization\.unit$"
```

Result: **3/3 passed**. Both SDL light smokes enter `5.25` into the numeric field, observe the changed Inspector draft, and confirm Scene component data has not changed before Apply. Existing pointer/command-history assertions still exercise Apply and Undo/Redo; this keyboard-input smoke does not claim keyboard activation of Apply or keyboard-only Apply/Undo. The localization unit test passes.

Full Release regression:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Build completed. CTest result: **117 passed, 2 failed, 1 skipped of 120 in 142.76 s**. The skipped test was `editor.window_mixed_dpi.sdl.smoke` because no suitable mixed-scale display pair was available. The failures were `editor.runtime_bgfx_vulkan_game_view.tap.smoke` and `.tap.resize_stress.smoke`, in Vulkan capture dimensions immediately after resize. On focused rerun, the first passed and resize-stress failed again on the frame-19 capture; following frames reported the requested extent. These unrelated Vulkan resize checks remain unresolved. No physical-keyboard test was performed. See [07.2d7 report](reports/07.2d7-light-inspector-numeric-keyboard-edit.md) and D246.

## 07.2d8 — Vulkan resize baseline capture timing

The Vulkan Game View resize trace requested its baseline screenshot at frame 19, one frame before the first synthetic resize. BGFX processes screenshot requests on its render thread; the initial baseline occasionally contained the 1280×800 extent even though the first resize event had not yet been reported by the Editor. Moved only that request to frame 8 to give the render queue more frames to capture 1100×720 before transitions. Screenshot count, resize cycle schedule, expected extents, and final readback assertions remain unchanged.

Release Editor build:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --target astro_editor --parallel 4'
```

Focused Vulkan resize checks:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^editor\.runtime_bgfx_vulkan_game_view\.tap(\.1280x800)?\.smoke$|^editor\.runtime_bgfx_vulkan_game_view\.tap\.resize_stress\.smoke$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --repeat until-fail:5 -R "^editor\.runtime_bgfx_vulkan_game_view\.tap\.resize_stress\.smoke$"
```

Result: **3/3 passed**, then two-cycle resize-stress repeated **5/5**. Full Release CTest passed **119, 0 failed, 1 skipped of 120 in 139.66 s**; mixed-DPI was skipped because the host lacks a suitable display pair. The first full run after the change had a transient DirectionalLight smoke failure because a generated temporary project directory already existed; the focused retry and final full run passed. MSVC still emitted three existing C4189 warnings for C# metadata smoke locals. Validation was on the Windows x64 AMD Vulkan device only. See [07.2d8 report](reports/07.2d8-vulkan-resize-baseline-capture.md) and D247.
## Подэтап 09.2 — Codex project context и plan validation

Проверка активного Release build tree `build/07.2d7-isolated`:

```powershell
cmake --build build/07.2d7-isolated --config Release --target astro_scene_command_tests --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^scene\.command\.integration$"
```

Integration coverage проверяет UTF-8 метаданные проекта/сцены, идентичность и состав снимка, доступный каталог команд, отклонение пустой метки, неизвестной команды, устаревшей версии схемы и повторяющегося ID шага. Также проверяется, что context read и plan validation не меняют сцену. Результаты реализации находятся в [отчёте 09.2](reports/09.2.md). Это не тест JSON/IPC, файловой системы, natural-language Codex, payload execution или permissions.

## Подэтап 09.3a — read-only property preview

Целевой Release integration test `scene.command.integration` проверяет typed before/after значения, идентичность Scene/Entity/property, no-op, устаревшую версию команды, отсутствующий entity, неизвестное свойство и отсутствие изменения Scene. Команда и результаты приведены в [отчёте 09.3a](reports/09.3a-property-preview.md).

## Подэтап 09.3b — подтверждение и применение

Unit `ai.codex_change_review.unit` проверяет отсутствие pending preview, отсутствие мутации при preview, отказ при изменении активной сцены/устаревшем значении, обновление preview, транзакционное применение, Undo/Redo и Cancel. `editor.ai_change_review.smoke` открывает изолированный проект, синтетически нажимает Preview и Confirm в панели Editor и проверяет отображённый typed diff и новое имя сущности; тест сохраняет временную сцену до регрессии проверки сохранения. Эти проверки охватывают только имя сущности через `entity.set_property`, а не permissions/границу безопасности или произвольные команды.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --target astro_editor astro_codex_change_review_tests --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "ai\.codex_change_review\.unit|editor\.ai_change_review\.smoke"
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Проверка 2026-11-23: целевой набор **2/2 passed**; полная Release-сборка прошла; CTest **121 passed, 0 failed, 1 skipped из 122 за 131,67 с**. `editor.window_mixed_dpi.sdl.smoke` пропущен, потому что на этом хосте нет подходящей пары дисплеев. Сборка выводит три существующих MSVC C4189 warnings о неиспользуемых локальных переменных smoke C# diagnostics. Итоги и ограничения: [09.3b report](reports/09.3b-editor-confirm-apply.md).

## Подэтап 09.3c — typed review видимости SpriteRenderer

`ai.codex_change_review.unit` также проверяет preview видимости уже назначенного SpriteRenderer: no mutation, отказ при смене проекта и stale-текстуре, сохранение AssetId, транзакционные Apply/Undo/Redo и Cancel. `editor.ai_sprite_visibility_review.smoke` открывает тестовый проект, синтетически нажимает Preview и Confirm, затем сохраняет и загружает Scene повторно, проверяя новое значение visibility и неизменённый AssetId. `editor.localization.unit` проверяет русские подписи новой формы. Этот тест не проверяет добавление компонента или назначение нового ресурса.

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "ai\.codex_change_review\.unit|editor\.ai_change_review\.smoke|editor\.ai_sprite_visibility_review\.smoke|editor\.localization\.unit|scene\.command\.integration"
```

На Windows x64/MSVC Release целевой набор прошёл **5/5**, полная Release-сборка прошла, CTest сообщил **122 passed, 0 failed, 1 skipped из 123 за 135,39 с**. Пропущен только `editor.window_mixed_dpi.sdl.smoke`, поскольку подходящая пара масштабируемых дисплеев недоступна. Сохранились три MSVC C4189 warnings для C# metadata-smoke локальных переменных в `editor/main.cpp`. Подробности и известные ограничения: [09.3c report](reports/09.3c-sprite-visibility-review.md).

## Подэтап 09.3d — подтверждаемое создание 3D-примитива через AI Change Review

Unit `ai.codex_change_review.unit` дополнен проверками read-only preview, ожидаемого Entity ID, родителя/имени/формы/видимости, отказа при изменении проекта или расходовании ожидаемого ID, подтверждения через транзакцию, стабильного Undo/Redo и Cancel. Новая оконная проверка `editor.ai_primitive_creation_review.smoke` использует панель Editor, подтверждает Cube, сохраняет временную сцену и проверяет повторную загрузку объекта. Локализация и regressions старых review UI сценариев также проверяются.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "ai\.codex_change_review\.unit|editor\.ai_(change_review|sprite_visibility_review|primitive_creation_review)\.smoke|editor\.localization|scene\.command\.integration|editor\.primitive_material\.smoke"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Windows x64/MSVC Release: focused review/localization/scene-command/primitive set **7/7 passed**. Full Release build passed; complete CTest **123 passed, 0 failed, 1 skipped of 124 in 189.32 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because a suitable pair of differently scaled displays was unavailable. Three existing MSVC C4189 warnings concern unused C# metadata smoke locals when `editor/main.cpp` is recompiled. See [09.3d report](reports/09.3d-primitive-creation-review.md).

## Подэтап 09.3e — AI Change Review для добавления Camera3D

Unit `ai.codex_change_review.unit` покрывает read-only preview, регистрацию актуальной транзакционной `camera3d.add`, идентичность проекта/сцены и целевой сущности, отказ при устаревшем состоянии, подтверждение через существующую команду, неактивное состояние камеры, Undo/Redo и отмену. `editor.ai_camera_addition_review.smoke` открывает тестовый проект, выбирает сущность без камеры, подтверждает добавление из панели, сохраняет Scene и проверяет Camera3D после повторной загрузки. `editor.localization.unit` проверяет новые RU-строки; `scene.command.integration` и четыре review UI smokes проверяют командные и предыдущие сценарии.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R 'ai\.codex_change_review\.unit|editor\.ai_(change_review|sprite_visibility_review|primitive_creation_review|camera_addition_review)\.smoke|editor\.localization\.unit|scene\.command\.integration|editor\.primitive_material\.smoke'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

На Windows x64/MSVC Release сборка завершилась успешно. Целевой набор: **8/8 passed**. Старые name-review, sprite-visibility и новый camera-addition smoke выдержали по три последовательных повтора. Полный CTest: **124 passed, 0 failed, 1 skipped из 125 за 507.13 с**; `editor.window_mixed_dpi.sdl.smoke` пропущен, так как отсутствует пара дисплеев с разным масштабированием. См. [09.3e report](reports/09.3e-camera-addition-review.md). Новые тесты доказывают только предусмотренный локальный workflow; они не подтверждают удалённый Codex transport, permissions, sandbox или ручное визуальное тестирование.

## Подэтап 09.3f — AI Change Review для параметров Camera3D

Unit `ai.codex_change_review.unit` проверяет read-only preview FOV/near/far, отсутствие изменений до подтверждения, отказ для сменившейся сцены/проекта и устаревшего lens snapshot, запрет no-op, выполнение `camera3d.set_lens`, сохранение Component ID и active-флага, Undo/Redo и Cancel. `editor.ai_camera_lens_review.smoke` использует активную камеру, подтверждает изменённые значения, затем сохраняет и повторно загружает Scene и сверяет lens, Component ID и active-флаг. `editor.localization.unit` проверяет переведённые поля и предупреждение о влиянии на Game View. Предыдущие review smoke, Scene command integration и primitive material regression включены в целевой набор.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --target astro_editor astro_codex_change_review_tests astro_editor_localization_tests --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R 'ai\.codex_change_review\.unit|editor\.ai_(change_review|sprite_visibility_review|primitive_creation_review|camera_addition_review|camera_lens_review)\.smoke|editor\.localization\.unit|scene\.command\.integration|editor\.primitive_material\.smoke'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.ai_camera_lens_review\.smoke$'
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

На Windows x64/MSVC Release target build прошёл; при компиляции редактора выведены три известные C4189 warnings о неиспользуемых локальных переменных C# metadata diagnostics. Целевой набор: **9/9 passed**; повторяемость нового camera-lens UI smoke: **3/3**. Полный CTest: **125 passed, 0 failed, 1 skipped из 126 за 134.27 с**. Единственный пропуск — `editor.window_mixed_dpi.sdl.smoke`, для него не было двух дисплеев с разным масштабированием. UI проверен автоматическим оконным smoke, вручную в активном редакторе не проверялся. Детали: [09.3f report](reports/09.3f-camera-lens-review.md).

## Подэтап 09.3g — AI Change Review для активного выбора Camera3D

`ai.codex_change_review.unit` проверяет Preview переключения и явной очистки камеры, отсутствие изменений до подтверждения, отказ при смене project/scene/активного выбора/идентичности компонента, запрет no-op, выполнение существующего `camera3d.set_active`, сохранение Component ID, Undo/Redo и Cancel. Два оконных smoke проходят по отдельности через Preview → Confirm: один переключает камеру, второй очищает её; каждый сохраняет и повторно загружает сцену и сверяет компонентные ID и active state. Clear smoke проверяет модель edit Scene; Play Mode остается на runtime-копии и не должен потерять свою активную камеру. Unit localization проверяет подписи и предупреждения для переключения/очистки.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --target astro_editor astro_codex_change_review_tests astro_editor_localization_tests --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R 'ai\.codex_change_review\.unit|editor\.ai_(change_review|sprite_visibility_review|primitive_creation_review|camera_addition_review|camera_lens_review|camera_activation_review|camera_clear_review)\.smoke|editor\.localization\.unit|scene\.command\.integration|editor\.primitive_material\.smoke'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.ai_camera_(activation|clear)_review\.smoke$'
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64/MSVC Release: target build and full build succeeded; target regressions **11/11 passed**, and the two added window smokes each passed **3/3** consecutive runs. Full CTest: **127 passed, 0 failed, 1 skipped of 128 in 138.16 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because the host does not expose the required two displays at different scales. Editor compile emitted three existing C4189 warnings for unused C# metadata diagnostic locals. Tests automate UI input and scene save/reload; manual GUI verification was not performed. Details: [09.3g report](reports/09.3g-camera-selection-review.md).

## Подэтап 09.3h — оценка контракта Transform для AI review

Это assessment-only slice; тесты не добавлялись, потому что runtime/UI-код не менялся. Перед оценкой Release build tree был актуален (`ninja: no work to do`). Профильные проверки Scene, transactional-команд, AI Change Review, Camera3D resolver и Scene View прошли **6/6**:

```powershell
cmake --build build/07.2d7-isolated --config Release --target astro_editor astro_codex_change_review_tests --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(ai\.codex_change_review\.unit|scene\.command\.integration|scene\.unit|runtime\.render3d\.camera_mesh\.unit|editor\.scene_camera_pose\.unit|editor\.scene_view_camera3d\.unit)$'
```

Инспекция контракта выявила, что Transform хранится локально, мировая Camera3D pose выводится через иерархию, но зарегистрированной typed transactional-команды для изменения Transform нет. Поэтому AI-предпросмотр/применение не добавлялись. Полный Release CTest не запускался повторно: изменений source/test не было; последний полный прогон 09.3g — **127 passed, 0 failed, 1 skipped of 128**. Результаты оценки и ограничения: [09.3h report](reports/09.3h-transform-contract-assessment.md).

## Подэтап 09.3i — транзакционная команда локального Transform

`entity.set_transform` v1 публикует полный local payload и девять отдельных numeric полей в каталоге команд. Integration test проверяет стабильный порядок/описание схемы, отсутствие мутации при dry-run, отклонение отсутствующей сущности и NaN, применение позиции/вращения/масштаба и Undo/Redo с неизменным Transform ComponentId. Scene unit дополнительно проверяет, что прямой setter сохраняет ComponentId и отвергает бесконечные значения без изменения прежнего Transform. Камера, Scene serialization, 3D renderer и текущие AI review действия включены в регрессионный набор.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --target astro_scene_tests astro_scene_command_tests astro_editor --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.unit|scene\.command\.integration|scene\.file\.integration|ai\.codex_change_review\.unit|runtime\.render3d\.camera_mesh\.unit|editor\.scene_camera_pose\.unit|editor\.scene_view_camera3d\.unit)$'
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Целевой Release build и полная Release сборка прошли; focused regression: **7/7 passed**. Первый полный CTest дал 126 passed, 1 failure и 1 skip: `editor.scene_view_mask_mips.cutoff_transition.hidpi.far.smoke` встретил уже существующий каталог проекта и сообщил, что не изменял его. Тест прошёл при отдельном повторе; следующий полный CTest завершился **127 passed, 0 failed, 1 skipped of 128 in 143.37 s**. Пропуск — `editor.window_mixed_dpi.sdl.smoke`, поскольку нет двух дисплеев с разным scaling. При перекомпиляции Editor MSVC показал три прежних предупреждения C4189 для неиспользуемых локальных C# metadata diagnostics. No visual Editor smoke was added: this slice introduces a command contract only and does not add an authoring widget or AI Transform review. Details: [09.3i report](reports/09.3i-transform-command.md).

## Подэтап 09.3j — AI Change Review для локального Transform

Unit-покрытие проверяет локальные before/after и read-only подготовку, несовпадение проекта, устаревшую цепочку родительских сущностей, применение через `entity.set_transform`, стабильность Transform Component ID, Undo/Redo, no-op и Cancel. Оконный smoke проходит кнопку предпросмотра и подтверждения синтетическим SDL/ImGui вводом, проверяет, что Scene не меняется до подтверждения, затем сохраняет и повторно открывает сцену с ожидаемым локальным Transform и Camera3D. World camera position/target/up показываются только как вычисляемая производная поза и не входят в payload.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.ai_transform_review\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.unit|scene\.command\.integration|ai\.codex_change_review\.unit|editor\.localization\.unit|editor\.scene_camera_pose\.unit|editor\.scene_view_camera3d\.unit|editor\.ai_(change|sprite_visibility|primitive_creation|camera_addition|camera_lens|camera_activation|camera_clear|transform)_review\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64 Release build succeeded. Focused regression passed **14/14**, and the new window smoke passed **3/3** consecutive runs. The full CTest run finished **128 passed, 0 failed, 1 skipped of 129 in 139.47 s**. The skipped test is `editor.window_mixed_dpi.sdl.smoke`; this machine has no pair of displays with different scaling. MSVC emitted three existing C4189 warnings for unused C# metadata diagnostic locals. Automated UI input does not replace manual physical mouse review. The Editor preview remains an in-process consent flow, not a security boundary. See [09.3j report](reports/09.3j-transform-review.md) and D258.

## Подэтап 09.3k — транзакционное переподчинение и AI Change Review

Unit-тесты проверяют read-only snapshot источника, целевой цепочки и полного затронутого поддерева; отклонение stale-preview после изменения предка назначения и Transform потомка; применение, сохранение local Transform/ComponentId, no-op, Cancel и Undo/Redo. Integration-тест каталога проверяет схему `entity.reparent`, dry-run без мутации, неизвестного родителя, запрет цикла, сохранение потомков и транзакционную историю. Editor smoke синтетическим SDL/ImGui вводом подтверждает preview без мутаций, изменение производной Camera3D world pose, применение, сохранение и повторное открытие сцены. Физическая мышь отдельно не тестировалась.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.ai_reparent_review\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.unit|scene\.command\.integration|ai\.codex_change_review\.unit|editor\.localization\.unit|editor\.ai_(change|sprite_visibility|primitive_creation|camera_addition|camera_lens|camera_activation|camera_clear|transform|reparent)_review\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64 Release build succeeded. Focused regression: **13/13 passed**; the new Editor smoke passed **3/3 consecutive runs**. Full CTest: **129 passed, 0 failed, 1 skipped of 130 in 145.33 s**. The skipped `editor.window_mixed_dpi.sdl.smoke` requires two displays with different scaling, unavailable on this host. MSVC emitted the existing three C4189 warnings for unused C# metadata diagnostic locals. This verifies registered command behavior, Editor UI automation and scene round-trip, but is not manual physical-mouse or cross-platform validation. See [09.3k report](reports/09.3k-entity-reparent-review.md) and D259.


## Подэтап 09.3l — Hierarchy drag/drop reparent

Smoke harness `--smoke-hierarchy-reparent` синтетическим SDL/ImGui вводом тащит одну сущность на другую и затем в отдельную зону корня сцены. Он проверяет применение `entity.reparent`, root unparent, Undo/Redo, сохранение local Transform и ComponentId, связи потомков, сохранение сцены и повторную загрузку. Это автоматизированный оконный ввод; ручное движение мышью отдельно не проверялось.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_reparent_drag\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(editor\.localization\.unit|scene\.unit|scene\.command\.integration|scene\.file\.integration|ai\.codex_change_review\.unit|editor\.ai_reparent_review\.smoke|editor\.hierarchy_reparent_drag\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64 Release build succeeded. The focused set passed **7/7** and the new smoke passed **3/3 consecutive runs**. Full CTest passed **130/131 with 0 failures and 1 skip** in **138.03 s**; `editor.window_mixed_dpi.sdl.smoke` is skipped because this host cannot provide two differently scaled displays. The first full run exposed the two new `PushID` strings to the existing UI-string localization check; they were changed to hidden ImGui IDs, after which localization and full CTest passed. The build retained three existing MSVC C4189 warnings for unused C# metadata-validation locals. Full test log: `build/07.2d7-isolated/09.3l-full-ctest.log`. See [09.3l report](reports/09.3l-hierarchy-drag-reparent.md) and D260.


## Подэтап 09.3m — оценка группового переподчинения

Это assessment-only подэтап: код, API и пользовательские ресурсы не менялись; новых тестов не добавлялось. Проверены текущие Scene/command/transaction контракты, доступность CMake/CTest/MSVC и существующий Hierarchy smoke.

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.unit|scene\.command\.integration|scene\.file\.integration|ai\.codex_change_review\.unit|editor\.localization\.unit|editor\.ai_reparent_review\.smoke|editor\.hierarchy_reparent_drag\.smoke)$'
```

Сборка актуальна (`ninja: no work to do`); профильный Release набор прошёл **7/7**. Полный CTest не повторялся, поскольку подэтап только оценивает существующие интерфейсы и не меняет код. Непосредственный предыдущий полный прогон 09.3l: **130 passed, 0 failed, 1 skipped of 131**; пропуск — `editor.window_mixed_dpi.sdl.smoke` без пары дисплеев с разным scaling. См. [09.3m report](reports/09.3m-multi-reparent-assessment.md), [09.3l report](reports/09.3l-hierarchy-drag-reparent.md) и D261.


## Подэтап 09.3n — групповое переподчинение Hierarchy

Integration-проверки `scene.command.integration` покрывают опубликованную unsigned EntityId-array схему, dry-run без мутации, отклонение пустого/неизвестного набора и цикла, дедупликацию и нормализацию выбранного предка с потомком, одну запись истории, no-op, сохранение локального Transform/ComponentId и Undo/Redo. `editor.hierarchy_reparent_many_drag.smoke` через синтетические SDL/ImGui события выбирает два независимых корня и потомка одного из них, переносит группу, проверяет Undo/Redo и round-trip файла сцены. Прежний одиночный drag, AI reparent review, сериализация и локализация входят в regression-набор.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_reparent_many_drag\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|scene\.file\.integration|editor\.localization\.unit|editor\.ai_reparent_review\.smoke|editor\.hierarchy_reparent_drag\.smoke|editor\.hierarchy_reparent_many_drag\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64/MSVC Release: full build passed; new smoke **3/3** consecutive runs; focused set **6/6 passed**. Full CTest **131 passed, 0 failed, 1 skipped of 132 in 144.73 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because the host does not provide two displays with different scaling. Recompiling Editor produced the three existing C4189 warnings for unused C# metadata diagnostic locals. UI input is synthetic, not physical mouse testing; other platforms were not tested. Full log: `build/07.2d7-isolated/09.3n-full-ctest.log`. See [09.3n report](reports/09.3n-group-reparent.md) and D262.


## Подэтап 09.3o — оценка массового Inspector

Assessment-only: проверены текущий primary-only Inspector, отдельный список Hierarchy selection, транзакционный `entity.set_transform`, `CommandSchema` типы и доступная модель `CommandTransaction`. Код, API, UI, проектные сцены и пользовательские ресурсы не менялись; новых тестов не добавлялось.

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.ai_reparent_review\.smoke|editor\.hierarchy_reparent_drag\.smoke|editor\.hierarchy_reparent_many_drag\.smoke)$'
```

Release-сборка актуальна (`ninja: no work to do`); профильный regression набор **5/5 passed**. Полный CTest не повторялся, так как код/тесты не менялись. Последний полный прогон 09.3n: **131 passed, 0 failed, 1 skipped из 132 за 144.73 s**. См. [09.3o assessment](reports/09.3o-multi-inspector-assessment.md) и D263.

## Подэтап 09.3p — групповой Inspector local Transform

`scene.command.integration` проверяет `TransformAssignmentArray`, dry-run без изменения live Scene, пустой/дублирующий/неизвестный набор, неконечное значение, отказ всей группы, одну запись Undo, no-op, стабильные ComponentId и Undo/Redo. `editor.hierarchy_multi_transform_inspector.smoke` открывает Editor fixture с двумя разными local Transform, проверяет mixed state, затем через общий handler Apply применяет одно поле к группе и проверяет Undo/Redo + сохранение/повторную загрузку Scene. Тестовый путь задаёт numeric draft напрямую и не является автоматизированной проверкой физического ввода текста в поле.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|scene\.file\.integration|editor\.localization\.unit|editor\.ai_reparent_review\.smoke|editor\.hierarchy_reparent_drag\.smoke|editor\.hierarchy_reparent_many_drag\.smoke|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure
```

Windows x64/MSVC Release build passed. After the draft-lifetime fix, new smoke passed **3/3 repeated runs**; focused regression passed **7/7**. Full CTest passed **132/133**, 0 failures, 1 skip in **144.02 s**; only `editor.window_mixed_dpi.sdl.smoke` skipped because this host lacks two monitors with distinct scaling. Complete output: `build/07.2d7-isolated/09.3p-full-ctest.log`. See [09.3p report](reports/09.3p-multi-transform-inspector.md) and D264.

## Подэтап 09.3q — реальный SDL/ImGui клавиатурный ввод и stale draft

`editor.hierarchy_multi_transform_inspector.smoke` активирует первое mixed numeric поле, отправляет Ctrl+A, SDL text input `12.5` и Enter. Проверка подтверждает изменение draft, отсутствие изменений Scene до Apply, затем внешне изменяет Transform и проверяет `stale == true`, `Apply disabled`, сохранение draft до Reload и его очистку при Reload. После обновления проверяются групповое Apply, одна запись истории, Undo/Redo и save/reload.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат: build успешен; новый smoke **3/3**, focused regression **3/3**, полный CTest **132/133**, 0 failures и 1 ожидаемо skipped (`editor.window_mixed_dpi.sdl.smoke`; на хосте нет двух дисплеев с разным DPI), **183.73 s**. В сборке остались три предупреждения MSVC C4189 для прежних неиспользуемых C# metadata smoke locals. Лог: `build/07.2d7-isolated/09.3q-full-ctest.log`. SDL smoke не равен ручной проверке физической клавиатуры. См. D265 и [отчёт 09.3q](reports/09.3q-multi-transform-keyboard-stale-draft.md).

## Подэтап 09.3r — сброс группового draft при смене выделения

`editor.hierarchy_multi_transform_inspector.smoke` вводит числовой draft в группу из двух сущностей, меняет selection до одной сущности, проверяет очистку значения и факт отображения сообщения `Selection changed; unapplied Transform edits were discarded.` Затем восстанавливает группу, проверяет новый snapshot и продолжает Apply, одну history entry, Undo/Redo и save/reload.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат: Release build успешен; новый smoke **3/3**, focused regression **3/3**, полный CTest **132/133**, 0 failures и 1 skipped за **146.54 s**. Пропуск `editor.window_mixed_dpi.sdl.smoke` требует двух дисплеев с разным DPI. Полный лог: `build/07.2d7-isolated/09.3r-full-ctest.log`. См. D266 и [отчёт 09.3r](reports/09.3r-multi-transform-selection-draft-discard.md).

## Подэтап 09.3s — замена multi-selection группой того же размера

`editor.hierarchy_multi_transform_inspector.smoke` создаёт draft, затем меняет состав выбора с пары `{primary, secondary}` на пару `{secondary, primitive fixture}`. Размер остаётся равен двум; проверяются фактический список Entity ID, очистка draft и показ предупреждения. После возвращения исходной пары выполняются Apply, одна запись истории, Undo/Redo и save/reload.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат: Release build успешен; smoke **3/3**, профильные тесты **3/3**, полный CTest **132/133**, 0 failures и 1 skipped за **149.76 s**. Пропуск mixed DPI требует двух дисплеев с разным масштабом. Полный лог: `build/07.2d7-isolated/09.3s-full-ctest.log`. См. D267 и [отчёт 09.3s](reports/09.3s-multi-transform-same-count-selection.md).

## Подэтап 09.3t — удаление участника группы при активном draft

Smoke создаёт групповой Transform draft, удаляет вторую сущность существующей командой `entity.delete_subtree` v1 и проверяет, что Inspector оставил только живую сущность, очистил draft и показал предупреждение. Затем Undo должен вернуть прежние Entity/Component IDs и Transform snapshot; smoke завершает исходные Apply/Undo/Redo/save/reload проверки.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат Windows x64 Release: build успешен с тремя предупреждениями MSVC C4189 в C# metadata smoke locals; новый editor smoke **3/3**, focused regression **3/3**, полный CTest **132/133**, 0 failures и 1 skipped за **148.50 s**. Пропущен `editor.window_mixed_dpi.sdl.smoke`, поскольку нужен второй DPI дисплей. Полный лог: `build/07.2d7-isolated/09.3t-full-ctest.log`. Детали: D268 и [отчёт 09.3t](reports/09.3t-multi-transform-delete-selection.md).

## Подэтап 09.3u — удаление поддерева с активным групповым draft

Временная smoke сцена включает выбранного Transform-родителя с дочерним объектом. Через `entity.delete_subtree` v1 удаляются оба объекта; тест проверяет сброс группового draft и уведомление, затем Undo восстанавливает оба Entity ID, Component ID, значения Transform и связь родителя с дочерним объектом.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат Windows x64 Release: build успешен с тремя C4189 предупреждениями о C# metadata smoke locals; editor smoke **3/3**, focused regression **3/3**, полный CTest **132/133**, 0 failures и один пропуск за **146.44 s**. Пропущен `editor.window_mixed_dpi.sdl.smoke` из-за требований к двум DPI дисплеям. Полный лог: `build/07.2d7-isolated/09.3u-full-ctest.log`. См. D269 и [отчёт 09.3u](reports/09.3u-multi-transform-subtree-delete.md).


## Подэтап 09.3v — SDL-клик по Hierarchy Delete subtree

Smoke `editor.hierarchy_multi_transform_inspector.smoke` перемещает указатель и отправляет down/up по центру реального ImGui-контрола **Delete subtree**, проверяя активацию handler, удаление выбранного родительского поддерева, очистку draft, предупреждение и Undo с восстановлением иерархии. Для корректного hit testing тест скрывает перекрывающие окна Open Scene, Game View и Settings. Команда и схема сцены не меняются.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Windows x64 Release: build успешен с тремя существующими MSVC C4189 warnings в C# metadata smoke locals; smoke **3/3**, focused regression **3/3**, полный CTest **132 passed, 0 failed, 1 skipped из 133 за 205.60 s**. `editor.window_mixed_dpi.sdl.smoke` skipped: нужны два дисплея с разным DPI. Полный лог: `build/07.2d7-isolated/09.3v-full-ctest.log`. См. D270 и [отчёт 09.3v](reports/09.3v-hierarchy-delete-button-smoke.md).

## Подэтап 09.3w — обычная раскладка с открытыми окнами

В smoke `editor.hierarchy_multi_transform_inspector.smoke` Game View и Settings остаются открытыми, а Hierarchy не получает программный focus. Reset layout разделяет Scene View и Game View на соседние области, поэтому оба viewport доступны и Scene View сохраняет прежнюю геометрию. Окно Open Scene, оставленное проверкой Ctrl+O, закрывается SDL-кликом по X; затем выполняется SDL move/down/up по реальной кнопке **Delete subtree**.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(scene\.command\.integration|editor\.localization\.unit|editor\.workspace_layout_policy\.unit|editor\.smoke|editor\.runtime_bgfx_game_view\.smoke|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Windows x64 Release: smoke **3/3**, профильные проверки **6/6**, полный CTest **132 passed, 0 failed, 1 skipped из 133 за 198.15 s**; пропущен `editor.window_mixed_dpi.sdl.smoke` из-за отсутствия второго дисплея с разным DPI. Сборка успешна с тремя C4189 warnings в C# metadata smoke locals. Лог: `build/07.2d7-isolated/09.3w-full-ctest.log`. См. D271 и [отчёт 09.3w](reports/09.3w-hierarchy-delete-normal-layout.md).

## Подэтап 09.3x — размеры compact/high-density-request dock layout

`EditorWorkspaceLayoutPolicy` задаёт `gameViewPaneFraction` (compact 0.55, wide 0.50). Unit test проверяет расчётную долю и минимальную projected width. `editor.hierarchy_multi_transform_inspector.smoke` проверяет actual wide dock node; compact near/far alpha-ramp smoke проверяют actual node при 900×650; high-density-request near/far smoke — actual node при 1440×900 с SDL high-density флагом. Smoke проверяет minimum width/height и непересечение с Hierarchy.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V -R '^(editor\.workspace_layout_policy\.unit|editor\.scene_view_mask_mips\.cutoff_transition\.(compact|hidpi)\.(near|far)\.smoke|editor\.hierarchy_multi_transform_inspector\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Release build успешен с тремя прежними C4189 warnings. Повторяемый Hierarchy smoke **3/3**, профильные тесты **6/6**, полный CTest **132 passed, 0 failed, 1 skipped из 133 за 197.29 s**. Единственный пропуск — `editor.window_mixed_dpi.sdl.smoke` (нет двух дисплеев с разными DPI). Фактические dock размеры: compact 900×650 — Game View **284×182**, Visual Logic **231×182**; wide 1100×1080 — **316×345** и **315×345**; high-density-request 1440×900 — Game View **414×288**. SDL выводил `displayScale=1.0`, `pixelDensity=1.0` во всех профилях, поэтому реальный Windows 125% scale не подтверждён. Лог: `build/07.2d7-isolated/09.3x-full-ctest.log`; профильный лог: `build/07.2d7-isolated/09.3x-focused-ctest.log`. См. D272 и [отчёт 09.3x](reports/09.3x-compact-hidpi-layout.md).

## Подэтап 09.3y — проверка реального Windows 125% (проверено с ограничениями)

Release build под Developer Command Prompt:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build/07.2d7-isolated --config Release --parallel 4'
```

Результат: exit code 0; при компиляции `editor/main.cpp` остались три прежних предупреждения C4189 для C# metadata smoke locals.

На главном дисплее scale был 100% (рекомендованный). Выбор secondary display 1 в Settings показывает disabled scale; главный display 2 разрешает менять его. Через штатный Windows UI применён 125%, затем восстановлен 100%; разрешение и топология экранов не менялись.

При 125% Hierarchy smoke:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --repeat until-fail:3 -R '^editor\.hierarchy_multi_transform_inspector\.smoke$'
```

Результат: **3/3 passed**. Целевая группа layout/DPI:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V -R '^(editor\.workspace_layout_policy\.unit|editor\.hierarchy_multi_transform_inspector\.smoke|editor\.scene_view_mask_mips\.cutoff_transition\.(compact|hidpi)\.(near|far)\.smoke)$'
```

Результат: **6/6 passed за 13.46 s**. SDL подтвердил `displayScale=1.25`, `uiScale=1.25`, `fontScale=1.25`, `pixelDensity=1.0`. Размеры не изменились относительно 100% и пересечение Game View/Hierarchy отсутствует: compact — **284×182** / **231×182**, wide — **316×345** / **315×345**, high-density request — **414×288** / **413×288** (Game View / Visual Logic).

Полный Release CTest при 125%:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результат: **127 passed, 6 failed из 133 за 195.43 s**, без пропусков; `editor.window_mixed_dpi.sdl.smoke` прошёл. Пять отказов — `editor.runtime_bgfx_directional_light.smoke`, `editor.smoke`, `editor.scene_view_mask_cutoff.equal.smoke`, `editor.scene_view_mask_mips.boundary.first-pass.near.smoke` и `.far.smoke`: захват финальных экранных пикселей не совпал с framebuffer при строгих BGRA8 sRGB thresholds. Шестой — `editor.ai_transform_review.smoke`: synthetic input оставил Transform на x=1.25 вместо ожидаемых 2,3,4. Это обнаруженные DPI-зависимые ограничения тестов/ввода; полный регрессионный прогон при 125% **неуспешен**.

После возврата 100% профильная retry-группа из восьми тестов прошла **3/8**: unit, Hierarchy и AI Transform. Пять pixel-readback тестов выше не прошли повторно до трёх запусков; полный Release CTest после возврата масштаба не запускался. Logs: `build/07.2d7-isolated/09.3y-125-focused-ctest.log`, `09.3y-full-ctest-125dpi.log`, `09.3y-100-focused-retry.log`. См. D273 и [отчёт 09.3y](reports/09.3y-windows-125-percent-check.md).

## 09.3z — стабилизация pixel-readback smoke

Для изоляции pixel-readback скрывать Scene View help tooltip только при `--smoke`; это плавающий UI overlay и он не входит в содержимое BGFX Scene View framebuffer. Порог comparisons не изменён. Проверено в Release при `displayScale=1.0`:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R '^(editor\.runtime_bgfx_directional_light\.smoke|editor\.smoke|editor\.scene_view_mask_cutoff\.equal\.smoke|editor\.scene_view_mask_mips\.boundary\.first-pass\.(near|far)\.smoke)$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Результаты: pixel-readback группа **5/5 passed**; полный CTest **132 passed, 0 failed, 1 skipped из 133 за 196.26 s**. `editor.window_mixed_dpi.sdl.smoke` пропущен из-за отсутствия двух экранов с различным DPI. AI Transform прошёл при 100%; real Windows 125% повторить для этого smoke не удалось в данном запуске, поэтому прежнее наблюдение при 125% остаётся незакрытым. Полный прогон не тестирует отдельную DPI transition пару. См. D274 и [09.3z report](reports/09.3z-dpi-pixel-readback-diagnosis.md).

## 09.3aa — AI Transform review на Windows scale 125%

Тестовый профиль `editor.ai_transform_review.smoke` проверяет preview и нажатие подтверждения AI diff. При системном масштабе 125% содержимое прежнего окна высотой 820 logical px не помещалось. Высота окна в этом smoke увеличена до 1000; product UI и DPI ввод не менялись.

Проверка:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --repeat until-fail:3 -R '^editor\.ai_transform_review\.smoke$'
```

Результат при `displayScale=1.25`, `uiScale=1.25`, `fontScale=1.25`: **3/3 passed**. После восстановления главного дисплея на 100% целевая проверка прошла **1/1**. Полный CTest при 100% дал **131 passed, 1 failed, 1 skipped из 133**; benchmark `editor.scene_view3d.benchmark.smoke` отдельно повторён и прошёл **1/1**, mixed-DPI тест пропущен из-за отсутствия двух мониторов с разными scale. Полный suite после retry не перезапускался.

## 09.3ab — повторный Release regression после изоляции smoke-проекта

Для smoke/benchmark имя project fixture содержит SDL ticks и timestamp `std::chrono::steady_clock`, уменьшая риск повторного использования каталога другим процессом или после нового запуска SDL. Старые временные каталоги не удаляются.

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --output-log build/07.2d7-isolated/09.3ab-benchmark-repeat.log --repeat until-fail:3 -R '^editor\.scene_view3d\.benchmark\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --output-log build/07.2d7-isolated/09.3ab-full-ctest.log --parallel 1
```

Сборка прошла с тремя известными MSVC C4189 warnings. Benchmark smoke прошёл **3/3**; полный CTest: **132 passed, 0 failed, 1 skipped из 133 за 142.29 s**. `editor.window_mixed_dpi.sdl.smoke` пропущен: среда не предоставляет два дисплея с разным DPI. Логи находятся в ignored build-каталоге.

## 09.3ac — проверка mixed-DPI предусловия на текущей конфигурации

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ac-mixed-dpi-target.log -R '^editor\.window_mixed_dpi\.sdl\.smoke$'
```

SDL перечислил два дисплея: `id=1 bounds=0,0,2560x1440 contentScale=1` и `id=2 bounds=-1920,0,1920x1080 contentScale=1`. Smoke завершился предусмотренным пропуском (exit code 77): `mixedDpiTransition=skipped reason=no-distinct-content-scales sourceScale=1`. Это подтверждает отсутствие подходящей пары в текущих настройках, а не отказ перехода окна. Системные настройки не менялись. Для полного перехода теста нужны два дисплея с различным `contentScale`.

## 09.3ad — реальный mixed-DPI переход и восстановление исходного scale

Через Windows Settings display 3 был временно установлен на 125%, display 2 остался на 100%. Целевая проверка:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ad-mixed-dpi-125.log -R '^editor\.window_mixed_dpi\.sdl\.smoke$'
```

Результат: **1/1 passed**. SDL сообщил `id=1@1.0`, `id=2@1.25`, выбрал `mixedDpiPair source=1@1 target=2@1.25`; переход обновил `uiScale`/`fontScale` до 1.25, обратный переход восстановил 1.0 (`sdlEventMask=3`). После возврата display 3 к 100% контрольная команда:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ad-mixed-dpi-restored-100.log -R '^editor\.window_mixed_dpi\.sdl\.smoke$'
```

корректно завершилась ожидаемым skip с `no-distinct-content-scales`. Разрешение display 3 осталось 1920×1080; разрешения и топология не менялись. Полный CTest не запускался.

## 09.3ae — полный Release CTest при 125% и контроль на 100%

Полный прогон при временно установленном Windows scale 125% на основном дисплее:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --output-log build/07.2d7-isolated/09.3ae-full-ctest-125.log --parallel 1
```

Результат: **130 passed, 3 failed, 0 skipped из 133 за 206.69 s**. Отказали `editor.scene_view_mask_cutoff.equal.smoke` и `editor.scene_view_mask_mips.boundary.first-pass.near.smoke` / `.far.smoke`. В каждом framebuffer comparison было `scene=756/768`, порог `98.5%`, tolerance `8/255`; экранный probe ожидаемого magenta `BGRA 255,0,255` дал `147,19,147`. Допуск не менялся.

После восстановления основного дисплея до 100% повторены те же три теста:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ae-125-failures-restored-100.log -R "^(editor\.scene_view_mask_cutoff\.equal\.smoke|editor\.scene_view_mask_mips\.boundary\.first-pass\.(near|far)\.smoke)$"
```

Итог: **3/3 passed**; readback `scene=758/768`. Windows Settings подтвердил основной дисплей `100% (рекомендуется)`, `2560×1440`.

Mixed-DPI контроль после возврата:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ae-mixed-dpi-restored-100.log -R "^editor\.window_mixed_dpi\.sdl\.smoke$"
```

Smoke корректно пропущен (`no-distinct-content-scales`), так как оба дисплея теперь `contentScale=1.0`. Это ожидаемое отсутствие предусловия, а не ошибка. Полный CTest при 100% не выполнялся. Сборка до DPI-прогона была актуальна (`ninja: no work to do`); production code и пороги не изменялись. Полные и focused логи находятся в игнорируемом `build/07.2d7-isolated/`.

## 09.3af — локализация MASK альфа readback расхождения

Release build diagnostic logging:

```powershell
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64
cmake --build build/07.2d7-isolated --config Release --parallel 4
```

На Windows scale 125% повторены три targets из 09.3ae:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3af-mask-diagnostic-125.log -R "^(editor\.scene_view_mask_cutoff\.equal\.smoke|editor\.scene_view_mask_mips\.boundary\.first-pass\.(near|far)\.smoke)$"
```

Результат: **0/3 passed** (воспроизводятся те же три отказа). В каждом случае SDL сообщил `displayScale=1.25`, `pixelDensity=1`, logical/pixel window и screenshot `1100×720`; BGFX target `596×354`, экранный rect `596×353`. На образце MASK cutoff target был `BGRA=(255,0,255,128)`, итоговый снимок — `BGRA=(147,19,147,191)`. Четыре MASK shader варианта сохраняют входную alpha для прошедшего cutoff; компоновка Scene View через ImGui смешивает этот пиксель повторно. Это локализует alpha contract issue; 125%-полный CTest не запускался в 09.3af.

Масштаб восстановлен через Windows Settings на 100%, затем выполнена контрольная группа:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3af-mask-control-100.log -R "^(editor\.scene_view_mask_cutoff\.equal\.smoke|editor\.scene_view_mask_mips\.boundary\.first-pass\.(near|far)\.smoke)$"
```

Итог: **3/3 passed**, `scene=758/768`. Production shader/rendering поведение, thresholds и API не менялись; добавлен только failure-only вывод alpha/DPI полей в `editor/main.cpp`. `git diff --check` прошёл с обычными LF→CRLF предупреждениями. Полный регресс не запускался. Следующий рекомендуемый подэтап — исправить alpha output MASK fragment после cutoff и покрыть тестами без ослабления порогов.

### 09.3ag — проверка MASK alpha output и Release DPI-регрессия

Smoke проверяет реальный Scene/Game BGFX результат; после alpha cutoff принятый MASK пиксель должен иметь alpha 255. Scene View cutoff и mip-boundary тесты также сравнивают alpha канал, не только RGB. Runtime Game View тест требует `gameAlpha=checked` при `MASK=ON`.

Сборка: `cmake --build build/07.2d7-isolated --config Release --parallel 4` — успешно; три ранее наблюдавшихся MSVC C4189 warnings остались.

Целевой набор при 100% — **4/4 passed**; Game View MASK alpha **768/768, maxDelta=0**, Scene View **762/768, maxDelta=39**. Полный CTest при 100% — **132 passed, 0 failed, 1 skipped из 133 за 200.55 s**. Пропущен `editor.window_mixed_dpi.sdl.smoke`, так как перед этим прогоном экраны имели одинаковый scale.

Целевые Scene View тесты при 125% — **3/3 passed**, `displayScale=1.25`, **760/768, maxDelta=39**. Полный CTest при 125% — **133 passed, 0 failed, 0 skipped за 215.85 s**, mixed-DPI transition прошёл. Системный scale затем восстановлен на 100%, разрешение 2560×1440. Проверены Windows x64 Release и локальный BGFX/D3D11 путь; другие GPU/backends не проверялись.

Логи: `build/07.2d7-isolated/09.3ag-mask-focused-100.log`, `09.3ag-full-ctest-100.log`, `09.3ag-mask-focused-125.log`, `09.3ag-full-ctest-125.log`.

### 09.3ah — аудит покрытия MASK shader variants

Перед оценкой выполнена Release сборка: `cmake --build build/07.2d7-isolated --config Release --parallel 4` — `ninja: no work to do`.

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.3ah-mask-baseline.log -R "^(editor\.runtime_bgfx_game_view_mask\.smoke|editor\.scene_view_mask_cutoff\.(below|equal|above)\.smoke|editor\.scene_view_mask_mips\.boundary\.first-pass\.(near|far)\.smoke)$"
```

Результат: **6/6 passed за 16.24 s**. Сопоставление test fixture и выбора shader подтверждает две unlit ветви: Scene View MASK factor-only cutoff использует untextured/color путь; mip-boundary и Runtime Game View MASK используют base-color texture. Их glTF triangle fixture содержит POSITION и TEXCOORD_0, но не NORMAL, поэтому Scene View ветвь с `useDirectionalLighting` и Runtime BgfxSceneRenderer `canLight` не активируются. Lit MASK fragment shaders компилируются при сборке, но их alpha output этим smoke не проверяется.

Production code, fixtures, GPU настройки и thresholds не менялись. Полный CTest не запускался: подэтап ограничен аудитом покрытия, а существующие целевые smoke дали базовую проверку. Доказательная база Windows x64 Release/BGFX/D3D11; см. [отчёт 09.3ah](reports/09.3ah-mask-shader-coverage-assessment.md). Следующий шаг — реальные lit MASK Scene/Game fixtures, включающие normals и активный DirectionalLight3D.
### 09.3ai — lit MASK smoke

Команды Windows Release:

```powershell
cmake --build build/07.2d7-isolated --config Release
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V -R '^editor\.scene_view_mask_lit\.(color|textured)\.smoke$'
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R '^(editor\.runtime_bgfx_game_view_mask\.smoke|editor\.scene_view_mask_cutoff\.(below|equal|above)\.smoke|editor\.scene_view_mask_mips\.boundary\.(first-pass\.)?(near|far)\.smoke)$'
```

Сборка прошла с тремя существующими MSVC C4189 warnings в C# metadata locals. Focused lit tests: **2/2 passed за 5.47 s** (`sceneLitMaskColor=1/textured=0` и `color=0/textured=1`; каждый readback 762/768, maxDelta=39). Существующие MASK cutoff/runtime/mip tests: **6/6 passed за 16.09 s**. Полный Release CTest: **134 passed, 0 failed, 1 skipped из 135 за 201.78 s**. Skip: `editor.window_mixed_dpi.sdl.smoke`, так как текущие дисплеи не имеют разных content scale. Логи: `build/07.2d7-isolated/09.3ai-lit-mask-focused.log`, `09.3ai-existing-mask-regression.log`, `09.3ai-full-ctest.log`. Lit smoke подтверждают GPU shader path и Scene View alpha/composition; unlit vertex-color MASK отдельным smoke ещё не покрыт. См. D283.

## 09.3aj — Scene View unlit vertex-color MASK smoke

Команды Windows x64 Release (из developer environment VS 2022):

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3aj-unlit-mask-focused.log -R "editor.scene_view_mask_unlit.color.smoke|editor.scene_view_mask_lit.(color|textured).smoke"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.3aj-mask-regression.log -R "editor.runtime_bgfx_game_view_mask.smoke|editor.scene_view_mask_cutoff.(below|equal|above).smoke|editor.scene_view_mask_mips.boundary.first-pass.(near|far).smoke"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.3aj-full-ctest.log
```

Новый fixture использует встроенный куб и factor-only MASK материал; только для Entity ID тестовой фигуры кешированный mesh переводится на vertex-color ветвь с alpha `128/255` и cutoff `0.5`. Smoke проверяет ровно один unlit color MASK submission целевой сущности, отсутствие textured submission для неё, cutout marker pixels и framebuffer/window readback с alpha. Первый прогон обнаружил ещё один unrelated unlit MASK submission в общей сцене; счётчик сузили до ID fixture, после чего test стал детерминированным.


## 09.3ak — Runtime Game View unlit vertex-color MASK

Команды Windows x64 Release (из developer environment VS 2022):

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3ak-runtime-mask-vertex-color-focused.log -R "editor.runtime_bgfx_game_view_mask_vertex_color.smoke|editor.runtime_bgfx_game_view_mask.smoke|editor.runtime_bgfx_game_view.smoke"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.3ak-full-ctest.log
```

Новый CTest передаёт `MASK=ON` и включает test-only `VERTEX_COLOR_MASK`. Временный проект получает factor-only material с cyan base color, alpha `0.5` и cutoff `0.5`; Runtime запускает изолированную Play Scene с одним примитивом. Тест требует один Runtime BGFX draw, ноль texture submissions/cache и видимые цветные pixels. Scene/Game framebuffer smoke сверяет все 768 samples с финальным окном и включает alpha; принятый MASK pixel должен быть opaque после cutoff. В обычном renderer/runtime коде режим включается только при явном тестовом environment flag.

Сборка Release прошла; остались три существующих MSVC C4189 warnings в C# metadata locals. Focused обычный Game View, текстурированный MASK и новый vertex-color MASK: **3/3 passed за 8.41 s**. Vertex-color MASK сообщил adapter `1`, texture submissions `0`, texture cache `0`, coverage **400 pixels**, readback **768/768, maxDelta=0**, alpha checked. Полный CTest: **136 passed, 0 failed, 1 skipped из 137 за 215.54 s**; `editor.window_mixed_dpi.sdl.smoke` пропущен из-за отсутствия дисплеев с разным content scale. Логи: `09.3ak-runtime-mask-vertex-color-focused.log` и `09.3ak-full-ctest.log` в ignored build directory. Проверены Windows x64/D3D11 unlit Runtime путь; lit Runtime MASK и другие backend не проверялись. См. [D285](DECISIONS.md#d285--runtime-game-view-unlit-vertex-color-mask-smoke-093ak) и [отчёт 09.3ak](reports/09.3ak-runtime-mask-vertex-color.md).

## 09.3al — Runtime Game View lit MASK color и textured smoke

Команды Windows x64 Release из Visual Studio Developer PowerShell:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -V --output-log build/07.2d7-isolated/09.3al-runtime-lit-mask-focused-final.log -R "^editor\.runtime_bgfx_game_view_mask_lit_(color|textured)\.smoke$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.3al-full-ctest-final.log
```

Добавлены CTest `editor.runtime_bgfx_game_view_mask_lit_color.smoke` и `editor.runtime_bgfx_game_view_mask_lit_textured.smoke`. Первый создаёт тестовый cube с vertex-color MASK factor, второй — UV cube с временным MASK base-color image. Оба включают directional light, передают mesh normals и требуют соответствующий Runtime BGFX lit MASK submission (`color=1/textured=0` либо `color=0/textured=1`). Alpha принимаемого фрагмента и framebuffer-to-window parity проверяются на всех 768 sample points; пороги старых тестов не менялись.

Release build успешен; остались три прежних MSVC C4189 warnings. Новые smoke: **2/2 passed** за 5.42 s; каждый дал **768/768**, `maxDelta=0`; color coverage **400 pixels**, textured coverage **1136 pixels**. Полный CTest: **138 passed, 0 failed, 1 skipped из 139 за 223.11 s**. Единственный skip — mixed-DPI, так как текущие дисплеи имеют одинаковый scale. Логи лежат в ignored build каталоге. Реально проверен Windows x64/D3D11; Vulkan, macOS, Android и iOS не проверялись. См. D286 и [отчёт](reports/09.3al-runtime-lit-mask.md).

## Этап 09 — AI Game Tester и optimization evidence

Проверено на Windows 11 x64/MSVC 14.44, Release, build tree `build/07.2d7-isolated`:

```powershell
cmake --build build/07.2d7-isolated --config Release --target astro_ai_test_runner astro_game_test_runner_tests astro_puzzle_test_scenario_file_tests astro_puzzle_campaign_game_test_runner_tests astro_puzzle_save_test_runner_tests astro_optimization_review_tests
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "^(ai\.(game_test_runner.*|puzzle_test_scenario_file\.integration|puzzle_campaign_game_test_runner\.integration|puzzle_save_test_runner\.integration|optimization_review\.unit)|runtime\.(physics2d\.integration|puzzle\.(unit|save\.integration)))$"
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.4-campaign-runner-full-ctest.log
```

## 09.6 — Codex review command allowlist

Windows 11 x64, MSVC 14.44, Release. Policy unit/integration and all related Game Tester / CLI tests:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(scene\.command\.integration|ai\.(codex_change_review\.unit|optimization_review\.unit|game_test_runner\.integration|puzzle_test_scenario_file\.integration|puzzle_campaign_game_test_runner\.integration|game_test_runner\.cli_help|game_test_runner\.cli_scenario|puzzle_save_test_runner\.integration))$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.6-codex-policy-full-ctest.log
```

The focused command/Codex/Game Tester integration group passed **9/9** before the Editor panel was added. The policy exposes eight review-approved commands; `entity.delete_subtree` and `script_behavior.add` return `PermissionDenied`. This is an in-process allowlist, not a sandbox or authorization boundary.

## 09.7 — Editor Puzzle Game Tester panel

The panel and project-bound runner were checked on Windows 11 x64/MSVC Release:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.puzzle_test_scenario_file\.integration|editor\.ai_game_tester\.smoke|editor\.localization\.unit)$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.6-stage09-final-ctest.log
```

Focused checks passed **3/3**. The Editor smoke generated a disposable project and scenario beneath its temporary smoke directory, opened **View → AI Game Tester**, ran the project-contained scenario, verified the deterministic replay report, then removed only its own fixtures. Complete Release CTest passed **146/147**, zero failures and one expected mixed-DPI skip, in **214.24 s**. Historical log: `build/07.2d7-isolated/09.6-stage09-final-ctest.log`. Campaign and SaveStore UI coverage was added later in 09.8; see below.

## 09.8 — Editor Puzzle Campaign and Save Game Tester

Windows 11 x64, MSVC 14.44, CMake/Ninja Release. Added strict campaign scenario file integration, campaign session replay, isolated SaveStore round-trip, editor localization, and the Editor Game Tester smoke:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(editor\.localization\.unit|ai\.puzzle_save_test_runner\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.puzzle_campaign_game_test_runner\.integration|editor\.ai_game_tester\.smoke)$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1
```

Release build passed. Focused checks passed **5/5**. Full CTest passed **147 tests with 0 failures and 1 expected skip out of 148** in **215.23 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because no suitable displays with different content scales were available. The Editor smoke runs Puzzle moves, a one-level campaign to authored `END`, and SaveStore round-trip from an isolated temporary project; save files are kept in the provider's isolated system temp folder. Campaign parser integration checks canonical round-trip, version/size/path/reference/transition rules, and byte-for-byte unchanged authored levels/campaign. No other GPU backend or OS was tested. Full run was performed directly with CTest; its exact result is recorded here (no raw stdout log was captured).

## 09.9 — Manual Physics2D check in Editor Game Tester

The panel selects two entities with Transform from the active Scene and configures a temporary static/dynamic box-body pair, gravity, fixed steps, fixed delta, expected collision events and optional final position. It calls the existing bounded provider, which runs twice on disposable copies of the authoring Scene. No component or authored Scene value is written by the test. The Editor smoke uses a separate temporary Scene and validates the expected Enter/Stay events, resolved position and deterministic replay.

Focused Release checks:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(editor\.localization\.unit|ai\.puzzle_save_test_runner\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.puzzle_campaign_game_test_runner\.integration|ai\.game_test_runner\.integration|editor\.ai_game_tester\.smoke)$"
```

Focused checks passed **6/6**. Full Release CTest:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.9-stage09-full-ctest.log
```

Full CTest passed **147/148**, with zero failures and one expected skip, in **213.91 s**. The mixed-DPI smoke was skipped because a suitable pair of displays with different content scales was unavailable. Complete output: `build/07.2d7-isolated/09.9-stage09-full-ctest.log`. The UI configuration was not persisted as a project scenario at that point. It did not collect screenshots or shared runtime logs. See [the 09.9 report](reports/09.9-editor-physics-game-tester.md).

## 09.10 — Project-bound Physics2D scenario format and Editor runner

Windows 11 x64, MSVC 14.44, CMake/Ninja Release. The version-1 `.astro-physics-test` parser, serializer and project reader are covered by an integration test. The Editor smoke creates a disposable scenario under a temporary project's `Tests/AI`, invokes it through the Game Tester, checks the collision/position report and confirms the authored Scene is unchanged.

Focused checks:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.physics_test_scenario_file\.integration|ai\.game_test_runner\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.puzzle_save_test_runner\.integration|editor\.localization\.unit|editor\.ai_game_tester\.smoke)$"
```

The focused command passed **6/6**. Full Release CTest:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.10-stage09-full-ctest.log
```

Final full-run result and duration are recorded in the [09.10 report](reports/09.10-physics-scenario-format.md). The only expected platform-dependent skip is the mixed-DPI smoke when no pair of displays with different content scales is available. The file is currently authored outside the panel; serializer output is canonical, but no file creation/editing UI is provided. It covers the project's active Scene only and up to 32 box-collider bodies over at most 120 fixed steps. No POSIX host or alternate GPU backend is claimed by this run.

## 09.11 — Cooperative cancellation in AI Game Tester providers

The provider APIs accept an optional `std::stop_token`; existing call sites continue to use an empty default token. A requested stop produces `core::ErrorCode::Cancelled`, separate from a failed scenario assertion. Checks are made before project work, between Puzzle actions/campaign visits and actions/Physics2D fixed steps, and before starting deterministic replay. The save/load test checks between its phases; its uniquely owned temporary directory is cleaned on early return.

The providers remain synchronous and do not create or own a worker thread. Callers that need cancellation during a run must execute the provider on a managed worker and request stop from its `std::stop_source`. An engine or filesystem call already in progress is not forcibly interrupted. The Editor Game Tester does not yet expose an asynchronous job or Cancel button.

Build and focused regression command:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.physics_test_scenario_file\.integration|ai\.game_test_runner\.integration|ai\.puzzle_test_scenario_file\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.puzzle_campaign_game_test_runner\.integration|ai\.puzzle_save_test_runner\.integration|editor\.localization\.unit|editor\.ai_game_tester\.smoke)$"
```

Release build passed. Focused suite passed **8/8**. Full CTest result is recorded in [the 09.11 report](reports/09.11-cooperative-test-cancellation.md).

## 09.12 — Editor Game Tester async jobs

The supported Editor Game Tester actions run one job at a time using a worker future and immutable copies of their inputs. The UI polls completion on the main thread, keeps each report tied to the captured project root, and offers **Cancel active test**. On Editor teardown the owner requests stop and waits for the worker. A stop request does not interrupt an engine or filesystem call already in progress. The Editor smoke's Puzzle scenario now uses this asynchronous path and the smoke acceptance checks its completed deterministic report.

Release build and focused regression:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.smoke|ai\.game_test_runner\.integration|ai\.puzzle_test_scenario_file\.integration|ai\.puzzle_campaign_game_test_runner\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.physics_test_scenario_file\.integration|ai\.puzzle_save_test_runner\.integration|editor\.localization\.unit)$"
```

Focused checks passed **8/8**. Full Release CTest passed **148/149**, with 0 failures and one expected `editor.window_mixed_dpi.sdl.smoke` skip, in **213.48 s**. Complete output: `build/07.2d7-isolated/09.12-stage09-full-ctest.log`. The smoke verifies asynchronous completion and result collection; it does not automate a user click on the Cancel control. Screenshot/log evidence capture and a general runtime frame-loop tester remain out of scope for this slice.

## 09.13 — Editor Game Tester Cancel control smoke

`editor.ai_game_tester.cancel.smoke` creates a disposable project, runs a stop-aware worker gate, targets the visible **Cancel active test** button using the actual ImGui rectangle, and synthesizes pointer move/down/up over separate frames. The smoke passes only if the button handler requests stop, the async task returns the distinct cancelled state, and the Editor has collected the completed job. The worker gate is test-only synchronization; production providers and cancellation handling are unchanged.

Verification on Windows 11 x64/MSVC Release:

```powershell
cmake --build build/07.2d7-isolated --config Release --parallel 4
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --repeat until-fail:3 -R "^editor\.ai_game_tester\.cancel\.smoke$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.smoke|ai\.game_test_runner\.integration|ai\.puzzle_test_scenario_file\.integration|ai\.puzzle_campaign_game_test_runner\.integration|ai\.puzzle_campaign_test_scenario_file\.integration|ai\.physics_test_scenario_file\.integration|ai\.puzzle_save_test_runner\.integration|editor\.localization\.unit)$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.13-stage09-full-ctest.log
```

Cancellation smoke passed **3/3 repeated runs**; focused Game Tester/provider group passed **8/8**. Full CTest passed **149/150**, 0 failures, one expected mixed-DPI skip, in **219.51 s**. The mixed-DPI test needs two displays with different content scale. This verifies the Cancel UI route and result collection, not forceful interruption inside an in-progress engine or filesystem call. See [09.13 report](reports/09.13-editor-game-tester-cancel-smoke.md).

Integration покрывает Puzzle moves/replay, strict scenario parser/serializer, safe ID/version/coordinate/size/order checks, authored campaign threshold/DEFAULT/END traversal через `PuzzleCampaignSession`, побайтную неизменность авторских уровней/кампаний, Physics2D bounded collisions/positions/replay и авторскую Scene isolation, SaveStore round-trip в уникальном системном temp каталоге. CLI smoke проверяет help и реальный запуск сценария на sample проекте `samples/ПазлКампания` с Unicode project path. Optimization Review unit проверяет улучшение метрики, отсутствие регресса остальных общих метрик, behavior fingerprint, comparison реальных TGA baseline/candidate, pixel tolerance с масками и отказ без image evidence.

Focused набор Game Tester/format/campaign/CLI/save/optimization и связанных Puzzle/Physics tests: **10/10 passed**. Полная Release сборка прошла. Полный CTest: **145 passed, 0 failed, 1 skipped из 146 за 215.33 s**; единственный skip — `editor.window_mixed_dpi.sdl.smoke`, так как подходящей пары экранов с разным content scale нет. Полный вывод: `build/07.2d7-isolated/09.4-campaign-runner-full-ctest.log`.

Ограничения остаются существенными: это не общий Codex transport/policy/sandbox, Editor UI orchestration ограничена перечисленными Puzzle/Physics2D/Save providers, общий Runtime frame loop не проверяется, общие engine logs/screenshots не собираются, общий campaign/transport/gameplay harness и автономный агент отсутствуют. Optimization Review проверяет предъявленные evidence, но сам не профилирует, не генерирует предложения и не оптимизирует ассеты. AI шаблоны зависят от незавершённых prerequisite Stage 08; полная приёмка Stage 09 не заявляется. См. [отчёт аудита](reports/09-stage-completion-audit.md) и [AI Integration](AI_INTEGRATION.md).

## 09.14 — Game Tester evidence export

Release verification on Windows 11 x64/MSVC uses the isolated Release build and CTest configuration already used for 09.13. `ai.game_test_evidence.integration` covers Puzzle, campaign, Physics2D and Save/Load serialization; correct UTF-8, control escaping, non-finite numeric rejection, full double precision, malformed UTF-8, version and 1 MiB rejection; unique output directories under a Unicode project root; and preservation of an authored sentinel. It also attempts an outside-pointing `.astro` symlink test. On this host the symlink creation is skipped because the process lacks the Windows privilege; therefore the symlink refusal branch is implemented but not exercised here.

`editor.ai_game_tester.evidence.smoke` runs a supported provider in a disposable Editor project, calls the same evidence export handler used by **Save latest report to project**, and verifies the version header, provider line, project-local path and resulting file before cleaning only its own fixture. This is not a pointer-click test of the export button.

Focused command:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.game_test_evidence\.integration|editor\.ai_game_tester\.evidence\.smoke|editor\.localization\.unit)$"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --repeat until-fail:3 -R "^editor\.ai_game_tester\.evidence\.smoke$"
```

The focused group passed **3/3**; the Editor evidence smoke passed **3/3 repeated runs**. The complete Release CTest result and log for this slice are recorded in [the 09.14 report](reports/09.14-game-test-evidence-export.md).
# 09.15 — Runtime frame-test runner

`ai.runtime_frame_test_runner.integration` проверяет реальный `RuntimeSession`: bounded frame-delta последовательность, fixed-step count/time expectations, dropped time, отказ на некорректных/неограниченных входах, cooperative cancellation и callback errors. Authoring Scene не изменяется. `ai.game_test_evidence.integration` дополнительно проверяет сериализацию Runtime отчёта. Набор Game Tester и экспорт: `ai.game_test_evidence.integration`, `ai.game_test_runner.integration`, `ai.runtime_frame_test_runner.integration`, `editor.ai_game_tester.smoke`, `editor.ai_game_tester.evidence.smoke` (**5/5** после разбиения optional targets).

Изолированную сборку без Puzzle можно повторить командами ниже из Developer PowerShell VS 2022. Она выключает тесты и собирает только `astro_ai_runtime_tester` для проверки модульности; это не заменяет полную Release CTest регрессию.

```powershell
cmake -S . -B build/09.15-no-puzzle -G Ninja -DASTRO_BUILD_AI_EDITOR_API=ON -DASTRO_BUILD_PUZZLE_RUNTIME=OFF -DASTRO_BUILD_AI_TESTER_CLI=OFF -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/09.15-no-puzzle --config Release --target astro_ai_runtime_tester --parallel 4
```

Полный Windows x64 Release CTest завершился: **152 passed, 0 failed, 1 skipped из 153 за 222.16 s**. Пропущен `editor.window_mixed_dpi.sdl.smoke`, поскольку на хосте нет пары экранов с разным scale. Лог: `build/07.2d7-isolated/09.15-stage09-full-ctest.log` (см. [отчёт 09.15](reports/09.15-runtime-frame-test-runner.md)).

## 09.16 — Codex project-file read policy

`ai.codex_project_files.integration` создаёт временный Unicode project и проверяет явный file allowlist, granted roots, common secret/generated path denylist, traversal/absolute/duplicate path отказ, hard file-count/per-file/aggregate byte limits, binary и invalid UTF-8 отказ, а также symlink escape. Symlink проверка выводит `SKIP DETAIL`, если Windows не разрешает создание symlink; это не отдельный CTest skip, поэтому успех теста не доказывает эту ветку на таком host.

Фокусированная регрессия команды/политики:

```powershell
cmd.exe /c build\07.2d7-isolated\run-release-build.cmd
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.codex_project_files\.integration|ai\.codex_change_review\.unit|scene\.command\.integration|editor\.ai_change_review\.smoke)$"
```

Последний focused запуск: **4/4 passed**. Полный Release CTest: **153 passed, 0 failed, 1 skipped из 154 за 221.76 s**. Пропущен только `editor.window_mixed_dpi.sdl.smoke` без различающихся display scales. API не является OS sandbox, не обнаруживает встроенные секреты в обычном тексте и оставляет TOCTOU риск; remote provider не подключён. Полный лог: `build/07.2d7-isolated/09.16-stage09-full-ctest.log`; подробности — в [отчёте](reports/09.16-codex-project-read-policy.md).

## 09.17 — typed Codex plan dry-run

`ai.codex_plan_dry_run.integration` покрывает все восемь типов payload review allowlist; sequential create/transform/rename/camera/reparent/sprite операции на копии; ожидаемый созданный Entity ID; ошибку позднего шага без изменения authoring Scene; command/payload mismatch; deny policy; и разделение metadata-only validation от executable dry-run.

```powershell
cmd.exe /c build\07.2d7-isolated\run-release-build.cmd
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^(ai\.codex_plan_dry_run\.integration|ai\.codex_project_files\.integration|ai\.codex_change_review\.unit|scene\.command\.integration|editor\.ai_change_review\.smoke)$"
```

Focused набор: **5/5 passed**. Полный Windows x64 Release CTest: **154 passed, 0 failed, 1 skipped из 155 за 221.10 s**; пропущен только mixed-DPI smoke из-за одинакового масштаба доступных дисплеев. Лог: `build/07.2d7-isolated/09.17-stage09-full-ctest.log`. Apply к авторской Scene и Undo/Redo одного многошагового плана ещё не тестируются этим dry-run.

## 09.18 — атомарное применение плана и одна точка Undo/Redo

`CodexProjectAdapter::confirmAndApplyPlan` отвергает неполный, чужой или устаревший preview; повторно вычисляет dry-run, затем stages transactional команды и применяет их к authoring Scene. Весь plan попадает в один history item. `TransactionHistory` умеет применить новый хвост staged steps и откатить все уже применённые шаги до commit; неудача позднего action не добавляет частичный item. Undo/Redo проверяется вместе с сохранением стабильных entity/component IDs; allocator остаётся монотонным.

Проверки: `core.unit`, `scene.command.integration`, `ai.codex_plan_dry_run.integration` — **3/3 passed**; Release build прошёл. Integration покрывает результатный Scene, единый Undo/Redo, устаревший review и сохранение последующей пользовательской правки. Core unit дополнительно покрывает позднюю ошибку после раннего применённого шага и отсутствие частичной истории. Полный Windows x64 Release CTest — **154 passed, 0 failed, 1 skipped из 155 за 218.96 s**; skip — `editor.window_mixed_dpi.sdl.smoke`, потому что нет пары экранов с разными scale. Лог полного повторного запуска: `build/07.2d7-isolated/09.18-stage09-full-ctest-retry.log`. Первый полный запуск дал невоспроизводимый `prefab.integration`; отдельный повтор этого теста прошёл 1/1, а затем полный прогон прошёл. Backend apply API не создаёт пользовательское согласие; Editor diff/approval UI пока отсутствует.

## 09.19 — project-bound multi-step review session model

`CodexPlanReviewModel` хранит один `CodexChangePlanPreview` и caller-supplied project/Scene identities. Confirm при смене любого пути или Scene ID отказывает до apply и сохраняет preview; cancel закрывает preview; успешный confirm применяет план через 09.18 и очищает review state. Это модель состояния для будущего UI, не визуальная панель и не запрос согласия.

Проверки `ai.codex_plan_dry_run.integration`, `ai.codex_change_review.unit`, `core.unit` прошли **3/3**; Release build прошёл. Тест проверяет отсутствие изменения Scene при prepare, отказ для другого проекта, cancel, успешное matching подтверждение и одну undoable history entry. Полный Windows Release CTest: **154 passed, 0 failed, 1 skipped из 155 за 227.80 s**; смешанный DPI пропущен из-за одинаковых доступных экранных scale. Лог: `build/07.2d7-isolated/09.19-stage09-full-ctest.log`.

## 09.20 — Codex plan file UI workflow

`ai.codex_plan_dry_run.integration` verifies version-1 serialization/parsing and typed payload round-trip, Unicode and quote escaping, malformed/unknown plans and dry-run behavior. `editor.ai_codex_plan_review.smoke` creates a disposable project and plan, invokes the actual Editor preview/apply buttons through queued SDL mouse events, checks that the Scene name remains unchanged during preview, verifies the diff is presented, then checks the explicit apply result. The test removes only its own unique temporary project. Focused UI check passed **1/1**. The full 09.20 CTest is recorded in the [09.20 report](reports/09.20-codex-plan-file-format.md); latest full CTest after 09.21 is **155/156** with one expected mixed-DPI skip, recorded in [report 09.21](reports/09.21-profile-based-optimization-focus.md).

## 09.21 — optimization profile focus

`ai.optimization_review.unit` checks preparation-bound, submission-bound, balanced, incomplete and invalid profile handling; suggestions must include measured evidence and declare that they apply no change. `editor.scene_view3d.benchmark.smoke` runs the fixed 1/100/500/1000-mesh Release scenes and verifies each reports 48 samples, preparation/submission and full-frame metrics, plus a bounded optimization focus/evidence/next-measurement line. Focused tests passed **2/2**. Full Release CTest: **155 passed, 0 failed, 1 skipped out of 156 in 221.63 s**; mixed-DPI skipped because available displays had the same scale. Log: `build/07.2d7-isolated/09.21-stage09-full-ctest.log`.

## 09.26 — C# proposal parse, review and explicit write

`ai.codex_code_change_file.integration` checks `.astro-csharp-change` version, exact UTF-8 byte lengths, round-trip, Unicode paths/source, the fixed project-local `AI/Plans` read, unsafe/traversing/non-C# paths, invalid hashes, size limits and trailing-data rejection. `editor.csharp_code_change_review.integration` checks that preparing a proposal leaves the script unchanged, preview data includes before/after, confirmation is required to write, a different project and a stale source are rejected, external user edits survive, Cancel is read-only, and traversal/hash mismatch are rejected. `editor.ai_csharp_change_review.smoke` drives the actual Editor preview and confirm buttons, verifies preview leaves the temporary source unchanged and verifies the explicit confirmation writes only its isolated test script. The existing `editor.csharp_code_workspace.unit` additionally covers stale editor-save protection. `editor.localization.unit` checks localized strings. These are Release CTest checks; they do not compile proposed C# code or exercise arbitrary Codex transport. Full Stage 09 acceptance remains open as listed in [the stage audit](reports/09-stage-completion-audit.md).
### Stage 09.29 — Runtime input transition trace

`ai.runtime_frame_test_runner.integration` asserts the three-frame production mapping trace is ordered as `pressed`, `held`, and `released`, and that a 4,096-transition trace is capped at 1,024 entries with a truncation warning. `ai.game_test_evidence.integration` asserts the trace is serialized. Editor visibility is covered by `editor.ai_game_tester.smoke`; report packaging by `editor.ai_game_tester.evidence.smoke`. Focused checks passed **4/4**; full Release CTest passed **160/161**, with only the mixed-DPI test skipped because the available displays have equal content scale. This evidence does not assert gameplay effects. See [09.29 report](reports/09.29-runtime-input-event-trace.md).

### Stage 09.30 — Game View visual baseline

`ai.game_test_evidence.integration` validates the fixed project path `Tests/AI/VisualBaselines/<id>.tga`, safe IDs, bounded 24/32-bit TGA, orientation normalization, exact dimensions, per-channel threshold, differing-pixel threshold, and preservation of baseline bytes. `editor.ai_game_tester.game_view_evidence.smoke` captures a real Game View frame, compares it to a baseline created only inside its temporary test project, and checks report packaging. The check is an explicit action after capture; it does not run automatically per scenario. See [09.30 report](reports/09.30-game-view-visual-baseline.md).

Release build passed; focused checks: latest run **2/2** after final smoke assertions (earlier broader run 4/4); full CTest **160 passed, 0 failed, 1 skipped of 161 in 230.56 s**. Only `editor.window_mixed_dpi.sdl.smoke` skipped because connected displays had equal content scale. Full output: `build/07.2d7-isolated/09.30-game-view-visual-baseline-full-ctest.log`.

### Stage 09.31 — dynamic-region masks for Game View baselines

`VisualBaselineMaskRect` uses top-left image pixel coordinates. The comparator accepts at most 64 rectangles; each must have positive dimensions and fit completely inside matching actual/baseline images. Masked pixels are excluded from compared-pixel and channel-average metrics, and `excludedPixels` is reported. It rejects a mask set that excludes the full frame. Editor exposes 16 session-local rectangles and includes the excluded count in the evidence log. Integration checks a masked mismatch, denominator/count, out-of-bounds rejection, and full-frame exclusion rejection; the real Game View evidence smoke remains in place. Masks do not persist across Editor restarts and are not auto-selected for authored scenarios.

### Stage 09.32 — optimization visual review requires captures

`ai.optimization_review.unit` supplies actual TGA byte arrays for baseline and candidate. It verifies equal-image acceptance, rejection above the explicit pixel threshold, acceptance when a changed pixel is deliberately masked, correct compared/excluded counts, and rejection when only the old numeric difference field is set. The shared `astro_ai_visual_comparison` target remains independent of Puzzle/runtime targets. Caller-provided performance metrics and behavior fingerprints are not authenticated; this does not automate paired execution, candidate generation or applying a change.
### Stage 09.37 — Windows metadata worker profile environment

Standalone Windows integration command (uses the already provisioned local .NET SDK; no network restore sources are configured):

```powershell
$repo = (Get-Location).Path
$sdk = Join-Path $repo 'build/04.5-dotnet-sdk'
pwsh -NoProfile -File tests/integration/runtime/CSharpMetadataValidatorTests.ps1 `
  -RepositoryRoot $repo `
  -DotnetRoot $sdk `
  -ValidatorProject (Join-Path $repo 'tools/csharp/metadata-validator/AstroEngine.CSharpMetadataValidator.csproj') `
  -WorkParent (Join-Path $repo 'build')
```

The probe confirms that the worker's standard profile paths/identity are redirected, the outside sentinel and loopback attempt remain denied, and the timeout path still terminates. Windows may replace `LOCALAPPDATA`, `TEMP`, and `TMP` with AppContainer-specific values. The integration passed on Windows 11 x64. Full Release CTest was run with `ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.37-worker-profile-isolation-full-ctest.log`: **161 passed, 0 failed, 1 skipped of 162 in 167.96 s**; only mixed-DPI was skipped due to equal display scales. This is not a general AppContainer security certification.

### Stage 09.38 — optimization evidence pairing

```powershell
cmd.exe /c build\07.2d7-isolated\run-release-build.cmd astro_optimization_review_tests
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 -R "^ai\.optimization_review\.unit$"
```

`ai.optimization_review.unit` checks matched scene/environment fingerprints and equal sample counts, then rejects scene mismatch, renderer/environment mismatch, unequal or zero samples, out-of-range counts, and missing/malformed fingerprints. The test passed **1/1**. Full Release CTest passed **161 passed, 0 failed, 1 skipped of 162 in 167.65 s**; mixed-DPI skipped because the connected displays shared a scale. Context strings remain caller-supplied and unsigned; this test proves pair consistency checks only, not measurement authenticity or an automated benchmark run. Log: `build/07.2d7-isolated/09.38-optimization-context-pairing-full-ctest.log`.
### Stage 09.39 — Codex MCP stdio bridge integration

```powershell
pwsh -NoProfile -File tests/integration/runtime/CodexMcpBridgeTests.ps1 `
  -RepositoryRoot (Get-Location).Path `
  -DotnetRoot (Join-Path (Get-Location).Path 'build/04.5-dotnet-sdk') `
  -BridgeProject (Join-Path (Get-Location).Path 'tools/csharp/codex-mcp/AstroEngine.CodexMcp.csproj') `
  -WorkParent (Join-Path (Get-Location).Path 'build')
```

The standalone integration restores with `tools/csharp/NuGet.Config` (all package sources cleared), builds the .NET BCL-only process into a unique ignored temporary directory, and drives MCP over redirected UTF-8 stdin/stdout. It checks initialize/tool discovery, notifications, Unicode project reads, explicit root enforcement, generated/binary path filtering, path traversal, embedded-credential heuristic, a Windows junction escaping the granted root, 512 KiB aggregate read budget, plan creation, and no-overwrite behavior. The test removes its own junction target and unique test directory. It does not configure or launch Codex itself. It passed; full Windows Release CTest passed **161/162** with **0 failures** in **170.30 s**, with only the mixed-DPI smoke skipped because available displays shared the same scale. Log: `build/07.2d7-isolated/09.39-codex-mcp-full-ctest.log`. See [09.39 report](reports/09.39-codex-mcp-stdio-bridge.md).

### Stage 09.40 — PrimitiveRenderer typed plan review

```powershell
cmd.exe /c build\07.2d7-isolated\run-release-build.cmd
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "scene.command.integration|ai.codex_plan_dry_run.integration|editor.ai_codex_plan_review.smoke|editor.localization.unit"
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.40-ai-primitive-plan-full-ctest-final.log
```

The focused checks passed **4/4**. Full Release CTest passed **161**, failed **0**, skipped **1** of **162** in **173.83 s**. The sole skip was `editor.window_mixed_dpi.sdl.smoke` because available displays had the same scale. Integration coverage checks strict plan serialization, invalid enum rejection, disposable-scene dry-run, Apply and Undo/Redo; Editor smoke verifies the preview/apply UI and final primitive kind/visibility. Build/test evidence is Windows 11 x64/MSVC only. Full log: `build/07.2d7-isolated/09.40-ai-primitive-plan-full-ctest-final.log`.

### Stage 09.41 — Codex C# proposal through MCP

```powershell
$repo = (Get-Location).Path
pwsh -NoProfile -File tests/integration/runtime/CodexMcpBridgeTests.ps1 `
  -RepositoryRoot $repo `
  -DotnetRoot (Join-Path $repo 'build/04.5-dotnet-sdk') `
  -BridgeProject (Join-Path $repo 'tools/csharp/codex-mcp/AstroEngine.CodexMcp.csproj') `
  -WorkParent (Join-Path $repo 'build')
```

The offline protocol integration discovers the fourth tool and verifies creation of an inert `.astro-csharp-change`: source hash and UTF-8 byte count match, the existing script remains byte-identical, traversal and missing source fail, and duplicate proposal IDs do not overwrite. `Scripts` is explicitly startup-granted in the fixture. The tool does not compile or execute C#. The standalone integration passed. The Release build wrapper exited 0 (Ninja reported no pending C++ work). Full CTest passed **161**, failed **0**, skipped **1** of **162** in **168.31 s**; only `editor.window_mixed_dpi.sdl.smoke` was skipped because available displays shared the same scale. Full log: `build/07.2d7-isolated/09.41-codex-csharp-proposal-full-ctest.log`.

### Stage 09.42 — paired optimization measurement capture

Focused Release checks:

```powershell
cmd.exe /c build\07.2d7-isolated\run-release-build.cmd
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure -R "editor.scene_view3d.benchmark.smoke|editor.ai_optimization_pair.integration"
```

Both checks passed (**2/2**, 15.12 s). The CTest compares the same Release executable to itself as a control; it verifies report collection and does not claim an optimization. Full Release CTest command and result: **162 passed, 0 failed, 1 skipped of 163 in 179.12 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because attached displays have equal content scale. Log: `build/07.2d7-isolated/09.42-paired-optimization-full-ctest.log`. The standalone script was also run locally against the same executable; its report recorded four fixed scenes, 48 samples each, Direct3D 11 and `automaticAcceptance=false`. See [report 09.42](reports/09.42-paired-optimization-measurement-capture.md).

### Stage 09.43 — paired visual benchmark evidence

The pair integration reads the dedicated Scene View render target into a bounded BGRA8 staging texture during an unmeasured warm-up frame and encodes a top-left TGA; it excludes dynamic Editor chrome. The harness enforces a 64 MiB image bound and calls `compareGameViewScreenshotTga` through `--compare-benchmark-capture-tga`, records dimensions/hash/pixel counts and tolerance 8/channel, checks mesh submissions, and rejects paths outside `build/`/`AI/`. The self-pair control now requires exact equality: all four 617×376 captures compared **231,992 pixels with zero differences**. Focused test passed **1/1 in 10.67 s**; full Release CTest passed **162/163**, 0 failures, 1 mixed-DPI skip in **179.46 s**. Log: `build/07.2d7-isolated/09.43-scene-view-capture-full-ctest.log`. Gameplay is not captured, provenance is unsigned, and automatic acceptance stays false. See [report 09.43](reports/09.43-benchmark-visual-pair.md).

### Stage 09.44 — isolated C# gameplay smoke worker

Focused Windows verification:

```powershell
cmake -S . -B build/04.5-csharp-host -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DASTRO_BUILD_CSHARP_RUNTIME=ON -DASTRO_DOTNET_ROOT="$((Get-Location).Path)/build/04.5-dotnet-sdk" `
  "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /EHsc" `
  "-DCMAKE_CXX_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG" `
  "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO" `
  "-DCMAKE_SHARED_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO"
cmd.exe /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake --build build\04.5-csharp-host --config Release --parallel 4'
ctest --test-dir build/04.5-csharp-host -C Release -R "runtime.csharp_host.integration|runtime.csharp_metadata_validator.integration" --output-on-failure
```

The C# worker test invokes the managed lifecycle from an AppContainer child assigned to the supervisor's Job Object. It checks the fixed-step Transform result, missing-entity rejection, and that the input Scene file's SHA-256 is unchanged. Final focused outcomes: `runtime.csharp_host.integration` and `runtime.csharp_metadata_validator.integration` **2/2 passed in 24.96 s**; the latter also runs existing metadata, AppContainer file/loopback denial, profile isolation, timeout, and child-isolation checks. Full C#-enabled Release CTest passed **68/68 in 50.98 s**, log `build/04.5-csharp-host/09.44-full-csharp-ctest-correct-flags.log`. The first run used an old build tree with empty Release compiler flags and produced 11 unrelated heap/segfault failures; after restoring `/EHsc`, `/O2`, `/Ob2`, `/DNDEBUG`, and release linker flags, those 11 tests passed **11/11**, and the full suite passed. The corrected build emits one existing C++20 `u8path` deprecation warning in `CodexCodeChangeFile.cpp`; no C4530 exception-semantics warnings remain. The C#-enabled tree is Windows x64/MSVC/.NET-only; the generic Release CTest tree has C# scripting disabled. This worker is not yet surfaced in the Editor AI Game Tester.

Final generic Release build wrapper: exit **0**, Ninja reported no pending work. Full Release CTest: **162 passed, 0 failed, 1 skipped of 163 in 178.18 s**. The only skip was `editor.window_mixed_dpi.sdl.smoke` because available displays had equal content scale. Log: `build/07.2d7-isolated/09.44-full-release-ctest.log`. Limits and exact input bounds: [09.44 report](reports/09.44-sandboxed-csharp-game-test.md) and [D328](DECISIONS.md#d328-run-c-gameplay-smoke-only-in-a-bounded-appcontainer-child-stage-0944).
# 09.45–09.46 — C# AI Game Tester integration and bounded logs (Windows x64)

Configure the C#-enabled Release tree with `ASTRO_BUILD_CSHARP_RUNTIME=ON` and the local .NET SDK, then build `astro_csharp_game_test_runner_tests`. The integration creates a fresh temporary project and build manifest, stages the sample script and scene, and executes the suite through the Editor executor, .NET supervisor, AppContainer worker and Job Object. It verifies the expected Transform, cancellation, and source preservation. Run:

```powershell
cmake --build build/04.5-csharp-host --config Release --target astro_editor astro_csharp_game_test_runner_tests
ctest --test-dir build/04.5-csharp-host -C Release -R "^ai\.csharp_game_test_suite\.integration$" --output-on-failure --timeout 90
```

The integration passed **1/1 in 2.82 s** on Windows x64 with local .NET SDK 10.0.404 and checks a Russian UTF-8 log line, expected Transform, a 200-step log truncation marker, cancellation and source preservation. Generic no-C# compatibility `ai.game_test_suite_runner.integration` plus `editor.ai_game_tester.smoke` passed **2/2**. Full generic Release CTest passed **162/163 in 180.91 s**; C#-enabled full Release CTest passed **166/167 in 219.20 s**. The sole skip in both runs was mixed-DPI, because connected displays shared a scale. Full logs: `build/07.2d7-isolated/09.46-full-generic-ctest.log` and `build/04.5-csharp-host/09.46-full-csharp-ctest-final.log`. C# integration is Windows-specific; these checks do not cover screenshot capture, sidecar assemblies or non-Windows execution. See [09.45 report](reports/09.45-csharp-game-tester.md) and [09.46 report](reports/09.46-csharp-game-test-logs.md).

## 09.47 — automatic post-suite visual assertion

`editor.ai_game_tester.smoke` now requires the regression-suite flow to capture a Game View frame after completion, create a temporary same-frame baseline only in its isolated test project, compare the pixels through the existing bounded TGA comparator, and retain a passing suite/evidence result. `editor.ai_game_tester.game_view_evidence.smoke` continues to cover the explicit capture/report-attachment path. `editor.localization.unit` checks the added Russian UI labels. Focused command:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release -R "editor\.ai_game_tester\.smoke|editor\.ai_game_tester\.game_view_evidence\.smoke|editor\.localization" --output-on-failure --parallel 1
```

Result: **3/3 passed**. Full Release regression command:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.47-auto-suite-visual-full-ctest.log
```

Result: **162 passed, 0 failed, 1 skipped of 163 in 177.52 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because the attached displays have the same content scale. The automated screenshot is one current Editor Game View frame after the suite, not per-case gameplay output; comparator mismatch and capture errors set the suite assertion to failed. See [09.47 report](reports/09.47-automatic-suite-visual-check.md).

C#-enabled cross-check after 09.47: built `astro_editor` and `astro_csharp_game_test_runner_tests` in `build/04.5-csharp-host`; `ai.csharp_game_test_suite.integration` passed **1/1 in 2.55 s**. This focused run supplements, but does not replace, the recorded full C#-enabled CTest from 09.46.

## 09.48 — optimization report digest and structure verifier

The Windows pair integration (`editor.ai_optimization_pair.integration`) now writes the JSON plus a sibling `.sha256`, calls the report verifier, and passes `-VerifyIntegrityFailure` so a same-size modified JSON copy must be rejected against the original digest. The verifier checks bounded UTF-8 input, report version/acceptance limits, fixed 1/100/500/1000 mesh scenes with 48 samples, render contract, safe capture directory/path, and actual TGA SHA-256, dimensions and payload. Manual command:

```powershell
pwsh -NoProfile -File scripts/verify-optimization-pair.ps1 -ReportPath <full-path-to-report.json>
```

This reads the adjacent `.sha256` sidecar. A successful result verifies internal byte/file consistency only; it cannot authenticate who produced either file. Focused integration passed **1/1 in 11.62 s**. Full Release command and log:

```powershell
ctest --test-dir build/07.2d7-isolated -C Release --output-on-failure --parallel 1 --output-log build/07.2d7-isolated/09.48-optimization-report-integrity-full-ctest.log
```

Result: **162 passed, 0 failed, 1 skipped of 163 in 180.53 s**. The mixed-DPI smoke skipped because attached displays shared the same content scale. See [09.48 report](reports/09.48-optimization-report-integrity.md).

## 09.49 — distinct optimization executable identity

`ai.optimization_review.unit` accepts a valid evidence pair with different 64-character hexadecimal executable hashes, then rejects an identical binary hash, a missing baseline hash and a malformed candidate hash. These caller-supplied values are not proof that measurements or TGA captures came from those binaries. Focused and full Release results: see [09.49 report](reports/09.49-optimization-distinct-executable-review.md).

## 09.50 — Codex MCP stdio bridge integration

On Windows, CMake registers `ai.codex_mcp_stdio.integration` only when `pwsh` and `build/04.5-dotnet-sdk/dotnet.exe` are available. It builds the bridge to a unique isolated output directory and checks JSON-RPC initialization, exactly four tools, bounded UTF-8 reads, secret/path/junction/size refusals, plan creation/no-overwrite, C# proposal hash/source integrity, and clean process exit. It makes no model calls and transmits no project content. Focused test passed **1/1 in 2.78 s**. Full Release CTest passed **163/164**, zero failures, one expected mixed-DPI skip in **184.00 s**. Log: `build/07.2d7-isolated/09.50-codex-mcp-ctest-full.log`. See [09.50 report](reports/09.50-codex-mcp-project-setup-and-ctest.md).
## 09.52 — MCP-created Scene plan handoff

The Windows offline MCP stdio integration creates a new plan through the actual bridge, then launches `astro_codex_mcp_plan_handoff_tests` with that temporary project root. The native harness exercises production `readCodexProjectFiles`, `parseCodexChangePlan`, `CodexPlanReviewModel`, and typed `CodexProjectAdapter` dry-run code. It verifies the planned rename is visible in the preview, the source Scene stays unchanged, and cancelling clears the pending preview. No plan is applied and no model is called. Focused CTest: `ai.codex_mcp_stdio.integration` and `editor.ai_codex_plan_review.smoke` — **2/2 passed**. Full Release run: **163 passed, 0 failed, 1 skipped of 164**; see [09.52 report](reports/09.52-mcp-plan-handoff.md).
## 09.53 — MCP plan confirmation and shared history

The native handoff executable now checks the full test-only review lifecycle for the actual plan written by the MCP integration: parse and preview, cancel, prepare again, explicit `confirmAndApply`, exactly one undo entry, Undo restoring the original entity name, and Redo restoring the planned name. This uses only its in-memory Scene; the MCP temporary project plan remains unchanged. Focused bridge and Editor review smoke passed **2/2**. Full Release CTest and build output are recorded in [09.53 report](reports/09.53-mcp-plan-confirm-undo.md).
## 09.54 — Per-case visual assertion feasibility assessment

Baseline commands and results:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release -N -R "game_test_suite|ai_game_tester|game_view_evidence|visual_baseline"
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^(ai\.game_test_suite_runner\.integration|editor\.ai_game_tester\.smoke|editor\.ai_game_tester\.game_view_evidence\.smoke)$"
```

The focused baseline passed **3/3**. No product implementation occurred, so the 09.53 full Release result remains the latest full regression. Per-case visual tests cannot be claimed until provider render state is handed to the Editor frame thread and results identify their own baselines/captures. See [09.54 assessment](reports/09.54-per-case-visual-assertion-assessment.md).
## 09.55 — Puzzle case render-state handoff

`ai.game_test_runner.integration` restores the returned final snapshot and checks its board dimensions and score against the passing provider result. `ai.game_test_suite_runner.integration` verifies that the exact `PUZZLE` case carries that snapshot while Campaign and Physics cases do not. This protects the association and avoids pretending other providers have Puzzle state. Snapshot stays in memory; serialized report bytes and level files are not changed. See [09.55 report](reports/09.55-puzzle-case-visual-state.md).

## 09.56 — Puzzle per-case visual preview/comparison

Build the Windows x64 Release Editor and run focused checks:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.game_test_evidence\.integration|ai\.game_test_suite_runner\.integration|editor\.ai_game_tester\.smoke|editor\.ai_game_tester\.game_view_evidence\.smoke|editor\.localization\.unit)$"
```

The focused set passed **5/5**. The image integration exercises bounded normalized TGA cropping (including invalid bounds); Editor smoke checks the existing suite and Game View evidence flows. In the regression suite report, use **Preview Puzzle result** then **Compare board pixels** on the Puzzle case. The compare reads `Tests/AI/VisualBaselines/<scenario-id>.tga` and never creates or overwrites it. Metrics attach to that in-memory case; they are not yet written into saved evidence. Only Puzzle is supported. Full Release CTest command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build/07.2d-release-clean/09.56-stage09-full-ctest.log
```

Result: **163 passed, 0 failed, 1 skipped of 164 in 283.36 s**. The sole skip was `editor.window_mixed_dpi.sdl.smoke`, because available displays had the same scale. This run covers the existing Windows x64 environment; it does not verify the interactive compare button with a user-authored baseline, other providers, mixed-DPI displays, or non-Windows backends. See [09.56 report](reports/09.56-puzzle-case-visual-comparison.md).

## 09.57 — Editor smoke for Puzzle case Preview/Compare

The dedicated `editor.ai_game_tester.case_visual.smoke` runs the Editor's regression case flow, restores the exact Puzzle snapshot read-only, activates Compare, captures and crops its board, creates the temporary baseline only under the isolated smoke project's canonical root, and invokes the production comparator. It requires a passing case result with more than zero compared pixels and byte-for-byte baseline preservation. This is a same-run self-compare that validates wiring and case association, not detection of a changed baseline.

Focused Release checks:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.game_test_evidence\.integration|ai\.game_test_suite_runner\.integration|editor\.ai_game_tester\.smoke|editor\.ai_game_tester\.case_visual\.smoke|editor\.ai_game_tester\.game_view_evidence\.smoke|editor\.localization\.unit)$"
```

Result: **6/6 passed in 23.22 s**. The separate cap-regression check for the case visual smoke and two light-inspector smokes passed **3/3 in 31.00 s**. Full Release verification:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8 && ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.57-stage09-full-ctest.log'
```

Build reported `ninja: no work to do`. Full CTest passed **164 tests, 0 failed, 1 skipped of 165 in 297.35 s**. The skip was `editor.window_mixed_dpi.sdl.smoke` because available displays have the same scale. This does not verify changed-baseline failure with the desktop capture path, persisted per-case metrics, other provider kinds, mixed-DPI displays, or non-Windows capture backends. See [09.57 report](reports/09.57-puzzle-case-visual-smoke.md).

## 09.58 — Versioned persistence of Puzzle visual metrics

`serializeGameTestEvidence(GameTestSuiteReport)` emits evidence envelope v2 only if a case has `visualCompared=true`; all prior providers and suites without visual data remain at v1. The v2 lines identify the safe Puzzle scenario and persist pass/fail, different/compared pixel counts, maximum channel delta, and diagnostic. Visual values are validated before serialization. The Editor copies the exact updated suite report to the latest-evidence slot after Compare, so the existing explicit **Save latest report to project** action writes these values. Screenshots remain optional sibling TGA files; image data and Puzzle snapshots are not embedded.

Focused Release baseline and post-change set:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.game_test_evidence\.integration|ai\.game_test_suite_runner\.integration|editor\.ai_game_tester\.case_visual\.smoke|editor\.ai_game_tester\.evidence\.smoke|editor\.ai_game_tester\.game_view_evidence\.smoke)$"
```

Before changes, the build was current and the focused set passed **5/5**. After changes, build passed and the same set passed **5/5 in 23.84 s**. It covers v1 preservation, v2 metrics, failed comparisons, invalid counts/provider kinds, exact project-local file round-trip, and Editor capture/save. Full Release CTest:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8 && ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.58-stage09-full-ctest.log'
```

The post-change full result and skip reason are recorded in [09.58 report](reports/09.58-puzzle-case-visual-evidence.md). There is no evidence-file reader or migration yet; compatibility here means old v1 files are not changed and new ordinary reports still serialize as v1. Metrics remain Puzzle-only and are not cryptographically attested.

## 09.59 — Changed-baseline Puzzle visual regression

The Editor smoke creates its baseline under the unique temporary test project, verifies canonical-root equality, inverts the bounded TGA pixel payload, and runs the same Puzzle Preview/Compare path. It requires the comparison to fail beyond the configured default threshold, the case and aggregate suite to fail, version-2 evidence to contain a failed visual row/diagnostic, and the temporary baseline bytes to remain unchanged during comparison. This negative fixture is generated only for the smoke; it never opens or changes a user project baseline.

Focused Release command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.ai_game_tester\.case_visual\.smoke|ai\.game_test_evidence\.integration|ai\.game_test_suite_runner\.integration)$"
```

Result: **3/3 passed in 10.75 s**. Full Release build reported `ninja: no work to do`; full CTest passed **164 tests, 0 failed, 1 skipped of 165 in 238.45 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because available displays shared the same scale. Log: `build/07.2d-release-clean/09.59-stage09-full-ctest.log`. This does not provide non-Windows or non-Puzzle visual validation.

## 09.60 — Bounded Game Test evidence reader

`parseGameTestEvidence` reads only v1/v2 UTF-8 envelopes within the existing 1 MiB limit. It exposes the version and ordered decoded key/value records, preserving duplicate and unknown keys. Integration coverage parses serializer output for Puzzle, Campaign, Physics2D, Save/Load, fixed-step Runtime, input-map, v1 suite, and v2 visual suite. Negative cases cover unknown versions, oversized input, malformed UTF-8, truncated/empty fields, raw controls, unknown escapes, and noncanonical hex escapes. This parser does not perform file I/O, typed report restoration, or schema migration.

Focused Release command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^ai\.game_test_evidence\.integration$"
```

Result: **1/1 passed in 0.32 s**. Full Windows x64 Release CTest passed **164 tests, 0 failed, 1 skipped of 165 in 295.47 s**. The mixed-DPI smoke skipped because available displays had the same scale. Log: `build/07.2d-release-clean/09.60-stage09-full-ctest.log`.

## 09.61 — Project-bound read of saved Game Test evidence

The integration test writes v1/v2 reports through the production writer, reads them back using both absolute and project-relative paths, checks parsed fields/metrics, and verifies report/source bytes remain unchanged. It rejects a report outside the selected project, an ordinary file outside `.astro/AIReports`, a malformed envelope, and an over-1-MiB file before loading. The reader also requires the exact generated report filename and `report-<ticks>-<sequence>` directory shape, canonical containment, regular non-symlink file, complete read, and stable file size. The test does not use or alter authored Assets/Scenes.

Focused Release command:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^ai\.game_test_evidence\.integration$"
```

Result: **1/1 passed in 0.28 s**. Full Release CTest passed **164 tests, 0 failed, 1 skipped of 165 in 308.03 s**. `editor.window_mixed_dpi.sdl.smoke` was skipped because available displays shared the same scale. Log: `build/07.2d-release-clean/09.61-stage09-full-ctest.log`. Same-size concurrent rewrites and non-Windows filesystems were not tested.

## 09.102 — live MCP draft and Editor preview (manual)

On the Windows desktop, `create_change_plan` created `AI/Plans/live-09-20261206-cube-review.astro-codex-plan`. The Editor-created test project `build/09.102 Live Plan Review` received a byte-identical copy (SHA-256 `1937A3CBA436164A88972E747839669CBDD1876DFADAB239E4138D1F67FA3E26`). View → AI Change Review → Preview plan file successfully parsed the cube-creation step and displayed `+ Entity 1: Codex Preview Cube`; Cancel was used and no Apply occurred. This is interactive evidence only: no CTest/build was run, no model call was made, and the MCP draft and Editor project were not the same project. See [09.102 report](reports/09.102-live-mcp-editor-preview.md).

## 09.103 — direct same-project MCP to Editor preview (manual)

The local Release MCP bridge ran over stdio with `--project-root "build/09.102 Live Plan Review" --allow-root Assets`. MCP protocol negotiation and `create_change_plan` succeeded; the bridge wrote a new plan under that project. Without copying it, the Editor's View → AI Change Review → Preview plan file path `AI/Plans/same-root-live-20261206.astro-codex-plan` displayed the summary, typed cube command and `+ Entity 1: Same Project Preview Cube`. Cancel discarded the preview; Apply was not selected and the Scene stayed empty.

Full Release build succeeded. Full CTest: **177 passed, 0 failed, 1 skipped of 178 in 362.42 s**; `editor.window_mixed_dpi.sdl.smoke` skipped because connected displays share the same scale. Log: `build/07.2d-release-clean/09.103-baseline-ctest.log`. This was a manual UI check, not automated evidence; no product code changed and no application model/provider call was made.

## 09.104 — active project path in AI Change Review

The existing plan-review Editor smoke asserts the active-project context is rendered before the relative plan path. Targeted Release checks (`editor.localization.unit`, `editor.ai_codex_plan_review.smoke`, `editor.ai_change_review.smoke`, `editor.ai_sprite_visibility_review.smoke`) passed **4/4**. The first full run found two shared-panel smoke failures because the fixed test window clipped later controls; after increasing the smoke-only window height, the targeted set and full run passed. Final full Release CTest: **177 passed, 0 failed, 1 skipped of 178 in 332.16 s**. The skip is equal-scale mixed DPI. Log: `build/07.2d-release-clean/09.104-final-ctest.log`.
## 09.105 — Game Tester visual labels and scope notice

All six provider-specific visual smokes require the inline diagnostic notice; Physics2D also requires its correct comparison label. These smokes still exercise the real preview/compare path and changed-baseline rejection. `editor.localization.unit` checks Russian strings. Focused Release CTest: **7/7 passed** (`editor.localization.unit` plus Puzzle, Campaign, Save, Physics2D, Runtime Input and C# per-case visual smokes). A multiline notice initially caused two previews to fall below their minimum chart height; moving the notice inline fixed both. Release build command: `cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --parallel 8'` — succeeded. Full CTest: **177 passed, 0 failed, 1 skipped of 178 in 336.88 s**; `editor.window_mixed_dpi.sdl.smoke` skipped because connected displays share scale. Log: `build/07.2d-release-clean/09.105-game-tester-visual-labels-full-ctest.log`.
## 09.107 — Linux Editor configure feasibility

Environment: WSL2 Ubuntu 24.04.5, GCC 13.3.0, CMake/Ninja already available. No SDL3/bgfx/ImGui development packages were found through `dpkg-query` or `pkg-config`. A disconnected configure probe was run:

```bash
cmake -S . -B build/09.107-linux-editor-probe -G Ninja -DASTRO_BUILD_EDITOR=ON -DBUILD_TESTING=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DCMAKE_BUILD_TYPE=Release
```

Result: **configure failed, exit 1 before generation or compilation**. `samples/stack_spike/CMakeLists.txt:2` reports `The 00.3 experiment currently requires Windows x64 MSVC`. This identifies the first platform guard, not a Linux compiler failure in `editor/` or a complete dependency audit. No package install, network fetch, product source change, or Linux Editor test was performed. Prior 09.99/09.100 Linux runs only validate the portable targets/importer with Editor off.

## 09.106 — Live same-project MCP confirmation and history

The local MCP bridge created `same-project-apply-20261206.astro-codex-plan` in the isolated project's `AI/Plans` using `create_change_plan`; SHA-256: `8181396EC388B5DAFC9E18B25903B17FD3E256B460F396E33DB39DBCD4FF617C`. The Editor read that same file and previewed `+ Entity 1: MCP Apply Probe Cube`. Explicit confirmation applied it; the hierarchy and Scene View showed the entity. UI Undo removed it, Redo restored it, and a final Undo restored the empty in-memory Scene. No Editor Save action was used; after exit, the project listing contained no Scene file. This manual path uses deterministic test text, not model output.

After the live check, focused Release CTest passed **3/3**: `ai.codex_plan_dry_run.integration`, `editor.ai_change_review.smoke`, and `editor.ai_codex_plan_review.smoke`. The full Release regression remains the 09.105 result (**177 passed, 0 failed, 1 conditional mixed-DPI skip of 178**); it was not rerun because this substep made no product-code change. Build baseline: `cmake --build build\07.2d-release-clean --config Release --parallel 8` reported `ninja: no work to do` before the manual check.

## 09.127 — Same-project MCP draft, Editor Apply, and history

The local MCP bridge ran over stdio with `--project-root` set to `build/09.102 Live Plan Review` and `Assets` as the sole read root. After `initialize` and `tools/list`, `create_change_plan` wrote `AI/Plans/codex-09127-scratch-20261207.astro-codex-plan`; SHA-256: `4235AF8E7884EB983F47798AF26158128436F05E4A1A8C18F5DFB9AC3B62F6D6`. It reported that no Scene was changed. The plan contained one `entity.create_primitive` Cube operation named `Codex MCP Scratch Probe`.

In the Release Editor, the active project path matched this scratch project. Preview displayed the plan summary and one entity addition. Explicit Apply reported one undoable change and the entity appeared in Hierarchy. Edit → Undo removed it, Redo restored it, and a final Undo returned the in-memory Scene to its prior empty state. The Editor exited without saving; no Scene file was created. The root user-owned `AI/` directory was not opened or modified.

Focused Release regression after the UI run:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.codex_mcp_stdio\.integration|ai\.codex_plan_dry_run\.integration|editor\.ai_change_review\.smoke|editor\.ai_codex_plan_review\.smoke)$"
```

Result: **4/4 passed in 9.85 s** (`ai.codex_plan_dry_run.integration`, `ai.codex_mcp_stdio.integration`, `editor.ai_change_review.smoke`, `editor.ai_codex_plan_review.smoke`). No product code changed, so the full CTest suite was not rerun; the latest full result remains 09.125 (**182 passed, 0 failed, 1 conditional equal-scale mixed-DPI skip of 183**). The plan text was authored for this deterministic validation, not returned by an external model/provider. This does not verify external provider policy, model provenance, production-scene safety, or other platforms.

## 09.128 — Assistant-generated plan through the local MCP bridge

For this isolated test, the assistant generated one bounded operation for a synthetic task: create a cube named `AI Generated Cube 09128`. A local MCP process was started with `--project-root` set to `build/09.102 Live Plan Review` and `Assets` as its sole read root. MCP `initialize` negotiated protocol `2025-11-25`; `tools/list` exposed the plan tool; `tools/call` invoked `create_change_plan` with ID `model-09128-cube-20261207`. The bridge wrote `AI/Plans/model-09128-cube-20261207.astro-codex-plan` and stated that no Scene was changed. SHA-256: `13ECED8A54A4B2FEE4426F1265A49EA94EA4DDBDA1A8CB75C0E1874DF4941964`.

The Release Editor opened that scratch project, previewed one `entity.create_primitive` Cube operation, and showed the addition before mutation. After explicit Apply, the named entity appeared in Hierarchy. UI Undo removed it, Redo restored it, and final Undo returned the in-memory Scene to empty. The Editor closed without saving. No `.scene` file was present in the scratch project afterward; the user-owned root `AI/` directory was untouched.

Baseline before the UI: `cmake --build build/07.2d-release-clean --config Release --parallel 8` under the initialized VS 2022 x64 environment reported `ninja: no work to do`; the focused four-test set passed **4/4 in 11.02 s**. Post-UI regression:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(ai\.codex_mcp_stdio\.integration|ai\.codex_plan_dry_run\.integration|editor\.ai_change_review\.smoke|editor\.ai_codex_plan_review\.smoke)$"
```

Result: **4/4 passed in 9.09 s**. No product code changed, so the full CTest suite was not rerun; latest full recorded result is 09.125 (**182 passed, 0 failed, 1 conditional mixed-DPI skip of 183**). This is assistant-authored test content sent to a local stdio MCP server, not an automatically routed user request through the Codex MCP client and not an external model/provider call. It does not verify provider permissions, production-project safety, or other platforms.

## 09.132 — Hierarchical world-transform cache

The new unit assertions in `runtime.render3d.scene_packet.unit` cover repeated lookup identity, two child transforms sharing a translated/rotated/scaled parent, and a missing-entity error. The candidate Release regression set also ran `runtime.render3d.camera_mesh.unit`, `editor.scene_view_camera3d.unit`, and `editor.native_editor_appcontainer_benchmark.integration`.

```powershell
cmake --build build\07.2d-release-clean --config Release --parallel 8
ctest --test-dir build\07.2d-release-clean -C Release --output-on-failure --parallel 1 --output-log build\07.2d-release-clean\09.132-full-ctest.log
```

The build passed. Full CTest passed **182/183**, with zero failures and one expected skip because the available displays had equal content scale, in **349.43 s**. The mixed-DPI transition itself remains untested on this display configuration.

Performance validation used `tests/integration/runtime/NativeEditorBenchmarkTests.ps1` with the Release baseline and candidate Editor binaries, the fixed `triangle.gltf` fixture, four fixed mesh-grid scenes, Direct3D 11, and AppContainer plus Job isolation. Five sequential matched pairs captured 48 frames per scene per binary; all runs proved both isolation controls and all corresponding pixel hashes matched. Median `mesh_prepare_p95` improved 1.0859→0.6855 ms (500 meshes) and 3.0852→1.9093 ms (1000 meshes). Frame-wall timings stayed near 10 ms due to VSync; no whole-Editor FPS gain is claimed. Raw logs are in the ignored attached worktree at `C:\Users\zheka\.codex\worktrees\w132\AstroEngine\build\w132runs\`.

## 09.133 — Real project Scene profile availability assessment

Read-only enumeration command:

```powershell
rg --files C:\Users\zheka\Desktop\gpt -g '*.astro-scene' -g '*.astroproj' -g '*.astro-project' -g '*.scene' -g '!**/build/**' -g '!**/third_party/**'
```

Result: four `.astro-scene` test fixtures under `AstroEngine/tests/fixtures` and no project files. Inspection of `NativeEditorBenchmarkTests.ps1` confirms that the safe runner accepts only the fixed `triangle.gltf` fixture and `astro_editor.exe --benchmark-3d`, whose scene set is fixed; it cannot profile arbitrary project Scene input. The Release build was current (`ninja: no work to do`). No test was run because no product code changed and the required real Scene input is absent. Do not interpret the existing synthetic mesh-grid timings as measurements of a user game.

## Stage 09.136 — transform cache scratch reuse

Release build and focused regression command:

```powershell
cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_scene_render3d_tests --parallel 8
ctest --test-dir build\07.2d-release-clean --output-on-failure --parallel 1 -R "runtime\.render3d\.scene_packet\.unit|runtime\.render3d\.camera_mesh\.unit|editor\.scene_view_camera3d\.unit|editor\.native_editor_appcontainer_benchmark\.integration"
```

The build succeeded and focused tests passed **4/4**. The transform unit test also resolves a 64-entity parent chain followed by its root using the same cache. Full Release CTest log: `build/07.2d-release-clean/09.136-full-ctest.log`, **110 passed, 72 failed, 2 skipped of 184 in 394.03 s**. That full run preceded the final constant-space cycle-check refinement; after it, the Release build and all four focused tests passed again. Most failing Editor UI tests reported `uiScale=2`; one unrelated managed diagnostics test failed its `sentinel-inherited=0` assertion. The two skips were the Vulkan texture smoke (unavailable runtime path) and mixed-DPI smoke (equal attached display scales).

Five matched pairs used `scripts/run-optimization-pair.ps1`; each binary was supervised in AppContainer + Job, measured 48 frames across the fixed 1/100/500/1000 mesh scenes, and captured all four Scene Views. The report verifier passed for every pair; all 20 captures had zero differing pixels. Reports and local SHA-256 values are in [09.136 report](reports/09.136-transform-resolver-scratch-reuse.md). Reports are local and unsigned; synthetic fixtures do not establish real-project or other-GPU performance.
# 09.156 — POSIX metadata descriptor flags and FIFO rejection

The standalone `editor.csharp_metadata_path_policy.posix.unit` now checks that `PosixAssemblyFile`'s descriptor has `FD_CLOEXEC` and refuses a FIFO with a `.dll` name. The fixture keeps the FIFO open read/write while invoking the opener, so the test itself does not block if nonblocking open is removed.

Focused repeat and full Linux profile (WSL):

```sh
cmake --build build/09.119-linux-graphics -j2 --target astro_csharp_metadata_path_policy_posix_tests
ctest --test-dir build/09.119-linux-graphics --output-on-failure --repeat until-fail:10 -R '^editor\.csharp_metadata_path_policy\.posix\.unit$'
cmake --build build/09.119-linux-graphics -j2
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 1
```

Result: focused test passed **10/10**; full suite passed **72/72**, no skips, in **4.39 s**. This test target is POSIX-only and standalone; it does not test or enable Editor script execution. See [09.156 report](reports/09.156-posix-assembly-descriptor-flags.md) and D437.
# 09.157 — Windows AppContainer per-process committed-memory denial

The native child in the metadata-validator AppContainer probe reserves and commits 16 MiB chunks without touching the pages. It must observe Windows refusing a later commit between 384 MiB and the configured 512 MiB per-process Job Object limit; successful allocations are all released before it proceeds to network/file/timeout checks. The C# validator rejects an absent, malformed, too-early, or over-limit denial result.

Build the changed Windows targets from a VS 2022 x64 developer environment:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_appcontainer_native_process_probe astro_csharp_metadata_validator --parallel 8'
```

Then run the security integration and related C# regressions:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$'
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_csharp_game_test_runner_tests --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(ai\.csharp_game_test_suite\.integration|editor\.ai_game_tester\.csharp_case_visual\.smoke)$'
```

Results: validator security integration **1/1 passed in 46.90 s**; C# game-test integration and Editor smoke **2/2 passed in 14.99 s**. The Windows 11 test stopped at **520,093,696 bytes (496 MiB)**. The entire CTest suite was not rerun. This does not validate aggregate memory, physical working-set, CPU/storage quotas, or POSIX enforcement. See [09.157 report](reports/09.157-windows-worker-memory-limit.md) and D438.
# 09.158 — Windows AppContainer active-process limit

`AppContainerWorker.LaunchInAppContainer` now configures `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` with a limit of 8. In `runtime.csharp_metadata_validator.integration`, the native probe attempts at most 12 suspended descendants. It requires `CreateProcessW` to fail with `ERROR_NOT_ENOUGH_QUOTA` before the probe cap and terminates/waits for every child it created. This exercises the actual inherited worker Job; it is not merely a unit test of a constant.

Build and run:

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_appcontainer_native_process_probe astro_csharp_metadata_validator --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$'
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_editor astro_csharp_game_test_runner_tests --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^(ai\.csharp_game_test_suite\.integration|editor\.ai_game_tester\.csharp_case_visual\.smoke)$'
```

Results: targeted builds succeeded; security integration passed **1/1 in 42.41 s**. It created six children, then observed `ERROR_NOT_ENOUGH_QUOTA`; the memory check in the same fixture stopped at **520,093,696 bytes (496 MiB)**. The two C# game-test regressions passed **2/2 in 13.29 s**. Full CTest was not rerun. Threads, job-wide aggregate memory, disk, and other OS limits remain unverified. See [09.158 report](reports/09.158-windows-worker-process-limit.md) and D439.
# 09.159 — Observe Windows Job Object aggregate peak usage

For `native-process-probe` only, the outer trusted validator queries `JobObjectExtendedLimitInformation` on the still-open Job handle after the AppContainer process has completed. It adds `PeakJobMemoryUsed` to the bounded test response. The PowerShell integration requires the Job peak to be at least the child's known committed bytes and prints both numbers.

```powershell
cmd.exe /d /s /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul && cmake --build build\07.2d-release-clean --config Release --target astro_csharp_metadata_validator --parallel 8'
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R '^runtime\.csharp_metadata_validator\.integration$'
```

Result: validator build succeeded; security integration passed **1/1 in 42.43 s**. Per-process child commit stopped at **520,093,696 bytes** and the Job peak was **533,151,744 bytes**. This measures a single fixture, does not impose an aggregate quota, and does not establish a peak budget for other operations. See [09.159 report](reports/09.159-windows-job-memory-peak.md) and D440.

## 09.165 — Windows worker launch cleanup injection

Run the offline Windows security integration:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^runtime\.csharp_metadata_validator\.integration$"
```

The `--test-job-limit-policy` self-check requires 14/14 scenarios: empty/partial/full ownership, failures while creating/associating the completion port, assigning the process and resuming its thread, plus an injected failure for each of the six cleanup operations. It verifies all remaining cleanup actions are attempted and ownership is cleared. This validates the cleanup orchestration through delegates; it is not native Win32 fault injection.

## 09.166 — startup and cleanup failure interaction

The metadata validator integration requires `cleanupScenariosPassed == 18`. In addition to 09.165, four scenarios pair each startup failure (completion-port creation, association, process assignment, thread resume) with a cleanup failure. They assert the exact primary launch exception message, one separately captured cleanup error, all subsequent cleanup calls and cleared ownership. Run the focused Windows test with the 09.165 command; the full sequential Release regression log for this change is `build/07.2d-release-clean/09.166-stage09-full-ctest-serial.log`.
