# S1 — черновой контракт сцены, ресурсов, wire и вывода изображения

Дата: 18.12.2026. **DRAFT, для совместного review FW/Desktop/HW/QA.**  
Владелец: Contracts; интеграцию координирует Александр/lead. Ссылки: [S0](S0_REPORT_RU.md), [архитектура v0.2](../../ARCHITECTURE_V02_RU.md), [CPU Board Rev0](../../CPU_BOARD_REV0_RU.md). Новые подтверждения получены от координатора S1; не заменять в коде старое публичное API до отдельного согласования.

## 1. Что принято, что предлагаем

**Утверждено автором:** процессор STM32H745IIT6; LTDC с RGB565; Qt desktop для Windows и macOS; минимум 30 FPS, 60 FPS stretch; демонстрация — плоскость и простые 3D-примитивы, часть движется, часть реагирует на действия. Ранее: SDRAM footprint DNP на CPU Board, общий portable engine, отдельный программатор, модульный devkit, обе аудиоархитектуры, no hot swap.

**DRAFT:** конкретные модели панели/SDRAM/NOR, электрический connector/тайминги, структура сцен и wire ABI, численные precision/tick/limit, golden fixture geometry/route/texture set, Qt version/libraries/licensing, input mapping, parser signatures. Документ ниже — кандидаты, а не утверждённые byte layout, clock tree или набор компонент runtime. Цель S1: договориться о semantics ДО двух несовместимых реализаций. Никаких обещаний о достигнутом FPS без стендовой проверки.

Развести два уровня:
- **SMOKE-S1** — минимальная идентичная на ПК и STM32 сцена: плоскость + static/moving/interactive primitives, flat material, input/tick/render/loader. Это проверка механизма; не доказательство продуктовой текстурированной производительности.
- **PERF-S1** — один версионированный представительный scene+trace, той же wire версии/feature set, для заявленного 30 FPS minimum и 60 stretch на STM32. QA/R&D предлагают нагрузку, FW/Desktop уточняют target budget, автор утверждает. Если текстуры временно отсутствуют, отчёт помечается flat-only; продуктовый критерий textured low-poly закрывается отдельным тестом.

## 2. Source scene / переносимый IR (кандидат v0)

Редактируемый проект и runtime image — разные типы данных. Qt хранит/редактирует source, один CLI/библиотека compiler преобразует его в canonical IR и бинарный контейнер, общий runtime читает. Ни JSON parser, ни Qt, ни glTF loader не требуются на MCU. Qt GUI viewport может иметь удобную hardware preview, но regression и проверка игры используют тот же portable renderer/loader на ПК. GUI не содержит отдельного игрового симулятора или packer.

Минимальные логические сущности:

| Сущность | Обязательные поля-кандидаты | Семантика |
|---|---|---|
| Scene | schema_version, scene_id, node list, resource table, spawn, ambient/background | Один уровень, одна сцена на первом этапе; id стабилен при редактировании, не зависит от указателя/имени файла. |
| Node | node_id, mesh_ref, material_ref, transform, optional movement, optional interaction | Для начала плоский root-level список; стабильный integer ID уникален в сцене, ссылки разрешаются заранее. Иерархия позже отдельной feature. |
| Transform | position xyz, rotation, scale | Кандидат: meters, right-handed, Y-up, +X вправо, camera forward -Z, winding CCW по внешней стороне; локальный mesh transform в последовательности Scale→Rotate→Translate. Desktop UI может показывать angle в degree, но общая canonical rotation/единица/порядок Euler/quaternion и quantization согласуются до pack. |
| Mesh | mesh_id, vertex_count, index_count, indexed triangles, bounds | Источник: встроенный примитив или mesh. Compiler **предлагается выпекать** plane/cube/pyramid в indexed triangles, а не заставлять два renderer генерировать разную геометрию. Из исходного примитива не следует collider автоматически. Нормали/UV опциональны при feature. |
| Material | material_id, flat RGB565 color, optional texture_ref | Первое flat-only изображение; 16 bit RGB565, explicit numeric pixel value/packing. Texture sampling, UV/atlas/lighting расширяются только через согласованный feature profile. |
| Movement | kind, start/end (или axis), period_ticks, phase, enabled | Предложение PingPongTranslation как минимально тестируемая независимая от FPS анимация; Spin позже/по review. Детерминированный tick, начальная фаза и округление на границах периода описываются отдельно. |
| Interaction | kind, action, target_node_id or self, range/selection policy | OnInteract (input rising edge) → ToggleMotion и/или ToggleColor. Выбор объекта — runtime, не GUI; предложить ближайший допустимый target в согласованной зоне по deterministic distance + tie-break node_id. Альтернатива первого smoke — явный test target при известной позиции. Не скрывать это различие в тестах. |
| Spawn / input | camera/player transform, action mapping, optional camera parameters | Камера и стартовая точка, движение/поворот, Interact; input trace привязан к tick. Реальная аппаратная раскладка не включается в сцену. |
| Collider (optional) | kind box/plane, local bounds, node_ref | Для ходьбы может потребоваться пол+box. Не блокировать первый scene render коллизиями; включить только утвержденную semantics для gameplay acceptance. |

