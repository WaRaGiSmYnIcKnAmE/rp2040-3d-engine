# Firmware / engine — S0: аудит и план переноса

Дата: 18.12.2026. **Статус:** проектное предложение для согласования командой. Исходники и конфигурации сборки не изменены. Это не готовая прошивка STM32 и не результаты стендовых испытаний.

## 1. Контекст и ответственность

- Основная цель: STM32H745 (рекомендуемый H745IIT6 LQFP176 — до утверждения аппаратной командой); M7 выполняет render/runtime, LTDC выдаёт RGB565 320×240, M4 либо внешний аудио-МК обрабатывает звук, QSPI NOR-картридж. SDRAM предусмотрена DNP; v0 работает только с внутренней SRAM.
- Сохранять единое C/C++ ядро для ПК, STM32H7 и экспериментальных RP2040/RP2350/ESP32-P4. Не обещать аппаратную совместимость плат, одинаковую производительность или нативный игровой ABI между МК.
- Владелец firmware: код runtime, portable API движка, платформенные драйверы и bring-up; программная часть программатора/аудио, контракты с desktop/editor и hardware. Общий формат ресурсов и протоколы — совместно с соответствующими владельцами, через ADR/ICD.
- Текущий код читается из `dev/firmware`; изменения PR #1 уже видны в базе этой ветки, сам PR на момент проверки оставался open. Следовать актуальной архитектуре [v0.2](../../ARCHITECTURE_V02_RU.md) и [CPU Board Rev0](../../CPU_BOARD_REV0_RU.md). Не слить в master, не фиксировать непроверенный pinout.

## 2. Что фактически есть в коде

| Компонент | Состояние | Риск / вывод |
|---|---|---|
| `engine/Renderer.cpp`, `Renderer.h` | Portable C++17: Q16.16, clipping 6 плоскостей, перспективный проектор, culling, Q4 subpixel, reciprocal depth, band binning, band height 16; `prepare()` и `renderBand()`; максимум 1024 vertices/mesh и 1024 подготовленных треугольника | Не зависит от Pico SDK и переносим; глобальные статические кэши, stats и настройки камеры делают его singleton и не гарантируют реентерабельность. Вынести контекст/рабочую память; сохранить baseline до оптимизации. |
| `Defines.h`, `Renderer.h` | Константы 320×240 compile-time; полосы полноширинные | Стартовый профиль годится. Сделать конфигурацию render target/stride/viewport явной, не менять координаты и tie-break без новых tests. |
| `Mesh.h`, `Vertex.h`, `Object.h`, `Scene.h` | Mesh хранит std::vector вершин, signed int indices, RGB565 triangleColors, есть UV; Scene хранит до 100 Object* | UV не участвуют в rasterizer: текущий рендер плоский. Векторы/указатели запрещены в сериализации; разделить authoring и runtime view над validated asset storage, выделять память исключительно в init/load (в будущем — фиксированные пулы). |
| `3d-renderer.cpp` | Pico SDK, время, две тестовые меши, HUD и band DMA прямо из main | Разделить демонстрацию, game loop и презентацию; сейчас это демонстрационный цикл, не ROM loader/игровая ОС. |
| `ILI9341.cpp/.h` | SPI/DMA, ownership до wait(), фиксированные pins и RGB565 | Сохранить только как legacy platform/rp2040, не подключать к STM32. Для LTDC передавать backbuffer напрямую контроллеру вместо SPI-копирования. |
| `CMakeLists.txt` | Единственная Pico SDK-конфигурация + embedded ELF; SDK 2.0.0, C11/C++17 | Выделить независимый CMake target и presets. Portable engine должен собираться без загрузки Pico SDK. |
| `tests/renderer_test.cpp`, `tests/run.sh`, `.github/workflows/build.yml` | Native ASan/UBSan, ARM CI; тесты fixed math, clipping, depth, seams, invalid indexes, limits и seeded random | PR #1 сообщает о прохождении; ветку S0 заново не компилировал, hardware FPS не измерен. Добавить golden images/CRC, лимиты allocator, tests invalid/truncated cartridge и backend conformance. |

