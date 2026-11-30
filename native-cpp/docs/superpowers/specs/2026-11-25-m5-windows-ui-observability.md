# Спецификация M5: `windows-ui-observability` — честная наблюдаемость в Windows UI

| Поле | Значение |
|---|---|
| Стабильный ID модуля | `windows-ui-observability` |
| Пакет | M2–M6, 2026-11-25 (`docs/superpowers/prompts/M2_M6_2026-11-25/M5_WINDOWS_UI_OBSERVABILITY_RU.md`) |
| Версия | V1 |
| Дата | 2026-11-28 |
| Статус | **APPROVED 2026-11-28** (одобрено пользователем; решения §10.1 закрыты). Реализация — только после отдельной команды и плана. |
| Родительская архитектура | `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` |
| Связанные спецификации | M1 `vision-source-contract`; M2 `field-roi` (`2026-11-25-m2-field-roi.md`); M3 `gate-calibration-safety` (`2026-11-25-m3-gate-calibration-safety.md`); M4 `pi-performance-telemetry` (`2026-11-25-m4-pi-performance-telemetry.md`, APPROVED 2026-11-28) |
| Активное дерево | `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp/` |

## 1. Допущения

1. Целевой UI — OpenCV HighGUI `camera_ui` (`src/laptop/opencv_main.cpp`, `opencv_app.cpp`, `cv_widgets.cpp`). SDL/ImGui `camera_laptop_ui` не является целью M5 и не должен ломаться, если собирается.
2. M1 уже реализован и является единственной границей разбора Pi-статуса. M2/M3 реализованы. M4 реализован и его spec APPROVED; M5 только **читает** аддитивные поля M4 и не меняет их семантику.
3. Текст в окне — латиница (Hershey ASCII), без FreeType, кириллицы и новых зависимостей. Русские подписи передаются транслитерацией; это решение пользователя от 2026-11-28.
4. Логический canvas фиксирован: 1280×720; окно масштабирует его равномерно с сохранением 16:9. Это решение пользователя «первый вариант» от 2026-11-28. Поддерживаемый минимум — 1024×576; reference — 1280×720; проверяемый больший размер — 1600×900. Перекомпоновки (reflow) нет.
5. Pi-метрики показываются только для свежего валидного статуса. Нет статуса, секции, поля или статус устарел — это `UNAVAILABLE`, `N/A` или `STALE`, но не `0` и не значение PC.
6. Legacy-корневой `fps` не используется для `PI NOW`, `PI EMA`, `PI AVG`. Он остаётся в `ParsedStatus` только для обратной совместимости и не выводится как Pi-метрика.
7. Pi-фрагменты в M5 v1 **не рисуются поверх кадра**: показываются только presence/count/summary. Overlay отложен до отдельного подтверждения transform на реальном тракте; это осознанное отклонение от п. 6.7 prompt, одобренное пользователем 2026-11-28 (§10.1).
8. Пороги, калибровка, `saved_gates.json`, `imgui.ini`, Pi/V4L2/service/serial/моторы и runtime-конфиги M5 не меняет.
9. Runtime-числа и «24+ FPS» в этой spec — не измерения. Приёмка UI не заменяет Pi runtime или hardware-проверку.
10. Все изменения UI — только после approval этой spec и отдельного плана реализации.

## 2. Цель и не-цели

### 2.1 Цель

Сделать окно `camera_ui` честным инструментом наблюдения:

- разделить **PI** (данные Pi) и **PC UI** (локальный темп обработки кадров на ПК);
- показать M4-метрики Pi с явными именами и источником;
- показать Field ROI, фрагменты и тайминги Pi без смешивания с PC-local диагностикой;
- сохранить читаемость и управляемость при 1024×576, 1280×720 и 1600×900;
- убрать оставшиеся обрезки, наложения и ложные нули;
- покрыть семантику отсутствия/устаревания тестами.

### 2.2 Не-цели

