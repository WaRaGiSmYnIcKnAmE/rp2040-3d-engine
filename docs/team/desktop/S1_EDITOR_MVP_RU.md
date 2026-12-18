# Desktop S1 — MVP редактора сцен и сквозной демонстрационный проект

Статус: **утверждённое направление и предлагаемые критерии реализации**; не готовые схема данных, API, GUI или прошивка.
Основание: [Desktop S0](S0_REPORT_RU.md), [архитектура платформы v0.2](../../ARCHITECTURE_V02_RU.md), решения владельца проекта на S1. Ветка desktop, S1. Все численные ограничения, source schema, runtime semantics и wire format, кроме уже утверждённых целей, подлежат совместному review Firmware/Integration.

## 1. Что утверждено

- Desktop-приложение на **Qt 6/C++**, Windows и macOS. GUI только на хосте. CMake, общий переносимый renderer/runtime и CLI; не писать второй движок в GUI.
- Первая демонстрационная сцена — плоскость с несколькими геометрическими примитивами: часть статичная, часть движется, часть реагирует на действия игрока. Она должна пройти через реальный компилятор проекта и формат картриджа, а не быть зашита в firmware или нарисована в Qt.
- **30 FPS на целевом микроконтроллере** для согласованной сцены как проверяемая проектная цель. 30 FPS не объявлять достигнутыми до физического замера. Базовое разрешение 320×240, RGB565.
- Сначала согласованные shared contracts, минимальный host toolchain и общий runtime, затем Qt GUI. Не ждать огромного редактора для bring-up и не начинать массовый GUI до согласования wire contract.

## 2. Объём MVP Editor

R3 Editor — редактор **размещения и поведения** low-poly объектов. На первом этапе не Blender, не IDE для произвольных игровых скриптов, не графический движок на Qt.

### 2.1 Функциональные границы

| Функция | MVP и наблюдаемый результат |
|---|---|
| Project | New / Open / Save / Save As; относительные пути, версия исходной схемы, один проект с 1+ сценами и выбранной entry scene. Сохранение не портит исходник при ошибке. |
| Scene | Создать/удалить/дублировать объект, уникальный стабильный ID; список объектов, selection, названия, список типов примитивов. Простой flat scene graph/root level; hierarchy reparenting и сложные parent transforms только после однозначного runtime contract. |
| Primitives | Plane, Cube и Pyramid/Tetrahedron (название/геометрия утвердить). Примитивы — детерминированно генерируемые host-меши из треугольников, общие reusable resources, без отдельной логики генерации в firmware. Сферу/цилиндр можно добавить позже. |
| Transform | Translation XYZ, rotation (единицы/порядок в UI документированы), scale XYZ; числовой Inspector прежде gizmo. Выбранный объект отображается в viewport. Ошибочные NaN/Inf, degenerate scale, выход из согласованного диапазона — диагностика/reject, не UB. |
| Material | Flat color, target palette/цвет RGB565; преобразование цвета и rounding едины с shared contract. Uniform material на первых mesh faces; не обещаем сиюминутно UV, texture atlas, lighting/PBR, alpha/depth transparency. |
| Motion | Встроенный декларативный компонент translation PingPong **или** Spin (минимально согласованный вариант). Редактируем enabled, amplitude/endpoints/axis, duration/speed, phase/start; проверять доступный диапазон. Не Qt animation: компонент исполняется общим runtime по фиксированным simulation ticks. |
| Interaction | Встроенный компонент OnInteract → ToggleMotion и/или ToggleColor с целевым object ID и ограниченным range. Политика выбора цели (дистанция/направление, tie-breaking, button edge) — joint spec. Не произвольный скрипт. |
| Camera / Spawn | Editor orbit/free view не меняет gameplay camera. В сцене задаётся PlayerSpawn/camera initial pose; play mode начинает из сохранённой точки, базовое движение и look yaw/pitch, единый InputAction state. Простая плоскость/box collision после согласования FW; не требовать полноценной физики для D0. |
| Preview | Target Preview: общий host runtime, 320×240 RGB565, nearest-neighbor fit, без подмены на иной GPU pipeline. Play/Stop, reset state; Play снапшот исходного проекта или последняя успешная сборка (stale явно видим), Stop возвращает исходную сцену, не сохраняет runtime state. |
| Validation/build | Reuse `r3build` одной библиотеки/CLI, ошибки с source path/ID/полем, warnings отличаются от fatal; target profile, размеры/лицензированные лимиты, кнопка export + verify посредством `r3inspect`, никаких второго writer/importer в GUI. |
| Undo and recovery | Undo/redo минимум для add/delete/duplicate, Transform/material/components; сохранение явно отмечает modified state, ошибки доступны пользователю. Асинхронный build с progress/cancel и coherent immutable snapshot; не оставлять валидный частично записанный пакет. |

