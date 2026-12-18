# Desktop S0 — архитектура инструментов R3 Console и первый сквозной прототип

Дата: 18.12.2026. **Статус: предложение к архитектурному review, не утверждённые форматы и не готовый код.** Ветка `dev/desktop`. Основания: [архитектура v0.2](../../ARCHITECTURE_V02_RU.md), [историческая дорожная карта v0.1](../../CONSOLE_ROADMAP_RU.md), [CPU Board Rev 0](../../CPU_BOARD_REV0_RU.md). Решения v0.2 имеют приоритет. Не блокируем разработку/заказ модульного стенда ради GUI.

## 1. Назначение инструментов

R3 Editor — оригинальный редактор low-poly игровых сцен, а **не** универсальный 3D-моделлер и не копия существующего редактора. Blender и другие внешние программы создают меши/UV, а R3 Editor собирает игру под аппаратные ограничения. Целевой сценарий: открыть проект → импортировать статический меш → разместить объекты/камеру/PlayerSpawn, задать коллайдеры и материалы → проверить лимиты → собрать картридж → запустить на ПК тем же движком, что работает на MCU → записать физический картридж.

Единый компилятор ресурсов используется и CLI, и GUI. Единый декодер R3C используется прошивкой, headless CLI и PC runtime. **Не реализовывать отдельный редакторский игровой runtime, отдельный упаковщик или альтернативное представление картриджа.**

## 2. Сравнение стеков

| Критерий | A — C++17/20 + CMake + Qt 6 Widgets | B — C#/.NET + Avalonia |
|---|---|---|
| Реализация редактора | Desktop UI, док-панели, деревья объектов, inspector, QImage для вывода программного рендерера | Desktop UI, XAML/MVVM, хорошее разделение модели и UI |
| Общий renderer/decoder C/C++ | Непосредственное использование C++ API при совместимом toolchain | Нужен C ABI (P/Invoke) либо отдельный native CLI/процесс и протокол с сериализацией |
| Сборка | CMake, одна экосистема с engine и firmware host tests; Qt — только GUI | .NET build плюс native CMake, упаковка native-библиотек под ОС/архитектуры |
| Кроссплатформенность | Windows/macOS/Linux; версии Qt и toolchain закрепить в CI | Windows/macOS/Linux; сверить support tiers перед релизом |
| Лицензии | Qt dual commercial/open-source; у LGPL/GPL есть обязательства, часть модулей только GPL; проверить точные модули и релизное распространение | Основной framework MIT, часть профессиональных инструментов и дополнений имеет другие условия |
| Сложность старта | Нужны навыки C++/Qt, размер SDK/дистрибутива | Быстрый CRUD GUI для опытного C#-разработчика, но integration cost на границе native renderer |
| Вывод | **Предпочтительный кандидат** | Резерв, если у команды сложится сильный .NET expertise и стабильный C ABI |

Рекомендация: Qt 6 Core/Gui/Widgets, CMake, host C++17 как минимальная совместимая основа, пока firmware не утвердил стандарт. CLI не требует Qt. Не включать Qt Quick, WebEngine, Qt 3D и сторонние тяжёлые движки по умолчанию. GUI-вывод первого прототипа — framebuffer общего software renderer в QImage с nearest-neighbor масштабированием. Не дублировать render pipeline в OpenGL. Дополнительный hardware-accelerated viewport для быстрого монтажа — только позже при доказанной необходимости, с отдельным названием и обязательным режимом Target Preview.

Источники для выбора:
- Qt GUI, CMake: https://doc.qt.io/qt-6/qtgui-index.html
- Qt Widgets: https://doc.qt.io/qt-6/qtwidgets-index.html
- Qt open-source licensing: https://www.qt.io/development/open-source-lgpl-obligations
- Avalonia platforms: https://docs.avaloniaui.net/docs/supported-platforms
- Avalonia framework / tooling license: https://docs.avaloniaui.net/tools/faq

## 3. Архитектурные границы и обмен данными

```mermaid
flowchart LR
  G["R3 Editor: GUI / undo / inspector"] --> P["Project model + schemas"]
  A["glTF / GLB, PNG, WAV"] --> I["Host asset importer"]
  P --> B["r3build / compiler lib"]
  I --> B
  X["Target profile: реальные лимиты firmware"] --> B
  B --> C["R3C + report.json"]
  B --> L["Диагностика и метрики"]
  C --> D["shared decoder/validator"]
  D --> H["Host runtime через platform/pc"]
  D --> F["MCU runtime через platform/stm32h7"]
  H --> V["r3play / headless / target preview"]
  C --> T["r3flash transport"]
  T --> U["USB programmer"]
  U --> N["NOR cartridge"]
  N --> F
```

