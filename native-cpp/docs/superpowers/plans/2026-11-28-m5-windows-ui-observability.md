# План M5: `windows-ui-observability`

| Поле | Значение |
|---|---|
| ID | `m5-windows-ui-observability` |
| Спецификация | `docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md` |
| SHA-256 спецификации | `0D04320106100ACF7BD9BAF075B243D273FA910D017989949906912CD8C5028B` |
| Дата | 2026-11-28 |
| Статус | **APPROVED 2026-11-28; реализация начата по отдельной команде.** |
| Активное дерево | `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp/` |
| Базовая линия | полный CTest 42/42; Windows UI проверен пользователем для текущих фиксов |
| Цель | честная наблюдаемость Pi и PC UI в OpenCV `camera_ui` |

## 1. Рамки и решения

- Целевое приложение — `camera_ui` (OpenCV HighGUI), не SDL/ImGui.
- Типографика — вариант A: `FONT_HERSHEY_SIMPLEX`, ASCII-транслитерация, без FreeType и кириллицы.
- Canvas — фиксированные 1280×720; окно масштабирует его равномерно 16:9.
- Поддерживаемые размеры: минимум 1024×576, reference 1280×720, large 1600×900.
- `PI` — только данные Pi из `ParsedStatus`; `PC UI` — локальная обработка кадров; `PC LOCAL` — локальный tracking/Field ROI.
- Legacy root `fps` не используется ни в одной PI-строке.
- Pi fragment overlay в M5 **не рисуется**; только `PI FRAG` текст. Overlay — отдельное решение M5.1 после проверки transform.
- `PC UI AVG` — среднее за последние 0.5 с, не за весь запуск.
- Fallback для aspect ratio обязателен в M5: letterbox-буфер и единый transform отрисовки/мыши, если Qt не держит 16:9.
- Плотная PI-панель подтверждена: все 16 метрик плюс `FIELD`/`FRAG`/`TIMING` на главном экране, без отдельного окна.
- Pi build/runtime, железо, 24+ FPS в M5 не проверяются и не заявляются.

## 2. Порядок задач

### Задача 1. Парсер M4-полей

**Файлы:** `src/laptop/status_panel_client.hpp`, `src/laptop/status_panel_client.cpp`, `tests/laptop/status_panel_client_test.cpp`.

Добавить в `PiPerformanceStatus` optional-поля:

- `fps_now`
- `fps_ema`
- `average_publish_fps_run`
- `p1_low_fps_window`
- `p1_low_window_samples`
- `camera_read_ms`
- `previous_publish_ms`
- `publish_failures_run`
- `frames_processed_run`
- `frames_published_run`
- `resources_age_ms`

Правила:

- ключ отсутствует, `null`, неверный тип или выход за диапазон → `std::nullopt`;
- отсутствие не превращается в `0`;
- измеренный `0` сохраняется;
- legacy root `fps` парсится отдельно и не влияет на новые поля.

**TDD:** сначала добавить в `status_panel_client_test` проверки present/absent/null/wrong type/out-of-range для каждого поля, `p1_low` с samples и без, `resources_age_ms`, `field_region.state` как reason, fragments empty vs missing. Затем реализовать парсер.

**Готово, когда:** тест парсера зелёный, старые проверки не изменены по смыслу.

### Задача 2. Чистая модель PI и PC UI

**Файлы:** новый `src/laptop/ui_status.hpp`, новый `src/laptop/ui_status.cpp`, `src/CMakeLists.txt`, `tests/laptop/opencv_app_test.cpp`.

Добавить чистые функции без GUI:

- форматирование optional-чисел: значение + единицы либо `N/A`;
- `make_pi_ui(status, has_status, age_seconds)` → заголовок, 16 строк метрик, `FIELD`, `FRAG`, `TIMING`, `STAGES`;
- `make_pc_ui(paused, has_recent_frame, now_fps, avg_fps)` → строки `PC UI NOW` и `PC UI AVG`.

Состояния PI:

| Условие | Вывод |
|---|---|
| `has_status == false` | `PI: UNAVAILABLE`, чисел нет |
| `valid == false` | `PI: INVALID`, чисел нет |
| `stale == true` или возраст > 2.0 с | `PI: STALE age=<s>s`, чисел нет |
| fresh + valid | `PI <src> OK` + метрики |

Метрики и источники:

`PI NOW` = `fps_now`, `PI EMA` = `fps_ema`, `PI AVG` = `average_fps_run`, `PI MIN IF` = `minimum_inter_frame_fps_run`, `PI P1 LOW` = `p1_low_fps_window` + `n=`, `PI READ` = `camera_read_ms`, `PI VISION` = `vision_processing_ms`, `PI PUB` = `previous_publish_ms`, `PI CYCLE` = `previous_frame_cycle_ms`, `PI MISSED` = `estimated_missed_frame_periods`, `PI PUB AVG` = `average_publish_fps_run`, `PI FAIL` = `publish_failures_run`, `PI FR` = `frames_processed_run/frames_published_run`, `PI CPU` = `cpu_percent`, `PI RSS` = `rss_mb`, `PI RES AGE` = `resources_age_ms`.

