# Сборка минимального приложения

## Metadata worker Win32 process boundary (09.124)

From an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_csharp_metadata_diagnostics_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.csharp_metadata_diagnostics\.unit|runtime\.csharp_metadata_validator\.integration|ai\.csharp_game_test_suite\.integration|editor\.native_editor_appcontainer_benchmark\.integration)$"
```

The process adapter is compiled as part of the Editor and metadata test target. Its fake-child check relies on the existing restricted handle list; no dependency installation or user script execution is needed for that unit test. See D407 and [09.124 report](reports/09.124-metadata-worker-win32-boundary.md).

## Metadata validator handle-inheritance test (09.123)

From an x64 Visual Studio 2022 Developer environment, build and run the Windows process-boundary test:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_csharp_metadata_diagnostics_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^editor\.csharp_metadata_diagnostics\.unit$"
```

The test uses a controlled child executable copied into its own temporary fixture. It does not require PowerShell or run user C# code; it checks the existing restricted handle list and output path. See D406 and [09.123 report](reports/09.123-metadata-worker-handle-inheritance.md).

## Editor C# project-build process service (09.122)

The service is part of `astro_editor`; its Windows unit test launches a controlled copy of its own test binary as a fake PowerShell child. Build and run the focused integration set from an x64 Visual Studio 2022 Developer environment:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_csharp_project_build_process_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(runtime\.csharp_project_build\.integration|editor\.csharp_code_workspace\.unit|editor\.executable_path\.unit|editor\.csharp_project_build_process\.unit|editor\.native_editor_appcontainer_benchmark\.integration)$"
```

The test does not need PowerShell or launch C# source. It validates process argument parsing, inherited standard handles, output capture, and exit status. It does not test the five-minute timeout by waiting five minutes. See D405 and [09.122 report](reports/09.122-csharp-project-build-process-service.md).

## Editor executable-path service (09.121)

The helper is part of `astro_editor`; its Windows unit test checks the running executable path. From an x64 MSVC developer shell:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_editor_executable_path_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "^(editor\.executable_path\.unit|editor\.scene_view3d\.benchmark\.smoke|editor\.native_editor_appcontainer_benchmark\.integration|editor\.ai_optimization_pair\.integration)$"
```

This isolates only the current executable-path lookup; the remaining process/AppContainer implementation stays Windows-specific. See D404 and [09.121 report](reports/09.121-editor-executable-path-service.md).

## Linux graphics integration smoke (09.119)

This opt-in WSL/Linux profile uses the local SDL3 source, prebuilt Linux BGFX/BIMG/BX Release archives, and installed Vulkan/X11 development files. It builds the graphics integration smoke only; it cannot be combined with the Editor or runtime demos. From the repository root in WSL2 with WSLg enabled:

```bash
cmake -S . -B build/09.119-linux-graphics -G Ninja -DASTRO_BUILD_LINUX_GRAPHICS_SMOKE=ON -DASTRO_BUILD_EDITOR=OFF -DASTRO_BUILD_STACK_SPIKE=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/09.119-linux-graphics --parallel 8
ctest --test-dir build/09.119-linux-graphics --output-on-failure --parallel 8
```

The configure can take several minutes because SDL probes the Linux platform and libc. This profile requires x64 GCC, Release and locally prebuilt `linux64_gcc` BGFX archives; it rejects Clang, Debug, other platforms, Editor and runtime demos. Missing optional ALSA, Wayland and OpenGL development packages disable those SDL backends; the validated profile uses X11 and Vulkan. This is not a Linux Editor build. See D402 and [09.119 report](reports/09.119-linux-graphics-smoke-cmake.md).

## Stack SDL/BGFX dependency setup (09.118)