**Точный вывод:** не переписывать ядро по ощущениям и не подменять software 3D GPU LTDC/DMA2D. PR #1 даёт корректную рабочую основу flat shading, но ещё не текстурированный движок и не консольный runtime. Фиксированный Q16.16 — эталон, а не обязательный fastest вариант для M7 с FPU; альтернативный float/ SIMD/ASM допускается только после замеров и сопоставления изображений.

## 3. Целевое дерево кода (проектное предложение)

```text
engine/core/         # portable geometry, clipping, raster, color, stats, memory workspaces
runtime/             # state machine, input map, asset service, game logic, diagnostics
shared/              # cartridge/protocol schemas and codecs, versions, CRC, no C struct dumps
platform/pc/         # headless tests + optional SDL desktop preview, file-backed cartridge
platform/rp2040/     # Pico SDK, SPI LCD, retain baseline
platform/stm32h7/
  common/            # board config, memory map, startup clock/IPC
  m7/                # main/render, LCD LTDC, DMA2D, QSPI, input/USB
  m4/                # IPC + audio mixer/SAI/DMA
platform/rp2350/     # later support; backend experiment
platform/esp32p4/    # later support; backend experiment
firmware/audio/      # external MCU audio backend B
firmware/programmer/ # separate USB cartridge programmer candidate
tests/               # native/unit/golden/fuzz/integration + bench procedures
demos/               # scenes/test data (own assets, permitted licenses)
```

**Принципы:** core не включает vendor headers и не обращается к GPIO, DMA, file paths, OS timers. Platform owns DMA and buffer lifetime, runtime owns scene/play state. CMake собирает portable library и отдельные platform executable targets. C++17 пока сохраняем; bare-metal + кооперативный scheduler/ISR+DMA для bring-up, RTOS только если доказана необходимость. Ошибки возвращаются кодами, динамическое выделение в кадре/ISR отсутствует. Общие структуры для двух ядер/файлов — fixed-width types, endian codec, нет ABI-зависимого `reinterpret_cast`.

### Проектные интерфейсы, не согласованный ABI

| Интерфейс | Семантика |
|---|---|
| `Display` | acquire/backbuffer или полосовой target, submit/present, wait/notification, width, height, stride, format, capabilities; не возвращать buffer, пока hardware им владеет. Contract позволяет full-frame и stripe backend раздельно, не заставляет RP2040 выделять 300 КиБ. |
| `Render` | `prepare(context, scene, camera)` → `renderBand(context, target, scratch, band)`; context/workspace принадлежат caller; mutable state только в рамках определённой фазы. |
| `Clock/Profiler` | monotonic ticks/us, timestamp, counters; frame CPU time, present latency и physical refresh — раздельно; DWT CYCCNT как дополнительный измеритель M7 с wrap-handling. |
| `Input` | snapshot кнопок, 4 осей, timestamps; deadzone/debounce/calibration вне hardware ISR. |
| `AssetReader` | bounded read(offset,len), size/capabilities, ошибки, optional async/prefetch; QSPI/file-backed одинаковая семантика. Loader сначала проверяет header/размер/CRC/offset/limits, после — выделение. |
| `Audio` | Одинаковые play/stop/mix/control + stats/underrun, backend M4 или внешний MCU; M7 владеет NOR, не допускать второго flash master. |
| `Logger` | неблокирующие или bounded очереди, диагностические коды/счётчики; printf не в ISR/hot path. |

## 4. STM32-профиль v0 — минимум RAM и кадрового обмена

