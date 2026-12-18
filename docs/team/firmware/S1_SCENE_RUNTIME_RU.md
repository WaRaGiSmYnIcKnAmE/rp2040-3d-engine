# Firmware S1 — переносимый симулятор, runtime и вертикальный срез M0

Дата: 18.12.2026. **Предложение для общего review; код и конфигурации MCU не изменены.** Параметры, помеченные как draft, не являются обещанием производительности или утверждённым ABI. Ветка отдела: dev/firmware. Связанный [S0](S0_REPORT_RU.md).

## 1. Цель и границы

Александр подтвердил STM32H745IIT6 + LTDC/RGB565, 320×240, 30 FPS минимум, 60 FPS stretch. Геометрия первой тестовой сцены — плоскость, примитивы, часть движется, часть интерактивна. Desktop — Qt для Windows/macOS. SDRAM остаётся DNP для M0.

**Вертикальный срез:** редактор → versioned cartridge/scene bytes → validated loader → deterministic game update → renderer → физический экран или Qt runtime preview; одинаковые assets и правила игры. Никакой обязательной нативной игры на картридже в M0. Не создавать второй рендерер на ПК: цель preview — честно показывать ограничения консоли. Режим редактирования с gizmo/selection может отдельно использовать средства GUI, но не подменять итоговый M0 preview.

Переносим ядро существующего PR #1 (flat, fixed-point, clipping, depth, bands), оставляем Pico backend. S1 — план, а не утверждение, что рендер уже поддерживает текстуры или STM32.

## 2. Слои и минимальные контракты (draft)

```text
tools/editor (Qt Win/macOS)   tools/simulator (Qt GUI / CLI)
          │ exported image                │ preview/control/replay
          └───────────────► shared loader/runtime ◄──────────── assets/service
                                    │ updates + immutable render snapshot
                                    ▼
                               engine/core
                                    │ renders RGB565 target/bands
                ┌───────────────────┴────────────────────┐
         platform/pc                                platform/stm32h7
 file-backed reader, RAM target,                  QSPI reader, ADC/GPIO,
 headless or QImage GUI adapter                   LTDC + AXI buffers
```

- **Runtime:** владеет состоянием объектов; `load(asset_reader, profile, arena)`, `reset(seed)`, `step(input_tick)`, `makeSnapshot()`; результат ошибок/метрики bounded. Не зависит от таймеров Qt, HAL_STM32, файловой системы или UI.
- **Renderer:** `prepare(snapshot,camera,workspace)` и последовательные `renderBand(target,zScratch,band)`, вход неизменяемый. Geometry/context owned by instance, mutable static globals убираем поэтапно. Color target — RGB565 native-endian pixels в RAM, stride явный; golden сериализуется u16 LE построчно, без padding. Depth остаётся reusable 16-row strip.
- **Display:** backend capability (scanout/full-frame или stream/bands), acquire/present token и completion. Запрещено повторно использовать буфер, пока его снимает LTDC/DMA/Qt paint. Без передачи указателей между ABI/на картридж. На RP2040 отдельный band stream не резервирует два полноразмерных кадра.
- **AssetReader:** единый bounded offset/size read, ошибки I/O и bounds; PC file reader и STM32 QSPI reader заменяемы. Схема образа, формат с endian/length/offset alignment/CRC утверждаются с editor + architecture. Parser проверяет размеры/счётчики/индексы/коллизии ID/совместимость профиля до выделения. Нет memcpy raw C++ struct из образа.
- **Input:** canonical per-tick snapshot, four signed normalized axes (-32767..32767 symmetric, 0 neutral), logical held/pressed/released bitsets. Raw ADC calibration/deadzone/debounce/Qt key mapping в adapter. Кнопка A — логическое действие, не GPIO/keyboard code в runtime.
- **Time/Profiling:** monotonic clock и счётчики только у scheduler/HAL; `step()` получает целочисленный tick, не wall-time/delta frame. Render snapshot включает tick/sequence. Trace events READY и PRESENT, ownership ясно определено ниже.
- **Audio:** M0 может использовать silent backend, но интерфейс событий стабилен; playback state не меняет game update. Полный QA audio stress отдельно после hardware bring-up.

Сигнатуры выше лишь предлагают семантику. Не фиксировать числовые поля, opcode/enum values, размеры structs или target APIs до общего контракта.

## 3. Fixed-step game update и frame scheduling