From an x64 MSVC developer shell with the existing Release build tree, use the local `build/spike-deps` cache. The dependency module validates the local source cache and never downloads dependencies:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_stack_spike --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure -R "^(stack_spike\.smoke|editor\.sdl_bgfx_window_context\.unit)$"
```

The CMake split does not enable these dependencies for Linux; the local graphics stack remains Windows x64 MSVC-only. See [09.118 report](reports/09.118-stack-spike-cmake-separation.md).

## Editor platform policy fixture (09.117)

The fixture checks the compiler flags/system libraries selected for the Editor and builds a minimal C++ target. From Windows PowerShell with CMake and an available compiler:

```powershell
cmake -S tests/platform/editor_platform_cmake -B build/09.117-editor-platform-windows -G Ninja -DBUILD_TESTING=ON
cmake --build build/09.117-editor-platform-windows --parallel 8
ctest --test-dir build/09.117-editor-platform-windows --output-on-failure
```

Under WSL/Linux, the same commands can use a separate `build/09.117-editor-platform-wsl` directory and the Ninja/GCC toolchain. This validates only the platform-policy helper; it does not configure or build the Linux Editor. See [09.117 report](reports/09.117-editor-platform-cmake-policy.md).

## Linux Vulkan Editor shader CMake target (09.116)

With the already prepared local Linux BGFX/shaderc cache, configure, build and test only the shader-generation CMake fixture:

```bash
cmake -S tests/platform/editor_shader_cmake -B build/09.116-editor-shader-cmake -G Ninja -DBUILD_TESTING=ON
cmake --build build/09.116-editor-shader-cmake --parallel 4
ctest --test-dir build/09.116-editor-shader-cmake --output-on-failure
```

This compiles ten Linux SPIR-V shaders and checks that every output exists and is non-empty. It does not configure or build `astro_editor`; the platform gate and Windows-only Editor services remain. No downloads are performed. See [09.116 report](reports/09.116-linux-editor-shader-cmake.md).

## SDL Vulkan surface-format diagnostic (09.115)

The same standalone WSL target now exercises the production Vulkan surface diagnostic in addition to the X11 window bridge. It requires the already prepared local Linux SDL3/BGFX/Vulkan cache and active WSLg X11 display; it performs no dependency downloads:

```bash
cmake --build build/09.114-sdl-bgfx-window --parallel 4
ctest --test-dir build/09.114-sdl-bgfx-window --output-on-failure --verbose
```

Expected evidence includes the BGFX Vulkan renderer, SDL-derived X11 window ID, two submitted frames, selected device name, and a BGRA8/RGBA8 surface format. The Windows Editor still needs the ordinary x64 MSVC Release build; this standalone fixture does not enable Linux Editor. See [09.115 report](reports/09.115-sdl-vulkan-surface-diagnostic.md).

## SDL→BGFX native window bridge checks (09.114)

The production Editor build uses the SDL native-window adapter for Win32 HWND and X11 `Display*`/`Window` handles. Windows validation from an x64 Visual Studio Developer shell:

```powershell
cmake --build build/07.2d-release-clean --config Release --target astro_editor astro_sdl_bgfx_window_context_tests --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^(editor\.sdl_bgfx_window_context\.unit|editor\.bgfx\.backend\.default\.smoke|editor\.bgfx\.backend\.vulkan\.smoke|editor\.window_geometry\.sdl\.smoke)$"
```

With the already prepared WSL SDL3 and BGFX/BX/BIMG cache, build and run the isolated X11/Vulkan integration:

```bash
cmake -S tests/platform/sdl_bgfx_window -B build/09.114-sdl-bgfx-window -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/09.114-sdl-bgfx-window --parallel 4
ctest --test-dir build/09.114-sdl-bgfx-window --output-on-failure
```

The WSL smoke needs an active WSLg X11 display and does not compile or launch `astro_editor`. Neither path enables Wayland or general Linux Editor support. See [09.114 report](reports/09.114-sdl-bgfx-window-bridge.md).

## SDL/BGFX Editor platform boundary (09.113)

The current Windows Editor target is not a Linux build recipe: `samples/stack_spike` imports Win64 `.lib` files and rejects non-Windows/MSVC, while Editor links Windows system libraries and emits Windows BGFX shader binaries. The cached Linux SDL/BGFX Vulkan probes are standalone artifacts only. Keep `ASTRO_BUILD_EDITOR` gated until CMake has platform-specific dependency targets, shader outputs, and an SDL→BGFX native window/display adapter covered by a platform test. See [09.113 audit](reports/09.113-sdl-bgfx-bootstrap-portability-audit.md).

## C# code workspace on Linux (09.112)

The portable workspace file-I/O code can be checked without building the Windows-only Editor target. From WSL in the checkout, build and run `editor.csharp_code_workspace.unit` using the commands under [09.112 in TESTING.md](TESTING.md#09112--posix-c-source-workspace-writes). This covers file editing persistence only; it does not build or execute scripts or establish Linux Editor support. See [09.112 report](reports/09.112-posix-csharp-workspace-writes.md).

## Project-file integration on Linux (09.111)

The project-file integration test can now be compiled with GCC in WSL even though `ASTRO_BUILD_EDITOR` remains unsupported there. From WSL, use the `build/09.111-linux-project-file-wsl` commands in [TESTING.md](TESTING.md#09111--posix-project-file-persistence). The Windows Editor remains built with the normal MSVC Release tree. This change only covers project creation and Puzzle project settings, not Linux Editor startup or arbitrary project-file operations. See [09.111 report](reports/09.111-posix-project-file-persistence.md).

## WSL graphics dependency smoke (09.110)

The existing local SDL3/BGFX source cache was built for Linux x64 after installing a narrow X11/Vulkan header set in Ubuntu WSL. SDL/X11 window creation, BGFX Vulkan init/clear/shutdown, and all current Editor SPIR-V shaders passed isolated build probes. Build artifacts remain in ignored `build/`. This does not build the Editor; the main target and Win32 service files are still Windows-only. Repro steps and the exact apt/GENie commands are in [09.110 report](reports/09.110-linux-sdl-bgfx-vulkan-probe.md).

## WSL SDL dependency probe (09.109)

The cached SDL3 source cannot configure a standard Linux desktop video backend in the current WSL image: it reports missing X11/Wayland development libraries and retains only dummy/offscreen video. WSLg runtime variables alone do not provide the required development headers. Do not treat a headless SDL build as Editor support. A broad SDL/X11/Wayland/Vulkan/Mesa graphics development package set was simulated only and would install 51 packages plus upgrade 18; no `apt` mutation was performed. See [09.109 report](reports/09.109-linux-graphics-dependency-readiness.md).

## Platform support status (09.108)

Linux WSL currently builds portable core/importer configurations only. `ASTRO_BUILD_EDITOR=ON` fails at the explicit Windows x64 MSVC guard in `samples/stack_spike/CMakeLists.txt`; the local BGFX binary cache contains only Win64 libraries and `shaderc.exe`. Do not remove this guard to imply Linux support. A Linux Editor port still needs platform-specific SDL3/BGFX targets, native window/display handles, Vulkan/SPIR-V shader compilation, and explicit handling for Win32 filesystem and AppContainer C# services. See [09.108 report](reports/09.108-linux-editor-portability-map.md) and [09.107 probe](reports/09.107-linux-editor-feasibility.md).

## Опциональный 3D BGFX Runtime adapter (Windows x64)

Использует локальные SDL/BGFX/BX файлы в `build/spike-deps`; сеть и автоматическая загрузка зависимостей не используются. Из Developer PowerShell x64:

```powershell
cmake -S . -B build/07.2d-release-clean -DASTRO_BUILD_STACK_SPIKE=ON -DASTRO_BUILD_RENDER3D_BGFX_SMOKE=ON -DASTRO_BUILD_RUNTIME_BGFX_3D=ON -DASTRO_BUILD_GLTF_IMPORTER=ON -DASTRO_BUILD_EDITOR=ON -DBUILD_TESTING=ON
cmake --build build/07.2d-release-clean --config Release --parallel 8
ctest --test-dir build/07.2d-release-clean -C Release --parallel 1 --output-on-failure -R "^runtime\.render3d\.scene_packet\.bgfx\.smoke$"
```

Adapter target: `astro_runtime_bgfx_scene3d`. It borrows the host BGFX program/context; destroy or clear it before `bgfx::shutdown`. Test screenshot is saved under the build tree. This prototype is not a Play-host integration or a portable graphics configuration.

Проект использует C++20, CMake 3.20+ и CTest. Preset windows-debug требует Ninja и предварительно настроенного компилятора. Для MSVC нужен C++ toolchain с Windows SDK и Developer PowerShell x64. Установка инструментов требует отдельного согласования; проект ничего не скачивает.

Для MSVC CMake задаёт статический CRT согласованно для проекта (`/MT` в Release, `/MTd` в Debug), так как optional editor использует предсобранные статические SDL3/bgfx библиотеки. Зависимые библиотеки и targets должны использовать совместимую runtime-конфигурацию.

## Команды Windows 11

Из корня репозитория в подготовленном терминале:

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
& '.\build\windows-debug\engine\runtime\astro_headless.exe'
```