Пока это **памятевой бюджет, не утверждённый .ld**:
- AXI SRAM 512 КиБ: два RGB565 кадра `320×240×2=153600 B` каждый, 300 КиБ в сумме. Остаток банка 212 КиБ. Выравнивание на 32 B как минимум для D-cache maintenance; проверка linker map, DMA accessibility и реального расположения.
- Переиспользуемый 16-строчный Z-band: 10 КиБ. Для LTDC пишем цвет в backbuffer строками, не выделяем два цветовых band сверх кадра.
- Geometry cache по текущим оценкам README около 94 КиБ на native; измерить фактический target. При условии размещения в AXI вместе с кадрами и Z остаётся около 108 КиБ до остальных данных, поэтому не считать весь «1 МБ» единым свободным блоком. Geometry/caches при измерениях могут размещаться в иных доступных банках; M7-only hot data/code — DTCM/ITCM при подходящем размере и модели доступа. Не помещать LTDC/обычные DMA buffers туда вслепую.
- Разнести RAM mailbox/M4 stacks/audio PCM; .ld M7 и M4 проверяются на непересечение. shared memory имеет заданного владельца по каждому индексу ring buffer, HSEM/IRQ или flags, барьеры и согласованную MPU/cache policy.
- Предпочесть начальную диагностическую MPU-конфигурацию, в которой coherency однозначна, затем сравнить cacheable write-back + clean с некэшируемым target. При CPU→DMA/LTDC чтении clean нужных линий перед передачей владения; при DMA→CPU записи — требуемые invalidate/maintenance с выравниванием, исключить грязные CPU линии и одновременную запись DMA и CPU в перекрывающиеся cache lines.
- LTDC сканирует frontbuffer; M7 растеризует backbuffer. Submit — запрос reload на vertical blank, swap по подтверждённому событию reload/кадра, не просто после первого IRQ. Пока кадр не готов — повторяем frontbuffer, tearing не допускаем. DMA2D только clear/copy/blend/convert, не 3D triangle GPU. Статистика отдельно по вычислению и present, период панели по её datasheet.
- Два кадра при 60 Гц: полезная полоса LTDC 9.216 МБ/с; замерить arbitration + underflow при одновременном render/DMA2D/QSPI. Если 60 FPS не проходит, исследовать 30 FPS, 160×120 с pixel doubling, ограничение overdraw/triangles; физический видеопоток всё равно 320×240.
- SDRAM DNP: не инициализировать FMC/не читать нераспаянную память; тестировать базовый профиль без неё.

## 5. Bring-up после утверждения интерфейсов/железа

| Gate | Минимальная диагностическая прошивка | Acceptance (предложение для QA) |
|---|---|---|
| B0, board/power | SWD attach, read device/revision, reset/boot, безопасные GPIO и отключённые периферийные силовые линии | Питания/токи/терморежим проверены hardware; ожидаемый ID, recovery после reset; отсутствуют незадокументированные glitches. |
| B1, clocks | CubeMX .ioc и pin/clock report, RCC/PLL/VOS по актуальной errata; UART, 1 Hz GPIO, timer; проверка M4 boot handshakes | UART log содержит target/revision/clock; частота и timer сверены измерением; 100 reset cycles без hang/HardFault. |
| B2, memory | SRAM init/ECC в соответствии с RM, linker map, guard patterns, memory map; проверить отсутствие SDRAM | Map без overlap; guard/canaries; boot и диагностика работают с DNP; stack/heap limits задокументированы. |
| B3, inputs | ADC scan+DMA, debounced buttons, snapshot | Все 4 оси реагируют, нейтраль и границы калибруются; 12/14 кнопок проходят mapping; зафиксированы шум и latency. |
| B4, display | Сначала pattern/цветовые полосы с одной framebuffer; затем DMA2D rectangle и doublebuffer page flip | Геометрия/ориентация и RGB colors корректны, PCLK/DE/HS/VS сверены с panel datasheet; 1000 swap без обнаруженного tearing/underrun; тест conformance на real hardware, измерение FPS отдельно. |
| B5, cartridge | Read JEDEC/SFDP, bounded read, CRC fixture, detect/error; USB/programmer backend сначала отдельно | 10 последовательных чтений образа дают один CRC; corrupted/unsupported/truncated образ отклоняется без записи/аварии; отсутствие карты обрабатывается; addressing >16 MiB — по выбранному NOR. |
| B6, audio A/B | PCM tone без чужих assets, ring buffer/IPC, SAI DMA либо SPI команды; flow control | 10 мин tone+рендер без зарегистрированного underrun при согласованном режиме; p95/p99 frame time, sample rate, latency и ток записаны; никаких одновременных конфликтующих выходов. |
| B7, vertical slice | Один low-poly fixture file → validated loader → draw → input | Тестовый образ, PC и STM32 одинаковые ресурсы, воспроизводимые CRC/golden; бюджет frame time 33.3 мс p95 для согласованной сцены как начальная цель, 16.7 мс p95 — stretch goal, без заявления достигнутого FPS до замеров. |

## 6. Первые две задачи (после review S0)

