# QA — S0: критерии готовности и тестовая матрица

**18.12.2026 · ветка `dev/qa` · статус: предложение к утверждению.** На S0 QA не меняет код, CI, форматы и pinout. Числа ниже, кроме уже утверждённых целей проекта, — кандидаты для согласованных тестов; это не измеренные характеристики.

## 1. Что проверено на общей базе

Прочитаны [архитектура](../../ARCHITECTURE_V02_RU.md), [CPU Board](../../CPU_BOARD_REV0_RU.md), [правила отделов](../../TEAM_WORKFLOW_RU.md), README, CMake, `tests/renderer_test.cpp`, `tests/run.sh`, `.github/workflows/build.yml`, заголовок Renderer. База: `dad3d1daf9c644663804d83903cb3c09f00f6c5a`.

- Фактически подтверждено GitHub Actions: [run 50279811567](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/actions/runs/50279811567), оба jobs `native` и `rp2040` завершились success. Нативный C++17 runner с GCC, ASan/UBSan, `-Wall -Wextra -Werror`; cross-build Pico SDK 2.0.0, pico_w, Release, вывод размера ELF.
- Имеются инварианты/барьерные значения края полосы и depth, fixed math/camera/RGB565, закраска без щелей, видимость и winding, near/far clipping, порядок глубины, malformed indices, ёмкость, seeded random geometry. Random-тест проверяет отсутствие выявленных ASan/UBSan ошибок, но не попиксельную правильность. Тестовая сцена и CPU-рендерер пока без текстур; отсутствует golden corpus для нескольких backend, отдельный тест DMA ownership/кэша, парсер картриджа, проверка сборки STM32 и независимый тест декодирования образов.
- Проверены сведения CI через GitHub, самостоятельно сборку/тест не перезапускал. Ни физического DevKit, ни STM32 FPS, ни фактических токов, ни подтверждения электрической совместимости нет. Зелёный legacy CI — обязательный минимум для общих изменений, но не разрешение на изготовление PCB и не доказательство готовности STM32.

## 2. Gates разработки

| Gate | Артефакты и критерий выхода | Кто поставляет / кто проверяет |
|---|---|---|
| G0 ARCH freeze | Утверждены ADR и ICD платы/дисплея/картриджа/аудио/питания; артикулы, версии datasheet и errata, выбранный полный order code MК, CubeMX .ioc + полный pin report/clock tree/DMA, сверка с физическим корпусом; матрица всех режимов, запас пинов, бюджет SRAM/Flash и владение DMA/IRQ/IPC; у несогласованных пунктов owner + blocker. | Hardware/Contracts/R&D; QA проверяет трассируемость; Александр утверждает ключевые решения. |
| G1 Release to fabricate | Altium исходники и библиотеки, ERC/DRC без необоснованных ошибок (waivers документированы), pin-map MCU ↔ schematic ↔ netlist ↔ ICD, BOM с DNP SDRAM, реальный stackup/правила SI/USB, footprint/STEP/ориентация, power tree/current/thermal budget, Gerber/NC Drill/assembly files и testpoint/bring-up plan. Peer review двух функций: аппаратная и firmware. Подписанный release manifest, номер ревизии платы. | Hardware, Firmware, QA; владелец подтверждает производство. |
| G2 DevKit bring-up | Поэтапно G2.1–G2.5 (ниже); повторяемый стендовый протокол на согласованной конфигурации, логи и измерения. Ошибка вводит систему в безопасное диагностируемое состояние. Не заявлять успешное питание/SDRAM/LTDC до физической проверки. | Hardware + Firmware; QA независимый протокол/повтор. |
| G3 Engine/runtime | Baseline host/RP2040 без регрессий, STM32 cross-build и согласованные RAM/stack budgets; тестовые кадры/переносимость, frame time и память на реальном DevKit. Формат сцены/asset принят; прозрачный отчёт о незавершённых функциях. | Firmware + R&D; QA golden/benchmark gates. |
| G4 Vertical slice | Один оригинальный проект сцены → CLI deterministic pack → programmer → фактическая Flash → runtime load/validate → изображение/ввод/звук. Один набор fixtures для desktop, shared parser, firmware и PC simulator. Ошибочные данные не приводят к зависанию/выходу за границы. | Desktop + Firmware + Contracts; QA end-to-end. |
| G5 Pilot/release | Повтор на нескольких экземплярах выбранного HW rev; длительная работа, безопасное питание, traceability платы/прошивки/картриджа/SDK, производственный тест каждого комплекта, BOM/себестоимость по факту, лицензии. | Весь проект; отдельный release sign-off. |

