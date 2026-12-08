# Codex / AI Integration и безопасность

## Native candidate provenance binding (09.135)

`run-optimization-pair.ps1 -CandidateBuildResultPath <build-result.json>` emits report v3. It embeds the exact UTF-8 build-result bytes and SHA-256, then checks the result against the candidate executable and its post-build provenance: proposal ID/hash, candidate snapshot manifest/tree, provenance and EXE digests. The report verifier rejects mismatched or modified embedded result bytes. Existing report v1/v2 remains readable; self-pairs without a candidate build result stay v2. This is unsigned local traceability, not proof of authorship, producer identity, approval or exact compiler reads. Native programs still run only through the fixed AppContainer + Job supervisor. The 09.135 measured candidate was rejected on performance and not applied. See D416 and [09.135](reports/09.135-native-candidate-provenance-binding.md).

## Native optimization pair sandbox boundary (09.134)

The paired runner now starts only the local .NET metadata-validator supervisor. Each baseline/candidate executable is copied to a temporary input root and launched there under the fixed no-capability AppContainer + Job benchmark contract. The supervisor validates scene metrics and TGA pixel hashes before a create-new export into an empty output directory; the script restricts evidence to `build/` and compares images without invoking either Editor binary a second time. This covers the current Windows fixed benchmark route, not every native candidate execution path, signatures, tamper-proof evidence or all Windows escape classes. The CTest self-pair verifies identical pixels for the current binary only. See D414 and [09.134](reports/09.134-sandboxed-native-benchmark-pairs.md).

## Scene View cold-transition and warm-cache profile (09.93)

The fixed AppContainer/Job benchmark now validates cache counters and cache/asset/geometry/bounds/material/GPU-buffer phase fields. It samples 48 steady-state frames after 24 warm-up frames and also emits one first rendered frame after each benchmark scene transition. The latter is not guaranteed cold because Scene View keeps its cache between scene runs; the 1000-mesh transition sample had 500 reuse and 500 misses. No generic process, path or command authority was added. Three pairs preserved exact image payload hashes; results remain local and unsigned. See D377 and [09.93](reports/09.93-scene-view-cache-profile.md).

## Preparation timing evidence in the fixed Editor benchmark (09.92)

The benchmark now emits bounded p50/p95 values for collection/cache updates, camera setup, sort-key generation and stable sorting, while preserving the original total preparation metric. Per-frame phase totals must match the original within 0.01 ms; the C# AppContainer validator accepts legacy summary metrics for explicit historical baseline comparisons, while the current PowerShell CTest contract requires all new fields. No external paths, processes, commands, or candidate execution were added. Measurements remain local and unsigned. See D376 and [09.92](reports/09.92-scene-view-preparation-profile.md).

## Release Scene View candidate measurement (09.91)

The fixed benchmark supervisor keeps the staged Editor, shaders and fixture in a read/execute-only input root. The Editor may write four bounded TGA captures only beneath the explicit `ASTRO_WORKER_PROFILE_ROOT`; the C# worker validates the output count, TGA dimensions/layout and pixel payload hashes, then removes the unique AppContainer/Job root. This supports exact visual pairing for the draw-index candidate and does not permit arbitrary paths, command arguments, or proposal binaries. Results remain local and unsigned. See D375 and [09.91](reports/09.91-scene-view-draw-index.md).

## Fixed native Editor benchmark containment and review (09.90)

The fixed Windows `--benchmark-3d` path now stages a bounded Editor binary, `.bin` shaders and one fixed glTF fixture into the existing no-capability AppContainer worker. The Editor verifies its own AppContainer token and Job membership, then reports its BGFX renderer. The supervisor caps time/output and checks four fixed 48-frame metrics, cleanup and input hashes. Proposal p90 was built from a hash-bound snapshot and measured only through this fixed route; its `thread_local` scratch change regressed 1000-mesh preparation p50 about 9.4% across three pairs and was not applied. This is not a generic native sandbox, signed benchmark evidence, gameplay behavior proof, or visual candidate acceptance. See D374 and [09.90](reports/09.90-native-editor-benchmark-candidate.md).

## Manifest-bound native candidate build (09.86)

The opt-in builder accepts only an explicit validated snapshot manifest, creates a new ignored Release build tree and writes a result tied to the exact candidate provenance. It never executes the produced binary. CMake FetchContent is disconnected, but no OS network sandbox is applied; configuration/build scripts and the compiler run with the caller's account permissions. Treat the runner as safe for reviewed project snapshots/build files only. A successful fixture integration is not evidence that an actual AI proposal compiles or that native candidate execution is contained. In the 09.86 work session, the connected AstroEngine MCP `list_project_files` and bounded `read_project_files` were invoked successfully; an over-budget multi-file read was rejected. This is direct current-session read-only tool evidence, not proof of the Editor's confirmation/apply transaction or another Codex CLI configuration. See D370 and [09.86](reports/09.86-isolated-native-candidate-build.md).

## Candidate snapshot provenance consumer (09.85)

The build-provenance script accepts the snapshot manifest only through an explicit `-CandidateSnapshotManifest` argument. It rehashes the complete copied tree, validates the proposal envelope/digests and the candidate source, then records exact snapshot/proposal identity. Candidate mode bypasses Git discovery entirely, avoiding accidental attribution to a parent checkout. These SHA-256 checks are unsigned integrity data, not a signature, approval, or sandbox. Fixture tests use a synthetic executable and do not configure/build or launch proposal code. See D369 and [09.85](reports/09.85-snapshot-build-provenance.md).

## Native proposal snapshot builder (09.84)

After the Editor's read-only proposal review, the PowerShell snapshot builder prompts via `ShouldProcess`, then can create a separate source copy under ignored `build/` and replace only the hash-verified target in that copy. This is a local filesystem copy and source transformation; it is not native execution permission. The script is bounded and fail-closed for unsupported paths, stale source, reparse points, excess size/count and copy hash mismatches. Manifest hashes are unsigned. Focused tests passed **4/4** and full Windows Release CTest passed **176/177**, with one conditional mixed-DPI skip and no failures. No build/run is performed and the full checkout has not been materialized by this test. See D368 and [09.84](reports/09.84-native-candidate-snapshot.md).

## AppContainer graphics timeout path (09.83)

The trusted fixed SDL/BGFX probe includes an explicit test-only hang after renderer initialization. The supervisor must terminate the worker Job Object at 10 seconds and remove its temporary root. This is coverage for the existing C# metadata worker containment path, not a general native-code sandbox or authorization to execute AI proposals. See [09.83 report](reports/09.83-appcontainer-graphics-timeout.md) and D367.

## Graphics probe failure-path check (09.82)

The test now requires an exact BGFX pixel-mismatch error for a deliberately incorrect expectation. A generic BGFX/device failure cannot masquerade as proof that the mismatch guard works.

## BGFX sandbox readback (09.81)

The security integration now confirms a deterministic offscreen BGFX D3D11 clear/blit/readback using a fixed test pattern inside the bounded AppContainer worker. This is diagnostic evidence for a trusted probe only; Editor and proposal execution remain disabled in this path.

## AppContainer readback and cleanup assertions (09.80)

Only the fixed trusted graphics probe is staged into the worker input ACL. The test validates a known D3D11 CPU readback and reports whether the supervisor removed its unique temporary root. No AI proposal, user native code, scene, or project asset is loaded; the result does not authorize candidate execution.

## Trusted SDL/BGFX sandbox smoke (09.79)

A fixed build-local probe validates only SDL3 hidden-window and BGFX D3D11 initialization inside the restricted worker. It accepts no scene, asset, script or proposal input. A successful smoke does not authorize loading or executing AI-generated native code; that policy remains unchanged.

## Native execution boundary probe (09.78)

The trusted AppContainer worker created a hardware D3D11 device while its independent file/network denial checks still passed. This does not authorize arbitrary native candidate execution: SDL/BGFX Editor startup and the complete candidate lifecycle in the same security boundary remain unverified. No proposal or user code is launched by this probe.

## Stage 09 — 09.77 native candidate sandbox boundary

The existing AppContainer integration protects the .NET metadata/game-test workers and proves filesystem/network denial for its probe. It does not show that the full SDL/BGFX Editor or a renderer benchmark can run in that restricted token. Do not equate the two paths or execute native proposal code in the ordinary Editor process. See D361 and [09.77](reports/09.77-native-execution-sandbox-assessment.md).

## Stage 09 — 09.76 native proposal creation through MCP

`create_native_optimization_proposal` writes a new `.astro-native-optimization-change` under `AI/Plans` for one current `.cpp/.hpp` file below `engine/runtime` or `engine/scene`, and computes the exact base SHA using the same bounded UTF-8/read-root policy. An optional expected hash rejects stale source observations; duplicates, traversal, other modules, no-op payloads and missing/denied source are rejected. The writer does not change, build or execute source. MCP approval remains prompt-gated. See D360 and [09.76](reports/09.76-mcp-native-proposal-writer.md).

## Stage 09 — 09.75 native proposal Editor preview

AI Change Review показывает hash-проверенную базу и точную replacement-версию native proposal в режиме read-only. Cancel не меняет проект. Никакого native Apply/Build/Run пути пока нет; MCP не создаёт такой proposal. См. D359 и [09.75](reports/09.75-native-proposal-diff-preview.md).

## Stage 09 — 09.74 native proposal read boundary

`readNativeOptimizationProposal` извлекает один proposal из `AI/Plans` и читает только разрешённый исходник под `engine/runtime` или `engine/scene` через project-read policy, включая обычный secret heuristic. Сверка base SHA отклоняет stale proposal; проверенная база возвращается Editor для предпросмотра. Версия 2 дополнительно разрешает точечный фрагмент только для `editor/main.cpp`: полный исходник привязан SHA-256, старый фрагмент обязан встречаться ровно один раз, а Reader показывает только старый/новый фрагменты. Snapshot builder применяет его лишь к копии. Это по-прежнему не apply/build/run interface; созданный в 09.89 кандидат собран, но не запущен и не измерен. См. D358, D373 и [09.89](reports/09.89-editor-native-patch-proposals.md).