| Область | Владелец и граница |
|---|---|
| `tools/editor/` | Desktop: GUI, project model, undo/redo, импорт/расстановка, маршрутизация диагностики. Никаких STM32 HAL headers. |
| `tools/build/` | Desktop: importers, compiler, host validators, `r3build` и `r3inspect`, детерминированная сериализация. |
| `tools/simulator/` | Firmware + Desktop: wrapper общего `engine/core` и `runtime`, `r3play`, headless tests, вывод кадра, ввод с клавиатуры/мыши/геймпада. Нативный PC runner CLI — основа GUI preview. Firmware владеет core/runtime и его API, Desktop владеет presentation/input mapping на ПК. |
| `tools/flasher/` | Desktop: serial transport abstraction, клиент протокола, CLI и позже UI. Не реализует неизвестный аппаратный flash driver. |
| `shared/` | Integration + Firmware + Desktop: R3C byte layout, resource ID/types, limits, endian reads, CRC, safe decoder/validators, programmer protocol, version negotiation. Никаких host dependencies в общих файлах. |
| `tests/fixtures/` | Общие оригинальные fixtures/expected files, зависимости на согласованную спецификацию. |

В host code разрешены контейнеры, dynamic allocation и файловые API при bounded input. Ограничения embedded: владельцы firmware определяют arenas, pools, SRAM budgets; Desktop не передаёт heap-структуры через C++ ABI, не предполагает layout struct или pointers на host. Если появится отдельный GUI process, использовать стабильную CLI/IPC границу с версией протокола, а не второй renderer.

## 4. Исходные данные ≠ cartridge

### 4.1 Проект разработчика (текстовый, proposal)

```text
DemoRoom/
  project.r3proj                   # JSON: версия source schema, id игры, настройки
  scenes/room01.r3scene.json         # узлы/компоненты/трансформы
  assets/meshes/room.glb
  assets/textures/wall.png
  assets/audio/step.wav
  .r3/                             # локальный импорт-кэш (не в Git)
  build/                           # образ и отчёт сборки (обычно не в Git)
```

- Source schema имеет независимую версию от R3C. Идентификаторы исходной игры и узлов стабильные UUID или другое согласованное непротиворечивое представление. Не применять порядок JSON-ключей или абсолютный путь как семантический ID.
- Manifest: `schema_version`, `game_id`, `title`, `game_version`, `target_profile`, `entry_scene`, список сцен и asset IDs. Сцена: стабильный ID, camera/spawn, scene nodes с parent ID и Transform (T/R/S), `MeshRenderer(mesh_id, material_id)`, `Collider`, `Trigger`, metadata. Не утверждаем сейчас конкретные имена JSON-ключей, types или значения enum.
- Не исполнять native code/scripts при импорте. MVP — статическая сцена и встроенные declarative gameplay components; произвольная VM и игры с native code не реализуются на этом этапе.
- Paths относительные к проекту, проверяются против выхода за его корень; external glTF assets копируются или явно отклоняются за пределами проекта. Безопасное сохранение: временный файл + атомарная замена в пределах возможностей ОС. Открытие неподдерживаемой версии — понятная ошибка, не silent destructive migration.
- Импорт статического glTF/GLB 2.0: indexed triangles, локальные позиции, material, UV0 при наличии. Поддерживаемые примитивы/расширения whitelist. Неподдерживаемые skins, animation, morph, PBR extension — явная диагностика либо осознанное упрощение по выбранному формату, а не тихое исчезновение содержимого.
- Согласовать вместе с Firmware координаты и метод импорта: glTF праворукая система, +Y вверх, +Z вперёд, метры; runtime basis, handedness, transform convention, rotation, winding, texture origin, front face/culling и near/far — отдельная ADR. Отрицательный determinant меняет winding; MVP может явно отклонять сложные трансформации, если ещё не реализовано исправление. Добавить тест-образец с асимметричным треугольником, UV и разноцветными углами, чтобы ловить зеркала/перевороты.
- Texture import PNG → RGB565 или индексированный atlas — согласно профилю; в первом fixture flat RGB565. WAV → согласованный PCM/ADPCM и блоки только после аудио ADR. Учесть color transfer, alpha, channel order, quantization; не менять цветовую спецификацию прошивки односторонне.
- Target profile описывает измеренные/утверждённые лимиты (формат, максимальный образ, размеры/выравнивание секций, vertices per mesh, декодированный размер, рабочий набор и текстуры, профиль дисплея). До измерений marked experimental; предельный размер картриджа нельзя использовать как объём оперативной памяти.

Источники glTF: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html (coordinate systems, meshes, accessors).

### 4.2 Образ R3C (бинарный, joint)

Дорожная карта v0.1 предлагает `R3C1` little-endian, версию major/minor, runtime minimum, game ID, заголовок, directory, entry scene, sizes/offsets/CRC. Секции-кандидаты: META, SCENE, MESH, MAT, CHUNK, COLLIDER, TRIGGER, AUDIO и др. Это **не финальный byte layout**, не реализовывать его по догадке.