### 2.2 Рабочий экран

Один рабочий экран Qt Widgets, нативная кроссплатформенная оболочка с приспосабливаемыми dock-панелями.

- Слева — **Scene objects** с кнопками Create Plane/Cube/Pyramid, Duplicate/Delete; список, выбор.
- Центр — **Scene viewport / Target Preview**, выбор режима Editor view или Play, кнопки Play/Stop/Reset.
- Справа — **Inspector**: Name, Transform, Material, Motion, Interaction, Camera/spawn, в зависимости от выбранного объекта.
- Снизу — **Build / Validation** (ошибки, предупреждения, статус, output path, imported assets, оценка ресурсов). Build action и отдельное Export verified cartridge.

Только необходимые названия и controls. Не делать набор фиктивных кнопок, визуально точную копию существующего proprietary editor, graph editor, terrain sculpting, advanced gizmos или asset marketplace. Графический viewport реализуется как image нашего renderer (позже возможно вспомогательное ускоренное окно, с явной пометкой, не являющееся Target Preview).

## 3. Source model и межотдельный контракт

Source project versioned JSON (согласование формата), независимо от wire format R3C. Host layer может выделять память и использовать std/Qt model API; общий decoder/runtime не включает QWidget, vendor headers и host-only dependencies.

```text
PrimitivePlayground/
  project.r3proj
  scenes/playground.r3scene.json
  assets/...
  build/playground.r3c
  build/report.json
```

- Manifest: source schema version, stable game ID, name/version, target profile, scene list/entry scene ID.
- Scene: stable scene ID, objects (stable node IDs), type/component references, Transform, Material, Motion/Interaction if enabled, spawn.
- Host-side source primitives могут иметь type/parameters. Compiler преобразует их в обычный common IR Mesh + Material + Instance. Firmware не зависит от строкового значения `Cube` и не генерирует cube/table в runtime.
- Source transform хранит числовые authored units (согласовать); UI может отображать градусы. Canonical compiler IR / wire quantization, координатная система, scale sign, rotation representation, winding, UV origin и цвета фиксируются совместно. Не сереализовать C++ struct/layout напрямую, не копировать Qt objects в cartridge. Поскольку импорт glTF позже, учитываем RH +Y up, но runtime convention ещё не утверждаем.
- References по IDs, не по pointers, индексам UI-строк или абсолютным путям. Compilation deterministic stable order; same source + assets + toolchain + profile produce identical byte output. Source editor source IDs сохраняются при rename/reorder.
- Версии source/R3C/runtime не смешивать. Unknown required feature/runtime version — ясная ошибка. Экспорт зависит от `target_profile` и его capability limits; это согласованные лимиты, не выдуманные значения исходя только из объёма NOR.
- Все компоненты Motion и Interaction описаны декларативно с согласованным набором действий. Могут быть в отдельных ресурсах или внутри IR; это задача `shared/` и Integration, а не односторонний выбор Desktop.
- Golden fixture — source project, canonical IR/deterministic image, documented initial camera/spawn/tick config, input trace, expected sampled state (position, enabled/color), RGB565 frame for known camera. Версия fixture меняется только вместе с review shared contract. Если разные optimized backends имеют ожидаемые отличие чисел/пикселей, заранее фиксировать tolerances и reference implementation; не обсуждать post hoc как "всё нормально".

### Обязательные договорённости перед реализацией

| Контракт | Владелец и вопрос |
|---|---|
| R3C wire | Integration (FW+Desktop review): точные offsets, widths, endian, CRC/alignment, versioning, required flags, size/ref/reject rules. |
| Scene/geometry | FW + Integration (+Desktop test fixtures): orientation, world units, winding, transform range/rounding, primitive mesh basis, material representation, runtime IDs. |
| Deterministic gameplay | FW + Integration: sim tick, input actions, interpolation/step policy, interaction target and priority, toggle semantics, restart/load behavior. |
| Host target API | Firmware: buildable CMake target общей библиотеки, loader/validator and runtime init/tick/present/diagnostics, framebuffer format/stride/orientation, lifecycle/state ownership. Desktop владеет UI and host integration. |
| Target profile/validation | FW + QA + HW: actual capacity, SRAM/triangles/resources, per-blob max, framebuffer, measured/experimental caps. Desktop валидирует и сообщает, не постулирует hardware throughput. |
| Programmer transport | Firmware/Integration: USB protocol, valid mark/verify/recovery; Desktop client once contract approved. |

