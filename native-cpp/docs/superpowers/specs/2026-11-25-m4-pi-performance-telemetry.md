# Спецификация M4: `pi-performance-telemetry` — честная телеметрия производительности Raspberry Pi

| Поле | Значение |
|---|---|
| Стабильный ID модуля | `pi-performance-telemetry` |
| Пакет | M2–M6, 2026-11-25 (`docs/superpowers/prompts/M2_M6_2026-11-25/M4_PI_PERFORMANCE_TELEMETRY_RU.md`) |
| Версия | V1 |
| Дата | 2026-11-28 |
| Статус | **APPROVED 2026-11-28** (одобрено пользователем; решения §12.2 закрыты). Реализация — только после отдельной команды и плана. |
| Родительская архитектура | `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` |
| Связанные спецификации | M1 `vision-source-contract`; M2 `field-roi` (`2026-11-25-m2-field-roi.md`); M3 `gate-calibration-safety` (`2026-11-25-m3-gate-calibration-safety.md`) |
| Активное дерево | `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp/` |

## 1. Допущения

1. M4 — **измеримость**, не оптимизация. Ни один порог, этап vision или качество детекции не меняются. Оптимизация hot path — только M6 по отдельному slice и профилю.
2. M1 остаётся границей источника истины: Pi-статус — единственный операционный источник Pi-метрик; PC-local метрики в M4 не входят. Типизированный разбор M1 (`PiPerformanceStatus`, `PiVisionTimingStatus`) не переписывается.
3. Legacy-семантика корневого `fps` не меняется и не переименовывается. Новые поля — аддитивные, только внутри `performance`.
4. Baseline после M3: host CTest 41/41; Windows UI runtime, Pi build/runtime, hardware camera и 24+ FPS — **не проверены**. Число тестов в реализации фиксируется отчётом, а не hardcode.
5. В этой фазе запрещены Pi/SSH/сеть/камера/V4L2/service/serial/моторы/прошивка/runtime-конфиги. Runtime-числа в этой spec — не измерения, а определения контракта.
6. Целевое железо — Raspberry Pi 4 Model B, Linux; host-проверки идут на Windows/MSYS2, поэтому CPU/RSS на Windows всегда `unavailable` — это ожидаемо, а не дефект.
7. Полевой запуск в будущем — только `--no-serial` и только по отдельному разрешению.
8. `1% low` входит в V1 по решению пользователя 2026-11-28. Определение, окно и правило выборки — §4.1. `minimum_inter_frame_fps_run` остаётся минимумом `1/dt` и от `1% low` не зависит.
9. Ни одна метрика не публикуется как «здоровый ноль», если измерение недоступно. В JSON недоступная метрика отсутствует, а не равна `0` или `-1`.
10. M4 не отображает метрики в UI. Потребление полей — M5.

## 2. Цель

Сделать телеметрию Pi однозначной и проверяемой:

- развести current/instant FPS, сглаженный FPS, средний за запуск, минимум межкадрового FPS и `1% low`;
- развести processed и published счётчики и показать стоимость публикации;
- измерить границы `capture/decode` (через `camera_read_ms`), `vision` (существующие stage timings) и `publish` (encode + ZMQ);
- дать компактную терминальную строку не чаще 1 Гц, вне hot path;
- добавить аддитивные поля в существующий `performance`, не ломая M1-парсер и legacy-ключи;
- гарантировать детерминированные тесты без `sleep` через инъекцию времени;
- не создавать измеримого ухудшения hot path; заявлять это только по измерению, а не по предположению.

## 3. Текущие факты источника

### 3.1 Главный цикл `src/pi_camera/service_main.cpp`