### 3.1 Логика 60 ticks/s (draft)

```text
monotonic scheduling
 accumulate(elapsed); while tick_due (bounded catch-up):
   input = consumeCanonicalInput(next_tick)
   game.step(input)          // только game state, без render/IO blocking
   ++tick
 when render_allowed and backbuffer_available:
   snapshot = game.makeSnapshot()  // frozen transforms, flags, material IDs, camera
   begin(frame_id, tick)
   renderer.prepare(snapshot)
   render bands into backbuffer
   READY(frame_id, tick)
   display.submit(frame_id)
 on backend completion / LTDC confirmed reload:
   PRESENT(frame_id, vblank_seq, tick)
```

- Tick rate 60 Гц не значит 60 rendered FPS. Даже при 30 FPS обновление логики ~2 ticks/кадр. Игра и состояние движения не зависят от того, сколько кадров отрисовано/показано. В M0 render последнего полного tick без интерполяции: проще воспроизвести. Интерполяция — будущий feature, если нужен визуально плавный 60 Гц.
- Frame loop bare-metal на M7 кооперативный; input/timer ISR только ставят flags или bounded samples, не вызывают renderer; render может выполнять этапы/полосы с точками обслуживания задач. PC scheduler может использовать Qt timer для пробуждения, но вычислять число due ticks по monotonic time; использовать бездрейфовый rational/integer tick accumulator (не округлять постоянно 1/60 в целые мс).
- Live catch-up draft: максимум 4 update ticks за проход после задержки; при переполнении backlog увеличивать explicit counter, не делать гигантский variable dt и не скрывать потери. Реализация политики пропуска времени требует review, а acceptance: **нулевой сброс/пропуск tick в нормальном benchmark**. Headless replay не ограничен wall-clock, выполняет ровно N steps.
- Input edge фиксируется на **tick**, действие вызывается один раз на pressed transition, held не повторяет. Bounded queue/latch должна переживать промежуток между game ticks; переполнение диагностируется. Удержание/симультанные события обрабатываются детерминированно. Keyboard opposite axes cancel; focus loss → neutral input.
- Render snapshot переносит stable entity id, pose, flags, mesh/material IDs. Renderer не может менять gameplay, не вызывает editor. Если кадр ещё готовится, используем предыдущий показанный, не даём фронтбуферу быть наполовину обновлённым.
- Benchmark отдельно в paced 30/60 mode (согласована частота панели) и uncapped CPU mode. Не считать все отрисованные кадры показанными. При 30 Гц render pacing — через каждые два vsync при целевых 60 Гц панели, а не sleep(33), который накапливает drift.

### 3.2 Предложение первых компонентов

Простой фиксированный массив EntityState (до 32 в M0), не полноценный ECS: transform, references, visibility, behavior type/params, runtime flags. Поведения M0 ограничены `STATIC`, `ROTATE`, `OSCILLATE`, `TOGGLE_ON_INTERACT`; приоритет/композицию (один/несколько компонентов на объект) утвердить. Rotate/oscillate вычисляется от tick/phase, не от frame number. Камера +Z forward, +Y up, текущая winding-конвенция engine; положение update в фиксированных world units, clamp/normalize движения. Геометрия только AABB/world bounds или floor clamp как MVP; нет общего физического движка, skeletal animation, scene scripting VM, persistent saves, multiplayer.

## 4. Две reference fixtures: smoke и performance

### 4.1 S1 smoke — 6 объектов, минимальная детерминированная сцена (draft)

Цель — доказать полный цепочку exporter/loader/update/render/input, быстро отлаживать parser и визуальную правильность. Не заменяет полноценную QA performance scene.

| Объект | Геометрия (примерные исходные tri) | Поведение |
|---|---:|---|
| Плоскость 300×300, y=0, z center=170 | 2 | static floor |
| Куб x=-60,z=100,y=15, side 30 | 12 | static, ориентир |
| Куб x=50,z=120,y=15, side 30 | 12 | rotate вокруг Y |
| Пирамида x=-30,z=165, base y=0, base 30,height 30 | 6 | bounded oscillate по X |
| Сфера x=0,z=90,y=12, radius 12, 8 sectors | 112 | nearest interaction target, A toggles material/state |
| Куб-маркер x=22,z=90,y=8, side 16 | 12 | visible state toggled from interaction, либо независимый static (согласно общему контракту) |
| **Итого** | **156** | 6 entities |