## Stage 09 — 09.73 native candidate boundary

Существующий MCP draft surface не создаёт native C++ proposal; его C# proposal нельзя подменять под native optimization provenance. будущий C++ candidate обязан быть hash-bound к базе, просматриваться как полный diff и собираться в отдельном source/build root. Запуск native candidate без отдельного подтверждения и OS sandbox может дать ему права Editor-процесса и потому не включается в автоматический AI pipeline. Pair self-smoke — только wiring/report check. См. D357 и [09.73](reports/09.73-native-candidate-safety-contract.md).

## Stage 09 — 09.72 POSIX receipt test scope

Linux/WSL Release проверяет POSIX-ветвь эксклюзивной записи receipt и review/filesystem integration. Это backend-neutral локальный тестовый профиль, не подтверждение macOS SDK, Apple Clang, GUI/backend, iOS или Android. См. D356 и [09.72](reports/09.72-linux-release-verification.md).

## Stage 09 — 09.71 C# application receipt

После отдельного подтверждения проверенный C# change review оставляет читаемый проектный receipt в `AI/Plans/<proposal-id>.astro-csharp-applied`. Он содержит только относительный путь `Scripts/` и SHA-256 proposal/base/applied bytes; создаётся без перезаписи, после чтения сохранённого source обратно. Это учётная запись для локального аудита, не криптографическое подтверждение пользователя и не доверенный provenance. Квитанция не доказывает влияние на native renderer/Editor benchmark, а отказ её записи после записи исходника оставляет честно сообщённый частичный результат. См. D355 и [09.71](reports/09.71-csharp-application-receipts.md).

## Stage 09 — 09.70 provenance optimization benchmark

On Windows, when PowerShell 7 and Git are available at CMake configure time, each link of `astro_editor` writes an unsigned `.provenance.json` beside the executable. It records the executable hash/size, CMake configuration and compiler, cache/build-rule hashes, Git HEAD/dirty state and a deterministic digest of eligible source inputs. `scripts/run-optimization-pair.ps1` requires this file, checks the executable and build configuration before/after each run, and writes the snapshots into report v2. `scripts/verify-optimization-pair.ps1` accepts historical v1 and checks the v2 snapshot fields and canonical digest. This is local traceability only: it does not prove exact compiler reads, author identity, an AI proposal, or a user's approval/application. See [09.70](reports/09.70-optimization-build-provenance.md), D354 and the [Stage 09 audit](reports/09-stage-completion-audit.md).

## Stage 09 — 09.69 sidecar DLL в sandbox C# тестах

Game Tester принимает sidecar-зависимости только из текущего проверенного C# build handoff: до 16 DLL, каждый файл до 64 MiB, суммарно до 128 MiB. Build manifest pin-ит SHA-256 для DLL из `Scripts/References/`; builder проверяет путь и reparse points. AssetRegistry проверяет хэш в generation, затем supervisor повторно сверяет его до и после staging. Worker принимает лишь уникальные DLL имена и снова проверяет хэши и CLI metadata перед запуском. Пути сценария не могут выбирать сборки. Другие операции AI/Editor и Editor Play не получают произвольную загрузку файлов. Это ограничивает inputs, но не гарантирует безопасность кода внутри управляемых DLL и не является общей ОС sandbox сертификацией. Нативные DLL, packages/NuGet и произвольные runtime assets этим контрактом не поддерживаются. Stage 09 остаётся открытым; см. [09.69](reports/09.69-csharp-game-test-managed-sidecars.md), D353 и [аудит](reports/09-stage-completion-audit.md).

## Stage 09 visual evidence boundary (09.68)

C# gameplay suite cases now expose only the selected entity's finite Transform start/result coordinates, and only when the isolated C# worker reports both AppContainer and Job Object membership. The Editor can preview the coordinates and compare the selected case chart with its existing case baseline. The Windows smoke stages the repository's built-in sample into an isolated temporary project and executes the real worker; it verifies that altered pixels fail while the temporary baseline remains unchanged. This is diagnostic position output, not gameplay rendering, and does not increase sandbox guarantees. The chart projection is transient and not embedded in evidence; existing bounded case summaries/logs and visual comparison metrics keep their established format. Stage 09 remains open. See [09.68](reports/09.68-csharp-case-visual-state.md), [D352](DECISIONS.md#d352), and the [audit](reports/09-stage-completion-audit.md).

## Stage 09 visual evidence boundary (09.67)

Supported case-specific visuals now include Puzzle, Campaign, Save/Load, deterministic Physics2D geometry and Runtime Input action frames. Input visuals are capped at 128 frames by 32 actions and depict only the mapped action states, not gameplay execution. The dedicated Input UI smoke checks Preview/Compare, saved evidence and unchanged temporary baseline bytes. Full Windows Release regression passed 168 with zero failures and one expected mixed-DPI skip. C# gameplay cases still have no Editor visual handoff; other Stage 09 audit blockers remain. See [09.67 report](reports/09.67-runtime-input-case-visual-state.md) and the [audit](reports/09-stage-completion-audit.md).

## Stage 09 visual evidence boundary (09.66)

Puzzle, final Campaign visit, restored Save/Load and deterministic Physics2D cases now provide case-specific preview state. Physics2D supplies only test body positions and box extents; the Editor shows a diagram, not a full scene render. The dedicated UI smoke exercises preview, visual mismatch reporting and immutable temporary baseline bytes. Full Windows Release CTest after 09.66 passed **167/168** with zero failures and one expected same-scale mixed-DPI skip. Input-map and C# gameplay providers still lack renderer-backed state. The local MCP interaction remains an offline/file-list check rather than a live model-to-Editor Apply flow. Stage 09 is not complete; see [09.66 report](reports/09.66-physics2d-case-visual-state.md) and [audit](reports/09-stage-completion-audit.md).

## Stage 09 current visual-evidence boundary (09.62–09.64)

The regression suite associates actual renderer-compatible Puzzle state with Puzzle cases, the final visited board with Campaign cases, and the snapshot restored by the isolated SaveStore with Puzzle Save/Load cases. Preview/Compare and evidence v2 are verified by actual Editor UI mismatch smokes for all three case types. Physics2D, input-map and C# cases have no visual-state handoff. A local MCP `list_project_files` operation responded in the current session, but this was a file-name allowlist response only: no project file contents were read, no plan was generated, and no Editor apply occurred. Stage 09 remains open; see [the audit](reports/09-stage-completion-audit.md) and [09.65 report](reports/09.65-campaign-save-visual-result-recording.md).

## Наборы регрессионных тестов проекта (09.34)

Панель AI Game Tester принимает ID набора, который разрешается только в `Tests/AI/<id>.astro-game-test-suite`. Формат версии 1 — строгий ASCII, не более 16 КиБ и 32 сценариев. Каждая запись указывает только поддерживаемый типизированный provider (`PUZZLE`, `CAMPAIGN`, `PHYSICS`, `INPUT`, `SAVE`) и безопасный ID. Для `SAVE` ID обозначает исходный Puzzle level, который открывается через project reader; сохранение/загрузка выполняются в изолированном временном каталоге ОС. Произвольные пути, команды, callbacks, скрипты и сетевые запросы форматом не задаются. Редактор выполняет сценарии последовательно на отменяемом worker, продолжает после обычных ошибок сценария и останавливается по отмене. Physics работает с копией активной сцены. Исходные уровни, кампании и сцены не меняются. Отчёт содержит итоги и диагностику каждого сценария; экспорт в `.astro/AIReports` выполняется только по отдельной команде. Детерминированный replay отмечается как «не проверялся» для INPUT и SAVE providers, которые не выполняют двойной replay.

```text
ASTRO_GAME_TEST_SUITE 1
ID regression
CASE PUZZLE intro-smoke
CASE CAMPAIGN campaign-smoke
CASE PHYSICS collision-smoke
CASE INPUT movement-smoke
CASE SAVE intro-level
END
```

Сводка копирует строки журналов каждого provider в case report с лимитом 4 КиБ на сценарий и диагностикой об усечении. Она объединяет уже имеющиеся providers, но не запускает C# или другую произвольную логику игры и не подключена к общему Runtime Logger. INPUT проверяет mapping и action edges с доверенным пустым callback; это не gameplay-сценарий. См. [отчёты 09.34](reports/09.34-game-test-regression-suites.md), [09.35](reports/09.35-suite-input-save-providers.md), [09.36](reports/09.36-suite-provider-log-aggregation.md) и решения D318–D320.

Статус: AI-assisted authoring закреплён как ключевая цель AstroEngine. Реализованы ограниченные in-process typed API/review, optional local stdio MCP bridge с read roots и plan drafts, explicit project-read allowlist, Puzzle/campaign/Physics2D/save test providers, worker с отменой и report export. 09.22 добавил backend normalized-input replay через production `InputMapping` и `RuntimeSession`; 09.23 — строгий project-local `.astro-runtime-input-test`; 09.24 — Editor worker/UI для такого action-map сценария; 09.25 — full-window capture; 09.27 — отдельный Game View framebuffer readback; 09.28 — bounded log capture для доверенных host Runtime callbacks. Изображения и захваченные callback logs прикрепляются к evidence только проектному отчёту; автоматической отправки наружу нет. Input map всё ещё не запускает game scripts и не проверяет произвольное gameplay. В 09.17–09.20 реализованы typed plan, dry-run, review, file interchange и явный Editor apply/Undo. 09.33 добавляет только эвристический отказ читать UTF-8-файлы с распространёнными признаками встроенных учётных данных. Это снижает случайную передачу очевидных ключей, но не является полным поиском секретов. In-process guards не являются OS sandbox. Project-local Codex MCP config создан и распознан CLI с обязательным подтверждением каждого вызова; локальный handshake прошёл, но живой вызов инструмента из текущей desktop-сессии не проверен. OS capability enforcement, общий Editor/runtime log collector, gameplay-backed test orchestration и automatic per-scenario visual checks не завершены. Модельная генерация и применение оптимизаций, а также Stage 08 prerequisites для templates тоже остаются открытыми. Adapter остаётся доверенным кодом, не security boundary для сети или исполнения. Подробности и ограничения — в [аудите Stage 09](reports/09-stage-completion-audit.md), [09.39 report](reports/09.39-codex-mcp-stdio-bridge.md), [отчёте 09.33](reports/09.33-codex-embedded-secret-screen.md) и предыдущих отчётах соответствующих срезов.