| Строки | Что происходит | Следствие для M4 |
|---|---|---|
| 524–539 | `service_started`, `previous`, `next_frame`, `have_previous_frame`, `fps=0`, `min_fps=∞`, `frames_processed/published`, `previous_resources` | Состояние метрик живёт локальными переменными цикла; вынести в тестируемый модуль |
| 542–547 | `read_start = steady_clock::now()`, `engine.read_reusing(frame)`, счётчик кадров | `read_reusing` включает grab+retrieve+downscale (`camera_engine.cpp:38-49`), без разбивки по фазам |
| 550–552 | `now = steady_clock::now()` сразу после успешного read; `previous = now` | Timestamp кадра определён однозначно: момент успешного возврата read |
| 553 | `last_inter_frame_ms = seconds*1000` | dt считается между успешными read |
| 554–558 | `instantaneous=1/dt`; `min_fps`; `fps = 0.82*fps + 0.18*instantaneous` | EMA с фиксированным alpha 0.18, по кадрам, а не по времени. Первый кадр инициализирует `fps` |
| 559–564 | `estimated_missed_frame_periods += ceil(dt/expected)-1` при `dt > 1.5*expected`; `expected` из negotiated fps, fallback 30 | Это оценка по negotiated rate, не hardware counter |
| 588 | `tracking.track(track_input)` | Stage timings доступны после вызова |
| 623 | `StatusBuilder{}.build(statuses, fps, {640,360}, "pi")` | Legacy root `fps` = EMA-значение; non-finite → 0 (`status_builder.cpp:60`) |
| 624–637 | `field_region` | Не входит в M4, не менять |
| 638–646 | `vision_timing_ms` из `tracking.last_stage_ms()` | Stage boundaries: `tracking.cpp:77/161/214/230/358/360`; `total_ms` — от начала `track` до конца кластеризации |
| 647–649 | `service_elapsed_s = now - service_started`; `average_fps = frames_processed / elapsed` | Знаменатель — время последнего read, т.е. исключает обработку/публикацию текущего кадра |
| 650–659 | `performance` JSON | Публикуются `average_fps_run`, `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `vision_processing_ms`, `estimated_missed_frame_periods`, `rss_mb`, `cpu_percent` |
| 676–678 | `publish_status_video` → `++frames_published` | Результат отправки проверяется, но отказ не считается; время публикации не измеряется |
| 679–680 | `last_frame_cycle_ms` присваивается **после** publish | Опубликованное `previous_frame_cycle_ms` — цикл предыдущего кадра. Имя честное, но это нигде не зафиксировано |
| 681–693 | Resource sample ~1 Гц: `getrusage` + `/proc/self/statm`; CPU% по дельте | Значения в status — последний завершённый sample (до ~1 с давности); на не-Linux `-1` |
| 695–727 | `--test-state-file` snapshot: `frames`, `published`, `fps`, `performance`, … | Единственное место, где видны счётчики кадров; удобная точка интеграционной проверки |
| 729–733 | `sleep_until(next_frame)` | Цикл искусственно ограничен negotiated fps; при `--frame-delay-ms` — тестовый темп |

### 3.2 Подтверждённые дефекты семантики (не значения)

- `minimum_inter_frame_fps_run` до второго кадра публикуется как `0.0` (`service_main.cpp:652`). Это не измерение, а отсутствие измерения — нарушение правила «missing ≠ 0».
- `cpu_percent`/`rss_mb` используют `-1` как sentinel, но M1-парсер всё равно даёт `0.0F` при отсутствии, а UI/лог могут показать `0`. Sentinel не документирован в wire-контракте.
- Публикация не измеряется: нет `publish_ms` и нет счётчика отказов `publish_status_video`.
- `frames_processed`/`frames_published` — `int`, в JSON не публикуются, разница processed/published не наблюдаема.
- Нет `camera_read_ms`; `previous_frame_cycle_ms` смешивает read+vision+encode+send, поэтому нельзя понять, где потерян бюджет кадра.
- Периодической терминальной строки нет; стартовые логи (`service_main.cpp:483`, `:521`) телеметрией не являются.
- EMA по кадрам при паузе ведёт себя не как time-constant EMA: после паузы alpha остаётся 0.18 на кадр, а не на время. Это надо задокументировать, а не «улучшать» молча.

### 3.3 Потребитель и контракт M1

`src/laptop/status_panel_client.cpp:228-241` читает `performance.*` как optional float (`average_fps_run`, `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `vision_processing_ms`, `estimated_missed_frame_periods`, `rss_mb`, `cpu_percent`) и `vision_timing_ms.*` (`status_panel_client.cpp:216-226`). Неизвестные ключи игнорируются. Отсутствующий ключ даёт `present=false`, значение по умолчанию `0.0F` — поэтому M5 обязан отличать unavailable по `present`, а не по нулю.

### 3.4 Тесты и CMake