Останавливайтесь при ненулевом коде команды. CTest не собирает приложение: сначала необходима успешная сборка. Лог тестов находится в `build/windows-debug/Testing/Temporary/LastTest.log`.

### Русская локаль MSVC с Ninja

Если компилятор печатает `/showIncludes` по-русски, а Ninja показывает `unscanned` compile rules или не обновляет объекты после изменения заголовков, задайте prefix при конфигурации. Иначе у MSVC/Ninja могут остаться старые `.obj` с прежним layout типов:

```powershell
cmake -S . -B build/windows-debug '-DASTRO_MSVC_SHOWINCLUDES_PREFIX=Примечание: включение файла:'
cmake --build build/windows-debug --clean-first --config Debug
ctest --test-dir build/windows-debug -C Debug --output-on-failure
```

Опция задаёт только строковый prefix `/showIncludes` для dependency scanning; она не меняет пути исходников или компилятор. Используйте текст prefix ровно в том виде, как MSVC печатает его перед путём header. Для уже собранного дерева выполните одноразовую clean rebuild после смены настройки, чтобы все прежние `.obj` получили dependency records.

## Чистая сборка без удаления файлов

Используйте новый каталог; команда ниже останавливается, если он уже существует:

```powershell
if (Test-Path '.\build\acceptance-00.1') { throw 'Choose a new empty build directory' }
cmake -S . -B build/acceptance-00.1 -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/acceptance-00.1
ctest --test-dir build/acceptance-00.1 --output-on-failure --no-tests=error
& '.\build\acceptance-00.1\engine\runtime\astro_headless.exe'
```

