# QA S1 — воспроизводимая эталонная сцена Bench-01

Дата: 18.12.2026. Ветка: `dev/qa`. Связь с [S0 QA gates](S0_REPORT_RU.md).

**Подтверждённое владельцем направление:** плоскость с примитивами (часть движется, с частью можно взаимодействовать), STM32H745IIT6 + LTDC/RGB565, 320×240 native, минимум 30 FPS, 60 FPS stretch. **Все прочие численные параметры ниже — предложение QA до согласования**, не измерения и не утверждённые характеристики. SDRAM DNP в первом профиле; другой профиль указывать отдельно. Не переносить PC/RP2040 FPS на STM32. S1 пока определяет fixture, не добавляет игру/формат/драйверы.

## 1. Два независимых теста

- **Smoke-01** — маленький fixture для цепочки редактор → pack → shared parser → Firmware / PC. Плоскость, статический, движущийся и интерактивный примитив, один action; точная минимальная структура совместно с Contracts. Не является тестом 30 FPS.
- **Bench-01** — расширенный, неизменяемый fixture производительности/интеграции, определённый ниже. Хранятся исходные scene data, версия и hash собранного картриджа, trace replay, эталонные кадры (или согласованная погрешность). Любая смена геометрии, маршрута, текстур или настроек — новый revision fixture, не скрытая оптимизация.

## 2. Геометрия и материалы (Bench-01 v0, proposed)

Координаты мира +Y вверх, +Z вперёд, +X вправо, единица условная; камера FOV y=60°, near=0,125, far=64. Базовые меши indexed triangles, фронт ориентирован наружу, плоскость фронтом в +Y. Отсутствуют прозрачность, динамические тени, фоновые ассеты, освещение/звук допускаются только в отдельно обозначенном профиле. Угол и представление чисел оговаривает контракт, сравнение в пределах допуска. Для перформанса одинаковый набор материалов, backface culling, clipping и глубина всегда включены.

| Примитив | Геометрия | Экземпляры | Треугольники до culling/clipping |
|---|---|---:|---:|
| Пол | сетка 8×8 квадратов 3×3, по 2 tris, x=[−12,12], z=[0,24], y=0 | 1 | 128 |
| Куб | сторона 1,2, 6 квадов ×2 | 12 | 144 |
| Пирамида | квадратное основание 1,4, высота 1,5, закрытое основание 2 tris +4 грани | 8 | 48 |
| Октаэдр | вершины на 6 осях от центра, радиус 0,8, 8 граней | 4 | 32 |
| **Итого** | 4 общих меша | **25** | **352** |

Предлагаемая каноническая структура вершин: пол 81 позиция/UV (глобальный UV), 24 вершины куба (UV отдельно на гранях), 16 вершин пирамиды (4 основание + 4×3 на сторонах), 24 вершины октаэдра (3×8), итого 145 уникальных записей в четырёх мешах при таком способе кодирования. Экземпляры ссылаются на меш; дублирование/packing контейнера может различаться, но объектные и исходные triangle counts неизменны. Остальные vertex attributes — только по общей спецификации. UV квадратных граней четырьмя углами [0,1]²; треугольных (0,0),(1,0),(0,5;1); origin/vertex order — по контракту. В QA-отчёте указывать фактические counters после culling, clipping и overdraw, а не утверждать 352 rasterized tris в каждом кадре.

Исходный центр куба y=0,6, пирамида стоит основанием y=0, октаэдр центр y=1,0. Начальный yaw=0. Точные исходные позиции x,z:

| ID | x,z | Поведение |
|---|---|---|
| C01 | −1,6; 5 | interactive |
| C02 | −5; 4 | moving |
| C03 | 5; 4 | static |
| C04 | −6; 8 | moving |
| C05 | 1,6; 10 | interactive |
| C06 | 5; 9 | moving |
| C07 | −6; 12 | static |
| C08 | 6; 13 | static |
| C09 | −1,6; 15 | interactive |
| C10 | −5; 17 | moving |
| C11 | 5; 17 | static |
| C12 | 7; 21 | static |
| P01 | −8; 3 | static |
| P02 | 8; 5 | static |
| P03 | −9; 8 | moving |
| P04 | 9; 10 | static |
| P05 | −9; 14 | static |
| P06 | 9; 16 | moving |
| P07 | −8; 21 | static |
| P08 | 1,6; 20 | interactive |
| O01 | −7; 6 | static |
| O02 | 7; 7 | moving |
| O03 | −7; 18 | moving |
| O04 | 7; 19 | static |

**8 moving, 4 interactive, 12 static и плоскость**. Все объекты видимы по правилам камеры, ни один не отключается специально для повышения FPS.

### Процедурные текстуры

4 текстуры T0..T3, 64×64, RGB565, nearest, clamp UV. Общий объём декодированных texels: 4×64×64×2 = 32768 байт (32 КиБ). Без mipmaps на базовом профиле. Создавать offline, без сторонних ассетов. Для целых координат u,v ∈ [0,63] при conventional row-major, origin фиксируется в контракте:

| ID / назначение | RGB565 при условии true | RGB565 при false | Условие |
|---|---|---|---|
| T0 floor | 0x7BEF | 0x39E7 | ((u//8 + v//8) % 2) == 0 |
| T1 cubes | 0xF800 | 0x001F | (u//8 % 2) == 0 |
| T2 pyramids | 0x07E0 | 0xFFE0 | ((u+v)//8 % 2) == 0 |
| T3 octahedra / selection highlight | 0xFFFF | 0x780F | (u%8 == 0 or v%8 == 0) |

Пол UV растёт от (0,0) в (x=−12,z=0) до (1,1) в (x=12,z=24). В каждом C/P material initially T1/T2 respectively; O uses T3. Переключение interactive объекта меняет T1/T2 ↔ T3, не число объектов/треугольников.

## 3. Детерминированная симуляция и replay

Логический tick n = 0..3599 (60 Hz, ровно 3600 steps; t=60s — end sentinel n=3600). Реальное время берётся от монотонного таймера, fixed timestep/catch-up; совокупное число missed/dropped simulation ticks должно быть 0. Не масштабировать виртуальное время под скорость отрисовки. Преобразования являются функцией tick, а не числа отрисованных кадров. Тестовые моменты: reset, sanity/smoke; прогрев отдельным проходом 10 с; затем reset scene/state/trace и 60 с измерения. Три независимых прогона, одинаковый fixture и setup.

Движение без непереносимого случайного числа и trig для траектории. Для moving IDs по порядку C02,C04,C06,C10,P03,P06,O02,O03 назначить offset phase i×30 ticks, i=0..7. Пусть k=(n+30i)%240 и q=1−abs(k−120)/60 (треугольная волна в [−1,+1], период 4 с).
- C02,C04,C06,C10: x=x0+0,6q; yaw=(n+30i)%360 градусов.
- P03,P06: y=0,25(q+1) (смещение от основания), yaw=(n+30i)%360.
- O02,O03: yaw=(2n+30i)%360; roll/pitch без дополнительной анимации.
- Все иные поля постоянны; interactive материал меняется только заданным действием.

Камера y=1,8; yaw 0 смотрит +Z; положительный yaw направлен к +X (по смыслу направления, SDK может конвертировать знак). Между keyframe — линейная интерполяция x,z и yaw (значения в таблице не заворачивать). Pitch=0, roll=0. Цели поворотов — нагрузить различные видимые области и clipping. Камера в тестовом API кinematic; управление реальным стиком, физика и столкновения относятся к дополнительному тесту. Скриптовый replay не заменяет проверку Input HAL.

| t, с | tick | x | z | yaw° | Action |
|---:|---:|---:|---:|---:|---|
| 0 | 0 | 0 | 1 | 0 | reset |
| 6 | 360 | −1 | 2,5 | 35 | — |
| 12 | 720 | 0 | 4 | −45 | 1: activate C01 |
| 18 | 1080 | 1 | 6,5 | 50 | — |
| 24 | 1440 | 0 | 9 | 45 | 2: activate C05 |
| 30 | 1800 | −1 | 11,5 | −50 | — |
| 36 | 2160 | 0 | 14 | −45 | 3: activate C09 |
| 42 | 2520 | 1 | 16,5 | 50 | — |
| 48 | 2880 | 0 | 19 | 45 | 4: activate P08 |
| 54 | 3240 | 2 | 21 | 90 | — |
| 60 | 3600 | 0 | 23 | 180 | stop |

Action в tick сначала обновляет позу и transforms, затем посылает фронт виртуальной кнопки в тот же input/interaction API, который использует игровое управление. Состояние released на следующий tick. Выбирается ближайший interactive объект в радиусе 2,25 по XZ (включая, при равенстве — лексикографически по ID), и переключается material. В каждом заданном моменте ровно один interactive в радиусе; ожидаемый ID проверяется assertion в тестовом runner. После 4 событий C01,C05,C09,P08 выделены, остальные объекты не изменили назначенный материал. Второй тест: на месте подхода повторное нажатие возвращает исходный материал, нажатие вне радиуса ничего не меняет.

Golden fixtures (runtime scene ticks 0,359,720,721,1440,2160,2880,3599) — canonical transforms/material ids/counts для проверки парсинга и логики. Кадры в тех же ticks рендерить в специальном correctness режиме с зафиксированной камерой/состоянием; performance replay **не изменять** ожиданием сохранения каждого эталонного кадра. Заранее утвердить независимый reference/допуск, orientation и RGB565; hardware readback/фото панели — отдельная проверка физического display.

## 4. Инструментирование, скрипт измерения

- Включить benchmark profile: 320×240 native, полноэкранный RGB565, 2 framebuffer, DNP internal SRAM, LTDC VBlank swap; частоты и mode display записать из фактической конфигурации. Первичный тест audio off; texture/animation/interaction включены. Записать версии chip/PCB/firmware, CMake/toolchain flags+clock tree, memory map, fixture SHA-256, runtime settings и measured refresh. Повторить с populated SDRAM и/или аудио отдельно; маркировать результаты.
- ID выдаётся каждому законченному кадру; `READY` после завершения raster & cache sync и до запроса present; `PRESENT` только после реально подтверждённого VBlank/shadow reload с новым front ID (не после постановки запроса). Повтор одного front ID на refresh не создаёт новый кадр. Hardware LTDC refresh/underflow counts отдельно.
- Использовать монотонное время (us, unwrapped ≥64 bits); DWT cycles применим как дополнительная детализация с учётом wrap и реальной частоты. Записывать этапы setup, raster, texture/cache, queue/swap, peak RAM/stack по bank, errors/drops. Не печатать blocking UART per-pixel/per-frame; preallocated trace ring, без malloc/IRQ logging, DMA/host capture с доказанной полосой. Потеря trace = invalid, overhead оценить сравнением с выключенной трассировкой; память trace входит в измеренный budget. Не хранить гигантский CSV в SRAM во время benchmark.
- CSV host-export: `event,t_us,frame_id,action_id,start_us,sim_tick,metric,value`. Строки `BEGIN`, `END` (END.sim_tick=3600); `READY` (frame_id, start_us), `PRESENT` (frame_id), `INPUT` (action_id, sampled t), `ACTION` (action_id, apply t, sim_tick, metric=target id), `VISIBLE` (action_id, frame_id, t_us первого PRESENT с applied state), `COUNTER` (metric,value итоговая дельта за run). Остальные counters/метрики допускаются. Требуемые: `invalid_geometry, dropped_geometry, ltdc_fifo_underrun, trace_lost, sim_tick_dropped, refresh_count`; planned frame repeats ≠ error. Timestamp VISIBLE является software-to-scanout, **не** физическим появлением пикселя.
- Предлагаемый host-скрипт Python 3 (стандартная библиотека). Это пример расчёта из **фактической** трассы, не реализованный сборщик прошивки, в S1 не запускался. Сохранять отдельный CSV каждого прогона.

```python
# usage: python bench_analyze.py trace.csv
import csv, math, sys

rows = list(csv.DictReader(open(sys.argv[1], newline="", encoding="utf-8")))
def ev(kind):
    return [r for r in rows if r["event"] == kind]
def ts(row):
    return int(row["t_us"])
def pct(a, p):
    if not a:
        return None
    return sorted(a)[math.ceil(len(a) * p / 100) - 1]
def only(kind):
    a = ev(kind)
    assert len(a) == 1, (kind, len(a))
    return a[0]

begin, end = only("BEGIN"), only("END")
t0, t1 = ts(begin), ts(end)
seconds = (t1 - t0) / 1e6
assert seconds > 0 and int(end["sim_tick"]) == 3600
assert abs(seconds - 60) <= 0.017, "benchmark clock window invalid"
p = sorted((r for r in ev("PRESENT") if t0 <= ts(r) < t1), key=ts)
ids = [int(r["frame_id"]) for r in p]
assert len(ids) == len(set(ids)) and ids == sorted(ids), "invalid PRESENT IDs"
assert len(p) > 1, "too few presents"
interval_us = [ts(b) - ts(a) for a,b in zip(p,p[1:])]
ready = [r for r in ev("READY") if t0 <= ts(r) < t1]
render_us = [ts(r) - int(r["start_us"]) for r in ready]
assert all(x > 0 for x in interval_us + render_us)
assert render_us, "missing READY timings"
counters = {r["metric"]: int(r["value"]) for r in ev("COUNTER")}
zero = ["invalid_geometry", "dropped_geometry", "ltdc_fifo_underrun",
        "trace_lost", "sim_tick_dropped"]
assert all(k in counters for k in zero+["refresh_count"])
assert all(counters[k] == 0 for k in zero), counters
present_by_id = {int(r["frame_id"]): ts(r) for r in p}
expected = {1:(720,"C01"), 2:(1440,"C05"), 3:(2160,"C09"), 4:(2880,"P08")}
inp = {int(r["action_id"]): ts(r) for r in ev("INPUT")}
act = {int(r["action_id"]): r for r in ev("ACTION")}
vis = {int(r["action_id"]): r for r in ev("VISIBLE")}
assert len(ev("INPUT")) == len(ev("ACTION")) == len(ev("VISIBLE")) == 4
latency_us = []
for k,(tick,target) in expected.items():
    assert int(act[k]["sim_tick"]) == tick and act[k]["metric"] == target
    assert present_by_id[int(vis[k]["frame_id"])] == ts(vis[k])
    assert inp[k] <= ts(act[k]) <= ts(vis[k])
    latency_us.append(ts(vis[k]) - inp[k])
fps = len(p) / seconds
p95, p99 = pct(interval_us,95), pct(interval_us,99)
print("unique_FPS", fps, "panel_Hz", counters["refresh_count"]/seconds)
print("present_interval_us p50/p95/p99/max", pct(interval_us,50),p95,p99,max(interval_us))
print("render_us p50/p95/p99/max", *(pct(render_us,q) for q in (50,95,99)),max(render_us))
print("4 action input-to-scanout us", latency_us)
print("approved FPS threshold:", "PASS" if fps >= 30 else "FAIL")
# proposed thresholds, require approval; rounding allowance <1us
print("proposed base timing:", "PASS" if fps >= 30 and p95 <= 33334
      and p99 <= 50001 and max(interval_us) <= 100000 else "FAIL")
print("proposed stretch:", "PASS" if fps >= 60 and p95 <= 16667
      and p99 <= 33334 else "FAIL")
```

Скрипт — анализ одного прогона; полный runner запускает три прогона и считает минимальный FPS и худшие p95/p99. Провал/trace lost не отбрасывать как «неудобный» run: разобраться и повторить с отчётом исходного FAIL. Если измерение близко к порогу (допуск осциллятора, граница окна в один кадр), предложить дополнительно 180 с и оценку uncertainty, а не округлять вверх. Отдельно фиксировать actual shader/texture mode и изменение качества.

## 5. Критерии приёмки

| Метрика | 320×240 native baseline | Stretch |
|---|---|---|
| Эффективные новые отображённые кадры/реальная секунда | **≥30**, все 3 валидных прогона (owner target) | ≥60 (owner stretch) |
| Интервал между уникальными VBlank presents | p95≤33,334 мс, p99≤50,001 мс, max≤100 мс (предложение) | p95≤16,667 мс, p99≤33,334 мс (предложение) |
| Корректность | 25 объектов, 352 исходных tris, все 4 action target/state верны; no unexpected invalid/dropped geometry/underflow/sim ticks lost | то же |
| Render CPU / ready latency | raw p50/p95/p99/max, setup/raster/cache отдельно, без утверждения target до профилирования | то же |
| Память | два framebuffer 300 КиБ, 32 КиБ decoded textures если resident, actual memory map, stack watermarks, allocation errors=0, malloc/new in frame/IRQ=0. Предложение: ≥10% headroom каждого фактически задействованного SRAM bank с учётом DMA/shared/stack; точную норму согласовать по linker map (не суммировать разные banks). | то же |
| Latency (первый проход) | 4 recorded interactions, input API→apply не позднее next sim tick, input→first present max≤100 мс (предложение), raw 4 values | показать сырые значения; p95 по 4 событиям неинформативен |

Separate input latency fixture: ≥30 повторений toggles на одном видимом объекте с интервалом 0,5 сек (предложение); input GPIO edge→first NEXT visible frame via GPIO marker + фотодиод на ROI, логический анализатор/осциллограф; физический input-to-photon p95≤100 мс (предложение), программный sampled input→first present p95≤66,667 мс (предложение), raw p50/p95/p99/max. Сравнить simulated action vs реальная кнопка; программный trace не заменяет scanout/response панели. Отдельно UI/input bounce/calibration tests из S0.

**Optional Audio-A/B profile:** run тот же fixture с одинаковым agreed PCM/media/voice count (предложение для начального stress: stereo 44,1 кГц, 16 бит, 1 loop + 4 коротких effects на контрольных ticks; формат и число голосов не утверждены). Фактический sample rate, PCM underrun/overrun/timeout, audio command latency, frame p95/p99 и unique FPS, ток A/B; никаких новых fps claims без повторов. Пока не установлен аудиоконтракт/плата, обозначить NOT RUN; не блокировать G0 исследования, отдельный A/B gate после bring-up.

## 6. Передача между отделами (первый шаг)

- **Contracts:** определить canonical fixture schema/ID/version, coordinate & UV, interpolation/number tolerance, runtime action codes, trace schema; закрепить raw project + binary hash/manifest и правила scene load. Golden oracle согласовать в независимом от проверяемой реализации виде.
- **Desktop:** генератор scene fixture из данного манифеста + четыре исходные procedural textures (без сторонних ресурсов), CLI pack/inspect + fixture determinism; Smoke-01 прежде Bench-01. Полный GUI пока не требуется. Поставить raw scene, compiled pack, semantic decoded counts и проверку версии/limits.
- **Firmware:** до hardware — host replay/semantic check, no allocations in frame, instrumentation API + event IDs, correctness captures. После работоспособного DevKit — bench сборка LTDC native, clocks/map/watermark, raw CSV. Нельзя фальсифицировать presenter timing программным delay.
- **R&D/Hardware:** фактический panel timing, clock/temperature/power budget, trace route и физический latency fixture; repeatability.
- **QA:** независимый golden/reference consistency и проверка log/manifest, G3/G4 reports; fixture, p95/p99 и headroom требуют утверждения Александра до использования как обязательного gate, 30 FPS minimum уже принят. При изменении требований новый fixture revision и сравнение старого/нового профилей.

**Статус:** только спецификация/пример скрипта. Никакая физическая сборка, benchmark, scene file, компилятор, golden images либо CI не созданы и не запускались в рамках S1.