В 09.41 local MCP bridge может создать инертный C# proposal, связанный SHA-256 с конкретным существующим `Scripts/*.cs`. Это даёт Codex транспорт к уже имеющемуся Editor preview/confirm workflow, но не делает Semantic C# validation, build или execution. Для этого инструмента каталог `Scripts` должен быть явно добавлен в startup grants; чтение этого кода может передать его модели. См. [MCP bridge guide](CODEX_MCP_BRIDGE.md) и [D325](DECISIONS.md#d325-codex-can-create-only-hash-bound-inert-csharp-proposals-stage-0941).

В 09.37 отдельный Windows metadata-only worker получил явную временную user-profile environment вместо путей/имени пользователя из процесса Editor; integration probe проверяет перенаправление стандартных переменных и сохранение AppContainer file/network denial. Windows может подменить `LOCALAPPDATA`, `TEMP` и `TMP` на значения AppContainer. Это не подключает Codex transport, не запускает проектные C# scripts и не подтверждает полную безопасность враждебных PE. См. [отчёт 09.37](reports/09.37-worker-profile-isolation.md) и D321.

## Граница интеграции

AI Editor API доступен локально через типизированные команды. Для Codex предусматривается отдельный адаптер. AI — один из главных авторских workflows продукта; при этом подключение AI adapter/provider не требуется для запуска игры или редактора. Это не снижает приоритет AI-разработки, а отделяет её от runtime-зависимостей и конкретного поставщика.

AI не изменяет внутреннее состояние сцен в обход команд. Общие контракты команд, транзакций и ограничений обратимости определены как требования в [ARCHITECTURE.md](ARCHITECTURE.md).

### Реализованный локальный фасад (09.1)

`astro::core::AIEditorApi` получает ссылку на зарегистрированный `CommandRegistry`, сообщает версию фасада (1.0), возвращает детерминированный каталог схем и предоставляет typed `validate`/`execute`. Выполнение делегируется исходному registry: применяются его валидаторы, аудит и история транзакций. Каталог перечисляет только установленные при запуске команды; это не обещание полного набора операций движка. Текущие Scene-команды и поля описаны в [COMMAND_API.md](COMMAND_API.md).

После 04.14 каталог Scene-команд содержит `entity.set_property`, `entity.set_sprite_renderer` и `script_behavior.add`, `script_behavior.set_enabled`, `script_behavior.remove`. Поэтому AI caller может авторить C# binding теми же undoable commands, что и Inspector. Командный Scene-слой проверяет структуру ссылки, но не текущий project build; Editor runtime consent capture проверяет полный script set и свежие build hashes перед любым Play load.

Это библиотечный API внутри процесса редактора. У него нет сетевого или JSON протокола, динамического разбора payload, отдельной модели разрешений или подтверждения пользователя. In-process callers должны считаться доверенным кодом; API нельзя выставлять наружу как защищённый endpoint.

### Codex project context и описательный план (09.2)

При `ASTRO_BUILD_AI_EDITOR_API=ON` собирается отдельная библиотека `astro_ai_editor`; тестовая конфигурация также собирает её, когда `BUILD_TESTING=ON`. Runtime/editor без тестов не включает adapter по умолчанию. `astro::ai::CodexProjectAdapter` получает `AIEditorApi` и может:

- вернуть копию переданной ему активной загруженной Scene: ID/имя сцены, сущности с ID/именем/родителем, Transform и список известных типов компонентов с ID и schema version;
- вернуть вместе с этим только фактически зарегистрированные схемы команд;
- проверить описательный план версии 1: ограничение размера summary и числа шагов, уникальные step ID, непустые намерения, зарегистрированные command ID и актуальные версии схем.

Снимок детерминированно сортируется по Entity ID и типам/ID компонентов. Источник — объект Scene в памяти; adapter не открывает каталог проекта и не обходит файловую систему. План не содержит типизированных payload и не может быть выполнен через этот adapter. Natural-language model/Codex transport отсутствует. Ошибки содержат причину для caller. Эти ограничения намеренны: построение diff, согласие пользователя, динамический transport и выполнение относятся к следующим подэтапам.

#### Ограниченная политика Codex review (09.6 slice)

`CodexCommandPolicy` использует default-deny allowlist для операций, у которых есть конкретный typed preview и подтверждение в Editor: `camera3d.add`, `camera3d.set_active`, `camera3d.set_lens`, `entity.create_primitive`, `entity.reparent`, `entity.set_primitive_renderer`, `entity.set_property`, `entity.set_sprite_renderer`, `entity.set_transform`. `readContext()` показывает только эти схемы. `validatePlan()` отдельно отклоняет зарегистрированные, но не разрешённые команды, включая `entity.delete_subtree` и `script_behavior.add`, с `PermissionDenied`; новые команды автоматически не становятся доступными Codex review.

#### PrimitiveRenderer через Codex plan (09.40)

Typed payload `.astro-codex-plan` для `entity.set_primitive_renderer` содержит существующий EntityId, примитив только из `Cube`, `Plane`, `Sphere`, `Cylinder` и логическое `visible`. Парсер/сериализатор версии 1 сохраняет прежний формат и отвергает некорректные значения. Editor показывает дифф формы/видимости; до отдельного Apply authoring Scene не меняется. Применение повторно использует существующую команду и одну Undo/Redo транзакцию. Проверены round-trip, недопустимый enum, dry-run, Apply, Undo/Redo и UI smoke. Это разрешение только на форму/видимость уже существующего PrimitiveRenderer, не на создание/удаление сущностей или изменение материалов.

Это защита от случайного использования неподтверждённой команды внутри доверенного процесса, а не OS sandbox или граница безопасности: review model и Editor работают в одном процессе. Узкий local stdio MCP bridge описан отдельно в 09.39; он не добавляет общей capability-модели или изолированного исполнения и не применяет Scene-планы. В текущем checkout есть проектный локальный конфиг с `prompt` approval; сервер запускается Codex только при вызове инструмента, а чтение файлов может передавать их содержимое поставщику модели. Расширять allowlist следует только вместе с typed diff, повторной проверкой stale preview, прямым подтверждением и regression-тестом.

### Read-only typed property preview (09.3a)

`previewSetProperty(scene, commandSchemaVersion, payload)` поддерживает только `entity.set_property`. Он требует, чтобы эта версия команды была зарегистрирована как transactional, считывает старое значение из переданной Scene, валидирует новое значение её Property schema и возвращает typed `before`/`after`, identity и флаг `changesValue`. При невалидном entity/property/value или устаревшей версии возвращается ошибка. Никакие данные не записываются.

### Editor approval и применение (09.3b–09.3g)

В панели **AI Change Review** Editor показывает имя выбранной сущности, предложение и typed diff до/после. Пользователь может отменить preview или нажать **Confirm and apply**. Подтверждение доступно только при открытом проекте. Перед исполнением review model проверяет совпадение project/scene identities и Scene ID, заново вычисляет preview на текущем состоянии и отказывает, если before/after устарели или значение больше не изменяется. После этого она вызывает существующую transactional-команду `entity.set_property` через `AIEditorApi`; команда сохраняет обычные валидацию, аудит и Undo/Redo. Успешное применение помечает сцену как изменённую.

В 09.3c тот же flow расширен на изменение видимости существующего `SpriteRenderer` через `entity.set_sprite_renderer`. Предложение сохраняет AssetId; до подтверждения повторно сверяются component ID, AssetId и исходное значение visibility. UI не создаёт компонент и не подбирает новый ресурс. Undo/Redo остаются ответственностью исходной транзакционной команды.

В 09.3d панель позволяет подготовить создание встроенного 3D-примитива через уже существующую transactional-команду `entity.create_primitive`: пользователь задаёт имя, форму (Cube/Plane/Sphere/Cylinder), видимость и выбирает, будет ли выбранная сущность родителем. Preview показывает ожидаемый следующий Entity ID и параметры, не меняя Scene. До подтверждения review повторно проверяет project/scene identity, Scene ID, ожидаемый ID и все параметры; затем выполняется обычная команда, возвращается созданный Entity ID, а undo/redo и сохранение используют существующий путь движка. Создание геометрии не записывает пользовательские asset-файлы.

В 09.3e добавлен узкий review для создания `Camera3D` на выбранной сущности. Preview только проверяет зарегистрированную версию транзакционной команды `camera3d.add`, валидирует целевую сущность и формирует предложение; Scene не меняется. Подтверждение повторно сверяет корень проекта, путь сцены, Scene ID и существование цели, затем вызывает ту же команду через `AIEditorApi`. Добавленная перспективная камера по умолчанию неактивна, чтобы не менять Game View неожиданно. Unit-тесты проверяют устаревшую цель/проект, Undo/Redo и Cancel, а оконный smoke сохраняет и повторно загружает сцену. См. [отчёт 09.3e](reports/09.3e-camera-addition-review.md).