Пример семантического source (иллюстрация, НЕ окончательная JSON schema и НЕ wire):

```json
{
  "schemaVersion": "draft-v0",
  "sceneId": 1,
  "spawn": { "position": [0, 1.6, 6], "yawDegrees": 0 },
  "nodes": [
    { "id": 10, "primitive": "plane",   "position": [0, 0, 0],   "scale": [8, 1, 8], "material": 1 },
    { "id": 20, "primitive": "cube",    "position": [-2, 0.5, 0], "scale": [1, 1, 1], "material": 2 },
    { "id": 30, "primitive": "cube",    "position": [0, 0.5, 0],  "scale": [1, 1, 1], "material": 3,
      "motion": { "kind": "pingPongTranslate", "offset": [2,0,0], "periodTicks": 120, "enabled": true } },
    { "id": 40, "primitive": "pyramid", "position": [2, 0.5, 0],  "scale": [1, 1, 1], "material": 4,
      "interaction": { "event": "Interact", "action": "ToggleMotion", "targetNode": 30 } }
  ]
}
```

ID 40 — интерактивный узел, ID 30 движется; это пример зависимости, не утверждённая геометрия/координаты/камера. Materials, dimensions, mesh vertices, normals, UVs, actual camera projection, collision & range/selection не полностью записаны в примере: Golden bundle дополнит. Запрещены произвольный machine code, исполняемые скрипты или безлимитные встроенные assets в S1.

### 2.1 Update / взаимодействие

Предложение: fixed logical 60 Hz simulation tick (не тождественно 60 FPS рендера). Input snapshot содержит normalized axes/buttons/action edges/time/tick. Один rising edge Interact применяется один раз в строго определённом tick; не поведение на каждом отрисованном кадре. Pause/resume, switch motion phase / interpolation, порядок actions и target selection требуют review. Предлагается tick-ordered update: snapshot → action resolve → state mutation → motion/update → render snapshot; golden фиксирует выбранный порядок и округление. При пропуске render кадров simulation state не изменяет semantics. Ресурсы read-only, state mutable отдельно, не записывать native struct обратно в cartridge image.

## 3. Wire/container — эскиз структуры для совместного review

Предложения из [v0.1](../../CONSOLE_ROADMAP_RU.md) можно переиспользовать (название R3C историческое, не утверждённое), **нет** принятого production magic, byte offsets, struct packing, ABI, signature или format version. Не писать два независимых packer/loader на основе этой таблицы.

Предлагаемые правила: canonical little-endian numeric bytes, фиксированные размеры, явный знаковый диапазон, offset относительно начала образа, bounded sections, stable integer IDs, directory, version + feature/capability flags, checksum coverage. Никаких адресов MCU, native C/C++ pointer/bitfield/packed structs/memcpy неподтверждённого ABI. Явно оговорить unaligned decode; writer сортирует directory/resource IDs детерминированно. Конкретный magic, размеры, выравнивание, CRC алгоритм/параметры, порядок полей/offsets и scale/rounding — следующий baseline совместно accepted.

