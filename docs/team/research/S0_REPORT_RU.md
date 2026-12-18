# R&D — стартовый отчёт S0
18.12.2026 • Research • статус: предложение к архитектурному review (не результаты стенда).

## База и ограничение

Исходный контекст: [архитектура v0.2](../../ARCHITECTURE_V02_RU.md) и [CPU Board Rev 0](../../CPU_BOARD_REV0_RU.md). STM32H745, общий portable engine, LTDC/RGB565 320×240, целевой профиль 30 FPS / stretch 60 FPS, два аудиобэкенда, NOR-картридж. Корпус IIT6/LQFP176 — рекомендуемая замена ZIT6 (предстоит утверждение). SDRAM x16 с первого PCB, но DNP в M0. Никаких измеренных FPS, BOM или гарантий актуальной доступности здесь пока нет.

## R-01 (P0) — физическая совместимость pinmux / тактирования / памяти / панели

**Риск:** 118 назначений в проектном LQFP176 оставляют 2 свободных GPIO; одного отсутствующего либо несовместимого сигнала достаточно, чтобы сменить pinmux, панель или корпус. Дополнительно SDRAM, RGB, QSPI и питание нельзя верифицировать только машиночитаемой таблицей AF.

**Что проверено по первичным источникам:** DS12923 Rev 3 (таблицы 8/9 и рисунок LQFP176), RM0399 Rev 4 (главы RCC, FMC, LTDC, QUADSPI, ADC), AN4938 (питание), ES0445 Rev 6. В ES0445 §2.13.1 обнаружена конкретная ловушка: обращение к регистрам LTDC при отключённом pixel clock может остановить устройство; сначала включить pll3_r_ck, затем интерфейс регистров LTDC. Учитывать актуальность errata и конкретный silicon revision.

**Метод:**
1. Hardware выбирает действительные артикулы до заказа (IIT6, SDRAM x16/32 МиБ кандидат, конкретный TFT/FPC и коннектор). Для LCD выписать RGB bit mapping, I/O напряжения, polarity/setup/hold, pixel clock и пределы H/V porch, подсветку, init sequence. 400×262 при 60 Гц — лишь иллюстрация PCLK 6,288 МГц, не настройки панели.
2. Создать и сохранить настоящий .ioc с выбранным корпусом: pin/AF, clock tree, PLL, DMA/DMAMUX и выбранные режимы питания. Сверить автоматически с таблицами DS12923, отдельно специальное питание, NRST/BOOT, VCAP, USB, ADC analog-only.
3. Review ICD CPU ↔ carrier, Display и Cart. SDRAM только локальная (не по шлейфу); не отдавать её DNP GPIO другим функциям; проверить stackup, логику разъёмов, последовательность включения и тестплощадки. На стенде сначала включение без SDRAM, после её установки проверка всех адресов memory pattern/refresh.

**Критерии:** ноль конфликтов pin/AF и неподтверждённых обязательных пинов; все рассчитанные тактовые частоты, напряжения и тайминги внутри datasheet, документированные применимые errata и workaround; .ioc/review/PCB release gate подписаны Hardware/Firmware/QA; выбранная панель даёт устойчивый вывод тестового изображения и 60 Гц при фактических её таймингах (если поддерживает 60), без underrun и с зафиксированной осциллограммой. SDRAM не является блокером M0, но footprint и FMC должны быть полноценными и прошедшими review.

**Зависимости:** Hardware (BOM, pinmux, ICD, схемы); Firmware (.ioc, clock init, LTDC test); QA (bring-up checklist). Блокирует разводку и покупку платы.

## R-02 (P0) — кадровый бюджет и борьба за память

**Риск:** LCD работает на 60 Гц, но CPU ещё не доказал 30 FPS рендеринга; LTDC, DMA2D, M7, QSPI и DMA — конкурирующие мастера общей памяти. RM0399 §2.2.3 подтверждает общий AXI interconnect. AN4839 подтверждает 32-байтовые линии cache M7; некорректное владение буфером/maintenance может дать устаревшие пиксели.