- `src/CMakeLists.txt:65-83`: `camera_pi_logic` (`status_builder`, `cam_settings`, `serial_link`), тесты линкуются к нему и регистрируются через `add_test`. Новый чистый модуль метрик должен следовать этому шаблону.
- `src/CMakeLists.txt:107-115`: `camera_service` и `pi_zmq_loopback` с `CAMERA_SERVICE_PATH`.
- `tests/pi_camera/status_builder_test.cpp`: legacy ключи, non-finite `fps → 0`.
- `tests/integration/pi_zmq_loopback_test.cpp:117-127`: запуск `--fake-camera --max-frames 200 --frame-delay-ms 50` с `--test-state-file`; `:161-167` проверяет `src`, `gates`. Здесь же проверяются новые поля и терминальная строка.
- Нет ни одного unit-теста метрик: логика зашита в `main` и ненаблюдаема без процесса.
- `capture_config`/`downscale_reuse` покрывают capture-слой, но не тайминги.

## 4. Семантика метрик (нормативно)

Обозначения: кадр `n` — успешный `read_reusing`; `T_n` — `steady_clock::now()` сразу после возврата read; `T_start` — момент перед входом в цикл (текущий `service_started`).
`dt_n = T_n - T_{n-1}` только для `n ≥ 2` и `dt_n > 0`.

| Метрика (JSON) | Единица | Определение | Первое значение | Недоступно |
|---|---|---|---|---|
| `fps_now` | fps | `1 / dt_n` | `n = 2` | отсутствует ключ |
| `fps_ema` | fps | `e_1 = 1/dt_2`; `e_n = 0.82*e_{n-1} + 0.18*(1/dt_n)`. Frame-sampled EMA, alpha 0.18, без time-constant | `n = 2` | отсутствует ключ |
| `average_fps_run` (есть) | fps | `frames_processed / max(elapsed, 1e-6)`; `elapsed = T_n - T_start` | `n = 1` | не бывает (всегда ≥0) |
| `average_publish_fps_run` | fps | `frames_published / max(elapsed, 1e-6)`, где `frames_published` — на момент сборки статуса (без текущего кадра) | первая сборка статуса | отсутствует ключ |
| `minimum_inter_frame_fps_run` (есть) | fps | `min(1/dt_k)` по всем `k` за lifetime процесса | `n = 2` | **отсутствует ключ** (не `0`) |
| `p1_low_fps_window` | fps | `1000 / mean(худшие k dt)`; `k = max(1, ceil(0.01*M))`; `M` — dt в кольцевом буфере, см. §4.1 | `M ≥ 100` | отсутствует ключ |
| `p1_low_window_samples` | count | `M` — на скольких dt посчитан `p1_low_fps_window` | `M ≥ 100` | отсутствует ключ |
| `inter_frame_ms` (есть) | ms | `dt_n * 1000` | `n = 2` | отсутствует ключ |
| `previous_frame_cycle_ms` (есть) | ms | `T_end(n-1) - read_start(n-1)`, где `T_end` — после publish предыдущего кадра | после 1-го publish | отсутствует ключ |
| `camera_read_ms` | ms | `T_n - read_start(n)`; включает grab+retrieve+downscale | `n = 1` | отсутствует ключ |
| `vision_processing_ms` (есть) | ms | `tracking.total_ms` текущего кадра | `n = 1` | не бывает |
| `previous_publish_ms` | ms | `T_after_publish(n-1) - T_before_publish(n-1)`; включает `imencode` и отправку | после 1-го publish | отсутствует ключ |
| `publish_failures_run` | count | Число `false` от `publish_status_video` за lifetime | первая сборка статуса (0) | не бывает |
| `frames_processed_run` | count | `uint64` processed кадров | `n = 1` | не бывает |
| `frames_published_run` | count | `uint64` успешных publish на момент сборки | первая сборка статуса (0) | не бывает |
| `estimated_missed_frame_periods` (есть) | count | `+= max(0, ceil(dt_n/expected)-1)` при `dt_n > 1.5*expected`; `expected = 1/negotiated_fps` (fallback 30) | `n = 2`, иначе 0 | не бывает (0 = оценка отсутствия пропусков) |
| `cpu_percent` (есть) | % | `100 * Δcpu_seconds / Δwall` между двумя завершёнными sample-ами, окно ≥ 1 с | после 1-й завершённой пары sample-ов | **отсутствует ключ** (не `-1`, не `0`) |
| `rss_mb` (есть) | MiB | RSS из `/proc/self/statm` × page size | первый успешный sample | **отсутствует ключ** |
| `resources_age_ms` | ms | `T_status_build - T_last_resource_sample` | после 1-го sample | отсутствует ключ |