- Не менять контракт M4 и не добавлять новые Pi-поля «на будущее».
- Не добавлять FreeType, кириллицу, SDL/ImGui или новую тему.
- Не менять алгоритмы tracking/Field ROI/калибровки.
- Не реализовывать Pi overlay фрагментов в M5 v1.
- Не измерять Pi производительность на Windows и не заявлять 24+ FPS.
- Не менять CAM SET layout, кроме уже подтверждённого fixed-canvas fix; CAM SET остаётся 640×480.
- Не переписывать SDL `layout_smoke_test` под OpenCV UI.

## 3. Принятые решения

| Решение | Значение | Следствие |
|---|---|---|
| Целевой стек | OpenCV HighGUI `camera_ui` | Не тащить ImGui; `camera_laptop_ui` только не ломать |
| Типографика | A: Hershey + латиница | Все новые строки ASCII; help/status/errors без кириллицы |
| Масштаб окна | fixed canvas 1280×720, uniform 16:9, min 1024×576, large 1600×900 | Нет reflow; hit boxes в координатах canvas |
| Разделение источников | `PI` и `PC UI` — разные секции | Заголовок секции обязателен; цвет не является единственным различием |
| Legacy `fps` | не мапить в PI NOW/EMA/AVG | Поле остаётся неиспользуемым в UI |
| Pi fragments | v1: только текст; одобрено 2026-11-28 | Overlay — отдельное расширение после проверки transform |
| Pi stale | скрыть числа, показать `STALE` | Не показывать последние значения как текущие |
| PC UI AVG | среднее за последние 0.5 с; одобрено 2026-11-28 | Локальная семантика, не Pi |

## 4. Текущее состояние и разрыв

### 4.1 Что уже есть

- Canvas `1280×720`; previews `{20,60,468,520}` и `{500,60,468,520}`; верхний ряд кнопок заканчивается около x=701; нижние кнопки y=610; LAB-слайдеры y=660.
- Правая колонка x=1000..1265: source input/CONNECT, `pi_status_summary`, gate status, log, connect error.
- `AppState::fps_ui` — один PC-показатель, вычисляется как `frames/elapsed` каждые ≥0.5 с; подпись сейчас `PC UI FPS`.
- `apply_pi_status()` формирует legacy-строку `PI <src> fps <legacy fps>` и заполняет radar; `fps_ui` не трогает.
- M1-парсер читает `field_region`, `vision_timing_ms`, legacy `performance` (8 полей), gates и fragments. M4-поля `fps_now`, `fps_ema`, `average_publish_fps_run`, `p1_low_fps_window`, `p1_low_window_samples`, `camera_read_ms`, `previous_publish_ms`, `publish_failures_run`, `frames_processed_run`, `frames_published_run`, `resources_age_ms` **пока не читаются**.
- Уже исправлены и визуально подтверждены: обрезка кнопок, дублирование CONNECT, обрезка лога, CAM SET fixed canvas.

### 4.2 Разрыв, который закрывает M5

1. Нет отдельной PI-секции с NOW/EMA/AVG/MIN IF/P1 LOW и явным источником.
2. M4-поля не разбираются, поэтому UI не может их показать.
3. `fps_ui` не разделён на NOW и AVG; подпись `PC UI FPS` не объясняет окно усреднения.
4. Field ROI, fragments и vision timing не имеют компактного представления; причина Field ROI уже приходит в `field_region.state`, отдельного `reason` в контракте нет.
5. Нет единой политики `UNAVAILABLE`/`N/A`/`STALE`/`INVALID`.
6. Нет проверки отсутствия Pi-полей и legacy `fps` в UI-тестах.
7. Нет проверки layout/подписей на 1024×576 и 1600×900 для OpenCV-окна.

## 5. Модель данных и семантика

### 5.1 Источники