Для каждой проверки в отчёте: ID, commit SHA, HW rev/серийный номер, дата, конфигурация/частоты/версии инструментов, fixture/seed, ожидаемое/фактическое, PASS/FAIL/BLOCKED/NOT RUN, ссылки на логи/осциллограмму. Не заменять результаты описанием методики.

## 3. G2: стендовая проверка, последовательность

| Тест | Проверяемый факт |
|---|---|
| G2.1 питание, reset и SWD | До включения контроль сборки, коротких замыканий, полярности, токовый лимит. Отдельно CPU с SDRAM **DNP**: измерить все rails, ток и VCAP по паспорту выбранного МК, boot/recovery, ST-Link, repeat cold/warm reset; проверить отсутствие подпитки выключенного модуля; минимальный UART/clock/timer test. |
| G2.2 память | Внутренние SRAM/ITCM/DTCM/AXI — адресный и pattern test в допустимых областях, linker map и stack watermark. Две RGB565 страницы по 150 КиБ в подходящем для LTDC банке (кандидат AXI SRAM), отдельные DMA/shared buffers. DNP: FMC init отключён, загрузка без SDRAM. Вариант с установленной SDRAM — отдельно: walking ones/zeros, адресный alias/pattern test, refresh/выдержка, burst, повторное чтение с LTDC нагрузкой, разные допустимые частоты/температуры/питание по datasheet. Не считать DNP подтверждением внешней RAM. |
| G2.3 LCD и ввод | Фактический LCD datasheet, 320×240, RGB565 color bars, шахматное поле, однопиксельная линия, края кадра, проверка цветовых каналов/ориентации. Измерить PCLK/DE/HSYNC/VSYNC, polarity/porches и panel refresh, сравнить с допустимыми таймингами. Атомарный swap на VBlank; повтор старого кадра без tearing при намеренно задержанной отрисовке; счётчики LTDC FIFO underrun и ошибок; RX/TX DMA/cache stress, запрет записи в front buffer. Все кнопки по таблице ICD, ADC min/center/max, dead zone, debounce и одновременные нажатия. |
| G2.4 носитель/USB/programmer | При отключённом питании модулей — смена картриджа; без горячей замены. Картридж отсутствует, неизвестный JEDEC ID, поддерживаемый чип, проверка erase/program/read-back/CRC и байт-в-байт; защитные тесты на отключение USB во время записи и повторную запись; адреса на границе 16 МиБ для выбранного 32–64 МиБ NOR; убедиться, что основной MCU и programmer не питают один картридж одновременно. USB enumerate/reconnect/recovery на поддерживаемой ОС. |
| G2.5 аудио A/B | Эквивалентная нагрузка музыка+эффекты+активный рендерер; p95/p99 frame time, задержка команды, PCM underrun/overrun/reset counters, частота Fs/каналы, воспроизводимый эталонный звук, ток. Для M4 — HSEM/mailbox и D-cache sync, для внешнего MCU — flow control, обработка busy/timeout/recovery. Исключить конфликт драйверов и двух мастеров Flash. |

Предлагаемый начальный короткий smoke-test — 10 холодных/10 тёплых стартов, 10 минут непрерывного LCD swap и устойчивого ввода без ошибок; интегрированная нагрузка/аудио — 30 минут. Эти интервалы не заменяют длительные квалификационные испытания. Финальные токи, температурные ограничения, погрешность ADC, latency budget, частоты и допустимые тайминги определяются документацией компонентов и владельцем проекта.

## 4. G3: справедливые критерии рендерера и профилирование

Профили: 320×240 native, остальные только как отмеченные экспериментальные режимы. Сцены: плоский baseline / текстурированный low-poly оригинальный уровень / overdraw stress. Для каждой фиксируются geometry/frame (треугольники до/после clipping, dropped/invalid), assets, траектория камеры, длительность/seed, целевое разрешение, настройки текстур и audio backend. Не сравнивать FPS разных сцен/малоразмерной картинки как одну скорость.

- Correctness: независимые golden fixtures для camera/frustum/clipping, near/far, depth order, shared edge и band boundaries; texture sampling/UV и перспектива после реализации; одинаковые ресурсы на headless PC и MCU, согласованный допуск пиксельной ошибки заранее. Не использовать сам проверяемый рендерер как единственный источник правильности эталона.
- Capacity: индекс/размер/overflow, неверная сцена, выход за лимит vertices/triangles; детерминированная ошибка/статистика, без порчи кадра и SRAM. No new/malloc в frame/ISR; stack watermark, memory budget per bank и измеренное high-water; D-cache clean/invalidate/barrier проверять нагрузкой, а не только чтением map.
- Performance: отделить completed unique rendered frames/s от refresh дисплея. Измерять setup/transform, raster, texture/cache, present/swap, p50/p95/p99 frame time, LTDC/FIFO errors, dropped frames; steady state после warm-up; raw time series и repeat. Для утверждённой текстурной сцены **30 FPS — цель**, 60 FPS — приоритет, не обещание. Предложение для согласования p95 frame time ≤33,33 мс для базового профиля, ≤16,67 мс для stretch; дополнительно sustained unique frame rate, нулевые необъяснённые dropped/invalid/underrun. Если не достигнуто — зафиксировать bottleneck/degradation profile, не рекламировать успех.