## 4. Первый целевой проект: Primitive Playground (рабочее название)

Оригинальная небольшая сцена. Не зашивать её отдельным native-mode demo непосредственно в MCU. Игровая логика должна храниться в данных, исполняться общим runtime и воспроизводиться в редакторском Play.

| Объект | Роль/проверяемое поведение |
|---|---|
| Floor | Плоскость (две треугольные грани), статична. |
| Static marker | Куб с flat color, без движения; помогает видеть winding/ориентацию камеры. |
| Moving marker | Куб или пирамида; перемещение между двумя точками (PingPong) либо вращение по фиксированным шагам (Spin). |
| Interactive marker | Отдельный примитив, реагирует на Interact: переключает цвет и/или разрешает движение другого согласованного объекта. |
| Spawn | Начальная позиция/ориентация gameplay camera, вид на плоскость и объекты. |

**Два уровня fixture:** Primitive Playground — небольшой функциональный smoke test редактора и pipeline D0/D1; QA S1 отдельно предлагает более сложную воспроизводимую benchmark-сцену (25 объектов, плоскость/кубы/пирамиды/октаэдры, движущиеся/интерактивные объекты и небольшие procedural textures), утверждаемую через QA+Integration+FW. При её утверждении измеряем целевые 30 FPS именно на этом согласованном benchmark, а smoke тестом подтверждаем базовую функциональность. Ни состав QA benchmark, ни поддержку текстур в раннем GUI не считаем утверждёнными до review.

Конкретные размеры, цветовые коды, число треугольников, параметры motion и координаты фиксируются в fixture **после** geometry+behavior contracts. Минимальный набор демонстрирует геометрию, несколько объектов, независимые transform, update/render split, управление, взаимодействие и сериализацию. Цель не перегружать MCU до первого замера. Не вводить обязательные текстуры, audio, collision, physics engine, animation clip или сценарный VM сверх этого объёма.

Сквозной UX:
1. Создать новый проект и сцену через редактор или minimal source fixture.
2. Добавить plane и primitive objects; настроить Transform, flat color, moving component и одну interaction, spawn.
3. Build/Validate → report с target profile, errors/warnings, size/limits. Fatal error блокирует успешный export.
4. Play preview на ПК: gameplay camera, движение примитива, Interact; Stop/Reset восстанавливают исходное состояние.
5. Export verified `.r3c` (portable artifact) и сохранить проект; переоткрытие и повторный build воспроизводят данные.
6. После M0 bring-up независимый USB-программатор пишет тот же immutable R3C, полный verify. Консоль загружает его из картриджа и на экране показывает тот же контент. Физические действия/оси эквивалентны abstract actions test trace, а не Qt event semantics.

## 5. Vertical slice D0 → GUI D1 → Hardware D2

### Gate 0 — согласование

- Review shared wire/IR, gameplay semantics, fixture, runtime PC API, target profile and safety/format validation.
- Письменное утверждение Integration+FW+Desktop. До этого можно согласовать UX, source model, тест-матрицу, но **не писать произвольные wire serializers, большой GUI или competing runtime**.
- Заказ/bring-up железа не зависит от готовности Qt-приложения.

### D0 — headless toolchain

- `r3build project.r3proj -o playground.r3c --report report.json` (commands proposal). Single compiler.
- `r3inspect playground.r3c --verify`: version/sections/CRC/references/bounds/profile validation с exit status и понятной диагностикой.
- `r3play playground.r3c --headless --input-trace trace.json --out frames/`: common runtime stepping, explicit tick numbers, sampled entity state snapshots + raw target framebuffer. Формат trace и имя команд согласовать; trace is host test input, not a cartridge resource.
- Determinism: две сборки identical byte hash на одной закреплённой версии toolchain и исходного проекта; cross-platform determinism test Windows/macOS (если diverges, выявить и исправить rounding/order/path/locale зависимости). Exclude timestamps from semantic output, use independent metadata in logs.
- Expected behavior trace: начальный state → несколько fixed ticks (движение) → один Interact (toggle exactly once) → release and steps (state persists as specified) → повторный Interact → Reset (initial state). Проверить невозможность двойного toggle при удержании кнопки, отсутствие side effect на другой объект и явное отклонение invalid target. Фиксированный input trace и predetermined ticks, не зависимость от скорости ПК/реального GUI timer.
- Golden reference frame: 320×240 RGB565 = 153 600 байт **при tightly packed stride 640**; фактический stride/orientation определяет контракт. Hash/compare reference frames at explicit ticks and state snapshots; PNG only for diagnostics, not canonical binary. For optimized differing backends — agreed tolerance+rule before running tests.
- Negative tests/fuzz where available: corrupt CRC, truncated/oversize file, unknown required feature, invalid enum, duplicate ID, overflow/overlap, missing target ID, invalid transforms and motion duration/range, unsupported source version/path escapes. Reject gracefully; no out-of-bounds, unbounded allocations or partial valid export.