Пояснения, обязательные в реализации и документации:

- `fps_ema` — не «сглаженный FPS за секунду». Это EMA по кадрам; при нерегулярном темпе её значение зависит от числа кадров, а не от времени. Менять alpha или переходить на time-constant EMA можно только отдельным решением.
- Legacy root `fps` остаётся идентичен текущему `fps_ema` (тот же аккумулятор), включая поведение «0 до второго кадра». Это legacy-заглушка, новые поля её не наследуют.
- `average_fps_run` и `average_publish_fps_run` — за весь запуск, не скользящее окно; перезапуск процесса обнуляет.
- `minimum_inter_frame_fps_run` — worst single interval, чувствителен к одной паузе; это не p1 и не «типичная просадка».
- `previous_frame_cycle_ms` и `previous_publish_ms` намеренно относятся к предыдущему кадру: статус собирается до публикации текущего. Лаг зафиксирован, а не скрыт.
- `estimated_missed_frame_periods` — оценка по negotiated rate. Не называть `dropped_frames`: фактических счётчиков capture/publish нет.
- Ресурсные метрики обновляются ~1 Гц и валидны только на Linux. `resources_age_ms` делает staleness явным.

### 4.1 Определение `1% low` (нормативно)

- Хранилище: кольцевой буфер последних `N = 3000` значений `dt` (мс между успешными read). При 30 FPS это ≈ 100 с; память — 12 КБ (`float[3000]`).
- `M = min(frames_processed - 1, N)`.
- Порог осмысленности: `M ≥ 100`. Меньше — оба ключа отсутствуют: при `M = 100` худший 1% = 1 кадр, то есть `1% low` дублирует `min` и вводит в заблуждение.
- `k = max(1, ceil(0.01 * M))` — число худших кадров.
- Отбор: `k` наибольших `dt` через `std::nth_element` (O(M), без полной сортировки), затем точное среднее по ним → `mean_ms`.
- `p1_low_fps_window = 1000 / mean_ms`.
- Это «средний FPS худшего 1% кадров в текущем окне», а не `p99(dt)` и не `min`.
- Окно скользящее: после `M = N` старые `dt` вытесняются. Приёмочный прогон 60–100 с при 30 FPS укладывается в окно целиком, поэтому для типового замера окно = весь прогон; для прогона длиннее ~100 с это «последние ~100 с», и имя метрики содержит `window`, а не `run`.
- Окно — **вариант A, скользящее**, подтверждено пользователем 2026-11-28. Вариант «весь прогон» отклонён: память растёт с длительностью, а имя `run` становится ложным при ограничении буфера.
- Пересчёт — на каждой сборке статуса, O(M) без сортировки. Стоимость фиксируется в отчёте (§10.2); если на Pi она значима, допускается пересчёт раз в 1 с без изменения семантики — это решение реализации, не спеки.
- Инвариант: `minimum_inter_frame_fps_run ≤ p1_low_fps_window ≤ average_fps_run` (при окне = всему прогону строго; при длинном прогоне средний FPS считается за весь запуск и может быть чуть ниже p1 окна).

## 5. Терминальная строка (нормативно)

Формат (одна строка, ASCII, без локализации):

```
PI fps now=%.1f ema=%.1f avg=%.1f min-if=%.1f p1low=%.1f frame_ms=%.1f vision_ms=%.1f read_ms=%.1f pub_ms=%.1f missed_est=%llu cpu=%s rss=%s
```

- `p1low` — `p1_low_fps_window`, только при `M ≥ 100`; иначе `n/a`.
- `cpu` — `%.1f%%` или `n/a`; `rss` — `%.1fMB` или `n/a`; недоступные `now/ema/min-if/p1low/pub_ms` печатаются как `n/a`.
- `frame_ms` в строке — `previous_frame_cycle_ms` (последний завершённый цикл).
- Частота: не чаще одного раза в 1000 мс по `steady_clock`; проверка и печать — вне обработки кадра, после publish, перед `sleep_until`.
- Никакого I/O, `flush`, форматирования и блокировок на каждом кадре. Строка формируется только в момент срабатывания.
- Первая строка — не раньше первого срабатывания (≥1 с после старта), с `n/a` для ещё не набранных метрик.
- Sink инъектируемый (по умолчанию `std::cout`), часы инъектируемые — для теста.
- Флаг отключения `--no-perf-line` — **решено 2026-11-28:** да; по умолчанию строка включена, флаг только выключает её.
- Строка не заменяет JSON и не влияет на него; ошибки/предупреждения остаются в `stderr`.