Выполняйте команды последовательно, проверяя успешное завершение. Генерация внутри каталога исходников запрещена. Пользовательские presets следует хранить в игнорируемом CMakeUserPresets.json.

## Локальные проверки 00.2

```powershell
pwsh -NoProfile -File scripts/verify.ps1
```

Скрипт требует PowerShell 7+, Git, CMake/CTest, Ninja, настроенный C++20-компилятор и clang-format в PATH. Он каждый раз создаёт новый build/verification/<UTC-время>-<ID>, проверяет форматирование без изменения исходников, запускает тесты PowerShell, конфигурирует чистую Debug-сборку, собирает и запускает CTest. После неудачной конфигурации или сборки зависимые шаги помечаются blocked.

report.json содержит статусы, точные аргументы процессов, пути инструментов и их версии, Git HEAD/status, SHA-256 исходников/скриптов, длительности и stdout/stderr. Логи каждого процесса также сохраняются отдельными файлами. Уникальные время/ID/длительности намеренно отличаются между запусками: воспроизводимы процедура и данные для диагностики, не байты отчёта.

Коды скрипта: 0 — обязательные проверки passed, 1 — failed/error/timeout, 2 — incomplete (есть blocked). Отсутствие clang-format блокирует полную проверку. Отсутствие опционального clang-tidy отмечается skipped; если он найден, включается ASTRO_ENABLE_CLANG_TIDY и анализ выполняется во время компиляции. При провале сборки результат анализа консервативно считается неуспешным; подробности — в логе сборки.