**FW-001 — вынести переносимую библиотеку, не изменяя изображение.**
- Согласовать минимальный display/render/clock API с architecture/controller и editor.
- Создать portable CMake target; сохранить legacy Pico build; перенести main/HUD в platform/demo слой; зафиксировать поведение existing Renderer. Внедрить явный context/workspace вместо глобальных mutable state поэтапно.
- **Acceptance:** native tests + ASan/UBSan зелёные; без SDK в portable target; CI Pico ELF собирается; CRC RGB565 для существующих детерминированных fixtures совпадает до/после; нет heap allocation в prepare/renderBand; оба backends проходят conformance; исходный benchmark baseline и ARM section sizes записаны. Без новых texture/physics features.

**FW-002 — минимальный STM32H745 CPU-module bring-up skeleton.**
- Блокируется подтверждённым order code, schematic/rev и .ioc/pin/clock map. Разрешено подготовить шаблон только после утверждения контрактов, но ни одной conjectural аппаратной конфигурации не считать ready-to-flash.
- CubeMX + CMSIS/HAL/LL, ARM GCC/CMake (версию фиксировать), M7/M4 linker/boot, UART logging, reset-safe GPIO, timebase и диагностические команды. Потом framebuffer pattern/LTDC по утверждённой панели.
- **Acceptance software:** clean STM32 cross-build M7/M4 без локальных абсолютных путей; map подтверждает отделённые memory sections, SRAM-only/DNP профиль и корректное выравнивание; release/debug ELF+map воспроизводимы по инструкции; обработчики ошибок записывают причину fault. **Acceptance hardware:** B0–B4 по очереди, измерения приложены, без фактической платы — статус исключительно «build/test only». RP2350/P4 в этом шаге не обязательны.

## 7. Зависимости и вопросы для координации

- **Hardware:** утвердить H745IIT6, board revision/mode pins, datasheet/errata, .ioc, физические ADC, reset/boot, clock/rail sequence, LCD panel timings/polarity; выбрать NOR и addressing/erase/write/verify, cartridge power-up/detect; M4/ExternalAudio конфигурация выбора/питания. Никаких фиксированных частот и GPIO из черновика без hardware review.
- **Editor/toolchain:** согласовать versioned cartridge manifest + section table в shared; координаты +Z forward/+Y up текущего engine, winding, units/quantization, color RGB565, texture layout/UV, limits; PC fixture и CLI exporter должны использовать один parser contract с runtime. Первым форматом простая статическая сцена и ресурсы, не исполняемый байткод/нативный код.
- **QA/integration:** версия тестовой сцены + golden CRC, frame p50/p95/p99, dropped triangles, overdraw, RAM high-water и I/O/audio underflow отдельно; воспроизводимый CI и доказательства bench acceptance.
- **R&D:** на равной геометрии сравнить baseline Q16.16 с M7 float, texture addressing/interpolation, bandwidth profile; определить scene budgets измерениями, не подменять исследование новым API.
- **Вопросы:** утверждаем C++17 + ARM GCC/CMake и осторожный bare-metal first? Какой конкретный дисплей/тайминги и какой формат NOR? Формат Scene v1/ICD кто утверждает? Согласовать базовую/нагрузочную reference fixtures до оптимизации. Открытый front/back ownership API с альтернативным streaming backend; вариант аудио A/B оставить исследовательским.

## Источники и границы проверки

- [PR #1](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/pull/1) — рендер v0.2 и заявленные тесты. Код проверен чтением в `dev/firmware`; hardware не тестировали.
- [ST RM0399](https://www.st.com/resource/en/reference_manual/rm0399-stm32h745755-and-stm32h747757-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) — memory/clock/IPC/peripherals.
- [ST AN4839](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-stmicroelectronics.pdf) — cache coherency.
- [ST AN4861](https://www.st.com/resource/en/application_note/an4861-lcdtft-display-controller-ltdc-on-stm32-mcus-stmicroelectronics.pdf) — LTDC и синхронизация буферов.
- Перед реализацией сверить конкретный order code, errata, board schematic, .ioc и выбранные datasheets. Приведённые критерии и интерфейсы являются проектными предложениями; сроки, FPS и выбор backend не заявлены как достигнутые.