| Блок (логическое имя, кандидат) | Data-to-wire намерение | Проверки до использования |
|---|---|---|
| Header | magic, major/minor, header_bytes, image_bytes, directory_offset/count, scene_entry_id, required_features, header CRC, target profile ID/version | supported version/profile, required features, all offsets/counts, header CRC; runtime должен уметь отвергнуть неподдерживаемый картридж до decode. |
| Directory | section_type, flags (required/optional), section_version, resource ID, offset, stored_bytes, decoded_bytes, CRC | checked add/multiply через достаточно широкий тип, within image/section bounds, align, overlap/duplicate, decoded max, required unknowable → reject. |
| META | product/game/scene identity, minimal user-visible metadata | bounded strings/encoding; максимум lengths. |
| SCENE / NODE | node_id, mesh_id, material_id, transform, optional behaviour/interaction refs; spawn | referential integrity; ограничить число nodes, mesh/material IDs, transform ranges и finite inputs до quantization; cycle check если hierarchy станет feature. |
| MESH | vertices/indices, counts, local bounds, encoding tag | предполагаемые packed vertices i16×3 + origin/scale (Q16.16 кандидат), u16 indices при согласованном vertex bound; проверка limits, triangle index count divisible by 3, каждый индекс < vertex_count. Ни один renderer не получает непроверенное значение. |
| MATERIAL | material ID, flat RGB565, flags, optional texture_id | rgb565 bit packing/byte order закрепить fixtures; flat-only profile reject required texture, не молча подменять цветом. |
| BEHAVIOUR | movement type, node id, params in canonical units, period ticks/phase/enabled | known allowed type, positive period и bounds, overflow-safe interpolation, enabled default и phase update. |
| TRIGGER | interaction event, controller node ID, target ID, action kind, target policy/range, params | target exists, permitted action, deterministic priority/single application, no opaque executable. Unknown required action → reject. |
| TEXTURE (defer/feature) | texture ID, sizes/format/filter, bytes | dimensions, size arithmetic, budget, unsupported format reject if required. Добавление после выбора profile и graphics R&D. |

Поля-кандидаты: uint32 для IDs/count/offset/size при согласованном max image (проверять через wider arithmetic), 16-битный RGB565/индексы, signed fixed-point для positions при явной шкале. Transform encoding **отдельный вопрос**: Q16.16, fixed angles vs quantized quaternion vs canonical IEEE representation; выбрать на одном эталоне с FW/Desktop/Research. Не называть такую таблицу исходом codec review.

Смена flash >16 МиБ/JEDEC/QSPI/CRC readback — отдельный Programmer/Cart ICD. Marker завершённой записи/programmer commit относится к контейнеру хранения, не к semantic scene. PC preview читает image файл через storage backend; не моделирует SPI NOR электрически. MCU читает bounded ranges через единственного cart master.

**Перед первым implementation baseline** совместно согласовать: 1) exact source/IR conventions; 2) machine-readable schema + byte layout table and version/feature policy; 3) profile ceilings (image bytes, working cache, objects/vertices/indices/triangles per frame, transform ranges/step); 4) canonical golden bytes+CRC+decoder result; 5) invalid cases. Research предложит оценочные лимиты, FW подтвердит доступную bounded memory, QA измерит; PC не заменяет STM32 throughput.

## 4. Display Board contract: LTDC/RGB565 (направление утверждено)

CPU/Carrier → Display Board (не конкретный FPC). **320×240 nominal logical output, 16 bit RGB565, physical interface RGB-параллельный LTDC**, actual panel timings/refresh/orientation зависят от выбранного datasheet; не приравнивать 60 Hz LCD к 60 unique FPS GPU/renderer. Не заменять на SPI 8080/MDMA без отдельного ADR и анализа конфликтов FMC с SDRAM. SPI здесь может остаться *управляющим init* панели, не основным видеопотоком.

| Спецификация ICD (до PCB) | Требуемая договорённость |
|---|---|
| Pixel data | R[4:0], G[5:0], B[4:0] logical bits, LTDC raw pin map/AF — по .ioc + проверке CPU Board. Панель RGB888/666 требует своего adapter mapping: старшие bits и low bits tie/replicate только если разрешено panel datasheet. Не считать все FPC совместимыми. |
| Video controls | PCLK, DE, HSYNC, VSYNC (наличие/режим/полярность), H/V active+porches+pulse width, sample edge, min/typ/max timing и требование clock stability. Хвосты/резервы на PCB не стандартизовать до выбора панели. |
| Auxiliary/power | RESET, init SPI/CS (если нужно), PWM/enable backlight, optional IRQ/TE; supply voltages, levels, direction, current, sequencing, safe state, ESD, power/ground/key/pinout. Driver питания подсветки — на адаптере по DS, не подавать guessed voltage на FPC. |
| Mechanical | Panel part/datasheet/rev, dimensions, orientation, connector part/FFC contact orientation/pin1, retention, adapter revision, mounting, test points. |
| Acceptance | Color bar + RGB order + all corners/orientation, reset/restart, stable VSYNC and exact measured timings, swap/swap-complete without tearing, power/current/temperature. QA фиксирует artifacts; hardware наполняет ICD, firmware проверяет .ioc/clock tree. |