| Секция | Источник | Что означает |
|---|---|---|
| `PI` | `ParsedStatus` из M1, полученный от Pi | Операционное состояние и метрики Pi |
| `PC UI` | локальный main loop `camera_ui` | Темп обработки кадров на ПК; не Pi |
| `PC LOCAL` | локальный tracking/Field ROI на preview | Диагностика ПК; не заменяет PI |

Запрещено: подставлять `fps_ui` в PI-строки; подписывать PC-значение как `PI`; показывать Pi-числа без `PI`-заголовка.

### 5.2 Обязательные поля PI

| UI label | JSON / parser | Условие показа | Если нет |
|---|---|---|---|
| `PI NOW` | `performance.fps_now` | fresh+valid | `N/A` |
| `PI EMA` | `performance.fps_ema` | fresh+valid | `N/A` |
| `PI AVG` | `performance.average_fps_run` | fresh+valid | `N/A` |
| `PI MIN IF` | `performance.minimum_inter_frame_fps_run` | fresh+valid | `N/A` |
| `PI P1 LOW` | `performance.p1_low_fps_window` + `p1_low_window_samples` | fresh+valid, поле есть | `N/A`; samples показать как `n=N/A`, если нет |
| `PI READ` | `performance.camera_read_ms` | fresh+valid | `N/A` |
| `PI VISION` | `performance.vision_processing_ms` | fresh+valid | `N/A` |
| `PI PUB` | `performance.previous_publish_ms` | fresh+valid | `N/A` |
| `PI CYCLE` | `performance.previous_frame_cycle_ms` | fresh+valid | `N/A` |
| `PI MISSED` | `performance.estimated_missed_frame_periods` | fresh+valid | `N/A` |
| `PI PUB AVG` | `performance.average_publish_fps_run` | fresh+valid | `N/A` |
| `PI FAIL` | `performance.publish_failures_run` | fresh+valid | `N/A` |
| `PI FR` | `performance.frames_processed_run` / `frames_published_run` | fresh+valid | `N/A` |
| `PI CPU` | `performance.cpu_percent` | fresh+valid, Linux | `N/A` |
| `PI RSS` | `performance.rss_mb` | fresh+valid, Linux | `N/A` |
| `PI RES AGE` | `performance.resources_age_ms` | fresh+valid | `N/A` |

`PI MIN IF` — минимум `1/dt`, не `1% low`. `PI P1 LOW` — отдельная метрика M4; она не переименовывает min и не заменяет его.

### 5.3 Field ROI, fragments, timing

| UI label | Источник | Формат / правило |
|---|---|---|
| `PI FIELD` | `field_region` | `PI FIELD <STATE> cov=<n>% m=<px>`; `state` — `field_region.state` (это reason); пустой state → `N/A`; нет секции → `PI FIELD UNAVAILABLE`; нет coverage/margin → `N/A` |
| `PI FRAG` | `fragments_present[3]`, `fragment_count[3]` | `PI FRAG G1:<n> G2:<n> G3:<n>`; отсутствующий count → `N/A`; все отсутствуют → `PI FRAG UNAVAILABLE` |
| `PI TIMING` | `vision_timing_ms` | `PI TIMING total=<ms>`; stages на следующей строке: `cvt`, `roi`, `mask`, `ccl`, `clust`; отсутствующий stage → `N/A`; нет секции → `PI TIMING UNAVAILABLE` |

Fragments — данные Pi в его processing-координатах; в v1 они не рисуются. Пустой массив и `fragment_count=0` — измеренный ноль и показываются как `0`; отсутствие поля — `N/A`, не `0`.

### 5.4 Состояния PI

| Состояние | Условие | Что видно |
|---|---|---|
| `UNAVAILABLE` | `has_status_ == false` | `PI: UNAVAILABLE`; чисел нет |
| `INVALID` | `status.valid == false` | `PI: INVALID`; чисел нет |
| `STALE` | `status.stale == true` или возраст >2.0 с | `PI: STALE age=<s>s`; чисел нет |
| `OK` | fresh + valid | `PI <src> OK` + поля §5.2–5.3 |