Числа world units в таблице — предложение fixture, а не реальные метры и не новый schema. Sphere8 в текущем Mesh::createSphere генерирует 58 vertices / 112 tri (2×8×7); exporter должен хранить quantized final meshes, а не рассчитывать тригонометрию отдельно на разных платформах. Плоскость/кубы/пирамида используют геометрию current engine; при добавлении per-face UV возможна дубликация вершин. Для M0-flat цвета RGB565, один material per face/object либо согласованный fallback.

- Camera initial (0,25,30), +Z forward, pitch/yaw=0 (все значения согласовать по golden). Движение left stick X/forward Z; yaw/pitch right stick; pitch clamp; camera height fixed; границы уровня. Digital fallback PC WASD + стрелки + Space/A debug action (Qt agent утверждает binding).
- Interact draft: один ближайший interactive ID в пределах радиуса по XZ (25 units); equal-distance tie → lowest stable id. A pressed переключает состояние и видимый цвет, не повторяется при hold. Решение проверяется и по state digest, и по RGB565 output, а не вручную «вроде изменилось».
- Smoke replay draft: ticks 0–39 forward +32767 (60 units/s при 60 ticks/s), далее neutral. На tick 40 press A, hold 40–59, release 60; press 61 повторно. При стартовом z=30 после 40 steps z=70, target z=90 находится в interaction radius. Expect exactly two transitions; фиксировать порядок update и edge sampling в contract. Повторить на 30/60 frames scheduling — state digest одного и того же tick совпадает. Дополнить fixture соответствиями clipping/depth cases из existing tests.

### 4.2 QA performance reference (согласование с QA)

QA S1 предложил более реалистичную benchmark scene: tiled floor + 12 кубов + 8 пирамид + 4 октаэдра (25 objects/352 исходных tri), 8 движущихся, 4 interactions, 4 RGB565 textures 64×64, fixed 60 Hz simulation/60 s deterministic route. Владелец fixture/replay — QA совместно с editor; в S1 benchmark report фиксируется одна версия и hash ассетов.

- **M0-flat**: выполняем smoke и плоскую версию reference QA scene (цвета вместо texture). Достижение 30/60 FPS на flat — промежуточный milestone.
- **M0-texture**: тот же QA reference/pose/replay, текстурированный low-poly pipeline → итоговый performance gate по согласованию QA. Нельзя объявить цель 30 FPS для полноценной M0 выполненной лишь по smoke/flat. Если QA изменит fixture, его version/hash и профиль зафиксировать, не менять сцену ради прохождения метрики без ADR.
- Texture extension: opaque RGB565 texture 64×64, ближайший texel (draft), 4 resident textures = 32 КиБ, UV из validated mesh; perspective-correct interpolation (при clipping интерполировать attribute до projection, затем u/z,v/z,1/z). Сначала корректность/golden, потом измеряем fixed/float и оптимизацию; affine или segmented correction только как явно отдельная quality/profile после R&D. Нет alpha blending, mipmap, dynamic lighting, normal maps.

## 5. Capability profiles и ограничители ресурсов

Proposal, значения согласовать с QA/editor и аппаратным тестированием:

| Cap | M0-flat | M0-texture target |
|---|---:|---:|
| Physical target | 320×240 RGB565 | 320×240 RGB565 |
| Logic | 60 ticks/s | 60 ticks/s |
| Render target | 30 FPS min/60 stretch на flat benchmark | 30 FPS min/60 stretch на согласованном QA benchmark |
| Entity instances | 32 active | 32 active |
| Meshes / materials | up to 16 / 32 | up to 16 / 32 |
| Raw triangles across visible submitted instances | 512 | 512 |
| Source vertices transformed across instances | 1024 | 1024 |
| Prepared triangles after clipping | 1024 | 1024 |
| Z storage | 16-row strip, 10 КиБ | 16-row strip, 10 КиБ |
| Texture assets resident | 0 required | ≤4 opaque 64×64 RGB565 (32 КиБ) |
| Arena/IO | static/configurable bounded | static/configurable bounded |
| SDRAM | disabled/DNP | disabled/DNP |