### 4.1 Memory и HAL display

Предложение для H745: два буфера 320×240×2 = 153600 Б на кадр, 307200 Б (300 КиБ) на пару. AXI SRAM — *кандидат* доступного LTDC bank, linker map и masters проверит FW; не класть буферы в недоступную LTDC TCM. Внутренний RAM baseline при SDRAM DNP; внешняя SDRAM позже как отдельный profile после измерений. 60 unique FPS требует создавать 4 608 000 новых pixel/s (9,216 MB/s полезных данных без blanking), но физический pixel clock и bandwidth определяются панелью, а bus contention зависит и от renderer/cache/audio DMA. Не утверждаем PLL clock/полярности/прочие timings без панели.

Portable contract:
1. `acquire` writable back buffer или tile/scanline sink с capabilities(width/height, format, stride, mode), ownership до completion; renderer не знает STM32/LTDC/DMA handles.
2. Mandatory end-of-frame + exactly one frame ID, request present. STM32 backend synchronizes cache/memory barriers, LTDC swap at vertical blank/reload event, передаёт бэкбуфер в front ownership только когда завершена отрисовка/подготовка. Старый front освобождается только после подтверждения switch. Никакой записи в front while active scan-out; на missed frame deadline повтор предыдущего frame ID, не torn render.
3. PC backend сохраняет такой же RGB565 logical image (Qt/SDL output blit/nearest upscale допустим), present semantics моделируются логически; simulator не моделирует физические VSYNC/FMC. RP2040/SPI legacy может быть tile sink, не требовать AXI/full double buffer от API; отдельный target profile.
4. Debug status: frame_rendered, unique frame_presented, repeated, deadline missed, vblank timestamp, render/update timings, cache/allocated bytes; counters monotonic и tagged backend/profile. Audio/storage latency/test integration измерять вместе с графикой.

Целевые targets: PC host + STM32 first; RP2040 как legacy/reference, RP2350 / ESP32-P4 экспериментальные backend позже. Qt не включать в portable engine/runtime, FreeRTOS/STM32Cube HAL нельзя включать в shared parser/math/scene core.

## 5. Golden fixture и ownership (согласование с Desktop и QA)

Два bundle различаются задачей, используют **один** codec/loader и declared feature/profile.

### 5.1 S1-SMOKE (кандидат)
- Исходный scene project, оригинальные assets (выпеченные plane/cube/pyramid), stable IDs/material flat colors, start pose + projection parameters, sample input trace with tick, expected target selection/action.
- Действия: старт/неподвижность; движение примитива; Interact→переключить движение/цвет (проверить state и изображение), повторное действие восстанавливает состояние; отсутствие target — no-op; событие не повторяется между render frames.
- Manifest: source schema/wire/profile revisions; compiler/runtime commit; fixture hashes, exact expected image bytes/hexdump/CRC; expected decoded node/resource counts and IDs, notable key tick transforms/material/behaviour enabled; independent reference RGB565 snapshot(s) + agreed compare policy; data-to-render semantics одинаковы.
- Negative fixtures: truncated image, corrupt header/CRC, offset+size overflow / overlap, unsupported required type/version/feature, too many nodes/decoded bytes, invalid vertex index or unknown node/material reference, unsupported trigger, zero duration/overflow transform. Отказ с error class до data access / mutation, no crash/OOB. CI loaders ПК tests and embedded later; assertions/lint alone не evidence.
- Принять только после common compiler produces fixture deterministic bytes (согласовать исключаемые volatile metadata), runtime decode matches semantic expectations на PC и STM32, одна trace даёт совместимое state; reference render сравним в согласованном tolerance if different optimized paths. Не делать фрейм-регрессию только с файла, сгенерированного тем же кодом, без independent expected/checks.