`src` — `status.src`; если пуст, заголовок `PI OK` (без выдуманного имени). Возраст считается от `received_at`; UI не пересчитывает M1-stale иначе, чем через `parse_status_payload`.

### 5.5 Правила отсутствия

- Нет статуса/секции → `UNAVAILABLE`.
- Секция есть, поле отсутствует или неверного типа → `N/A`.
- `N/A` и `UNAVAILABLE` — текст, не `0`, не `-1`, не последнее известное значение.
- Реальный измеренный ноль (`publish_failures_run=0`, `fragments=0`, coverage `0%`) показывается как `0`.
- `cpu_percent`/`rss_mb` на Windows отсутствуют штатно; это `N/A`, не дефект.
- Legacy `status.fps` не читается ни для одной строки PI.

### 5.6 PC UI

| UI label | Определение | Обновление | Нет кадров |
|---|---|---|---|
| `PC UI NOW` | `1/dt` между двумя последними успешно обработанными кадрами | на каждом `process_frame` | `N/A` |
| `PC UI AVG` | `frames / elapsed` за последнее окно 0.5 с | раз в ≥0.5 с | `N/A` |

- `PC UI NOW/AVG` измеряют обработку кадров на ПК, не Pi и не render-only цикл.
- При `PAUSE` показывать `PC UI NOW PAUSED`, `PC UI AVG PAUSED`; после возобновления окно сбрасывается.
- Если кадров нет >1.0 с, оба значения — `N/A`, не последнее значение.
- `PC LOCAL`-подпись на preview сохраняется; Pi-поля её не перезаписывают.

## 6. Layout

### 6.1 Логический canvas 1280×720

| Область | Rect (x,y,w,h) | Примечание |
|---|---|---|
| Верхние кнопки | x=20, y=10, h=34, gap=6 | текущие 11 кнопок и ширины сохраняются; текст целиком |
| Левое preview | `{20,60,468,520}` | raw portrait |
| Правое preview | `{500,60,468,520}` | PC-local processed |
| Нижние кнопки | y=610, h=32 | TARGET/SAVE/RESET/UNDO без изменений |
| LAB sliders | y=660, h=12; 3 колонки x=30/380/730 | подписи не пересекают трек |
| Правая колонка | x=1000, w=265 | все панели ниже |

Правая колонка:

| Панель | Rect | Содержимое |
|---|---|---|
| PC UI | `{1000,10,265,60}` | `PC UI`, `PC UI NOW`, `PC UI AVG` |
| Source | input `{1000,76,170,34}`, CONNECT `{1175,76,90,34}` | без изменения поведения |
| PI | `{1000,118,265,220}` | заголовок + §5.2–5.3, 2 колонки |
| Gate | `{1000,344,265,80}` | gate status, max 4 строки |
| Log | `{1000,430,265,154}` | последние записи, перенос строк |
| Error | `{1000,590,265,52}` | полный текст ошибки, max 3 строки |

Панели не пересекаются; между ними ≥6 px. Внутри PI — сетка 2×N: левая колонка x=1005, правая x=1125; значения выравниваются. Длинные значения заменяются по правилам §5 (`N/A`/`UNAVAILABLE`) или переносятся; обрезка в середине слова запрещена. Точная разбивка строк — на этапе плана, но все поля §5.2–5.3 должны быть доступны без скролла при reference.

### 6.2 Масштаб и окно

- `namedWindow(kMainWindow, WINDOW_NORMAL | WINDOW_KEEPRATIO)`; начальный `resizeWindow(1280,720)`; минимальный поддерживаемый размер 1024×576.
- Canvas всегда 1280×720; HighGUI/Qt масштабирует его равномерно. Не растягивать canvas под клиент и не менять координаты hit boxes.
- 1024×576 (scale 0.8), 1280×720 (1.0), 1600×900 (1.25) — обязательные проверки. При другом размере окно должно сохранять 16:9 (letterbox), а не искажать кадр.
- Если Qt-бэкенд не соблюдает `WINDOW_KEEPRATIO`, план обязан предусмотреть явный letterbox-буфер и единый transform для отрисовки и мыши; текущий CAM SET-фикс не переиспользовать вслепую.
- CAM SET остаётся отдельным окном 640×480 с fixed canvas; M5 его layout не перестраивает.