Первые задачи Integration/Firmware/Desktop: утвердить отдельную `docs/spec/cartridge-v1.md` с точными offsets, byte order, alignments, CRC algorithm/test vector, header/entry record sizes, version/required flags, ресурсными ID, правилами references/multiplicity, max sizes и reject rules. Golden file с annotated hex dump. В MCU нет сырых memcpy объектов/unsafe packed ABI; offset + length проверяются через расширенную арифметику, исключаются overlap, неразрешённые дубли/плохие ссылки и завышенные limits до allocation/read. CRC — integrity, не security signature. Образ без подтверждённого commit validity не запускается. Программатор и runtime должны отличать truncated/partly-written картридж от валидного (точный commit-marker согласовать). Переход через 16 MiB address space и 4-byte addressing — аппаратно-программный integration test, если карточка большей ёмкости.

Предлагаемый compiler pipeline: load source → schema+refs validation → parse/import assets with bounds → normalize coordinates/material semantics → deduplicate и target quantization → resource ID mapping → deterministic order → checked serialize/CRC → image + diagnostics. Не хранить JSON/glTF в R3C. Никаких timestamps, случайных UUID или абсолютных host paths в packed output; внешние assets фиксированы содержимым. Повторная сборка идентичного source и target profiles должна побайтно совпасть при закреплённых версиях инструментов и согласованных правилах округления. Отчёт отдельно (статические оценки не выдавать за фактический FPS).

## 5. Первый вертикальный срез (MVP-D0)

До железа, совместно с firmware:
1. Зафиксировать контракт minimum R3C (META, SCENE, MESH, MAT) и CPU Board runtime target assumptions; оригинальный fixture: одна маленькая асимметричная комната из плоско окрашенных indexed triangles, две материалы, одна фиксированная camera/spawn. На этом этапе допустим hand-authored minimal scene; glTF importer после CI fixture. Никакого обязательного SDRAM, текстур, звука, physics, VM или GUI.
2. Собрать CLI `r3build project.r3proj -o room.r3c --report report.json`. `r3inspect room.r3c --verify` проверяет версию, ресурсы, CRC, offsets, ограничения профиля; exit 0 при успешной проверке, nonzero при ошибке (конкретные exit codes в spec). Пример отчёта: total image bytes, per-resource stored/decoded bytes, vertices, triangles, worst/estimated working set, warnings/errors с source path+object ID.
3. `r3play room.r3c --headless --frames 1 --out frame.rgb565`: shared decoder + PC port того же renderer, fixed pose, RGB565 320×240, 153 600 байт raw frame (stride/byte order закрепить). PNG — дополнительный читаемый артефакт, не формат framebuffer. Проверить expected frame (bitwise для deterministic reference; иные backend допускают согласованную tolerance). Никаких искусственных "FPS" на ПК как эквивалента MCU.
4. На основе fixture сделать negative tests: unsupported major/minor/required feature, truncation, corrupt CRC, overflow/overlap, invalid references, exceeding target limits, плохой glTF/asset path. Проверить graceful rejection без UB, out-of-bounds, непредсказуемого allocation. Fuzz decoder на host + ASan/UBSan где доступно.
5. После M0 bring-up перенос образа через USB-программатор (`r3flash` с verify); тот же fixture на консоли. Проверить, что runtime загрузил ровно ту же сцены и виден ожидаемый кадр. Настоящие метрики на hardware: load time, frame render time и frame presentation cadence, SRAM high-water и cache reads, p95/p99 на том же сценарии.

**Acceptance D0:** host build из чистого clone, два одинаковых запуска r3build производят побайтно идентичный R3C, file проходит r3inspect, host render имеет 153 600 bytes и согласованный golden frame, malformed fixtures отклоняются с диагностикой. CI на Windows/Linux/macOS по мере наличия runner. Реальный hardware run/flash verify — отдельный gate после стенда. Пока нет утверждённой R3C spec, D0 не начинать кодом под формат.

## 6. Редактор после D0 (минимальный Qt GUI, D1)

- Главное окно: scene hierarchy, viewport (Target Preview), Inspector выбранного объекта, asset browser, build panel/diagnostics.
- Создать/open/save проект и сцену, undo/redo для добавления/удаления и Transform, импорт одного статического GLB, instantiate mesh/material, spawn/camera и простой box collider, режим selection.
- Перемещение/вращение/масштабирование (числовые поля сначала, gizmo позже), орбитальная/свободная камера и игровой Play/Stop.
- Build invokes same compiler API/CLI asynchronously, показывает ошибки кликабельными ссылками на объект/source file; process cancellation не оставляет valid partial image.
- Target preview использует тот же renderer, а не другой "красивый" renderer. Preview строится по актуальному проекту или последнему успешно скомпилированному пакету, stale state явно показывается.
- No GUI in firmware, no Qt headers in shared. UI-операции не блокируют event loop, worker jobs cancel/progress, owned immutable snapshots or explicit safe copy.
- Не разрабатывать раньше: собственный моделлер, animation editor, node graph/visual scripting, material graph/PBR, asset marketplace, онлайн-совместная работа, multi-platform packaging до первого подтверждённого source→R3C→host→MCU flow.