## 5. G4: общий контракт сцены/картриджа

Contracts задаёт идентификатор формата, версии и политику совместимости, endianness/тип чисел/координаты/UV/texture byte order, длины/смещения/выравнивания секций, лимиты ресурсов по профилям, checksum scope, обязательные поля, коды ошибок. Не читать host C/C++ struct как wire format; CRC проверяет целостность, не гарантирует безопасность. Изображение/сцена без произвольного машинного кода на M0.

Набор fixture (один commit, версия и SHA-256 manifest): minimal valid, representative textured, max valid, invalid magic/version, corrupt checksum, truncated/oversize/header, overlap/misaligned offset, integer overflow в count×size, out-of-range index, неизвестный обязательный/необязательный section, адресная граница Flash. Desktop CLI pack одинакового исходника выдаёт побайтово идентичный образ (либо документированный детерминированный canonical hash); inspector и firmware используют согласованные версии и коды ошибок. Programmer readback совпадает с образом; runtime не зависает, не исполняет непроверенный payload и выдаёт понятный статус ошибки. Проверять parser fuzz (ASan/UBSan) и аппаратные сценарии отдельно. На end-to-end тесте: известные действия пользователя и исходная камера, ожидаемая проекция/изображение/состояние сцены, конкретный звук, файл + логи + эталон.

## 6. Приоритетные улучшения тестов (после G0, не выполнены в S0)

1. **QA-T01 — переносимый golden/capacity harness.** Разделить существующий большой main на независимые именованные случаи, оставить sanitizer run; добавить детерминированные known-good сцены с golden/reference, экстремумы fixed-point, все шесть frustum planes, частичную последнюю полосу при иных разрешениях, границы лимитов и fuzz-seed/воспроизведение. CI GCC/Clang, explicit asserts active; legacy RP2040 cross-build сохранить, STM32 build после стабильного toolchain/.ioc/linker. Приёмка: одинаковые fixtures и отчёт по профилям, тесты падают при преднамеренной порче ожидаемого pixel/depth и при пограничной ошибке; .elf/map/size сохранить как CI artifacts. Не менять существующую архитектуру ради тестов без Contracts.
2. **QA-T02 — contract/asset fixtures + parser fuzz и E2E smoke.** Ввести после согласования версии формата общий corpus valid/invalid и round-trip readback; тестировать shared parser на host с ASan/UBSan + seeded fuzz, desktop serializer против byte fixtures, simulated corrupted Flash и ошибки ресурсов. Приёмка: один и тот же corpus в desktop и embedded test build, ни одного memory/sanitizer нарушения, стабильные согласованные error codes/error budgets, deterministic pack. HIL после сборки стенда; аппаратная проверка не заменяется зелёным host CI.

## 7. Что требуется для следующих задач

- Hardware: утверждённые MCU/package, панель и datasheet, SDRAM footprint/артикул DNP, ICD pin/rail/connector, testpoints, .ioc и hardware rev; точные критерии допустимых токов/напряжений/таймингов.
- R&D: фиксированные сцены и нагрузочные профили, метод измерения; явное решение по target 30/60 с frame-time budget.
- Firmware: сборочный контракт toolchain и linker/memory map, ownership DMA/cache/IPC, API для host/HIL instrumentation; формат сцены не разрабатывать отдельно от Desktop/Contracts.
- Desktop/Contracts: единая версия cartridge/scene/API, fixture corpus, error codes, programmer transport, способ детерминированной сборки; установить правила совместимости версий.
- Александр: 1) утвердить ли профиль 30 FPS + эксперимент 60 FPS и p95 в качестве первоначального performance gate? 2) выбор CPU H745IIT6 и конкретной панели — предшествует G1; 3) определить сборки/режимы DevKit для обязательной длительной проверки. QA рекомендует не утверждать pinout/заказ PCB до G0/G1; прошивки и приложение могут параллельно готовить только тестируемое общее ядро/контракты (без фиктивных hardware PASS).

**Следующий шаг QA:** согласовать gates с координатором и Contracts, после утверждения принять QA-T01 как первый коммит к тестам. Этот S0-коммит меняет только документацию QA — не код, не CI и не архитектурные решения.