**Расчёт:** 320 × 240 × 2 = 153 600 Б = 150 КиБ; два color buffers = 300 КиБ. В AXI SRAM 512 КиБ остаётся 212 КиБ до иных аллокаций. Полный Z16 дополнительно 150 КиБ, оставляя 62 КиБ в том же банке. Тайл 16×16 с Z16 = 512 Б (без bin list); полосовая/тайловая организация нужна именно из-за RAM, но геометрию, сцены и текстуры учитывать отдельно. LTDC видимая полезная нагрузка 60 × 153 600 = 9,216 МБ/с; это только поток RGB565, не суммарная нагрузка AXI. При M7 480 МГц весь бюджет 30 FPS — 16 млн циклов (208 циклов/пиксель), 60 FPS — 8 млн (104 циклов/пиксель), включая всю работу за кадр; при overdraw 1,5× для 60 FPS остаётся максимум 69 циклов/фрагмент без вычета остальной работы.

**Метод:**
- DWT CYCCNT на M7 (с корректным учётом wrap) измерить отдельно transform, clip/bin, raster/Z, texture fetch, cache clean, DMA2D, present wait и полный frame. LTDC: переключать front/back только на vertical blank, счётчик завершившихся swap, IRQ underrun. Двойной буфер 32-байтово выровнен; определить владельца каждого, корректные clean/invalidate/barriers/memory region. Не класть DMA-буферы в недоступную TCM. Прогнать cache-on/off, CPU vs DMA2D fill, AXI vs SDRAM (после установки), texture cache on/off и сравнить.
- Portable host renderer выдаёт golden images; предложенная стабильная benchmark-сцена — текстуры RGB565, 1 000 треугольников, до 1,5× overdraw, детерминированная камера. Числа и asset budget уточнить с автором/Editor, не обещать автоматически такой уровень. Добавить стресс-сцену с малой геометрией/высоким overdraw и отдельно геометрический тест.
- Профили 320×240 vs 160×120 (2× upscale) и 240×180 (scaled); нагрузка сначала без аудио/картриджа, затем с постоянной QSPI-читалкой + аудиостримом и повторить с M4 и внешним MCU. Записывать builds/clock, compiler flags, p50/p95/p99/max, число пропусков кадров, моделирование SRAM и отношение рендер FPS к частоте LCD, ошибки DMA2D/LTDC, underrun аудио.

**Предлагаемые критерии M0:** все golden test корректны; выходная частота LCD соответствует заявленному режиму; в контрольной согласованной сцене в native 320×240 p95 полного frame time ≤33,33 мс и не менее 30 уникальных кадров/с за длительный прогон; пропуски задокументированы, 0 tearing/FIFO underrun/ошибок DMA/аудио, 30 минут. Stretch 60 уникальных кадров/с и p95 ≤16,67 мс с теми же условиями. Не считать повторяющиеся scanout кадров за FPS. Если native 30 не достигается — профилировать до выбора SDRAM или уменьшения геометрии/разрешения. При необходимости утвердить отдельные budgets для game loop и worst-case frame time.

**Зависимости:** Firmware (portable renderer, tester и DWT, LTDC/DMA2D, QSPI/M4); Desktop (экспорт фиксированного сцены / golden); Hardware (Nucleo или DevKit, LCD, SDRAM); QA (benchmark runner, лог и критерии). До реального стенда возможно подтвердить лишь host correctness/estimated limits.

## R-03 (P0) — надёжный NOR-картридж/asset streaming

**Риск:** на 32–64 МиБ нужен корректный режим адресации за пределами 16 МиБ (24-bit), пропускная способность чтения и предсказуемая latency при параллельной работе LTDC и аудио. В ES0445 Rev 6, §2.8 зафиксированы следующие ограничения QUADSPI: зависание data-only indirect read или после записи нулевого CCR, критические внутренние тайминги, сбой повторного mapped-read последнего байта определённой FSIZE области (вплоть до AXI stall), риск clock duty при HCLK/prescaler 0. Не закладывать memory mapped/XIP в качестве обязательного механизма первого запуска; работать сначала в indirect-read и документировать workaround из errata, актуальной для silicon revision. В AN4760 §3.4.6 отдельно описана 4-байтовая адресация.