**D0 acceptance**: fresh checkout builds CLI on Windows and macOS, one source fixture compiles reproducibly and passes verify, expected runtime interaction/motion states from deterministic trace, actual framebuffer(s) meet shape/format contract and compare to golden reference; reject bad args/source/cart. Test count and hashes recorded with commit and target profile. No hardware FPS claim.

### D1 — минимальная Qt 6 UI

- Implement QMainWindow/dock UI, project/scene model, undo stack, inspector, basic editor camera, build panel, play controls.
- CLI/library from D0 only, not a UI-only loader or compiler. Async build with progress/cancel; ensure thread ownership/lifetimes and no UI update from rendering worker except scheduled safely to GUI thread.
- Target Preview derived from output of shared runtime (copy/ownership transfer safe across threads, QImage RGB16 or explicit conversion per framebuffer contract; Qt format not wire format).
- GUI functional smoke test: New → add floor, cube, moving/interacting objects → change Transform/Material and component fields → Save → close/Open → Validate/Build → Play/Interact/Stop → Export/inspect. Changes survive reopen, undo/redo behave predictably; malformed data surfaces error. Existing build marked stale after editing.
- Desktop acceptance: on supported initial OS a user can build and exercise scene without editor source hacks; raw and GUI-produced cart outputs identical for same source/profile. No requirement to add object picking gizmo, imports or arbitrary scripting before this works.

### D2 — физическая консоль и замер цели FPS

- D2 proceeds once CPU/display/input/cart programmer bring-up and firmware loader/render/input integration succeed. Same frozen QA-approved performance fixture (not merely the smaller functional smoke scene), image SHA/commit, input mapping and profile recorded, programmer verifies readback and validity. Do not compare scenes that differ between PC and MCU.
- fps measurement for **STM32 MCU**, no dependence on PC refresh/responsiveness. Instrument render duration, rendered frames, actual presented frame count/cadence vs LTDC refresh/VSYNC, simulation ticks, idle stall/overflow, SRAM high-water. Report average FPS and frame-time p50/p95/p99, test duration and methodology; count only newly rendered/presented frames, not repeated scans. Test with both static and motion/interaction trace.
- 30 FPS target: frame interval 33.33 ms. Proposed QA acceptance: window length and distinction between sustained presented FPS and render-time p95 confirmed with firmware; aim for sustained at least 30 newly presented frames/s on agreed scene including interactions, with p95 render ≤33.33 ms where appropriate. Not guarantee. If missed — log measured bottleneck, reduce overdraw/geometry or change renderer/asset representation through ADR, retest same scene. Do not silently downgrade scene to claim target.
- Keep quality and profile explicitly tied to fixed demo scene; do not infer FPS for arbitrary user content or extrapolate from theoretical AHB bandwidth/Qt preview.

## 6. Toolchain and OS matrix

Qt 6 Widgets + Core/Gui, C++17 minimum candidate until common library standard approved, CMake. No Qt dependency in CLI/shared runtime. Pin **specific tested Qt release + compiler + CMake** versions in project docs/CI after initial smoke, not unpinned `latest`; actual OS minimum versions based on tested Qt support configurations. Debug and Release both.

| OS | Priority | Compiler/toolchain and acceptance |
|---|---|---|
| Windows x64 | Confirmed target, primary configuration proposed | MSVC (matching Qt MSVC package, official supported version), CMake; GUI+host CLI build/test, deployment smoke on clean Windows without Qt installed. |
| Windows x64 alternate | Optional after primary green | MinGW-w64 matching Qt MinGW package and version; do **not** link MSVC-built Qt libs with MinGW app or reuse binary build tree. Separate preset/CI. Not required to declare both Windows compilers supported on day one. |
| macOS arm64 (Apple silicon) | Confirmed macOS target; arm64 proposed first | Apple Clang/Xcode command-line tools matching pinned Qt release; independent arm64 native build/test; .app bundle smoke on clean target macOS. |
| macOS x86_64 (Intel) | Conditional | Confirm author requirement/device availability and Qt support for pinned release before adding Intel/universal app. If no runner/device, document unverified/unsupported; do not claim support from cross-compile only. |
| Linux | Not required for MVP by S1 | Could keep headless CLI portability; GUI/release unsupported until requested and actually tested. |