## 6. JSON-контракт (аддитивный)

Внутри существующего `performance`:

- сохраняются все текущие ключи и их типы;
- добавляются `fps_now`, `fps_ema`, `average_publish_fps_run`, `p1_low_fps_window`, `p1_low_window_samples`, `camera_read_ms`, `previous_publish_ms`, `publish_failures_run`, `frames_processed_run`, `frames_published_run`, `resources_age_ms`;
- недоступные метрики **опускаются**, а не публикуются как `0`/`-1` (для `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `cpu_percent`, `rss_mb` это осознанное изменение поведения существующих ключей: M1-парсер уже трактует отсутствие как `present=false`, значение по умолчанию не меняется);
- `metrics_version` не вводится: schema review не показал пользы, а версия без миграции — лишний контракт;
- `vision_timing_ms` не меняет имена и границы;
- `field_region`, `gates`, legacy root `fps`/`src`/`frame_wh` не меняются;
- `--test-state-file` snapshot получает те же новые поля через `performance`, плюс остаётся `frames`/`published`.

Старые клиенты (M1-парсер, SDL UI, внешние скрипты) продолжают работать: отсутствующие ключи для них эквивалентны недоступности; неизвестные ключи игнорируются.

## 7. Отказные и граничные семантики

- `dt ≤ 0` (одинаковые timestamps, перевод часов назад): sample игнорируется, `fps_now`/`dt`/`min` не обновляются, деления на ноль нет.
- `dt` не-finite: невозможно для `steady_clock`; на всякий случай — sample игнорируется.
- Первый кадр: `fps_now`, `fps_ema`, `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_*` отсутствуют; `average_fps_run`, `camera_read_ms`, `vision_processing_ms`, счётчики присутствуют.
- Пауза/ stall: `fps_now` падает, `fps_ema` падает на 18% к новому значению за кадр, `min` фиксирует провал, `missed_est` растёт; `average_fps_run` продолжает падать монотонно. Это ожидаемое поведение, не ошибка.
- `publish_status_video == false`: `publish_failures_run += 1`, `frames_published_run` не растёт, `previous_publish_ms` всё равно измеряется (время потрачено).
- Нет ресурсного sample (не-Linux, ошибка `/proc`): `cpu_percent`/`rss_mb`/`resources_age_ms` отсутствуют; никогда не `0`.
- Переполнение: счётчики `uint64`; `estimated_missed_frame_periods` — насыщающее сложение; конверсия в JSON без потери точности для реалистичных значений; никаких `int`-переполнений.
- `M < 100`: оба ключа `1% low` отсутствуют, строка печатает `p1low=n/a`; это не ошибка, а нехватка выборки.
- В окне есть пауза: `p1_low_fps_window` падает, но не ниже `min` и не выше `average`; одна пауза на 1000 кадров даёт `p1_low` заметно выше `min` (см. §9, тест 4).
- `--once`/`--max-frames`: метрики валидны, но не являются устойчивым замером; приёмочные числа требуют отдельного длинного прогона.
- Короткий прогон (< 1 с): терминальная строка может не появиться — это не ошибка.

## 8. Архитектура и размещение

Рекомендуемый вариант A (принят как основа spec):

- новый чистый модуль `src/pi_camera/performance_metrics.hpp/.cpp` в библиотеке `camera_pi_logic`, без OpenCV/ZMQ/nlohmann в заголовке;
- `PerformanceMetrics` — состояние и формулы §4; вход: `TimePoint now`, длительность read, длительность vision, длительность publish, факт успеха publish, negotiated fps, resource sample; выход: `PerformanceSnapshot` с `std::optional` для недоступных полей; внутри — кольцевой буфер `float dt[N=3000]` для `1% low` (§4.1), без аллокаций на кадр;
- `PerformanceReporter` — только решение «пора печатать» и форматирование строки §5; I/O делает вызывающий;
- `service_main.cpp` заменяет локальные переменные метрик вызовами модуля и сохраняет порядок операций; JSON собирается из snapshot;
- регистрация: `src/CMakeLists.txt` (источник в `camera_pi_logic`, тест по шаблону `status_builder`).

Отклонённые варианты:

- B: расширять `StatusBuilder` — он чистый per-frame JSON-билдер без времени и состояния; смешение ухудшит тестируемость.
- C: оставить логику в `service_main.cpp` — ненаблюдаема без запуска процесса, детерминированные тесты §9 невозможны.

Границы таймеров фиксируются в коде комментарием: `camera_read_ms` = только `engine.read_reusing`; `vision_processing_ms` = только `tracking.track`; `previous_publish_ms` = `imencode` + два `zmq_send`; всё остальное в цикле — `previous_frame_cycle_ms - (read + vision + publish)` (residual не публикуется в V1).

## 9. Тесты (детерминированные, без `sleep`)

Новый `tests/pi_camera/performance_metrics_test.cpp` (линкуется к `camera_pi_logic`):

1. Первый кадр: `fps_now`/`fps_ema`/`min`/`inter_frame_ms` отсутствуют; `average_fps_run` и `camera_read_ms` присутствуют.
2. Ровно 30 Гц: `fps_now = 30`, `fps_ema` сходится к 30 по явной рекурсии, `average_fps_run` соответствует `frames/elapsed`.
3. Переменный темп + пауза 1000 мс: точная ожидаемая последовательность EMA (alpha 0.18), `min` = минимальный `1/dt`, `estimated_missed_frame_periods` = точное значение по формуле.
4. `1% low` и `min` на одной выборке: (a) 1000 dt (999×33.3 мс, 1×1000 мс) → `min = 1.0`, `p1_low ≈ 7.7` (среднее худших 10), инвариант `min ≤ p1_low ≤ average`; (b) `M = 99` → оба p1-ключа отсутствуют; (c) после 3100 dt ранняя пауза вытеснена из окна: `p1_low_window_samples = 3000`, `p1_low` возвращается к уровню обычных кадров.
5. Processed vs published: инъекция отказа publish; `frames_processed_run > frames_published_run`, `publish_failures_run` растёт.
6. CPU/RSS unavailable: snapshot не содержит значений; рендер строки даёт `cpu=n/a rss=n/a`, никогда `0`.
7. Границы таймеров: `previous_frame_cycle_ms ≥ previous_publish_ms`, `camera_read_ms ≥ 0`, `vision_processing_ms ≥ 0`; лаг `previous_*` проверяется на двух кадрах.
8. Reporter: при `t < 1000 мс` не срабатывает; при `t = 1000` срабатывает один раз; формат содержит `n/a` до данных; число вызовов sink ровно по числу срабатываний.
9. Backward compatibility: payload проходит M1 `parse_status_payload`; legacy ключи на месте с прежними типами; новые ключи разбираются как optional.
10. Overflow/saturation: `UINT64_MAX`-счётчики не дают UB; `dt = 0` игнорируется; длинный счётчик не ломает JSON.

Интеграционные проверки (`pi_zmq_loopback`, без реального железа):

- `--fake-camera --max-frames 200 --frame-delay-ms 50`: после ≥2 кадров в status есть `fps_now`/`fps_ema`/`camera_read_ms`; `minimum_inter_frame_fps_run` либо отсутствует (ранний кадр), либо > 0;
- `--test-state-file` содержит `frames_processed_run`/`frames_published_run`;
- терминальная строка появляется в логе не чаще 1 Гц: для прогона длительностью `S` секунд число строк ≤ `S + 1`;
- `--max-frames 1`: строка не обязана появиться, сервис завершается успешно.

Регрессия: `status_builder`, `capture_config`, `downscale_reuse`, `pi_zmq_loopback` + полный CTest.

## 10. Приёмка

### 10.1 Приёмка spec (сейчас)

- определения, единицы и границы таймеров однозначны;
- контракт JSON аддитивен, недоступность явная;
- частота и стоимость терминальной строки ограничены конструктивно;
- тесты детерминированы и покрывают §9;
- команды host/Pi и протокол измерения описаны;
- открытые решения вынесены пользователю, а не решены молча.

### 10.2 Приёмка реализации (позже, после плана и отдельной команды)

- strict TDD RED→GREEN для каждого пункта; новый тест `performance_metrics` зелёный;
- targeted `performance_metrics|status_builder|pi_zmq_loopback|capture_config|downscale_reuse` зелёные;
- полный CTest без регрессий относительно baseline 41/41;
- host build всех целей, включая `camera_service` и `camera_ui`;
- проверка отсутствия измеримого hot-path ухудшения: bounded `--fake-camera` прогон до/после, сравнение распределения `previous_frame_cycle_ms`; fake-camera на host **не** является Pi-измерением;
- `Pi build (pi-release)` и Pi runtime — отдельный разрешённый прогон, `--no-serial`, sustained ≥ 60 с; отчёт: `now/ema/avg/min-if/p1low` (+`p1_low_window_samples`), read/vision/publish ms, missed_est, CPU/RSS;
- `24+ FPS` в M4 не заявляется.

## 11. Границы

Вне scope M4: оптимизация камеры/hot path; UI-отображение и layout (M5); перцентили кроме p1-low (`p50/p95/p99`), окна другого размера, пересчёт по времени; переименование legacy `fps`; смешение PI/PC namespace; thermal-мониторинг; hardware-счётчики dropped frames; contour/mask payload; Pi deploy/SSH/сеть/V4L2/service/serial/моторы/прошивка; Git push; изменение `saved_gates.json`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`, `FIX_LOG.md` и незавершённых планов.

## 12. Пересечение с планами и открытые решения

### 12.1 Пересечение

- `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md`, Task 3 (profiling) и задачи по reliability/ресурсам: M4 даёт измерительную основу, но не закрывает чекбоксы этого плана. Предлагается **датированный addendum** к плану со ссылкой на spec M4, без переписывания истории; альтернатива — отдельный план `pi-performance-telemetry`.
- `2026-11-19-opencv-ui-rewrite.md` — M5; M4 не трогает UI.
- M1 spec остаётся DRAFT; M4 не переоткрывает M1 и не меняет его парсер.

### 12.2 Решения (закрыты 2026-11-28)

1. **`1% low` — решено пользователем 2026-11-28:** выводить три метрики FPS — average, min, `1% low`. Окно — **вариант A** (скользящее, 3000 кадров ≈ 100 с, среднее худшего 1%, порог `M ≥ 100`), подтверждено 2026-11-28.
2. `--no-perf-line` — **решено 2026-11-28:** да, флаг без изменения default.
3. Лаг `previous_publish_ms`/`previous_frame_cycle_ms` — **решено 2026-11-28:** оставить; порядок цикла не перестраивать.
4. `minimum_inter_frame_fps_run` — **решено 2026-11-28:** до второго кадра ключ отсутствует, не `0`.
5. План — **решено 2026-11-28:** датированный addendum к плану 2026-11-20, отдельный план не создаётся.

## 13. Команды проверки

Host (после реализации; версии фиксировать из вывода):

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
$env:CAMERA_CPP_TOOLCHAIN_PREFIX = 'C:/msys64/ucrt64'
$build = 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
cmake --build $build --parallel 8
ctest --test-dir $build -R '^(performance_metrics|status_builder|pi_zmq_loopback|capture_config|downscale_reuse)$' --output-on-failure
ctest --test-dir $build --output-on-failure
```

Pi (выполняет пользователь, только по отдельному разрешению):

```bash
cmake --preset pi-release
cmake --build --preset pi-release --target camera_service --parallel 2
ctest --preset pi-release
./camera_service --no-serial --max-frames 1800   # ~60 c при 30 fps, foreground
```

Для Pi-замера фиксировать: дату, железо/ОС, разрешение и negotiated fps, длительность, число кадров, `now/ema/avg/min-if`, `camera_read_ms`, `vision_processing_ms`, `previous_publish_ms`, `missed_est`, CPU/RSS, температуру (внешний замер, если доступен). Короткий smoke устойчивостью не считается.

## 14. Статус

Spec создана 2026-11-28, обновлена 2026-11-28 (`1% low` добавлен по решению пользователя, окно — вариант A), статус **APPROVED 2026-11-28**. Решения §12.2 закрыты. Реализация, тесты и runtime не изменялись; следующий шаг — план, затем отдельная команда на реализацию.