**Метод:**
- Согласовать один реальный NOR артикул, JEDEC ID/SFDP при наличии, reset/4-byte command set/QE/WP/HOLD, VCC, bus mode и скорость по datasheet. Использовать low-speed single SPI/indirect как эталон, затем quad; clock увеличивать ступенчато и контролировать джиттер/фронты/паразитное питание на carrier + slot.
- Стендовые pattern reads на всём диапазоне (в том числе 0x00FFFFF0/0x01000000 и самый конец), проверка CRC при N циклах, время sequential bursts и случайных чтений; fault tests short read, invalid metadata и CRC, reset во время обмена, cartridge absent. В DNP/no-cartridge init не зависать. Смена картриджа при выключенном питании.
- Формат компактного пакета ресурсов (magic, version, размеры, offsets, CRC, документированный endian и ограничения на объём сцены/текстур). Один контракт loader/editor/flasher. Не читать или исполнять произвольный код картриджа в M0. На реальном рендере профилировать cache hit/miss и дедлайны загрузок; аудио PCM stereo16 44,1 кГц ≈176,4 кБ/с без накладных. M7 владеет flash; M4/внешний MCU получает буферы.
- Сначала indirect-read подтверждённого образа без memory-map — только после успешных тестов добавить fast path, отдельным тестом запретить чтение последнего байта memory-mapped области и подтвердить безопасную обработку switch/abort/reset.

**Критерии:** корректные адреса по обе стороны 16 МиБ и весь образ; 0 несовпадений CRC за ≥100 полных циклов чтения, 0 зависаний при тестах без картриджа и malformed package; воспроизводимый build→flash→verify→load. Пропускная способность не менее 2× максимальной измеренной потребности asset/audio при общей нагрузке; абсолютная скорость и worst-case latency уточняются измерением сценария и cache budget, а не только номиналом QSPI. Согласовать пиковый scene-load timeout с runtime/UX.

**Зависимости:** Hardware (NOR/cartridge/slot, programmer и защита); Firmware (driver/loader/workarounds/audio DMA); Desktop (asset export, versioning); QA (fuzz/CRC/large addresses, HIL).

## Запросы к координатору

1. Утвердить H745IIT6 как основной артикул либо потребовать альтернативу с запасом GPIO; выбрать LCD и NOR до pinmux freeze.
2. Зафиксировать benchmark-сцены и формат метрик; 30 FPS native / optional 60 и варианты downscale — цели, а не измерения.
3. Зафиксировать общий контракт asset package между Firmware/Desktop/Programmer; назначить владельцев .ioc и hardware bring-up.
4. Создать единый реестр измерений: build commit, silicon revision, hardware revision, mode/clock, workload, measured metrics, logs, status.

## Первичные источники

- [DS12923 Rev 3 — STM32H745xI/G datasheet](https://www.st.com/resource/en/datasheet/stm32h745ii.pdf) — package, pin/AF, электрические характеристики.
- [RM0399 Rev 4 — STM32H745/755/H747/757 reference manual](https://www.st.com/resource/en/reference_manual/dm00176879-stm32h745-755-and-stm32h747-757-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf) — AXI masters и периферия.
- [AN4938 — hardware development](https://www.st.com/resource/en/application_note/an4938-getting-started-with-stm32h74xig-and-stm32h75xig-hardware-development-stmicroelectronics.pdf).
- [ES0445 Rev 6 — device errata](https://www.st.com/resource/en/errata_sheet/es0445-stm32h745xig-stm32h755xi-stm32h747xig-stm32h757xi-device-errata-stmicroelectronics.pdf) — §2.8 QUADSPI, §2.13.1 LTDC, также FMC/ADC.
- [AN4839 — cache M7](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-and-stm32h7-series-stmicroelectronics.pdf).
- [AN4861 — LTDC](https://www.st.com/resource/en/application_note/an4861-lcdtft-display-controller-ltdc-on-stm32-mcus-stmicroelectronics.pdf).
- [AN4760 — QUADSPI](https://www.st.com/resource/en/application_note/DM00227538.pdf) — 4-byte address и режимы.
- Сверить актуальность ревизий перед применением схем/драйверов. Даташиты конкретного LCD/SDRAM/NOR добавляются после выбора.