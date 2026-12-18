# Сводный отчёт S0 — создание отделов и первичный аудит

18.12.2026. Команда из шести рабочих агентов + координатор. Общая экспериментальная база dev/integration: PR #3 (объединение архитектурной документации и рефакторинга RP2040 PR #1). Основная ветка master не изменена.

## Отчёты
| Отдел | Отчёт | Коммит | Результат |
|---|---|---|---|
| research | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/research/docs/team/research/S0_REPORT_RU.md) | [e1fc9db](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/e1fc9dbf8397e038252f5440ceb3418ebf7e84dd) | pinmux/панель, измерения FPS/AXI, QSPI >16 МиБ/errata |
| firmware | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/firmware/docs/team/firmware/S0_REPORT_RU.md) | [81adfe7](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/81adfe7a8574c3b26e1be7ad95577657ba0fc6fa) | переносимый engine/HAL, бюджет SRAM и bring-up B0–B7 |
| desktop | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/desktop/docs/team/desktop/S0_REPORT_RU.md) | [82be0fc](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/82be0fcf1197dfe3998b00344c2468895f8b20ff) | Qt 6/CMake как кандидат, CLI+golden fixture до GUI |
| hardware | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/hardware/docs/team/hardware/S0_REPORT_RU.md) | [5aed17b](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/5aed17bcf92b0834e725279624232cd1a44237bf) | H745IIT6, SDRAM DNP, VOS0/LDO, LTDC pixel clock, PCB gates |
| contracts | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/contracts/docs/team/contracts/S0_REPORT_RU.md) | [e701422](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/e7014221fc405b2b0b9028a71e4063103ffbef11) | 10 общих контрактов, ownership, версии, совместные fixtures |
| qa | [S0](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/blob/dev/qa/docs/team/qa/S0_REPORT_RU.md) | [0a29e8b](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/commit/0a29e8b22e944acb6167fab2c86a4c5b073849a0) | CI проверен, gates G0–G5, golden tests/fuzz/E2E |

## Реальное состояние
- Все шесть отчётов сохранены независимо в собственных ветках. Изменений исходников, Altium PCB, .ioc и физической платы в S0 не было; отделы не сливались автоматически.
- QA проверил CI общей базы: [run 50279811567](https://github.com/WaRaGiSmYnIcKnAmE/rp2040-3d-engine/actions/runs/50279811567), host C++/sanitizers и RP2040 cross-build success. STM32, стабильность дисплея, текстуры, FPS и HIL пока не проверены.
- R&D и HW подняли аппаратные риски: LQFP144 не подходит для FMC SDRAM; предварительно H745IIT6 LQFP176. 480 МГц/VOS0 не допускает прямое питание VCORE встроенным SMPS (DS12923 Table 14), LTC/LTDC clock sequencing по ES0445; конкретная ревизия и topology требуют проверки. Картридж >16 МиБ — адресация/errata/CRC.
- Firmware предлагает сохранять существующую растеризацию и отделять engine/HAL от Pico SDK; плоские полигоны сейчас есть, текстуры и игровой runtime пока нет. AXI SRAM/двойной RGB565 + тайловый Z, cache/DMA и ownership VBlank.
- Desktop предлагает Qt 6 Widgets/C++/CMake; сначала минимальный headless CLI pack/inspect/render, согласованный формат картриджей, потом GUI. Qt лицензии и платформы не утверждены.
- Contracts фиксирует порядок согласования ICD, HAL, shared formats, audio A/B, programmer, golden assets. QA проверяет проектные критерии, а не утверждает решения.

## Приоритет S1 (предложение на утверждение)
1. Hardware + Research: подтвердить order code H745IIT6, выбрать точный RGB LCD, SDRAM и NOR, провести CubeMX pinmux/clock tree, проверить питание/errata.
2. Contracts: подготовить черновой ICD CPU/Display/Cart/Audio, согласовать с Hardware/Firmware, а также минимальный общий формат сцены/картриджа и golden fixture с Desktop/QA.
3. FW: начать независимое от платы выделение portable engine и host conformance после согласования границ. STM32 bring-up зависит от ICD и .ioc; не начинать полнофункциональный runtime раньше.
4. Desktop: минимальный pack/inspect/headless proof, как только зафиксирован wire contract v0; большой GUI после сквозного теста.
5. QA: acceptance criteria, host golden image/limits/fuzz, план стендовых проверок; целевые 30 FPS, 60 stretch — на согласованной демо-сцене, не измеренный результат.

## Вопросы владельцу
- Утверждаем STM32H745IIT6 и LTDC RGB565 в качестве baseline?
- Уточняем диагональ LCD, наличие и бюджет экземпляра, конкретный артикул.
- Qt 6/C++ для редактора? Какие ОС приоритетны?
- Утверждаем 30 stable FPS на эталонной сцене, 60 как stretch; требования к тестовой сцене?
- Не выбирать лицензии, корпус и парт номера молча. 

Это сводка; рабочие агенты запускаются на конкретные задачи, не работают непрерывно между обращениями. Ветки сохраняют контекст и результаты. 