### 5.2 S1-PERF (проект QA, не freeze)
QA предлагает один сценический workload: plane 8×8 tiles (128 tris), 12 cubes (144) + 8 pyramids (48) + 4 octahedra (32) = 25 objects / 352 исходных tris, 8 moving, 4 interactive; 4 процедурные RGB565 texture 64×64, native 320×240; recorded fixed tick trace, unique frame IDs. Все количества/размеры textures — **предложение**, кроме уже принятых resolution и 30/60 goals. Число исходных tris != число видимых/pixels/overdraw на кадр. Research/FW уточняют fixture, Desktop author/compiler выпускает deterministic pack, QA закрепляет manifest/route и acceptance; автор выбирает, считать ли текстурный PERF обязательным на этом milestone.
- **30 FPS minimum:** считать действительно новые **показанные** frames / elapsed time по одинаковому replay (не число render-loop итераций и не panel refresh), на реальном STM32 в задекларированной конфигурации с анимацией и input. QA фиксирует steady-state observation interval/warm-up до испытаний, per-frame timestamps, p50/p95/p99, missed/repeated frames/underrun, memory high-water mark, workload hash, board rev, firmware hash, clocks/mode, debug/release, SDRAM DNP/installed. Не считать одного короткого пика, fps on PC или FPS из расчётного bandwidth доказательством.
- **60 FPS stretch** — по той же методике, тому же fixture и profile, не менять сцену или разрешение без нового manifest.
- Раздельно SMOKE functionality, flat PERF, textured PERF, audio/storage contention results и error recovery. Результат с иной feature конфигурацией не должен рекламироваться как соответствие 30 FPS на принятом профиле.

### 5.3 Ответственность и передачи

| Команда | Deliverable | Кто принимает / критерий |
|---|---|---|
| Contracts/lead | baseline ID, canonical units/IDs/tick/input/scene semantics, wire byte layout/profile/compat policy, linked docs | Firmware + Desktop + QA review и решение координатора, не DRAFT. |
| Desktop | Qt source editor Windows/macOS (минимально scene edit/move/interact properties), **один** CLI packer, inspector/preview source+manifest, reproducible golden bytes; host builds | Firmware validates same image, QA compares independent expected; GUI позже после packer+loader, не блокирует core. |
| Firmware | common loader/parser, portable state/update/render, host adapter + STM32 HAL; frame ID counters, bounded memory, actual device results | Desktop uses runtime preview and tests; QA test execution, hardware-specific device bring-up не раньше ICD/clock/board readiness. |
| Hardware | Display ICD, exact panel/timing/power/connector, CPU board rev + .ioc review, measured signal/power/stability | Firmware configures platform, QA validate. **Без panel pinout/clock утверждения PCB не заказывать**. |
| Research | representative geometry/texture/overdraw workload, target profile budget, optimizations measured | QA checks same fixture/trace; changes affecting wire feature/precision via Contracts. |
| QA | independent expected fixtures/invalid vectors, recorded run IDs/timing, comparison policy (exact or approved tolerance), regression logs/malformed handling | Lead can certify function vs performance separately; не freeze wire by itself. |

## 6. Критерии совместимости и открытые решения

Compatibility gate для версии **одной** scene/container: deterministic identical bytes host Windows/macOS; packer output читается тем же runtime parser PC/STM32, identical logical state на checkpoints по trace, одинаковая semantics action; image regression exact для reference path либо явно утверждённая tolerance для оптимизированного math; unsupported features/version → explicit reject; no OOB/allocation overflow; correct rendering/scan-out separately tested. Интерфейс дисплея и framebuffer layout не является частью file ABI кроме canonical RGB565 data и declared target dimensions/features.

**До freeze/реализации:**
1. Firmwares/Desktop/Contracts: world/camera orientation, transform/rotation encoding/quantization, fixed update tick, movement interpolation and edge/action target policy; actual supported first material features, collision scope. Утвердить минимальные source schema и wire layout; Qt version, build/licensing — Desktop/author.
2. QA/R&D/Firmware: финальная representative scene и route + target profile (peak/steady working memory, visibility/assets/texture features, unique frame measuring). 30/60 goals уже утверждены; длительность/thresholds p95/99 не назначаем за QA.
3. Hardware: выбрать конкретную панель и согласовать Display adapter interface, supply/panel timing, LTDC pin/AF/clock и DNP SDRAM map; проверить CPU package pinmux, резерв GPIO, .ioc/errata. Exact NOR/cart geometry и programmer transport независимы от SMOKE host, но блокируют картридж на железе.
4. Lead согласует review: contracts draft → accepted semantics/layout → golden CI on PC + shared parser → bring-up STM32 → same test fixture on board → measured FPS → редактор/SDK. G1 hardware и host-only G3 по S0 параллельны; до работающего стенда не обещаем hardware performance, не разворачиваем весь runtime/editor.

**Статус передачи:** этот документ — согласованный с направлениями обсуждения Desktop/QA/HW черновик, не их формальная подпись. Ни ABI, ни точный pinout, ни scene IDs/geometry, ни новые threshold кроме требований автора этим документом не утверждаются.