Flasher первоначально отдельный CLI с fake transport для тестов; позже GUI: device selection, capacity, image metadata, progress, verify, abort/errors. Клиент протокола: HELLO/GET_INFO/BEGIN/ERASE/WRITE/READ/VERIFY/COMMIT/ABORT (имена предварительные). Integration совместно с programmer firmware фиксирует wire protocol, retries/idempotency и invalid-marker on interruption. По умолчанию не предоставлять raw destructive flashing мимо проверки.

## 7. Первые задачи и интерфейс с отделами

| ID | Задача | Зависимость / приёмка |
|---|---|---|
| DESK-D0-01 | Карта схемы проекта + import policy + пример minimal source | Согласованные game ID, coordinates, runtime component semantics; round-trip пример и reject invalid. Не изменять R3C ABI. |
| INT-D0-01 | Joint ADR shared cartridge v1 + golden fixture | Integration ведёт review Firmware/Desktop; точный byte layout, parser limits, CRC, error codes, versioning и fixture sample. |
| DESK-D0-02 | CLI build+inspect с детерминированной сборкой | После INT-D0-01: clean build, twice sha256 identical, successful inspect, negative fixtures. |
| DESK+FW-D0-03 | PC headless runtime renderer | После стабилизации минимального public runtime API и loader; headless frame, golden comparison. |
| DESK-D1-01 | Минимальная Qt оболочка / editor model / undo + preview | После D0: открыть fixture, изменить Transform, сохранить, собрать, увидеть результат, не дублировать compiler. |
| DESK+FW-D1-02 | Programmer protocol + CLI mock | Совместно с programmer firmware и Integration; abort/retry/safe invalid image. Реальный writer — после аппаратного bring-up. |

FW должен передать Desktop: стабильные структуры/функции shared decode, platform/pc target CMake/API; rules для координат/UV/materials, лимиты scene/resources/working set, feature flags и runtime capabilities, error codes, точные параметры framebuffer/byte order/stride/renderer config. Desktop отдаёт Firmware: canonical fixture source+image+expected frame, verified resource metadata, compiler profile/report и negative corpus. Hardware — не требует UI на стадии стенда; подтверждает физические ограничения и programmer transport, картриджную ёмкость/JEDEC/addressing, наличие LTDC и разрешение. QA/Integration — frozen contract owners, CI artifacts and review cross-directory changes, критерии измерений.

## 8. Open source и release discipline

- Начать с исходного кода, docs/spec, тестового проекта/fixture и reproducible commands. Не обещать OS support без CI actual. Закрепить выбранные dependency versions и CMake presets; versions R3C/source независимы от release GUI.
- Проверить лицензию каждого framework/module, image/audio/gltf library, generated renderer code и demo asset; не включать закрытые/чужие game assets, исходники сторонних игр, лицензии которых неизвестны, либо proprietary tooling как обязательную runtime dependency. Выбрать лицензии проекта после ADR, добавить dependency inventory, license notices и необходимые соответствующие исходники/инструкции для распространяемых компонентов. Qt LGPL/GPL obligations требуют отдельного review перед выпуском.
- Существующий архив задач/код RP2040 не переписывать без review. Desktop не трогает firmware/core/shared ABI без совместного PR после подтверждения контракта.

## 9. Вопросы для координатора

1. Утверждаем кандидат Qt 6 Widgets/C++ + CMake или владелец проекта предпочитает C#/.NET? Основной OS для разработчика и минимальный набор supported OS (предварительно Windows + Linux, macOS после проверки или сразу, если нужен)?
2. Кто утверждает R3C wire layout, допустимые feature flags и численные ограничения? Предлагаю Integration владеет спецификацией, Desktop compiler и FW parser совместно review; фиксируем minimum subset до GUI.
3. Сначала flat-color fixture и встроенная declarative gameplay логика, потом glTF+textures, или текстуры включить при выпуске D0 после первого измерения? Предлагаю flat-color D0 для быстрого доказательства сквозного pipeline, без обещания целевых 30/60 FPS до физического стенда.
4. Подтвердить отдельный USB programmer и PC OS support; protocol v1 фиксируется с FW/hardware, не заранее.

**Итог S0:** архитектура и первый вертикальный срез готовы к review. Исходный код и ABI не изменены. Все выборы из этого отчёта, кроме существующих принятых ADR, остаются предложениями.