Детали:

- нет секции → `PI FIELD UNAVAILABLE`, `PI FRAG UNAVAILABLE`, `PI TIMING UNAVAILABLE`;
- есть секция, нет поля → `N/A`;
- `PI FIELD <STATE> cov=<n>% m=<px>`; `state` — это reason, отдельного `reason` нет;
- `PI FRAG G1:<n> G2:<n> G3:<n>`; отсутствующий count → `N/A`, измеренный ноль → `0`;
- `PI TIMING total=<ms>` и строка stages `cvt/roi/mask/ccl/clust`.

**Тесты:** четыре состояния PI; missing vs measured zero; legacy `fps` не попадает ни в одну PI-строку; PC paused; отсутствие кадров >1 с → `N/A`; длинные значения не обрезаются в середине слова.

### Задача 3. PC UI NOW/AVG

**Файлы:** `src/laptop/opencv_app.hpp`, `src/laptop/opencv_app.cpp`, `tests/laptop/opencv_app_test.cpp`.

- `PC UI NOW` = `1/dt` между двумя последними успешно обработанными кадрами.
- `PC UI AVG` = `frames / elapsed` за последнее окно 0.5 с.
- Обновление — в `process_frame`, не в render-only цикле.
- При `PAUSE` — `PAUSED`; окно сбрасывается, после возобновления начинается заново.
- Если кадров нет >1.0 с — `N/A`, не последнее значение.
- Существующий `AppState::fps_ui` не ломать: он используется SDL/ImGui; для OpenCV добавить локальные `pc_ui_now_`, `pc_ui_last_frame_at_`, `pc_ui_window_start_`, `pc_ui_window_frames_`, `pc_ui_recent_`.

**Тесты:** форматтер `NOW/AVG`; `PAUSED`; timeout; отсутствие влияния Pi-статуса на PC-поля.

### Задача 4. Layout как чистые константы

**Файлы:** новый `src/laptop/opencv_ui_layout.hpp`, `tests/laptop/opencv_app_test.cpp`.

Прямоугольники:

| Область | Rect |
|---|---|
| Левое preview | `{20,60,468,520}` |
| Правое preview | `{500,60,468,520}` |
| PC UI | `{1000,10,265,60}` |
| Source input | `{1000,76,170,34}` |
| CONNECT | `{1175,76,90,34}` |
| PI | `{1000,118,265,220}` |
| Gate | `{1000,344,265,80}` |
| Log | `{1000,430,265,154}` |
| Error | `{1000,590,265,52}` |

Верхние кнопки, нижние кнопки и LAB sliders не меняют геометрию.

PI внутри — две колонки: `x=1005` и `x=1125`; строки с шагом 14, начиная с `y=150`; `FIELD`/`FRAG`/`TIMING`/`STAGES` — полноширинные строки ниже. Все 16 метрик и три детали должны помещаться в `PI` без скролла на 1280×720.

**Тесты:** панели не пересекаются; зазор ≥6 px; правый край ≤1265; подписи кнопок помещаются при scale 0.5; preview и логические hit boxes не меняются; последняя базовая линия всех строк PI ≤330 (`PI.y + PI.h − 8`), то есть нижний запас контента ≥8 px.

### Задача 5. Интеграция в `render_main`

**Файл:** `src/laptop/opencv_app.cpp`.

- Убрать старую строку `pi_status_summary` и верхний `PC UI FPS`.
- Рисовать `PC UI`-панель, `source`-строку, `PI`-панель, gate, log, error по layout из задачи 4.
- PI-панель — две колонки; детали — ниже; значения `N/A`/`UNAVAILABLE` не заменять нулями.
- Gate status — максимум 4 строки; log — с переносом; error — полный, максимум 3 строки, не внутри gate.
- Шрифты: заголовки 0.45, значения 0.5, детали PI 0.4, gate/log 0.4; эффективный минимум 0.32.
- Все user-visible строки — ASCII-транслитерация.
- `PC LOCAL FIELD ROI ...` на правом preview сохраняется; PI-строки его не перезаписывают.

**Проверка:** state-тесты `apply_pi_status` и gate-flow остаются зелёными; визуальная проверка — задача 8.

### Задача 6. Масштаб окна и aspect ratio

**Файлы:** `src/laptop/opencv_app.cpp`; при необходимости новый `src/laptop/display_transform.hpp/cpp` + тест.

