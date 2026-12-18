# S1 / R&D — экран QVGA для LTDC RGB565, подбор и проверка

Исследование на 18.12.2026. Принято: STM32H745IIT6, 320×240, LTDC, framebuffer RGB565, модульный стенд, SDRAM footprint без установки по умолчанию. Цель: оценить образцы и возможность закупки 20–50 шт. Цены страниц — ориентиры, не КП; наличие, доставка в РФ, итоговые налоги и курс не подтверждены. Никакой заказ не размещался.

## 1. Рекомендация

* Первый образец **Newhaven NHD-3.5-320240JF-ASXP**: IPS, хорошо документированный RGB, известный разъём, реально указан склад международного поставщика. Достаточно дорогой и яркий; проверить энергопотребление и движение.
* Кандидат в тираж **Winstar WF35XTWACDNN0** и его альтернативный кандидат **Raystar RFC350X-AWW-DNN**: IPS, умеренная яркость, одинаковые размеры/большинство контактов. Winstar есть ориентир для количества 20+, Raystar представлен российским поставщиком без наличия. До подтверждения механики, таймингов, начального состояния контроллера и точной ревизии не считать взаимозаменяемыми.
* Сравнительный бюджетный экран **Tailor Pixels TTX035THV-01**: TN, цена заметно ниже, хуже углы и заявленное время отклика. Образец полезен для проверки универсальности адаптера. Не выбирать для продажи только по цене.

| Модель | Технология, интерфейс | Яркость typ, CR typ | Габарит мм | Питание панели / подсветка typ | FPC | Ориентир закупки |
|---|---|---|---|---|---|---|
| NHD-3.5-320240JF-ASXP | IPS, RGB888, ST7272A | 1100 cd/m² (спецификация при 40 mA, карточка 1000), 800:1 | 76.9×63.9×3.2 | 3.3 V, 20 mA / 18.6 V 40 mA | 54, 0.5 mm | $26.90 (Newhaven); €24.71, 933 шт указано Mouser DE |
| WF35XTWACDNN0 | IPS, RGB888, ST7272A или экв. | 500, 800:1 | 76.84×63.84×3.27 | 3.3 V 20 mA / параметры BL запросить | 54; шаг уточнить | €23.96 (1+); €14.19 (20+), Texim |
| RFC350X-AWW-DNN | IPS, RGB888, ST7272A | 500, 800:1 | 76.84×63.84×3.27 | 3.3 V 20 mA / 19.2 V 20 mA | 54; шаг уточнить | Ультран, РФ: нет на складе, цена по запросу |
| TTX035THV-01 | TN, RGB888, NV3035 | 350, 350:1 | 76.9×64.0×3.10 | 3.3 V / 18.0 V 20 mA | 54; шаг уточнить по drawing | $7.69–11.54 диапазон каталога, не подтверждённая цена партии |

У всех четырех — 3.5", native landscape 320×240, площадь изображения порядка 70.08×52.56 мм; это именно 320 RGB-пикселей/строку, не 960 пикселей. Touch не требуется.

## 2. Отчёт по моделям

### IPS — Newhaven NHD-3.5-320240JF-ASXP