В 09.3f review расширен только на параметры объектива уже существующей Camera3D через `camera3d.set_lens`: вертикальный FOV, near и far. Preview сохраняет Component ID, исходные/новые значения и active-флаг. Перед применением сравнивается весь snapshot, чтобы не перезаписать внешнее изменение или заменённый компонент; вызов остаётся за транзакционной командой, которая сохраняет ID и active-флаг. Если камера активна, UI явно предупреждает, что новый объектив изменит Game View; переключать active camera этот срез не умеет. Unit-тест покрывает no-op, устаревшие значения, Undo/Redo и отмену; окно редактора сохраняет активную камеру и проверяет новые параметры после повторной загрузки. См. [отчёт 09.3f](reports/09.3f-camera-lens-review.md).

В 09.3g review разделяет два намеренных действия над активным выбором: «активировать выбранную Camera3D» и «очистить активную камеру». Read-only preview показывает текущую камеру и целевую (или «нет активной»), включая предупреждение о последствиях для Game View. Подтверждение повторно сверяет project/scene identity, Scene ID, предыдущую Entity/Component identity и целевую Camera3D Component ID, затем делегирует исполнение `camera3d.set_active`. Stale и no-op preview отклоняются; транзакция сохраняет Undo/Redo, а оконные smokes подтверждают переключение/очистку и повторную загрузку сцены. Очищается активная камера редактируемой сцены: Play Mode использует runtime-копию и не теряет свою камеру. См. [отчёт 09.3g](reports/09.3g-camera-selection-review.md).

#### 09.3h–09.3j — Transform в AI Change Review

В 09.3h AI review Transform был отложен: Transform задавался прямым `Scene::setTransform`, а отдельной typed-транзакции не было. В 09.3i добавлена команда `entity.set_transform` v1; `entity.set_property` по-прежнему отвечает только за имя.

Команда принимает весь Transform как локальные `position`, `rotationDegrees`, `scale`, проверяет его через существующую Scene-валидацию, сохраняет Component ID и делегирует изменение/Undo/Redo транзакции. В 09.3j панель AI Change Review редактирует девять чисел и показывает local before/after. Для Camera3D дополнительно вычисляет world position, target и up на копии Scene. Preview записывает Scene/Entity/Component IDs, исходный Transform и цепочку родителей с их Transform IDs, локальными значениями и связями. Подтверждение отклоняется, если целевой Transform, parent link или любой ancestor изменился; иначе вызывает `entity.set_transform`. Нулевые масштабы не запрещены новой бизнес-логикой; если вычисление мировой позы невозможно, UI сообщает об этом, не подменяя локальные значения. См. [09.3h assessment](reports/09.3h-transform-contract-assessment.md), [09.3i](reports/09.3i-transform-command.md) и [09.3j](reports/09.3j-transform-review.md).

Это ограниченный review для имени, видимости существующего SpriteRenderer, создания встроенного примитива, Camera3D, локального Transform и смены родителя, а не универсальный UI для всех typed payload. Отмена удаляет pending preview. Review model живёт в доверенном процессе редактора и не является OS/security boundary. JSON/IPC, модель permissions и allowlist, sandbox, checkpoints, общий rollback и тестирование произвольных команд остаются будущей работой.

#### 09.3k — изменение родителя сущности

Панель предлагает выбрать корень или допустимого родителя и до подтверждения показывает before/after, размер поддерева и производную мировую позу Camera3D, если она есть. Команда `entity.reparent` v1 меняет только ссылку родителя: локальные Transform и связи потомков сохраняются, мировая поза следует новой иерархии. Adapter snapshot охватывает исходную цепочку, целевую цепочку и каждую сущность перемещаемого поддерева; подтверждение пересоздаёт preview и отвергает любое расхождение, no-op и циклы. Применение делегируется транзакции с Undo/Redo. Режима сохранения мировой позы нет. Это конкретная операция AI Change Review внутри Editor, не общий механизм разрешений и не security boundary. См. [09.3k report](reports/09.3k-entity-reparent-review.md).

### Подтверждаемое предложение одного C# файла (09.26)

`ASTRO_CSHARP_CHANGE 1` (`.astro-csharp-change`) предназначен для передачи одного предлагаемого изменения существующего исходника. Читатель принимает только безопасный ID и строит путь `AI/Plans/<id>.astro-csharp-change`; проект не обходит файловую систему. Формат содержит относительный путь внутри `Scripts`, ожидаемый lowercase SHA-256 исходного UTF-8 текста и точное число байтов замены. Общий файл ограничен 256 KiB, замена — 240 KiB; NUL и некорректный UTF-8 отклоняются. Абсолютные пути, traversal, пути вне Scripts и расширения, кроме `.cs`, запрещены.

Editor загружает предложение, открывает указанный существующий скрипт и сравнивает его hash до показа предпросмотра. Две области показывают полный текущий и предлагаемый исходник; никакая запись на этапе preview не производится. Отдельная кнопка подтверждения повторно открывает проектный файл и сравнивает полный исходный текст/hash; при расхождении предложение отклоняется. Запись проходит через bounded atomic-save путь C# workspace. Если тот же файл открыт в редакторе и содержит несохранённый пользовательский текст, кнопка подтверждения блокируется. После успешной записи открытый чистый файл перезагружается.

Предложение не является C# parser/compiler, не проверяет семантический diff, не собирает и не запускает код, не применяется к C++ или нескольким файлам, и не создаётся автоматически Codex моделью. Его формат — только локальный interchange для будущего вызывающего adapter. SHA-256 предотвращает тихое применение к другому base-тексту, но не удостоверяет автора и не создаёт границу безопасности; in-process Editor и filesystem остаются под правами пользователя. Перед Play нужен отдельный осознанный шаг, сборка и доступные проверки.

## Возможности по мере развития

- Чтение дерева проекта и анализ сцен.
- Создание и изменение объектов, материалов, UI, графов логики и шаблонов игр.
- Предложение изменений, тестирование и составление отчётов.
- Изменение C# исходников — только с понятным файловым diff; запуск/сборка обновлённого кода проходит разрешения, явное подтверждение для рискованных действий и тесты.

Эти возможности вводятся по мере готовности необходимых подсистем, в явно назначенных подэтапах. Изменения шаблонов подчиняются требованиям [GAME_TEMPLATES.md](GAME_TEMPLATES.md).

## Пайплайн операции

Запрос → план → проверка схемы и разрешений → dry-run/diff → подтверждение для рискованных операций → транзакция → тесты → отчёт.

Применимость dry-run и обратимость конкретной команды должны быть документированы. Наличие этапа транзакции не означает, что любое runtime-действие можно отменить. Контрольные точки и откат AI-изменений следуют P09 из [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md).

## Ограничения доступа и выполнения

AI не получает неограниченного доступа к файловой системе, секретам и сети. Требуются:

- Список разрешённых директорий.
- Sandbox для сборок и тестов.
- Журнал действий.
- Контроль затрат и времени.
- Возможность остановки долгих операций.

Конкретный локальный транспорт, механизм разрешений, изоляция процессов, политика доступа к секретам и сети, лимиты и механизм остановки пока не выбраны. Локальность API сама по себе не подтверждает изоляцию. Эффективность ограничений должна быть проверена при реализации.

#### Эвристический фильтр встроенных учётных данных (09.33)