- Per-mesh max vertices до 1024 сохраняем, но ограничиваем и total transformed across instances в loader/profile. Static/current Renderer MaxTriangles 1024 после clipping; authored limit 512 сам по себе **не гарантирует** отсутствия clip expansion overflow. Считать actual dropped/invalid и требовать ноль на QA fixture во всех ракурсах.
- PC headless и **PC-M0 emulation profile** строго соблюдают те же limits, fixed math и ошибки; PC-unrestricted authoring preview не является доказательством вместимости. H745 M0 internal RAM — reference target; RP2040 legacy flat/strip capability отдельно, RP2350/ESP32-P4 экспериментальные profiles (не обещаем одинаковые caps/FPS). Feature flags должны явно отказывать в неподдерживаемой текстуре или режиме, а не молча деградировать; видимый fallback допустим только когда заявлен profile.
- Asset format содержит version/min runtime/profile & bounds (точные fields утвердить в shared контракте); editor build проверяет лимиты, runtime проверяет повторно. При превышении лимита сцены возвращать bounded error, показать диагностическое сообщение; renderer drops/counts если неожиданное overflow происходит, не пишет за выделенные буферы.

## 6. PC симулятор Qt + CLI

### Реализация и ownership

1. CMake target portable_core (без Qt и SDK), runtime+shared parser, `sim-headless` (CLI/file-backed asset reader), `sim-gui` (Qt Widget/window). Qt редактор импортирует backend library/header с тем же contract; не форкает renderer. Desktop агент владеет UI/editor/build pipeline.
2. Headless runner: `scene.img + replay + profile + ticks` → JSON/CSV trace, state digest, raw RGB565 u16LE/frame CRC; image export при необходимости только как представление. Один и тот же compiled asset binary для STM32 и PC. Replay file/device trace schema version закрепить с QA; CLI names draft.
3. Qt/Windows/macOS: QImage::Format_RGB16 (RGB565) с явным bytesPerLine=640 для tight 320 px raster; при нативном endian отличие от wire CRC учитывается экспортом little-endian. nearest display scaling/letterbox, pixel grid optional, **не** GPU пересчёт сцены. При wrap external RAM соблюдается alignment/ownership/lifetime: сначала безопасный copy/retained buffer в GUI; оптимизировать zero-copy только после proof, что image не переживает reusable target. Qt GUI paint и engine frame id различать.
4. Простая реализация в одном event thread для smoke — worker thread только если блокирует UI. При worker: Qt queued signal snapshot/frame ownership, bounded single/latest frame queue, GUI не получает mutable pointer на уже reused target. Смена/загрузка образа — транзакция, старый valid scene остаётся при parse error. Headless runner без QApplication и desktop dependencies.
5. Native CI Linux + Windows/macOS build/test Qt SDK в согласованных версиях, pinned toolchains C++17 baseline. Benchmark PC показывает регрессию и детерминизм, **не** вывод о FPS STM32.

## 7. Предварительный банк-ориентированный RAM budget M0 (target, не linker script)

KiB = 1024 B. STM32H745 memory regions неоднородны (AXI512, D2 SRAM1=128/SRAM2=128/SRAM3=32, D3 SRAM4=64, DTCM128, ITCM64). Не считать общую SRAM единым malloc. Подтвердить по DS/RM, bus matrix, конкретному target, linker map и .ioc.