* 3.5" normally-black transmissive, native QVGA, без сенсора; габарит 76.9×63.9×3.2 мм по Mouser. Viewing area Mouser 72.88×55.66 мм — не путать с active area.
* VDD 3.0/3.3/3.6 V, IDD 10/20/30 mA; VIH≥0.7VDD, VIL≤0.3VDD. Оптика: CR 640 min/800 typ, 70° min/80° typ во всех четырёх направлениях при CR≥10. Rise+fall 30 ms typ/40 max; это не гарантия каждого GtG перехода. Раб. −20..+70 °C; хран. −30..+80 °C.
* BL 17.4/18.6/19.8 V при 40 mA, ток 30/40/50 mA; 800 min/1100 typ cd/m². Типичное потребление только LED ~0.744 W; ток панели ~0.066 W, суммарно ~0.81 W до потерь boost и остальной системы.
* FPC 54/0.5 mm, документация рекомендует Molex 51296-5494. RESET# p8, CS/SPCK/SPDA p9–11 (3-wire serial для настройки), p12–35 RGB, HS/VS p36/37, DCLK p38, VDD p41/42, DE p52, GND p53/54. DE-only: HS/VS на GND; SYNC-only: DE на GND; SYNC-DE: все входы. До трассировки сверить контактную сторону по механическому чертежу; предусмотреть доступ к 3-wire config (даже если дефолтная конфигурация работает без записи).
* Документация именно этой ревизии имеет графические таблицы AC и режимов на стр. 7–12 (PDF). Числа не извлечены из no-touch PDF; предварительный профиль см. §4 по ST7272A и официальным листам родственных версий -T/-CTP. Перед заказом сверить таблицы оригинального листа и выполнить проверку образца.
* Снабжение: Newhaven $26.90, указан in stock; Mouser DE €24.71, 933 на момент отображения. Q20/Q50 — запросить отдельно, РФ не подтверждена.
* Источники: [datasheet exact](https://newhavendisplay.com/content/specs/NHD-3.5-320240JF-ASXP.pdf), [производитель / цена](https://newhavendisplay.com/3-5-inch-ips-tft-without-touchscreen/), [Mouser DE](https://www.mouser.de/de/c/optoelectronics/displays/lcd-displays/tft-displays-accessories/?display+resolution+-+pixels=320+x+240), [datasheet sibling -T, timing](https://newhavendisplay.com/content/specs/NHD-3.5-320240JF-ASXP-T.pdf#page=10), [sibling -CTP, timing](https://newhavendisplay.com/content/specs/NHD-3.5-320240JF-ASXP-CTP.pdf#page=14).

### IPS — Winstar WF35XTWACDNN0

* Normally-black, transmissive/glare, без touch, 4:3; 76.84×63.84×3.27 мм; AA 70.08×52.56 мм. 500 cd/m², CR 800 typ; заявлены 80° typ во всех направлениях. Раб. −30..+85 °C, хран. −40..+85 °C. Не найден численный GtG, запросить.
* VCC 3.0/3.3/3.6 V, ICC 20 typ/30 max mA. Параметры BL по найденной публичной версии 6 стр. не подтверждены, запросить LED If/Vf/максимум и конфигурацию. Не подставлять параметры Raystar автоматически. Входные пороги и допустимая последовательность питания уточняются.
* 54-pin FPC: 1/2 LED−, 3/4 LED+, 8 RESET#, 9–11 NC (не выводить туда активную SPI без перенастройки), 12–35 данные, 36 HSYNC default active-low, 37 VSYNC default active-low, 38 DCLK, 41/42 VCC, 52 DE active-high, 53/54 GND. Поставщик объявляет ST7272A **или equivalent**, полный модульный timing и pitch/mating FPC уточнить; §4 — только гипотеза профиля ST7272A.
* Texim: €23.96 (1+), €17.99 (2+), €15.76 (5+), €14.68 (10+), €14.19 (20+); срок по запросу, B2B. 50 шт/логистика запросом. РФ: карточка Ультран упоминает Winstar как аналог без складского остатка/цены.
* Источники: [точная карточка](https://www.winstar.com.tw/products/tft-lcd/wide-temperature-lcd/wf35xtwacdnn0.html), [datasheet](https://www.winstar.com.tw/uploads/files/593036874ab0ed6da5e48fcacad44d3e.pdf), [Texim price tiers](https://catalogue.texim-europe.com/product/Display-and-Touch-Solutions/Display-Panels/TFT-LCD-Display/detail/WF35XTWACDNN0-WSR), [Ультран](https://xn--80avhkje8d.xn--p1ai/catalog/indikatsiya-i-displeyi/displei/tft/rfc350x-aww-dnn/).

### IPS — Raystar RFC350X-AWW-DNN

* Normally-black wide viewing, native landscape, AA 70.08×52.56 мм; 76.84×63.84×3.27 мм. 500 cd/m² typ, CR800:1 typ; точные четыре угла и GtG в публичном листе не подтверждены, запросить. Раб. −30..+85 °C.
* ST7272A; 24-bit RGB. VCC 3.0/3.3/3.6 V по таблице, 20 typ/30 max mA. BL If 20 mA typ, Vf 16.2..20.4 V (19.2 typ); LED ~0.384 W typ, lifetime 50,000 h заявлен. VCC + BL ~0.45 W typ без преобразователя. Одинаковая контактная схема с Winstar (9–11 NC); проверить шаг/сторону, электрические пороги, фронты, sequencing. Полных модульных таймингов публичная 6-стр. спецификация не даёт: §4 лишь профиль запуска.
* РФ: Ультран указывает склад 0 и не публикует цену. Запросить цену/lead time 1, 2, 20, 50 шт и совпадение полного артикула; дополнительно запрос производителю. Поставка не подтверждена.
* Источники: [производитель](https://www.raystar-optronics.com/3.2-3.5-3.9-tft-lcd-display/wide-view.html), [точный лист](https://www.raystar-optronics.com/upload_files/tft-lcd-display-module/3-5-tft/tft-panel/RFC350X-AWW-DNN-datasheet.pdf), [Ультран](https://xn--80avhkje8d.xn--p1ai/catalog/indikatsiya-i-displeyi/displei/tft/rfc350x-aww-dnn/).

### TN — Tailor Pixels TTX035THV-01

* 3.5" normally white transmissive, NV3035, 76.90×64×3.10 мм; AA70.08×52.56 мм. 300 min/350 typ cd/m², CR350 typ; верх 55°, низ 65°, слева/справа 65° typ (CR≥10). Оптимум 12 часов, инверсия полутонов с другой стороны (6 часов) — для handheld это существенный риск. TON 25ms typ, TOFF 25ms typ (каждый до 40 max), возможное заметное смазывание. Раб. −20..+70 °C, хран. −30..+80 °C.
* VDD 3.0/3.3/3.6 V; VIH≥0.8VDD, VIL≤0.2VDD. BL — 6 LED, 16.2–19.8 V (18.0 typ), 20 mA typ → 0.36 W только BL. 54 контакта: BL p1–4, RESET# p8, SPENB/SPCK/SPDA p9–11, B/G/R p12–35, HSD/VSD/CLKIN p36–38, VCC p41/42, DEN p52, GND p53/54; TP контакты p48–51 в листе, у модели без TP оставить согласно указанию vendor. Сверить точный pinout и контактную сторону. NV3035C chip datasheet у поставщика перечисляет 8/24-bit RGB, **нативный RGB565 режим не подтверждён**; применять адаптацию §3.
* Для запуска: vendor-linked NV3035C controller rev0.4 указывает RGB24 DCLK 6.4 MHz, Htotal 408, Hactive 320, Vtotal 263, Vactive 240 → ~59.64 Hz. Data setup/hold ≥12 ns; HSD min 1 clock, VSD min 1 line; см. controller §9 p30–35. Полярности, размер blanking registers и соответствие **точному** TTX035THV-01 уточнить по модульному листу p8–10 (графики); не применять ST7272A timing по умолчанию.
* Производитель показывает $7.69–11.54 без разбивки Q20/Q50, предлагает enquiry. Panelook listing указывает MOQ2 и small orders; цену и фактическую доступность подтвердить запросом 2/20/50; в РФ склад не найден.
* Источники: [карточка/диапазон цены](https://tailorpixels.com/de/PRODUKTE/3-5-Zoll-tn-tft-rgb-320x240/), [точный datasheet rev1](https://tailorpixels.com/wp-content/uploads/2022/05/TTX035THV-01-SPEC.pdf), [NV3035C controller, vendor link](https://tailorpixels.com/wp-content/uploads/2022/05/IC-NV3035-Specification.pdf), [Panelook](https://www.panelook.com/TTX035THV-01-3-5-inch-TN-Display-TFT-LCD-RGB-Interface-320x240-Pixels-Low-Cost-for-Industrial-detail_149104.html).

## 3. RGB565 — критическая проверка физического интерфейса

Framebuffer RGB565 — 16 bits/pixel, LTDC формирует RGB-сигналы. При широкой панели RGB888, у которой все 24 входа существуют, не требуется буфер RGB888 в RAM. Выводить 16 старших значащих разрядов LTDC в старшие входы панели. По схеме pin naming этих четырёх панелей:

| Канал | LTDC/старшие входы FPC | Контакты FPC | Младшие входы FPC (8 суммарно) |
|---|---|---|---|
| R, 5 | R7…R3 | 35…31 | R2…R0 (30…28) |
| G, 6 | G7…G2 | 27…22 | G1…G0 (21…20) |
| B, 5 | B7…B3 | 19…15 | B2…B0 (14…12) |

ST7272A controller v0.5 §17.3 p88 описывает 65K 5:6:5 c DR7…3, DG7…2, DB7…3. Это подтверждает разрядность на уровне микросхемы, **не** утверждение, что точная LCD-модель с 54-pin RGB888 FPC изначально сконфигурирована в 565. Даже при таком driver-level режиме не оставлять незадействованные реальные CMOS-входы floating без явного указания datasheet.

* В первой ревизии адаптера заложить резистивную конфигурацию нижних восьми входов: GND либо репликация старших битов (при подтверждении pin direction, fan-out и общей 3.3V логики). GND даёт код белого RGB888 F8/FC/F8, репликация R/B = (v<<3)|(v>>2), G = (v<<2)|(v>>4) даёт FF/FF/FF, сохраняя физически 16 бит информации. Не соединять активные выходы друг с другом. Leave NC только на подтвержденных NC.
* 16 линий + PCLK/DE/HS/VS, общий GND и питание. На модульный разъём вывести конфигурируемый RESET и CS/SCK/SDIO; 3-wire config не является SPI-передачей framebuffer. Предусмотреть option footprints/straps, чтобы параллельные пиксели/команды не попадали на NC другой панели. Не считать все 54-контактные изделия взаимозаменяемыми: шаг, остекление, длина хвоста, верх/низ контактов и расположение pin1 проверяются.
* Мелкий контроллер 3.3V совместим только при выполнении VIH/VIL, MO/LTDC drive strength и абсолютных номиналов точного дисплея. Проверять уровень 3.3V и недопущение паразитного питания дисплея при выключенном VCC; RGB-тест до включения подсветки.
* Схемотехнике: 6-LED boost с constant-current feedback, dim/en, open-LED overvoltage protection, layout current loop отдельно от analog/audio. Варианты 20/40 mA задавать BOM/конфигурацией **на адаптере**, не универсальным напряжением фиксированного выхода. Защита и диапазон Vf ≥ максимума конкретной панели с необходимым запасом по драйверу; проверить нагрузку на батарею. 
* Источники: [ST7272A v0.5](https://www.orientdisplay.com/pdf/ST7272A.pdf), [ST AN4861 LTDC](https://www.st.com/resource/en/application_note/an4861-lcd-tft-display-controller-on-stm32-mcus-stmicroelectronics.pdf).

## 4. Тайминги, пропускная способность, критерии запуска

Профили панели хранятся отдельно в firmware, не зашивать единственную константу. ST7272A 2018/05 v0.5 §7.3.4 p44: DCLK 5–8 MHz (6 typ); Htotal 325..438 (371 typ), Vtotal 244..289 (260 typ); H active 320, V active240. Параметры производителя: Thbp 43 typ, Thfp 8 typ, Thw 4 typ; Tvbp 12 typ, Tvfp 8 typ, Tvw 4 typ. В SYNC требуется Thbp=43, Tvbp=12; эти интервалы по сумме typical включают sync pulse, то есть не слепо суммировать 43+8+4. Для LTDC стартовая гипотеза: HS pulse4, HBP39, HFP8; VS pulse4, VBP8, VFP8, если форма timing sheet подтверждает, что porch от начала sync. 371×260×60 = 5.7876 MHz. При 6 MHz ~62.20 Hz. Допустимые границы из таблицы не означают произвольное независимое комбинирование всех min/max. Для HS/VS/DE полярности и края DCLK см. модуль и controller p72; sibling-листы Newhaven подтверждают setup/hold 12 ns и duty40..60%. DE-only упрощает эксперименты, однако корректный режим выбирать по datasheet. Проверить осциллографом.

Для NV3035C предварительный профиль другой: Htotal408 × Vtotal263 × 60 = 6.43824 MHz; vendor nominal 6.4 MHz. Использовать именно support package панели и timings, не перенести ST7272A porches. В обоих случаях PLL/LTDC сконфигурировать по реальному измеренному DCLK, HSYNC, VSYNC. Документировать значения H/V sync/active/blanking, полярности, startup, refresh и проверку edge/setup/hold.

60 Hz кадровой развёртки означает 320×240×16×60 = **73.728 Mbit/s** активных пикселей = 9.216 MB/s чтений LTDC RGB565, RAM одного кадра 153600 bytes = 150 KiB, double-buffer 300 KiB. Не путать активный payload со скоростью DCLK из-за blanking и с доступной пропускной способностью CPU/AXI. Для чистого SPI 40MHz идеальный предел полной RGB565 передачи ~32.55 FPS без накладных расходов; RGB LTDC снимает эту проблему для scanout, но не гарантирует 60 render FPS (речь о CPU rasterizer, overdraw, texture/Z, bus conflicts). Отдельно измеряется LCD response (например 30ms и 50ms typ выше), возможное ghosting в играх даже при стабильном 60Hz.

Минимальные тесты:

1. Прогон RGB565 color bars, градиенты каждого канала, шахматка 1 px, рамка 320×240; на обоих адаптерах ни одного пропущенного/дублированного столбца, однозначное R/G/B, корректные чёрный/белый, отсутствие инверсии.
2. DCLK/HS/VS/DE scope/LA; panel requirements выполняются, ≈60Hz (цель 59–61 в рабочем профиле), нет сдвига, срывов строк. Проверка 30 минут непрерывного scanout, DMA2D/CPU writes и I/O load: 0 LTDC FIFO underrun, 0 tearing при swap на vblank.
3. LCD в неподвижном и движущемся демо, high-speed camera/фотодиод на black-white и gray-gray; зарегистрировать response/ghost trail, compare IPS vs TN. Целевой удобный motion — желательно transitions порядка 16.7ms или меньше; ни один приведённый лист не гарантирует такой отклик. Не путать с engine frame time.
4. Видимость под ±30° в типовых положениях handheld, получение нормальной чёрной сцены, отсутствие заметной grayscale-inversion. Оценить яркость и потребление при одинаковой яркости (например 150–250 nits), не только максимуме. Проверить backlight noise при PWM и аудио параллельно, разъём/кабель на устойчивость. 
5. Заказать 1–2 образца после сверки FPC/electrical/LED, запросить BL ток/напряжения, RGB timing и power sequence, минимальную/типичную DCLK, углы, GtG, ревизию/PCN, механический drawing, точный mating connector/contact side, MOQ, lead, availability Q20/Q50, доставку. Только потом замораживать посадочные места корпуса/серийный BOM.

## 5. Другие матрицы и локальные источники

* **VA/MVA**: реальный native QVGA 3.5" Newhaven NHD-3.5-320240MF-ASXV# (RGB MVA) официально EOL с 10.08.2021, поэтому исключён для повторяемой партии. [EOL](https://support.newhavendisplay.com/hc/en-us/articles/4415254532503-08-10-21-NHD-3-5-320240MF-ASXV). Touch-вариант MVA тоже EOL ([производитель](https://newhavendisplay.com/3-5-inch-premium-capacitive-tft-display/)). Существует VA transflective Blanview Ortustech COM35H3P43UTC — 3.5" **portrait 240×320**, Parallel RGB 18-bit/39pin по дистрибьютору, 200 cd/m², 900:1, 80° во всех направлениях; не подтверждены точный timing, полноформатный лист, цена. Для outdoor/low-power R&D можно рассмотреть как отдельный портретный профиль, но не в landscape shortlist. [Карточка](https://ifan-display.com/product/3-5-inch-colorful-blanview-tft-lcd-240x320/). Transflective описывает оптический режим, а не самостоятельный тип жидкокристаллического выравнивания.
* **OLED/AMOLED** — другое семейство дисплеев, без BL, хорошие motion/contrast, но в проведённом поиске не подтверждён поставляемый exact landscape 3.2–3.5" QVGA с parallel RGB16/18/24 и документацией. Не утверждаем, что таких экранов не существует; исключение из текущей закупочной подборки. MIPI-DSI/8080/SPI-only не подключаются непосредственно к LTDC RGB и не являются заменой модульного RGB.
* **YX-320240T35N016G**: [CompactTool](https://compacttool.ru/tonkiy-displey-visokoy-yarkosti-35quot-320240-ips-tft) показывает 1760 ₽, «ожидается». По продавцу IPS 3.5 QVGA, RGB888, ST7272, 54×0.5mm, 350 nits, 80° all, 30 ms, 3.3V, 76.84×63.84×3.27 мм. Пока нет точной спецификации изготовителя/подтвержденного наличия; потенциально удобная РФ-альтернатива, но не назначать layout/power driver по каталожному описанию. Запросить даташит и цену Q1/Q20/Q50.
* 3.2″ в поиске преимущественно 240×320 portrait либо 8080/SPI; вращение картинки не автоматически меняет физический scanout. Не выдавать их за native landscape. Разумно оставить альтернативный FPC-переходник, а не усложнять основной CPU board.

## 6. Решения и блокировки для отделов

**Hardware:** закрепить на межплатном интерфейсе RGB565 MSBs, timing lines, ground, RESET + опциональный config, display EN/PWM; на адаптере дисплея оставить 54-pin/FPC после сверки mating drawing, конфигурацию нижних разрядов, boost, test points. Не закупать разъём лишь по числу контактов. Питание BL Newhaven и Tailor различается типовым током вдвое.

**Firmware:** panel descriptors с отдельными таймингами/полярностями/reset/init; отсутствие необходимости SPI в data path. Цветовые test patterns, vblank flip, лог FIFO-underrun, workload test; DWT/GPIO timestamps для CPU renderer. Scanout 60Hz и render 60FPS — разные критерии. Не ставить SDRAM только ради RGB888, оценивать RAM/bandwidth с RGB565.

**Management/снабжение:** получить 2–3 КП с полной ревизией, ценой sample / 20 / 50, доставкой и доступностью; стоимость комплекта для покупателя 10–15 тыс. ₽ требует считать landed cost панели вместе с подсветкой/адаптером, не только объявленную цену. Отложить окончательный выбор до сравнительного теста IPS/TN. Отдельно запланировать альтернативные геометрии, если QVGA landscape перестанет быть доступна.

**Незакрытые вопросы**: точные тайминги всех конкретных вариантов перед Altium layout/первым включением, шаг/сторона FPC Winstar/Raystar/Tailor, Winstar BL, GtG на Winstar/Raystar, фактическое наличие Q20–50 и цена с логистикой, окончательное решение о нижних RGB-битах с изготовителем. Это стартовый shortlist по первичным листам и страницам предложений, не sign-off на производство.