### 6.3 Типографика

- `FONT_HERSHEY_SIMPLEX`, thickness 1, `LINE_AA`; без FreeType.
- Заголовки секций 0.45; основные значения 0.5; детали PI 0.4; gate/log 0.4. Минимальный эффективный размер при 1024×576 — 0.32; ниже не опускаться.
- Все новые строки — ASCII-транслитерация; никакой кириллицы в user-visible строках.
- Активное/неактивное/устаревшее различаются текстом (`ON`, `PAUSED`, `STALE`, `UNAVAILABLE`, `N/A`) и геометрией (рамка/заливка), не только цветом.
- Критические ошибки — отдельная панель §6.1, полный текст с переносом, не внутри gate-панели.

## 7. Pi fragments overlay: решение M5 v1

В M5 v1 overlay **не рисуется**. Причины:

- Pi-фрагменты приходят в координатах processing-кадра 640×360; путь receive → CCW rotate → resize 720×1280 → letterbox preview ещё не проверен на реальном тракте.
- Ошибочный overlay опаснее его отсутствия: он создаёт ложную привязку к воротам.
- Prompt допускает overlay только после проверенного transform.

В v1 показываются только `PI FRAG` presence/count/summary. Решение пользователя 2026-11-28: overlay в M5 не реализуется. Если он понадобится, spec нужно расширить отдельным решением и тестом синтетических fiducial-точек; без этого реализация overlay запрещена.

Для будущего M5.1 (не входит в эту spec) transform определяется как: bbox в 640×360 → CCW 90° → resize в 720×1280 → `fit_rect` в preview → offset preview; проверка углов и клиппинг; при несовпадении `frame_wh` или невалидном bbox — не рисовать.

## 8. Взаимодействие и регрессии

Сохранить без изменения поведения:

- выбор `TARGET G1..G3`, SAVE G1..G3, RESET THR + подтверждение, UNDO;
- выбор ROI на preview и его координаты;
- CAM SET, RADAR, HSV, INFO, help, POS, BIND FIELD, PAUSE;
- source input/CONNECT, clipboard, локальная камера;
- gate status/radar, сохраняемые в `saved_gates.json`.

Hit boxes остаются в логических координатах canvas. При масштабе окна HighGUI переводит координаты клиента в координаты изображения; отдельные «масштабированные» hit boxes не вводить. Проверить клики на 1024×576 и 1600×900: CONNECT, PAUSE, TARGET, SAVE, RESET, CAM SET, RADAR, HSV, INFO, слайдеры и выделение preview.

## 9. Тесты и приёмка

### 9.1 Unit / component

| Тест | Что покрыть |
|---|---|
| `status_panel_client_test` | все M4-поля: present/absent/null/wrong type/out-of-range; `p1_low` + samples; `resources_age_ms`; stale; legacy `fps` не влияет; `field_region.state` как reason; fragments empty vs missing |
| `opencv_app_test` (или новый `opencv_ui_layout_test`) | форматтеры PI/PC; `UNAVAILABLE`/`N/A`/`STALE`/`INVALID`; отсутствие `0` вместо missing; legacy fps не попадает в PI NOW/EMA/AVG; PC NOW/AVG окно и PAUSED; прямоугольники панелей не пересекаются; подписи кнопок помещаются при 0.5 |
| `cv_widgets_test` | перенос длинного лога/ошибки; пустой canvas; отсутствие обрезки в середине слова |
| `help_ru_test` | help остаётся ASCII; упоминания `PC UI NOW/AVG`, `PI`, `STALE` не ломают обязательные токены |
| `pi_video_client_test` | без изменений; регрессия приёма кадров/`frame_wh` |
| `layout_smoke_test` | SDL/ImGui не трогать; если он общий — только регрессия, не менять под OpenCV |