CMake Presets candidate: `win-msvc-debug`, `win-msvc-release`, optionally `win-mingw-...`, `macos-arm64-debug`, `macos-arm64-release`. Separate `build/<preset>` tree, compiler matching the installed Qt distribution, no absolute developer Qt paths committed; document Qt directory discovery via environment/cache. Do not add a package manager or paid GUI tooling as requirement without ADR. All source/fixture dependencies vendor- or package-lock appropriate after license review.

Windows packaging use official Qt `windeployqt` / supported deployment integration; macOS `macdeployqt` / supported CMake deployment, bundle Qt dynamic libraries/plugins with checked dependency list and license notices, test startup/r3build integration/file dialogs on clean machine. Code signing/notarization and portable installer policy later release gate, not required for local debug. macOS minimum and architectures are explicit and app runs natively on claimed hardware (Rosetta not proof of Intel build).

### Qt licensing cautions before distribution (not a legal conclusion)

- Qt supports commercial and open-source licensing; LGPLv3/GPL options and module-specific terms vary. Use Core/Gui/Widgets first, check exact module/plugin and version licenses. Avoid GPL-only module unless project's selected license and distribution model explicitly permit it.
- Prefer dynamic linking under LGPL path subject to compliance review; do not assume dynamic linking itself satisfies obligations. Preserve notices/license texts, track Qt and third-party components, provide corresponding source/required relinking or replacement information as applicable, and confirm any modifications, packaging and user rights.
- Own project source hardware/software license not yet frozen by this S1 document. Avoid restricted third-party assets, proprietary SDK redistribution, code from existing copyrighted games and unapproved dependencies. Original primitives/fixture geometry and colors can be released with project license.
- Before public binary distribution, QA/Integration record dependency inventory, exact versions, licenses, packaging audit and actual tests; seek specialist review for unresolved cases. No commercial Qt license purchase assumed.

Official Qt references:
- https://doc.qt.io/qt-6/supported-platforms.html — check against pinned release archive, not automatically latest.
- https://doc.qt.io/qt-6/windows.html
- https://doc.qt.io/qt-6/macos.html
- https://doc.qt.io/qt-6/windows-deployment.html
- https://doc.qt.io/qt-6/macos-deployment.html
- https://www.qt.io/development/open-source-lgpl-obligations

## 7. Work items

| ID | Owner | Deliverable, dependency |
|---|---|---|
| DESK-S1-01 | Desktop+Integration+FW | Approve source model/IR schema, primitive geometry and gameplay semantics, exact motion/interaction subset, shared R3C version; no duplicate ABI. |
| DESK-S1-02 | Desktop | Minimal original fixture Playground source + deterministic import/generation; after shared contracts. |
| DESK-S1-03 | Desktop+FW | Host CLI pipeline build→inspect→headless play, fixed tick/action trace, golden state/frames + malformed rejection tests. |
| DESK-S1-04 | Desktop+QA | Pinned Qt/toolchain selection and Windows/MSVC + macOS/arm64 native build smoke/CI; optional MinGW/Intel by request. |
| DESK-S1-05 | Desktop | MVP Qt editor using D0 API, scene CRUD, primitive placements, inspected components, Play/Stop, validation/export and GUI smoke; after D0 green. |
| DESK-S1-06 | Desktop+FW+Integration | USB programmer client/verify and capacity/error recovery tests once shared protocol ready. |
| DESK-S1-07 | FW+HW+QA (+Desktop fixture) | Physical same-image acceptance and measured 30 FPS target under documented test. |

## 8. Open points and handoff

- Confirm priority Windows compiler (MSVC recommended) and need for Intel macOS / Windows ARM before claiming OS architectures; choose exact Qt release and matching compilers after build smoke.
- Integration/Firmware: minimum behavior semantics and resource layout (movement mode, action names, fixed tick/input trace, selection/range policy, coordinates/rounding, material encoding); agree one fixture and expected samples before coding D0.
- QA/Firmware: exact compatible profiling/measurement point and test duration for 30 FPS target (sustained cadence plus p95/p99); use agreed scene.
- Hardware/programmer: capacity/profile, real USB wire transport and readback verification, failure/power interruption handling; UI-only success never means cartridge valid.

**S1 completed as plan:** user choices recorded, MVP scoped, vertical slice/acceptance specified, open contracts named. No GUI code, wire format, new source or firmware implementation committed.