- `namedWindow(kMainWindow, WINDOW_NORMAL | WINDOW_KEEPRATIO)`.
- Начальный размер 1280×720; поддерживаемые 1024×576 / 1280×720 / 1600×900.
- Canvas всегда 1280×720; hit boxes остаются логическими; отдельные масштабированные hit boxes не вводить.
- Обязательный fallback: letterbox-буфер и единый transform отрисовки и мыши; тесты углов, letterbox и кликов. Не откладывать на «если воспроизведётся».
- CAM SET не перестраивать; его fixed canvas 640×480 и текущий CAM SET-фикс сохраняются.

**Тесты:** углы/letterbox/клики; ручная проверка CONNECT, PAUSE, TARGET, SAVE, RESET, CAM SET, RADAR, HSV, INFO, sliders и ROI на 1024×576 и 1600×900.

### Задача 7. Help и регрессии

**Файлы:** `src/laptop/help_ru.cpp`, `tests/laptop/help_ru_test.cpp`.

- В раздел `Status` добавить `PC UI NOW/AVG`, `PI`, `STALE`, `UNAVAILABLE`.
- Сохранить обязательные токены: `Ctrl+V`, `CAM SET`, `RADAR`, `BIND FIELD`, `POS`, `HSV MASK`, `INFO`, `SAVE G1`, `GATES`, `exposure`, `brightness`.
- Проверить ASCII в user-visible строках OpenCV UI.
- Регрессии: TARGET/SAVE/RESET/UNDO, ROI selection, CAM SET, RADAR, HSV, INFO, POS, BIND FIELD, PAUSE, source input/CONNECT.
- `saved_gates.json` не менять как побочный эффект UI-теста.

### Задача 8. Верификация и приёмка

**Host build/CTest:**

```powershell
$env:PATH='C:\msys64\ucrt64\bin;C:\msys64\usr\bin;'+$env:PATH
cmake --build 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1' --config Release -j 8
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1' -C Release --output-on-failure
```

Ожидание: baseline 42/42 + новые тесты; точное число фиксируется в отчёте, не хардкодится.

**Windows UI, реальный `camera_ui.exe`:**

1. 1280×720 без источника: `PI: UNAVAILABLE`, `PC UI NOW/AVG` `N/A` или `PAUSED`, панели не пересекаются, кнопки целиком; нижняя строка PI-панели не обрезана, нижний запас ≥8 px.
2. 1024×576: читаемость, отсутствие обрезки; клики CONNECT/PAUSE/TARGET/SAVE/RESET/CAM SET/RADAR/HSV/INFO.
3. 1600×900: без растяжения/искажения.
4. `1:2:3`: одна запись лога, полный текст ошибки, без наложения на gate.
5. CAM SET: тёмный canvas, все 8 контролов, кнопки и `Ozhidanie`.
6. INFO/help: латиница, без обрезки.

Stale/invalid Pi — только unit-фикстуры; runtime stale без реального Pi не заявлять.

**Критерии готовности:**

- все unit/component тесты зелёные;
- полный CTest зелёный;
- скриншоты трёх размеров и сценариев приложены;
- нет регрессий;
- нет ложных нулей, PC-fallback в PI и legacy `fps` в PI-метриках;
- отчёт отделяет build/unit/Windows UI от Pi runtime.

## 3. Риски

| Риск | Влияние | Решение |
|---|---|---|
| Qt игнорирует `WINDOW_KEEPRATIO` | Неравномерное растяжение | Letterbox + transform обязательны в M5 |
| PI-панель плотная | Обрезка/нечитаемость | Тест layout на 1024; не опускать шрифт ниже 0.32; при переполнении вернуться к spec |
| Pi overlay отложен | Отклонение от prompt §6.7 | Явно подтверждено; не реализовывать в M5 |
| Stale без Pi | Нельзя доказать runtime | Unit-фикстуры; Pi runtime — отдельное разрешение |
| `resources_age_ms`/CPU/RSS на Windows отсутствуют | Ложное впечатление дефекта | `N/A`, не `0`; тест на отсутствие |

## 4. Решения по открытым вопросам (2026-11-28)

1. **Fallback для aspect ratio включён в M5.** Letterbox-буфер и единый transform отрисовки/мыши обязательны; не откладывать до воспроизведения.
2. **Плотная PI-панель подтверждена.** Все 16 метрик плюс `FIELD`/`FRAG`/`TIMING` на главном экране в две колонки, без отдельного окна.
3. **Реализация — только по отдельной команде.** После утверждения плана задачи 1–8 не начинать автоматически.

## 5. Результат фазы

После утверждения плана и отдельной команды:

- реализация идёт по задачам 1–8;
- каждый этап завершается тестами и отчётом;
- spec не переписывается без отдельного решения;
- Pi/Windows runtime-проверки — только по отдельному разрешению.