Тайм-аут отдельного процесса по умолчанию 300 секунд, настраивается `-TimeoutSeconds`; при превышении завершается дерево процесса. Вывод читается как UTF-8. Для старых инструментов, выводящих локальную кодовую страницу, читаемость не-ASCII-диагностики не подтверждена. Скрипт не является sandbox и запускает только локально доверенные инструменты/тесты.

Формат C++ задаёт .clang-format, общие настройки редактора — .editorconfig. Анализ .clang-tidy включает clang-analyzer и bugprone. Версии этих инструментов записываются в отчёт, но пока не проверены и не закреплены. Запуск вручную: `cmake --preset windows-debug -DASTRO_ENABLE_CLANG_TIDY=ON`; при отсутствии clang-tidy конфигурация должна завершиться ошибкой.

CI workflow в 00.2 не добавлен: реализован локальный вариант проверки. Для его использования в CI нужны подготовленный toolchain и запуск той же команды. Сетевые установки и внешние CI-запуски не выполнялись.

## Возможности и ограничения

`-DBUILD_TESTING=OFF` исключает регистрацию тестов. Сборка не требует сети после подготовки toolchain. UTF-8 включён для MSVC; пути в командах теста заключены в кавычки. Фактическая сборка в путях с пробелами и Unicode ещё не проверена.

Optional `astro_runtime_animation` (scalar track and timeline playback model) is enabled by `-DASTRO_BUILD_ANIMATION_RUNTIME=ON`; it has no SDL/bgfx/ImGui dependency. `ASTRO_BUILD_PUZZLE_RUNTIME=ON` also builds/links this target to preserve the earlier puzzle target's animation dependency. The editor and test configurations enable it automatically.

`astro_runtime_puzzle_save` is a separate optional adapter with no GUI or graphics dependency. Build it for a game by enabling both `-DASTRO_BUILD_PUZZLE_RUNTIME=ON` and `-DASTRO_BUILD_SAVE_RUNTIME=ON`; `BUILD_TESTING=ON` enables it and its integration test automatically. The Windows Editor's `Play Puzzle` mode requires `-DASTRO_BUILD_PUZZLE_RUNTIME=ON` when tests are disabled; when Editor is also enabled, its SaveStore adapter is linked automatically. Per-project preview settings are stored in `.astro/puzzle-save.settings`; progress slots use the user-writable SDL preference root plus the project's configured relative subdirectory. The rules-only Puzzle module stays independent of the file-backed SaveStore.