| Банк | Размещение (draft) | Cap | Остаток |
|---|---|---:|---:|
| AXI SRAM 512 КиБ | 300 framebuffer pair + 104 geometry workspace cap (README PR#1 ~94 native) + 10 Z band + 24 render/snapshot/diagnostic bounded workspace | 438 | 74 |
| D2 SRAM1 128 КиБ | 48 decoded scene/mesh/material/entity/arena + 48 texture pool (32 KiB data + alignment/metadata/spare) + 16 asset staging | 112 | 16 |
| D2 SRAM2 128 КиБ | 32 audio PCM/ring data + 32 M4 data/stack + 16 DMA staging + 8 input/other | 88 | 40 |
| D2 SRAM3 32 КиБ | 8 IPC/mailbox + 8 queue/counters | 16 | 16 |
| D3 SRAM4 64 КиБ | reserve (placement later) | 0 | 64 |
| DTCM 128 КиБ | CPU-only M7 stack 16 + hot state/scratch 64; no LTDC/DMA buffers | 80 | 48 |
| ITCM 64 КиБ | reserve code overlay, only by measured benefit | 0 | 64 |

Это budgets/caps, не фактические размеры. Проверить реальные geometry structs на ARM и desktop; если texture gradients растят workspace больше 104 КиБ, перераспределять после профилирования, а не нарушать reserves. Не резервировать лишний full-size Z framebuffer, два color bands или третий full framebuffer. Front/back pair: каждый 153600 B, stride 640, start aligned at least cache line (32B). CPU rendering пишет только back; before LTDC read cache clean по region + barriers, page flip VBlank reload confirmed. DMA2D writes и CPU cache require invalidate/clean policy, no DMA/CPU aliasing. M4 IPC and shared rings need memory attributes and ownership; M4 не использует M7 DTCM.

**RAM acceptance proposal:** .map по банкам обоих ядер без overlap + stack high-water/canary + explicit arena high-water for smoke/full benchmark; actual heap allocations at init/load reported; ноль allocations during step/render/ISR; не более согласованных caps, AXI spare ≥32 КиБ как начальный stop criterion. Проверить canaries и runtime bounds на target. Если бюджет превышен, не «лечить» SDRAM автоматически — сначала профилирование; SDRAM remains DNP для performance M0.

## 8. QA trace, метрики и gate

### 8.1 Canonical event definitions

| Event / counter | Семантика |
|---|---|
| INPUT(seq,t_us,tick_due) | canonical input acquired; action transition sequence id, monotonic timestamp; field schema с QA |
| APPLY(seq,tick,t_us) | state transition executed once; held не создаёт дубликаты |
| BEGIN(frame_id,tick,t_us) | start frame before prepare, render snapshot stable |
| READY(frame_id,tick,t_us) | raster, required cache clean and publication complete; ready для display submit |
| PRESENT(frame_id,tick,t_us,vsync_seq) | confirmed LTDC reload/ownership transfer to scanout at vblank; не вызов submit; повтор физического refresh того же frame не считается новым frame |
| UPDATE_TIME / PREPARE_TIME / RASTER_TIME | раздельные CPU timings; frame start→READY отдельно, READY→PRESENT latency отдельно |
| frame/replay counters | skipped/dropped presentation, underrun/error IRQ, logic backlog/skipped ticks/input overflow, dropped/invalid/culled/clipped/submitted/prepared triangles, shaded pixels/overdraw when instrumented |
| memory/IO/audio | per-bank map+watermark, alloc count, reader bytes/latency/errors, PCM underrun, clocks/error flags |

Уникальный monotonic frame_id назначается BEGIN; READY до PRESENT, без reusing ID. Если READY superseded до present, это explicit dropped_presentation (не засчитывать FPS). INPUT→APPLY→первый подтверждённый PRESENT с обновлённым state/action id — program latency; реальная photon/panel response — отдельная аппаратная метрика, не заявлять из IRQ. Timestamp monotonic wrap-safe; DWT CYCCNT при необходимости, trace bounded/nonblocking чтобы UART не искажал timed loop. Уровень инструментации подписан в отчёте.

### 8.2 Acceptance plan (числа — draft для QA, цели 30/60 подтверждены)

- Smoke: одинаковые state digests at given tick при render pacing 30/60/headless, exactly two toggles, malformed/truncated/unsupported data rejects, no crash/no OOB; golden RGB565 bytes/CRC на согласованных кадрах, fixed baseline cross-platform bit-exact (пока fixed-point), alternate backend numeric tolerance только явный ADR.
- Прогон существующих native tests ASan/UBSan + собственные tests update/input edge, repeated load/reset, replay, loader bounds/corruption, profile cap, renderer seam/depth/clip. Texture: checkerboard, clipped triangle correct UV, orientation, near/far, overlapping triangles, out-of-bounds UV mode agreed; не заменять текущую oracle.
- Performance: 60 s reference replay после фиксированного warmup (предложение 5 s; QA определяет общий capture window); повторить минимум 3 раза, каждую конфигурацию/частоты/firmware hash/scene hash фиксировать. Не смешивать smoke, flat, textured, audio stress. Report unique PRESENT FPS and inter-present p50/p95/p99, BEGIN→READY p50/p95/p99, state ticks, drops/error counters, max triangles and memory. Record actual measured panel frequency; count repeated physical refresh separately.
- 30 FPS gate: average unique PRESENT rate ≥30/s на согласованном replay и p95 inter-present interval ≤33.3 мс с допуском измерительной системы/реального measured refresh, предлагаем p99 ≤50 мс при 60 Гц; p95 BEGIN→READY ≤30 мс — engineering budget для запаса до vsync. Если панель реально не 60.000 Hz, QA утверждает tolerance заранее, не после теста. Stretch на тех же assets: ≥60/s и p95 inter-present interval ≤16.7 мс (с предсогласованным tolerance), engineering p95 READY ≤15 мс. Это тестовые предложения, не замеры.
- Ноль HardFault, corruption, DMA/LTDC underflow, dropped/invalid prepared triangles, backlog discarded/update skips, input queue overflow; ноль tearing в визуальном/стендовом тесте; audio backend stress gate дополнительно underrun=0 в согласованной нагрузке. Если CPU budget или output cadence не проходит, grade отдельно; сравнить software bottleneck/scanout bandwidth rather than скрывать цифры.
- Реальный H745 acceptance только после B0–B5 и официального LCD/NOR contract; ПК headless/GUI не доказывают hardware target, статус `verified on host` отдельно от `verified on target`.

## 9. Последовательность разработки (после contract gate)

1. **FW-001a** — baseline golden/run existing tests, portable CMake target/refactor render context/display contracts, не меняя flat output; code review + regression.
2. **FW-001b** — deterministic runtime update + Input/clock/asset reader abstraction; headless replay and smoke fixture (с editor/QA), capped profile + state digest.
3. **FW-001c** — Qt preview adapter; GUI integration только после PC runner; exporter imports real scene, not synthetic data via private C++ API.
4. **FW-001d** — texture path on host, correctness golden, QA benchmark flat/textured limits; профилирование CPU kernels, не оптимизировать вслепую. 
5. **FW-002** — portable backend plus minimal H745 hardware bring-up **после** validated board/.ioc/panel/NOR/clock; B0–B5 из S0; then smoke and timed QA bench with LTDC/DNP; audio A/B later.
6. **FW-003** — cartridge/programmer integration and vertical slice acceptance, target measurements, A/B tuning, M0 feature freeze. RP2350/ESP32-P4 после работающей первой реализации.

Работы 1–4 можно проводить на host после общего программного контракта, не дожидаясь платы. Не создаём неподтверждённый STM32 pinout/.ioc/firmware на S1.

## 10. Зависимости от команд и open decisions

| Владелец | Вход/контракт, блокирующий часть работы |
|---|---|
| Integration/architecture | Versioned shared scene/cartridge schema, limits & stable error IDs; renderer/display/update/input ABI ownership и policy future extension; утверждение конкретных M0 cap numbers и behavior types. |
| Desktop/editor | Qt SDK/toolchain + library integration; exporter coordinate convention, quantization, winding, RGB565, UV, mesh/material/entity IDs; smoke/QA assets from actual exporter; canonical input mapping and UI error surfaces. |
| QA | Согласованные fixture/replay hashes, tick order, expected state and pixel golden, READY/PRESENT trace schema, warmup/window/repeat/tolerance, benchmark threshold; документ dev/qa S1 benchmark. |
| Research | Texture quality/overdraw budgeting, fixed-vs-float evidence; alternatives не меняют default fixed oracle или texture profile без ADR. |
| Hardware | Approved H745IIT6 board rev, .ioc/clock tree/panel timing/polarity/NOR type+addressing/lifecycle/input wiring/audio mode/power safety; linker ranges + cache/DMA review. Host этапы не блокируются произвольным выбором панели. |

Вопросы для общего контракта: фиксированный unit scaling и угол/rotation encoding; interaction state/material toggle; canonical button bits + axes; texture wrap/clamp policy; scene manifest/capability flags, CRC endian; distinction authoring vs runtime preview. 

Источники: [архитектура](../../ARCHITECTURE_V02_RU.md), [CPU Board Rev0](../../CPU_BOARD_REV0_RU.md), [ST DS12923](https://www.st.com/resource/en/datasheet/stm32h745zi.pdf), [RM0399](https://www.st.com/resource/en/reference_manual/rm0399-stm32h745755-and-stm32h747757-advanced-armbased-32bit-mcus-stmicroelectronics.pdf), [AN4839](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-stmicroelectronics.pdf), [AN4861](https://www.st.com/resource/en/application_note/an4861-lcdtft-display-controller-ltdc-on-stm32-mcus-stmicroelectronics.pdf), [Qt QImage](https://doc.qt.io/qt-6/qimage.html). Код на dev/firmware проверялся чтением в S0/S1; никакие новые build/test/bench в S1 не выполнялись.