### 9.2 Host build / CTest

- Windows 10, MSYS2 UCRT64, GCC 16.2.0, OpenCV 5.0.0, Release.
- Полный CTest: baseline 42/42 + новые тесты; точное число фиксируется отчётом, не hardcode в spec.
- Статическая проверка: в user-visible строках OpenCV UI нет кириллицы; нет новых зависимостей.

### 9.3 Windows UI acceptance (обязательно)

Реальный `camera_ui.exe`, не только сборка; скриншоты:

1. 1280×720, нет источника: `PI: UNAVAILABLE`, `PC UI NOW/AVG N/A` или `PAUSED`, панели не пересекаются, кнопки целиком.
2. 1024×576: те же проверки; текст читаем, нет обрезки; клики CONNECT/PAUSE/TARGET/SAVE/RESET/CAM SET/RADAR/HSV/INFO работают.
3. 1600×900: те же проверки; нет растяжения/искажения.
4. Неверный source `1:2:3`: одна запись лога, полный текст ошибки, без наложения на gate.
5. CAM SET: открыть, не менять размер; тёмный canvas, все 8 контролов, кнопки и `Ozhidanie` видны.
6. INFO/help: латиница, без обрезки.

Stale/invalid Pi-семантика проверяется unit-тестами с фикстурами; без реального Pi нельзя заявлять runtime stale. Pi build/runtime, hardware и 24+ FPS в M5 не проверяются и не заявляются.

### 9.4 Acceptance criteria

- Все пункты §9.1–9.3 выполнены и приложены доказательства.
- Нет регрессий выбора/TARGET/SAVE/RESET/CAM SET/RADAR/HSV/INFO/help.
- Нет ложных нулей, PC-fallback в PI и legacy `fps` в PI-метриках.
- Pi overlay отсутствует и это явно указано; при желании overlay — отдельное расширение spec.
- Windows UI runtime подтверждён пользователем; build-only недостаточно.

## 10. Риски и открытые вопросы

| Риск | Влияние | Решение |
|---|---|---|
| Qt HighGUI игнорирует `WINDOW_KEEPRATIO` | Неравномерное растяжение на не-16:9 | План: явный letterbox-буфер и общий transform; acceptance на 3 размерах |
| Мелкий шрифт 0.4 при 1024×576 | Читаемость | Проверить скриншотом; при необходимости поднять минимум окна или шрифт |
| Pi overlay отложен | Отклонение от prompt §6.7 | Одобрено 2026-11-28; не реализовывать без отдельного расширения spec |
| Stale нельзя воспроизвести без Pi | Runtime-доказательство | Unit-фикстуры + отдельное разрешение на Pi; не подменять PC-проверкой |
| `resources_age_ms`/CPU/RSS отсутствуют на Windows | Ложное впечатление дефекта | `N/A`, не `0`; тест на отсутствие |
| Правая колонка плотная | Обрезка/наложение | Панели §6.1 и тест пересечений; проверка на 1024 |

### 10.1 Решения (закрыты 2026-11-28)

1. Pi overlay в M5 v1 **не реализуется**: только текст presence/count/summary. Подтверждено пользователем.
2. `PC UI AVG` — среднее за последние **0.5 с**, не за весь запуск. Подтверждено пользователем.

## 11. Результат фазы spec

Spec создана и одобрена 2026-11-28, статус **APPROVED**. Решения §10.1 закрыты.

- создаётся отдельный план реализации (не этот файл);
- реализация начинается только по отдельной команде;
- SHA-256 утверждённой версии фиксируется в отчёте approval; в сам файл не встраивается, чтобы не менять хэш;
- Pi/Windows runtime-проверки — только по отдельному разрешению.