The Puzzle runtime target also contains the standalone level-definition/file API (`PuzzleLevelDefinition`, `PuzzleLevelFile`) with no additional library dependency. Editor's **Puzzle Level Authoring** panel is available in the `Play Puzzle` Game View; its project catalog supports listing, opening, duplication, and confirmed ID rename. New IDs refuse collisions. Authored-level Save/Load uses the selected level identity and stores each level's manual slots below its project-specific SDL user-data directory. Format, GUI bounds and limitations are documented in [PUZZLE_LEVELS.md](PUZZLE_LEVELS.md) and [FILE_FORMATS.md](FILE_FORMATS.md#puzzle-level-v1-0618); results: [06.18](reports/06.18-puzzle-level-authoring.md), [06.19](reports/06.19-level-scoped-progress.md), and [06.20](reports/06.20-puzzle-level-catalog.md).

В этой среде CMake/CTest/Ninja и MSVC доступны через Visual Studio 2022 Developer Command Prompt x64. Фактические результаты текущей сборки и CTest приведены в [отчёте 01.5](reports/01.5.md); поддержку macOS/Android/iOS не проверяли.

## Editor Scene View alpha shader tools (07.2r)

When the optional Windows Editor is built with the glTF importer, CMake compiles the project-owned fragment shaders with a locally staged BGFX `shadercRelease.exe`. The build does not download tools. If that executable is missing but the source is already present under `build/spike-deps/bgfx`, run from the repository root in Visual Studio 2022 Developer PowerShell x64:

```powershell
Push-Location .\build\spike-deps\bgfx
& ..\bx\tools\bin\windows\genie.exe --with-tools vs2022
Pop-Location
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe' '.\build\spike-deps\bgfx\.build\projects\vs2022\shaderc.vcxproj' /m /p:Configuration=Release /p:Platform=x64 /v:minimal
cmake -S . -B build/07.2d-release-clean
cmake --build build/07.2d-release-clean --parallel 8
ctest --test-dir build/07.2d-release-clean --output-on-failure
```

`shadercRelease.exe` is produced under `build/spike-deps/bgfx/.build/win64_vs2022/bin/`. This local tool build compiles the already staged BGFX shader compiler and its cached dependencies; the source dependency directory is not edited by AstroEngine, and generated files remain in the ignored build tree. If `build/spike-deps/bgfx` has not been staged, the Editor shader target cannot be built offline; configure emits the required local tool path rather than fetching it.

## Упаковка Windows runtime (этап 05.6)

Из Visual Studio 2022 Developer PowerShell x64, при уже подготовленном локальном `build/spike-deps` с SDL3 и Dear ImGui:

```powershell
cmake -S . -B build/runtime-package -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DASTRO_BUILD_GAME_UI_DEMO=ON -DASTRO_BUILD_WINDOWS_RUNTIME_PACKAGE=ON
cmake --build build/runtime-package --target package --parallel 4
```

Готовый ZIP: `build/runtime-package/AstroEngine-Stage05.6-Windows-x64.zip`. Распакуйте архив и запустите `astro_game_ui_demo.exe` для seeded Puzzle demo или `launch_puzzle_campaign.cmd` для авторской двухуровневой кампании. Launcher ищет executable и данные через `%~dp0`, поэтому его можно запустить из любого текущего рабочего каталога. Данные примера находятся в `game-data/puzzle-campaign`; README и лицензии SDL3/Dear ImGui включены. Editor, build tools и тестовые ресурсы не включаются. Для другой кампании передайте `--project-root` и `--campaign` напрямую executable. Пользовательские слоты хранятся отдельно в SDL per-user data directory. CMake не загружает зависимости.

Чтобы проверить собранный пакет из чистого каталога, сконфигурируйте отдельную Debug-конфигурацию с `-DBUILD_TESTING=ON` и теми же двумя `ASTRO_BUILD_*` флагами, соберите её, затем выполните:

```powershell
ctest --test-dir build/runtime-package-tests -R runtime.windows.package.clean_start --output-on-failure --no-tests=error
```

CTest создаёт ZIP, распаковывает его в новый уникальный подкаталог, проверяет executable, launcher, README, лицензии и все три файла кампании, запускает `astro_game_ui_demo.exe --smoke`, затем запускает executable против bundled campaign и проверяет smoke сохранения/восстановления. Отдельная ручная проверка запускает `launch_puzzle_campaign.cmd --smoke` из другого рабочего каталога. Проектная лицензия не выбрана; наличие upstream license files не задаёт лицензию AstroEngine.

Архив содержит игровой UI прототип, один пример кампании и ручные слоты campaign progress, а не законченную игру. Произвольный проект не экспортируется, autosave, миграции профиля и checkpoint gameplay integration не реализованы. Перед выпуском продукта нужно завершить оставшуюся игровую интеграцию и отдельно оценить лицензионную политику всего приложения. Проверенные содержимое и ограничения: [отчёт 05.10](reports/05.10-self-contained-campaign-package.md).

## Проверка редактора и файловых сцен (02.4)

Из Visual Studio 2022 Developer PowerShell x64:

```powershell
cmake --build build/stack-spike --parallel 4
ctest --test-dir build/stack-spike --output-on-failure
```

Результаты прогона сохранены в `build/02.4-build.log` и `build/02.4-ctest.log`. Каталог сборки должен быть сконфигурирован заранее; для чистой конфигурации выберите новый каталог и следуйте инструкциям выше.

Подэтап 03.1 проверялся теми же командами. Итоговые логи: `build/03.1-build.log`, `build/03.1-ctest.log`; Windows x64/MSVC Debug, CTest 9/9.

Подэтап 03.3 проверен тем же Windows x64/MSVC Debug preset. CTest может отсутствовать в PATH даже в Developer shell; в данной установке используйте `& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe' --test-dir build/stack-spike --output-on-failure`. Логи: `build/03.3-build.log`, `build/03.3-ctest.log`. Editor использует встроенный Windows Imaging Component (WIC), внешняя библиотека не добавляется.

Подэтап 03.4 добавляет `astro_prefabs`, который собирается штатной CMake-конфигурацией без внешних зависимостей. Windows x64/MSVC Debug сборка и полный CTest 13/13 прошли; логи `build/03.4-build.log`, `build/03.4-ctest.log`. Отдельно: `ctest --test-dir build/stack-spike -R '^prefab\.' --output-on-failure`.

## Project C# scripts (04.9)

PowerShell 7 and an already available local SDK pinned by the project are required. Create `.astro/csharp-build.json` as described in [CSHARP_SCRIPTING_API.md](CSHARP_SCRIPTING_API.md), then run from the repository root:

```powershell
pwsh -NoProfile -File tools/csharp/build-project.ps1 `
  -ProjectRoot "C:\path\to\game-project" `
  -DotnetRoot "C:\path\to\dotnet-sdk"
pwsh -NoProfile -File tools/csharp/build-project.ps1 `
  -ProjectRoot "C:\path\to\game-project" `
  -DotnetRoot "C:\path\to\dotnet-sdk" -Check
```

Exit codes: 0 = successful/current, 1 = restore/compiler failure, 2 = invalid configuration/tool path, 3 = stale or missing successful output in check mode. Restore has no package sources. The build does not auto-register an AssetId, execute scripts, or sandbox C#.

## BGFX Vulkan fixed-surface resize patch (07.2ct)

For the staged BGFX revision `eebf5686a8c5f1c77e1af2dad17b5746ba17da8f`, apply the repository patch and rebuild its Release library from the project root:

```powershell
pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1
```

The script modifies only `build/spike-deps/bgfx/src/renderer_vk.cpp`, which is in the ignored local dependency cache. It validates the exact BGFX revision and refuses a dirty checkout before applying the patch. To validate, rebuild `astro_editor` and run `editor.runtime_bgfx_vulkan_game_view.tap.smoke`. Do not run the script against another BGFX revision without reviewing and adapting the patch first. This Vulkan-specific dependency change leaves default D3D11 selection unchanged.

To verify a pinned BGFX patch in a fresh local copy, stage BGFX, BX and BIMG under a new ignored directory in `build/`, check them out at the documented commits, copy/regenerate the matching Visual Studio projects, and pass that BGFX directory to the helper:

```powershell
pwsh -NoProfile -File scripts/build_bgfx_07_2ct.ps1 -BgfxRoot build/07.2cu-bgfx-clean/bgfx
```

The 07.2cu validation reused the Visual Studio project files from the same pinned BGFX checkout because `genie` was not available. A successful clean-copy library build confirms patch applicability and compilation; it does not replace a linked Editor smoke or a run on another Vulkan driver.

For the local repeatability check used in 07.2cv, CTest supports the repeat-until-failure mode without changing project files:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 --repeat until-fail:5 -R "^(editor\.runtime_bgfx_vulkan_game_view\.texture\.smoke|editor\.runtime_bgfx_vulkan_game_view\.tap\.smoke|editor\.runtime_bgfx_vulkan_game_view\.tap\.1280x800\.smoke)$"
```

Repeated passes on one physical GPU indicate same-host stability only. Use a second Vulkan device/driver before describing the patch as portable.

The in-process Vulkan resize stress is an opt-in CTest and requires no additional build option once `ASTRO_BUILD_EDITOR` and `BUILD_TESTING` are enabled:

```powershell
ctest --test-dir build/07.2d-release-clean -C Release --output-on-failure --parallel 1 -R "^editor\.runtime_bgfx_vulkan_game_view\.tap\.resize_stress\.smoke$"
```

It runs two bounded cycles and stores screenshots under the build test directory. This is local regression coverage; it does not replace a second-driver validation.