После проверки UTF-8 и до возврата содержимого `readCodexProjectFiles` отклоняет файл, если обнаруживает маркер PEM private key, распространённое присваивание `api_key`, `access_token`, `client_secret`, `password`/`passwd`/`pwd` с неплейсхолдерным значением или некоторые известные префиксы токенов. Содержимое отклонённого файла не включается в результат и не копируется в диагностическое сообщение. Подход намеренно fail-closed для совпавшего файла. Это узкая эвристика с возможными ложными срабатываниями и пропусками: неизвестные форматы, разбиение секрета, кодирование и обычные текстовые варианты могут пройти. Она не заменяет secret scanner, OS ACL/sandbox, явное согласие или проверку человеком. См. [09.33 report](reports/09.33-codex-embedded-secret-screen.md) и [D317](DECISIONS.md#d317-codex-project-read-screening-is-a-limited-secret-heuristic-stage-0933).

## AI Game Tester

Требуются детерминированные сценарии ввода и проверки коллизий, прохождения уровней, поведения транспорта и save/load; сбор логов и скриншотов, поиск регрессий.

Не обещать, что AI гарантирует отсутствие ошибок. Отчёты должны указывать выполненные сценарии, результаты и ограничения проверки.

### Реализованные deterministic runtime test runners (09.4 prototype)

Необязательная библиотека `astro_ai_game_tester` принимает типизированный сценарий Puzzle: authored level, ограниченный список соседних swaps и ожидаемые результаты ходов/итогового счёта. Каждый запуск повторяется на новом экземпляре игры; отчёт содержит результат каждого шага, диагностические строки, итоговый счёт и FNV-1a state fingerprint. Лимит — 4096 действий; ID сценария ограничен безопасным ASCII набором. Runner не принимает скрипты, команды оболочки, пути или произвольные callbacks и не меняет файлы проекта.

Пример доверенного C++ caller-а, который проверяет один авторский уровень:

```cpp
#include <filesystem>
#include <iostream>
#include <utility>

int runPuzzleSmoke(const std::filesystem::path& projectRoot)
{
auto level = astro::runtime::PuzzleLevelFile::read(projectRoot, "level-001");
if (!level)
{
    std::cerr << level.error().message << '\n';
    return 1;
}

astro::ai::PuzzleGameTestScenario scenario;
scenario.id = "level-001-smoke";
scenario.level = std::move(level).value();
scenario.actions.push_back({{2, 3}, {3, 3}, true, std::nullopt}); // this fixture must define an accepted swap here
auto result = astro::ai::runPuzzleGameTest(scenario);
if (!result)
{
    std::cerr << result.error().message << '\n';
    return 1;
}
if (!result.value().passed)
{
    for (const auto& line : result.value().log) std::cerr << line << '\n';
    return 1;
}
return 0;
}
```

Это обычная C++ integration point; текущий Editor/Codex transport сам этот пример не вызывает.

#### Файловый сценарий и CLI

Для запуска из сборки предусмотрен optional executable `astro_ai_test_runner`. Он читает только сценарий `Tests/AI/<id>.astro-puzzle-test` и уровень `Puzzle/Levels/<id>.astro-puzzle-level` внутри указанного проекта. ID — от 1 до 64 ASCII букв, цифр, `-` и `_`; оба пути проверяются на нахождение под корнем проекта после canonical path resolution. Файл сценария ограничен 64 KiB, количество ходов — 4096. Формат версии 1 принимает только ASCII directives без комментариев:

```text
ASTRO_PUZZLE_TEST 1
LEVEL intro
MOVE 0 0 1 0 ACCEPTED any SCORE any
FINAL_SCORE any
FINAL_FINGERPRINT any
END
```

`MOVE` задаёт две соседние координаты и проверки `ACCEPTED true|false|any` и `SCORE <unsigned integer>|any`. `FINAL_SCORE` обязателен; `FINAL_FINGERPRINT` необязателен. Директивы хода должны идти до итоговых assertions. Неизвестные/повторные директивы, лишние поля, невалидные координаты, другая версия и данные после `END` отклоняются. Канонический writer формирует тот же формат из typed scenario.

В корне репозитория Windows x64, из Developer PowerShell, отдельную CLI-сборку без тестов можно получить так:

```powershell
cmake -S . -B build/ai-test-runner -G Ninja -DASTRO_BUILD_PUZZLE_RUNTIME=ON -DASTRO_BUILD_AI_TESTER_CLI=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/ai-test-runner --config Release --target astro_ai_test_runner
.\build\ai-test-runner\engine\ai\astro_ai_test_runner.exe --project .\samples\ПазлКампания --scenario smoke-intro
```

CLI печатает итоговый результат, score/fingerprint и диагностику каждого шага. Exit code: `0` — сценарий пройден, `1` — проверяемое ожидание не совпало, `2` — неверные аргументы, загрузка или выполнение завершились ошибкой. Пути проекта поддерживают Unicode в Windows `wmain`; ID намеренно ASCII. Команда не подключается к Codex/Editor автоматически и не исполняет скрипты.

Если Editor собран с optional `astro_ai_game_tester` и Puzzle runtime, меню **View → AI Game Tester** открывает панель сценариев проекта. Puzzle сценарий читает `Tests/AI/<id>.astro-puzzle-test` и связанный уровень в `Puzzle/Levels`, запускает повторяемый runner и показывает результат, ходы, score, replay и журнал. Отдельная секция кампаний читает `Tests/AI/<id>.astro-puzzle-campaign-test`, campaign и levels из проекта, повторяет весь authored flow и показывает visits, `END`, replay и журнал. Формат кампании версии 1 ограничен 64 KiB и допускает только ASCII ID, `MOVE`, финальные assertions и `NEXT <level>|END`; project loader проверяет canonical containment, стартовый level, membership и согласованность переходов с последовательностью visits. Обе проверки работают на новых runtime экземплярах и не меняют authored campaign/levels.

Когда доступен optional `astro_ai_save_tester`, секция **Puzzle Save/Load** принимает ID существующего уровня, загружает его из открытого проекта и запускает выборочный snapshot round-trip в уникальном временном каталоге ОС. Она показывает результат и совпадение fingerprints; путь пользовательского save-файла этим UI не выбирается и не затрагивается. Editor smoke создаёт все fixtures только в disposable temp project и сверяет отчёты Puzzle, campaign и save.

Editor UI покрывает Puzzle moves, authored Puzzle campaigns, Physics2D и Puzzle SaveStore round-trip. Physics2D запускается как временная ручная проверка либо через project-bound version-1 `.astro-physics-test` reader. 09.25 добавил действие захвата всего окна Editor, а 09.27 — отдельный захват BGFX Game View framebuffer; обе фотографии могут быть вложены в project-local AI report по явному действию сохранения. Golden-image сравнения и общий Runtime log capture не подключены.

Дополнительно `runPhysicsGameTest` принимает authored Scene, explicit body/collider bindings, gravity и bounded fixed-step count. Он запускает реальный `PhysicsWorld2D` на копии сцены, проверяет ожидаемую последовательность collision Enter/Stay/Exit и конечные позиции, повторяет весь прогон и выдаёт события/fingerprint. Ограничения — 32 body и 120 fixed steps на scenario; исходная Scene не меняется.

Панель Game Tester также позволяет выбрать в активной Scene два разных объекта с Transform и задать временную пару Static/Dynamic box collider, гравитацию, fixed steps/delta, ожидаемую последовательность collision events и, при необходимости, конечную позицию Dynamic тела с tolerance. Она вызывает тот же `runPhysicsGameTest`, показывает фактические события/позиции/replay, а симуляция выполняется на копии Scene. Ручная форма ограничена двумя телами и default velocity; для сохраняемых сценариев есть отдельный reader версии 1. В UI нет редактора файла, но сценарий может задавать до 32 тел, trigger/velocity по каждому телу и assertions.

Для повторяемой Physics2D-проверки создайте `Tests/AI/<id>.astro-physics-test` и нажмите **Run saved Physics2D scenario**. Version-1 parser ограничивает файл 64 KiB, ID безопасным ASCII, 32 телами, 120 шагами и 4096 ожидаемыми событиями; разрешаются только active-scene entities с Transform, а сохранённый `SceneId` должен совпасть с открытой Scene. Body/Collider, expected events и position assertions валидируются до запуска. Сериализатор формирует канонический текст для такого файла.

```text
ASTRO_PHYSICS_TEST 1
SCENE 451
GRAVITY 0 -10
FIXED_STEPS 3
FIXED_DELTA 0.1
BODY 1 STATIC 0 0 0 2 0.5 0 1
BODY 2 DYNAMIC 0 0 1 0.5 0.5 0 1
EVENT 1 ENTER 1 2 0
EVENT 2 STAY 1 2 0
POSITION 2 0 1 0.001
END
```

`SCENE` должен содержать ID проекта-сцены с открытой Scene (примерное значение выше — только для структуры). Для `BODY`: EntityId, `STATIC|DYNAMIC`, velocity X/Y, gravity scale, box half-extents X/Y, trigger flag и enabled flag. Static body не может иметь скорость. Events должны ссылаться на назначенные тела и существующий fixed step; positions — на уникальные body IDs. Файл читает только fixed `Tests/AI` путь после canonical containment check. Reader не создаёт и не изменяет project files; simulation выполняется на Scene copy.

`astro_ai_save_tester` проверяет Puzzle SaveStore round-trip с реальным selective snapshot adapter. Он создаёт уникальный каталог исключительно под системным temp, сохраняет slot туда, меняет только runtime copy игры, восстанавливает данные и автоматически удаляет ровно созданный каталог. API не принимает пользовательский путь, project root или номер пользовательского save slot. Runner требует доступной optional Puzzle+Save runtime.

`runPuzzleCampaignGameTest` запускает авторскую Puzzle-кампанию через существующий `PuzzleCampaignSession`, дважды с чистого старта. Typed scenario задаёт ограниченную последовательность посещений уровня, действий, ожидаемых score/fingerprints и следующего уровня либо `END`. Runner проверяет реальный переход по score threshold/`DEFAULT`, загрузку следующего authored level и завершение на `END`; он не пишет проектные файлы. Лимит — 256 посещений кампании и 4096 действий суммарно. `PuzzleCampaignTestScenarioFile` добавляет version-1 reader/writer в project-relative `Tests/AI` и `runPuzzleCampaignTestScenarioFromProject`, используемый Editor UI. Это не общий сценарный orchestration для других жанров и не подключено к CLI.

Формат файла кампании:

```text
ASTRO_PUZZLE_CAMPAIGN_TEST 1
CAMPAIGN campaign-id
VISIT intro
MOVE 1 0 1 1 ACCEPTED true SCORE 180
FINAL_SCORE 180
FINAL_FINGERPRINT any
NEXT finale
VISIT finale
MOVE 1 0 1 1 ACCEPTED true SCORE 180
FINAL_SCORE 180
NEXT END
END
```

`FINAL_SCORE` обязателен для каждой visit; fingerprint необязателен. `NEXT` должен совпасть со следующей visit, либо `END` может завершить только последнюю. Неизвестные/повторные/неупорядоченные directives, небезопасные ID, версия и размер вне лимита, ссылки на level не из кампании, неправильная начальная visit и несогласованные переходы отклоняются до игрового replay.

Эти test-provider API не запускают произвольный C# или другую игровую логику. Puzzle campaign provider проверяет только authored Puzzle Campaign flow; transport/weapon systems и другие gameplay modules не покрыты. Providers не собирают общий engine log и не управляют общим Runtime/Game frame loop. Editor может отдельно приложить full-window TGA capture; runner не создаёт этот capture автоматически. Report-producing runners принимают опциональный `std::stop_token` и возвращают `ErrorCode::Cancelled` при запросе на безопасных границах между actions/steps/повторами. Editor управляет одним worker, показывает кнопку Cancel и применяет отчёт на UI thread; отдельный smoke подтверждает сам путь кнопки и collection результата. Уже начатый filesystem/engine вызов не прерывается принудительно. Отчёты проверяют correctness/regression только перечисленных backend-neutral систем. Fingerprint — regression label, не криптографическая подпись и не гарантия совпадения между разными компиляторами/версиями STL.

Сейчас providers отдельно покрывают Puzzle moves, authored Puzzle campaign traversal, bounded Physics2D collision/fixed-step и Puzzle SaveStore round-trip. Editor управляет одним активным provider job, опрашивает его результат вне worker и может запросить отмену. 09.25 добавил ручной full-window screenshot attachment; 09.27 — отдельное BGFX Game View framebuffer attachment. Пока нет общей gameplay orchestration, transport simulation, визуальных golden assertions или Runtime engine-log collector. Это тестовый harness, а не автономный AI агент. Fingerprint — регрессионная метка, не криптографическая подпись и не обещание совпадения между разными компиляторами/версиями STL.

Предложения оптимизации проверяются на изменения поведения и визуальные отличия. Исходные пользовательские ресурсы сохраняются при генерации оптимизированных копий.

### Проверка evidence оптимизационных предложений (09.5 slice)

Необязательная `astro_ai_optimization_review` принимает baseline/candidate measurements по frame time, памяти, загрузке и размеру сборки, порог допустимого визуального отличия, а также behavior fingerprints. Предложение проходит только при сравнении хотя бы одной метрики, улучшении без регресса других сравнимых метрик, наличии fingerprint без изменения и наличии визуальных измерений в заданном допуске. Валидатор возвращает объяснение и никогда не применяет оптимизацию.

Вызвавшая сторона обязана измерить одну и ту же фиксированную сцену и собирать метрики сопоставимым способом. Универсальный profiler, сбор GPU/OS метрик, принятие визуальных golden baselines, AI proposal generation и копирование/генерация ресурсов сюда не входят. Автоматический каталог или генерация игровых шаблонов блокируются отсутствием готовых Stage 08 prerequisites; см. [GAME_TEMPLATES.md](GAME_TEMPLATES.md).

Будущая работа AI с C# исходниками не означает доверенное или автоматически безопасное исполнение сгенерированного кода. Проектные скрипты должны рассматриваться как обычный код с правами процесса до появления отдельно проверенной изоляции.

### Разрешение на запуск C# в Play Mode (04.11, политика)

Перед будущей загрузкой скриптов Play Mode Editor должен собрать все enabled `ScriptBehavior` текущей Scene, разрешить каждую привязку и подтвердить актуальные build hashes. До загрузки CLR/assembly пользовательский диалог показывает точный набор: project и Scene, AssetId, source path, managed type, build fingerprint и идентификатор/хеш output generation. Подтверждение действует только на этот набор и одну Play-сессию; Stop или повторный Play требует нового согласия. Смена project/Scene, состава скриптов, manifest, source, assembly или runtimeconfig hash до загрузки инвалидирует его. После прямого подтверждения Editor повторно разрешает весь набор и сравнивает его с показанным snapshot непосредственно перед host load; любое расхождение прекращает запуск. Missing/stale/invalid binding и отмена блокируют весь script-set до lifecycle callbacks; ошибки не допускают частичного вызова компонентов. Hot reload в этом контракте отсутствует: изменения на диске относятся к следующему Play.

Согласие не сохраняется как повторно используемое доверие в project manifest, scene или user settings. Codex, AI Editor API, CLI, build success и тестовый отчёт не могут самостоятельно его выдать. AI может запросить Play-проверку, после чего ожидать прямого действия пользователя в Editor. Editor gate реализован в 04.12; 04.13 подключает его к Play: перед каждой уникальной host-загрузкой runtime повторно сверяет точный snapshot, затем запускает lifecycle enabled ScriptBehavior. Это UX/accidental-execution policy, не security sandbox: загруженный C# получает права текущего процесса, включая доступные ОС API/файлы/сеть. Низкоуровневая C++ функция `CSharpScriptHost::loadScriptAsset` сама не содержит permission gate и предназначена для доверенного использования и тестов.

## Будущая проверка реализации

При реализации соответствующих подэтапов проверить пайплайн команд, отклонение недопустимых схем и неразрешённых действий, подтверждение рискованных операций, ограничения директорий/секретов/сети, изоляцию сборок и тестов, аудит, лимиты и остановку. Проверить запуск игры и редактора без AI-интеграции и повторяемость детерминированных сценариев тестера.

Зависимости: Typed Command API, схемы, модель проекта/сцены, транзакции, диагностика и тестовая инфраструктура. Конкретные SDK, модели, протоколы и версии не выбраны. Исполняемых тестов и подтверждений безопасности пока нет.

### C# worker security boundary prototype (04.19)

The standalone Windows metadata-validator currently has no AI or Editor caller. Any later caller must preserve its bounded protocol and AppContainer policy; an AI request cannot grant capabilities, widen project paths, or bypass consent. Integration and project-root path validation are not implemented. The metadata reader is not certified for hostile PE, and the existing C# runtime host is still in-process/trusted-code-only. See [D084](DECISIONS.md#d084--windows-c-metadata-validator-worker-prototype-0419) and [04.19 report](reports/04.19-csharp-metadata-validator-worker.md).

### Game Tester evidence export (09.14)

After a supported test completes, **Save latest report to project** is enabled only while the report's captured root matches the open project. An explicit action creates `<project>/.astro/AIReports/report-<timestamp>-<sequence>/report.astro-ai-report`; previous reports and authored Assets/Scenes are not replaced. Evidence format v1 remains in use for ordinary reports. A regression suite with per-case Puzzle visual results uses format v2 and adds the scenario ID, comparison result, pixel counts, maximum channel delta, and diagnostic. Both are capped at 1 MiB, validate UTF-8, escape control characters, and finalize through a temporary file plus rename. They record only replay data actually produced; Save/Load does not claim that a deterministic replay ran. The full format contract is in [FILE_FORMATS.md](FILE_FORMATS.md#game-test-evidence-v1-and-v2-0958).

Canonical containment is checked before creating `.astro` descendants; an existing `.astro` symlink outside the project is rejected before `AIReports` is created. The threat model assumes no hostile concurrent process with write access to the project. Integration tests exercise all report types, Unicode, escaping, malformed UTF-8, size/version rejection, unique paths, and preservation of an authored sentinel. `parseGameTestEvidence` parses bounded v1/v2 envelopes into ordered decoded fields without dropping duplicate or unknown keys; `readGameTestEvidence` reads only a regular report file at the expected generated path beneath the canonical project's `.astro/AIReports`, with the same 1 MiB limit. Neither API reconstructs typed provider reports or migrates schemas. A concurrent same-size rewrite is not detected, and the filesystem threat model does not cover a hostile process with write access to the project. The symlink branch could not run on this Windows host because creating a symlink requires a privilege not available to the test process. Editor smoke invokes the same export handler and checks the resulting file; it does not claim pointer-click coverage. Reports do not include screenshots or a general Runtime log bundle, and are not cryptographic attestations.

### Explicit Editor screenshot attachment (09.25)

In **View → AI Game Tester**, finish a supported test, choose **Capture editor screenshot**, then choose **Save latest report to project**. The first action asks BGFX to capture the complete Editor window to a generated path in the OS temp directory; visible hierarchy, inspector, diagnostics and other panels may be included. The Editor waits for a stable capture file, reads at most 64 MiB, and removes only that generated file. The report writer accepts only an uncompressed 24/32-bit true-color TGA up to 8192×8192 with exact payload length; the image becomes `editor-window.tga` beside the report in a new `.astro/AIReports/report-*` directory. Existing reports and authored files are not replaced. This is a whole-window attachment, not an isolated Game View image or visual baseline; it does not send anything over a network. Integration checks format/bounds and authored-file preservation; the Editor evidence smoke exercises actual BGFX capture and report packaging. See [09.25 report](reports/09.25-editor-screenshot-evidence.md) and [Decision D309](DECISIONS.md#d309-editor-game-test-screenshots-are-explicit-bounded-report-attachments-stage-0925).

### Explicit Game View framebuffer attachment (09.27)

In **View → AI Game Tester**, finish a supported test, choose **Capture Game View screenshot**, then choose **Save latest report to project**. The capture blits the rendered BGFX Game View framebuffer to a bounded readback texture; the Editor checks the asynchronous completion frame, converts BGRA8 to a top-left-origin uncompressed TGA, and stores the bytes in memory until report save. The report writer validates dimensions, encoding, and exact payload length before placing it as `game-view.tga` next to the report. The output cap is 64 MiB and the source framebuffer is limited to 8192×8192. The 09.25 full-window action remains available separately as `editor-window.tga`. The smoke runs the actual Game View readback and verifies the report reference and attachment; integration tests cover row orientation and malformed input. It does not run extra gameplay, compare golden pixels, or collect general engine logs. No network transfer occurs. See [09.27 report](reports/09.27-game-view-capture.md) and [Decision D311](DECISIONS.md#d311--game-view-capture-is-a-bounded-explicit-report-attachment-stage-0927).

After the capture, enter a safe baseline ID and choose **Compare Game View to baseline**. The Editor reads only the existing `Tests/AI/VisualBaselines/<id>.tga`, checks canonical containment and image bounds, compares normalized TGA pixel channels, and reports the differing-pixel count, maximum channel delta, mean absolute channel delta, excluded-pixel count and every mask rectangle. Default tolerance is 8 per channel and at most 0.5% differing pixels; both controls are adjustable. Under **Dynamic regions to ignore**, add up to 16 top-left pixel-coordinate rectangles for deliberately changing regions; invalid or out-of-image rectangles fail validation, and all pixels cannot be masked. The lower-level API accepts up to 64 rectangles. Masked pixels are excluded from the comparison denominator. Rectangles are session-local and must be entered again after restarting the Editor. Dimensions must match. A failed comparison marks the latest test evidence failed and appends its metrics to the report log. The source baseline is read-only and is never regenerated by normal Editor use. This remains an explicit still-image assertion after capture: it does not automatically capture or compare a frame for each scenario. See [09.31 report](reports/09.31-game-view-dynamic-masks.md), [09.30 report](reports/09.30-game-view-visual-baseline.md), and [D315](DECISIONS.md#d315-dynamic-game-view-regions-are-explicitly-excluded-from-pixel-comparison-stage-0931).

### Bounded Runtime test callback log capture (09.28)

The optional `runRuntimeFrameTestWithLogger` API preserves `runRuntimeFrameTest` and accepts a distinct trusted host callback `(Scene&, fixedDelta, Logger&)`. A per-run logger uses the selected severity threshold and copies messages into `RuntimeFrameTestReport.log`, which the existing `serializeGameTestEvidence(RuntimeFrameTestReport)` emits as report log lines. Capture is capped at 1,024 entries, 64 KiB across entries and 4 KiB per message; overflow adds a visible warning instead of silently growing memory. Tests verify a real callback's Russian UTF-8 message, threshold filtering and both count/byte overflow paths. The project-local `.astro-runtime-input-test` reader still cannot specify callbacks; Editor's action-map scenario does not execute game logic or collect its logs. This is not a process-wide logger tap or OS sandbox. See [09.28 report](reports/09.28-runtime-test-log-capture.md) and [D312](DECISIONS.md#d312--runtime-test-logs-are-bounded-and-host-supplied-stage-0928).

### Bounded action transition trace (09.29)

Runtime input-map reports now append actual production `InputMapping` states for non-idle actions: `pressed`, `held`, and `released`, with frame index and normalized value. The same lines are shown in the existing Editor report panel and serialized by the existing evidence writer. Capture shares explicit bounds of 1,024 entries, 64 KiB aggregate and 4 KiB per entry; excess lines produce a truncation warning. This trace proves only action-map transitions. Project scenarios still do not execute gameplay callbacks or collect gameplay logs. See [09.29 report](reports/09.29-runtime-input-event-trace.md) and [D313](DECISIONS.md#d313-runtime-input-event-trace-is-action-map-evidence-stage-0929).

### Codex plan file review in the Editor (09.20)

In **View → AI Change Review**, enter a project-relative `.astro-codex-plan` path (default `AI/Plans/plan.astro-codex-plan`) and choose **Preview plan file**. The project must already contain the `AI/Plans` directory and the plan file. The reader receives only that root and path, accepts one regular UTF-8 file up to 256 KiB, and rejects traversal, symlink escape, common secret/generated paths and ungranted directories. The parser accepts version 1 only, with at most 256 typed allowlisted steps and bounded strings/numbers. Dry-run validates the command allowlist and current Scene without changing it.

Review the summary, each step and the displayed Scene diff. **Confirm and apply plan** is the only UI action that mutates the Scene; all steps enter one Undo/Redo transaction. **Cancel plan review** discards the preview. Changing the Scene or project after preview causes the bound review model to reject confirmation. This is a local interchange path for a plan prepared elsewhere: no model calls, Codex transport, automatic file creation, external network, OS sandbox, or complete secret scanning are provided. Ordinary text in an allowed plan may still contain secrets; do not treat project path grants as permission to disclose data externally.

Minimal example (entity ID must exist in the active Scene):

```text
ASTRO_CODEX_PLAN 1
SUMMARY "Rename the player"
STEP "rename-player" "entity.set_property" 1 "Set the player name" 2 "name" string "Hero"
END
```

### Profile-based optimization focus (09.21)

The Release `--benchmark-3d` already runs fixed mesh-grid scenes and records 48 measured frames per scene after warm-up, including mesh preparation/submission p50/p95, complete app-frame timing, process memory, draw counts and executable size where available. The optional optimization-review library now derives a diagnostic focus from the measured preparation/submission p95 values and prints the evidence plus a next measurement for each scenario. This is a deterministic heuristic, not model-generated advice, and it does not change code, materials or user assets.

To validate a candidate optimization, capture baseline and candidate measurements under the same scene/backend/Release conditions, then submit the measurements, both bounded TGA captures, an explicit visual threshold and behavior fingerprints to `reviewOptimizationEvidence`. Baseline and candidate now also need matching non-empty scene/environment fingerprints and equal non-zero sample counts; missing or mismatched contexts fail closed. The review compares actual image pixels (including declared dynamic masks), rejects performance regressions across comparable metrics, image differences above the threshold and behavior fingerprint changes. The old scalar visual-difference field is informational and cannot make a review pass. Context fingerprints and numeric values are still supplied by the caller, so they are not authenticated measurements. The API does not automate paired baseline/candidate execution, generate candidates or apply a proposal. See [D316](DECISIONS.md#d316-optimization-review-requires-actual-baseline-and-candidate-images-stage-0932) and [D322](DECISIONS.md#d322-require-matching-contexts-for-optimization-measurement-pairs-stage-0938).

### Paired Release benchmark evidence capture (09.42–09.43)

On Windows, `scripts/run-optimization-pair.ps1` runs two explicitly named AstroEngine executables from Release CMake build directories, in sequence, with the fixed `--benchmark-3d` workload. It requires the same renderer, target sizes, four mesh-grid counts (1/100/500/1000) and 48 samples each. A new UTF-8 JSON file records executable SHA-256 values, measured p50/p95 data, scene/environment fingerprints and deltas. The default destination is `AI/OptimizationReports`; use `-OutputDirectory build/...` for local checks. The output is harness-generated but unsigned and not tamper-proof; executable hashes identify the binaries, not their source provenance.

When `ASTRO_EDITOR_BENCHMARK_CAPTURE_DIR` is explicitly set, the benchmark also captures each fixed scene as TGA during an unmeasured warm-up frame. Output must be a new empty directory inside repository `build/` or `AI/`. The pair harness validates each bounded TGA and calls the existing C++ visual comparator for corresponding captures, recording dimensions, hashes, per-channel tolerance 8 and differing/compared pixel counts. If one executable predates capture support, the report marks the visual evidence partial; it never substitutes the candidate capture for a missing baseline.

The pair harness remains a review-evidence collector, not an apply or auto-acceptance tool: it always sets `automaticAcceptance=false`, does not capture gameplay behavior, and leaves differences for a human-selected tolerance/review. The Editor binary itself refuses comparison paths outside the repository `build/` and `AI/` roots. A child `astro_editor.exe` runs with the current user's OS permissions and is limited to 180 seconds; only run builds you trust. CTest uses the same Release binary on both sides as a control, validating capture/comparison and path rejection, not an optimization win. The initial full-window captures had 34 and 42 differing pixels with identical executable hashes. Capture now reads only the Scene View framebuffer; the latest same-binary control compared all four scenes at 617×376 and reported zero differing pixels. This confirms repeatability on the tested Windows/D3D11 host, not visual equivalence across different builds or gameplay correctness. See [D326](DECISIONS.md#d326-paired-optimization-capture-records-measurements-but-never-self-accepts-stage-0942), [D327](DECISIONS.md#d327-fixed-optimization-benchmark-captures-are-bounded-visual-evidence-stage-0943), and [report 09.43](reports/09.43-benchmark-visual-pair.md).

### Optimization report integrity check (09.48)

Each pair report now has a sibling `.json.sha256` sidecar written with create-new semantics. Run `pwsh -NoProfile -File scripts/verify-optimization-pair.ps1 -ReportPath <report.json>` to verify the exact report bytes, the strict fixed-scene/sample/render-contract fields, and hashes/dimensions of any referenced TGA captures. The pair integration smoke also alters a copy of the report and requires the verifier to reject it against the original digest. This detects accidental or uncoordinated edits when the digest is preserved; the sidecar is unsigned and can be recomputed with a modified report, so it does not authenticate the producer, executable source, or benchmark measurements. `automaticAcceptance` remains false and gameplay behavior remains `NOT_CAPTURED`. See D332 and [09.48 report](reports/09.48-optimization-report-integrity.md).

### Deterministic Runtime input replay (09.22)

`runRuntimeInputTest` uses a host-configured `InputMapping` and a trusted fixed-step callback with the actual disposable `RuntimeSession` Scene copy. It replays up to 4096 fixed-step frames and 16384 finite normalized physical-control samples; each frame must produce exactly one simulation step. The runner records action states, timing, fixed-step count and simulation time. Action bindings stay host-owned; scenario data cannot add bindings, invoke scripts, touch files or access the network. The integration test checks pressed/held/released edges, runtime-only Scene mutation, invalid controls and cancellation. This is a backend API slice, not Editor Play/Game View input automation or a project-file scenario format.

### Authored Runtime input-map scenarios (09.23)

The strict `.astro-runtime-input-test` v1 reader/writer accepts only ASCII directives, safe scenario IDs, finite normalized values, at most 64 KiB, 4096 frames, 256 samples and 256 expectations per frame, and 16384 total samples/expectations. Project reading is fixed to `Tests/AI/<id>.astro-runtime-input-test` after canonical containment validation. Bindings use the same production `InputMapping::bind` validation; scenarios can set backend-neutral physical controls and assert action value/down/pressed/released plus fixed-step/time totals. They cannot provide a callback, scripts, file path or network operation. Example:

```text
ASTRO_RUNTIME_INPUT_TEST 1
ID movement-smoke
FIXED_DELTA 0.016666666666666666
BIND "move.forward" KEY 26 0 1 0
FRAME
SET KEY 26 0 1
EXPECT "move.forward" 1 1 1 0 0.00001
END_FRAME
FRAME
SET KEY 26 0 0 0
EXPECT "move.forward" 0 0 0 1 0.00001
END_FRAME
EXPECT_RUN 2 0.033333333333333333 0.000000001
END
```

This verifies the project's input mapping and fixed-step action contract. It does not execute game behavior; a runtime/gameplay test still needs a trusted host callback or a supported genre-specific runner.

When `astro_ai_runtime_tester` is built, the Editor's **View → AI Game Tester** includes **Runtime Input Map Test**. Enter the scenario ID; the Editor loads the fixed `Tests/AI` path, creates the declared validated `InputMapping`, captures the active Scene, and runs an async cancellable job through `RuntimeSession`. The panel reports frame/step totals and action assertions; **Save latest report to project** uses the existing bounded `.astro/AIReports` writer. It runs no project scripts and does not claim gameplay coverage.
### Optional Codex MCP stdio bridge (09.39)

`tools/csharp/codex-mcp` is an opt-in local MCP server using only .NET 10 BCL. At startup, its command line fixes one project root and an explicit set of existing allowed roots. MCP tools can list a bounded text-file tree, read a bounded set of caller-selected UTF-8 files within those roots, and create a new `.astro-codex-plan` under `AI/Plans` without overwriting existing files. The bridge does not execute commands, scripts, builds, or Scene mutations and does not access a network. The Editor's existing plan reader/dry-run/diff/Apply confirmation remains authoritative.

The reader rejects traversal, path streams, reparse points, common generated/secret paths, binary files and common credential patterns. Content screening is heuristic, not a complete secret scanner. The process has the current user's OS privileges; this is not a sandbox and does not eliminate hostile concurrent filesystem races. When an AI client invokes file reads, returned project content enters that client's context and may be transmitted to its model provider. MCP tool calls require client-side approval policy; this checkout's ignored project config uses prompt mode and its CLI discovery has been checked. Live listing and a bounded UTF-8 README read succeeded in sessions 09.86 and 09.95. This verifies read-only tool routing only; no model-generated plan or live Editor confirmation/Apply was exercised. Build/use steps and exact limits are in [CODEX_MCP_BRIDGE.md](CODEX_MCP_BRIDGE.md); implementation and test evidence are in [09.39 report](reports/09.39-codex-mcp-stdio-bridge.md) and [09.95 report](reports/09.95-live-mcp-read-check.md).

### Windows-only isolated C# gameplay scenarios and bounded logs (09.45–09.46)

The project regression suite can now include a C# case that invokes the Editor's configured isolated worker. Create `Tests/AI/<id>.astro-csharp-game-test` with this strict ASCII format:

```text
ASTRO_CSHARP_GAME_TEST 1
ID movement
SCRIPT 1001
ENTITY 42
STEPS 3
EXPECT_POSITION 4.3 2 3 0.001
END
```

`SCRIPT` must be a nonzero AssetId registered in the current project build, `ENTITY` must exist in the active Scene and have that enabled ScriptBehavior attached, `STEPS` is 1–10,000, and expected coordinates must be finite with a tolerance in `(0,1000]`. Add `CASE CSHARP movement` to a `.astro-game-test-suite`. In Windows C#-enabled Editor builds the suite requires a fresh build manifest, stages a Scene copy into an OS temporary directory, invokes the existing .NET supervisor and AppContainer child, and compares the resulting Transform to the authored expectation. A missing/stale build or unavailable worker becomes an explicit failed case; it is not silently skipped. Cancellation terminates the supervisor Job Object. The case is reported as `REPLAY_NOT_CHECKED` because only one execution is currently compared.

The integration test drives the actual Editor executor with the sample assembly and verifies the expected Transform, UTF-8 C# Console output, cancellation and unchanged project Scene/script/assembly. The supervisor drains child stdout concurrently and captures at most 3 KiB, which is merged into the existing 4 KiB per-case diagnostic bound. The route accepts only AssetRegistry-resolved build inputs: it does not accept a path in scenario text, stage sidecar assemblies, or turn the separate in-process Editor Play path into a sandbox. The worker is currently Windows x64 only and AppContainer is not a general sandbox certification. Automatic screenshot/baseline checks per case and broader gameplay orchestration remain open. Logs originate in project code and can contain sensitive text; evidence stays local unless the user explicitly exports it. See [D328](DECISIONS.md#d328-run-c-gameplay-smoke-only-in-a-bounded-appcontainer-child-stage-0944), [D329](DECISIONS.md#d329-connect-project-authored-c-scenarios-to-the-editor-game-tester-stage-0945), [D330](DECISIONS.md#d330-capture-bounded-c-console-output-in-sandbox-test-evidence-stage-0946), [09.45 report](reports/09.45-csharp-game-tester.md), and [09.46 report](reports/09.46-csharp-game-test-logs.md).

### Automatic post-suite Game View comparison (09.47)

In **View → AI Game Tester**, enable **Compare Game View automatically after suite**, enter a baseline ID, and run a project regression suite. After the suite returns, the Editor captures one frame from its current BGFX Game View framebuffer and compares it with the existing `Tests/AI/VisualBaselines/<id>.tga`. The visual comparison is folded into the suite pass/fail and evidence log; missing or invalid baselines, failed readback, or out-of-tolerance pixels fail the suite assertion. The baseline is read-only. This is one post-suite view check, not an automatic screenshot for each scenario: current providers execute on isolated copies and do not publish their rendered state to the Editor. For dependable comparisons, keep the same project, renderer, viewport dimensions, and stable scene state; dynamic masks and tolerances use the existing session controls. Smoke coverage creates a same-frame baseline only in its temporary project and exercises the automatic completion path. See [D331](DECISIONS.md#d331-automatic-visual-assertion-is-post-suite-and-explicit-stage-0947) and the [09.47 report](reports/09.47-automatic-suite-visual-check.md).

### Distinct executable identity in optimization review (09.49)

`reviewOptimizationEvidence` now also requires baseline and candidate executable SHA-256 fields. It validates 64 hexadecimal characters and refuses missing, malformed, or identical hashes. This catches accidental self-pairs at the review API boundary. Hashes are still supplied by the caller and are not linked to the measurements, captures or JSON report, so this is not executable attestation or a security boundary. The paired harness remains separate; review still needs explicit image and behavior evidence and never applies code.
### MCP-created Scene plan handoff (09.52)

The offline stdio bridge integration now feeds its actual newly written `.astro-codex-plan` into a native harness for the Editor's one-file project read policy, strict plan parser and existing typed dry-run. The test verifies an isolated preview and cancel, and deliberately does not Apply. This connects bridge output to Editor review without invoking a model or transferring project content externally. Live desktop read-only MCP listing and bounded reading were later verified in 09.86, but this test and session evidence still do not cover the Editor's end-to-end GUI confirmation/apply flow. See [09.52 report](reports/09.52-mcp-plan-handoff.md).
### Confirmed MCP plan history coverage (09.53)

The local bridge integration now continues from a read-only preview into a fresh explicit confirmation on a test-owned Scene, then checks the single transaction through Undo and Redo. This proves the existing Editor review model integrates with shared history for the bridge's actual plan file. It remains an offline native test; MCP itself has no apply tool and no model call is made. See [09.53 report](reports/09.53-mcp-plan-confirm-undo.md).
### Per-case visual assertion status (09.54)

Project regression providers currently expose assertions and domain diagnostics but no common renderable case state. The one post-suite Game View capture remains a view-level check and cannot be reported as a screenshot of each provider's tested state. Any extension must hand an owned case render request to the Editor frame thread, compare it with that case's existing baseline, and fail closed on missing/stale capture. See [09.54 assessment](reports/09.54-per-case-visual-assertion-assessment.md).
### Puzzle case visual-state transport (09.55)

A passing or failed Puzzle provider report now carries its final deterministic `PuzzleSnapshot`; the corresponding `GameTestSuiteCaseReport` retains it in memory under that exact case. Existing level validation bounds the board to 4,096 cells. Persisted evidence continues to contain fingerprints and diagnostics, not the snapshot. No screenshot is captured or compared by this slice. See [09.55 report](reports/09.55-puzzle-case-visual-state.md).

### Live MCP draft and Editor preview (09.102)

The current desktop session created a new inert Scene-plan draft through the local MCP tool, then the Windows Editor parsed and displayed its dry-run in a separate Editor-created test project. The plan was copied byte-for-byte because Editor review reads only from the active project's `AI/Plans`; the draft was not reviewed in the same project that the MCP tool targets. The preview showed one cube-creation step and was cancelled without Apply. This demonstrates live draft creation and Editor preview, not model generation, same-project handoff, or end-to-end approval/application. See [09.102 report](reports/09.102-live-mcp-editor-preview.md).

### Direct MCP draft to Editor preview in one project (09.103)

A local stdio bridge process was started with an isolated Editor-created project's root; the MCP `create_change_plan` tool wrote a new inert draft into that project's `AI/Plans`, and the Editor previewed that exact file and showed its single-entity diff. Cancel left the Scene unchanged. No Codex configuration was broadened or edited. This verifies same-project local handoff and dry-run only; no application model call or Apply occurred. See [09.103 report](reports/09.103-live-same-project-mcp-editor-preview.md).

### Active project identity in Codex review (09.104)

AI Change Review now displays the active project's full UTF-8 filesystem path above its project-relative plan path, so reviewers can verify which project's `AI/Plans` is being read before previewing. The preview remains read-only until the existing explicit confirmation action. This is context display, not a permission grant or approval. See D387 and [09.104 report](reports/09.104-active-project-context-in-codex-review.md).
### Accurate per-case visual labels (09.105)

Physics2D comparison controls use a Physics2D label rather than the Puzzle-board label. All provider-specific previews disclose that their diagrams are diagnostic and not full gameplay frames. This clarifies the scope of existing case visual comparisons; it does not add arbitrary runtime scene capture or change evidence format. See D388 and [09.105 report](reports/09.105-game-tester-visual-labels.md).
### Live same-project plan confirmation and history (09.106)

The local bridge created a Scene-plan draft in an isolated project's own `AI/Plans`; the Editor read that exact file, showed its typed diff, and required the existing explicit confirmation before applying the entity creation. Manual Undo/Redo changed only the test Scene; the final Undo restored the empty state and the Editor exited without saving. The plan was a deterministic validation fixture, not an external model response. This verifies the live local handoff and approval UI, not model-provider provenance, network policy or a production-project Apply. See D389 and [09.106 report](reports/09.106-live-mcp-editor-confirm-undo.md).
