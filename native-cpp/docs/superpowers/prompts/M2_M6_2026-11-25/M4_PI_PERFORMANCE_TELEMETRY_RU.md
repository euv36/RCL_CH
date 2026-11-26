# PROMPT M4 — Pi Performance Telemetry

**Stable module ID:** `pi-performance-telemetry`  
**Alias:** M4  
**Зависимость:** M1 `vision-source-contract` (реализован; spec DRAFT)  
**Статус:** архитектурное направление утверждено; spec M4 не создана; implementation/Pi runtime запрещены.

> Читать вместе с `00_COMMON_PROTOCOL_RU.md`.

## 1. Цель

Спроектировать однозначную низконакладную телеметрию Raspberry Pi: отдельные current/instant FPS, сглаженный FPS, средний за запуск, минимум межкадрового FPS, stage timings, пропуски кадров и ресурсы. В терминал Pi — компактная строка не чаще 1 Гц. В существующий status JSON — аддитивные поля после согласования M1 contract.

M4 — измеримость, не оптимизация. Оптимизация camera hot path — по M6 после отдельного slice и только по профилю.

## 2. Факты активного дерева (перепроверить)

`src/pi_camera/service_main.cpp`:

- после успешного `engine.read_reusing(frame)` увеличивается `frames_processed`;
- интервал между успешными read timestamps → `seconds`; `instantaneous = 1.0 / seconds` для min и сглаженного `fps`;
- сглаживание: `fps = fps * 0.82 + instantaneous * 0.18` после первого значения; первый sample инициализирует FPS;
- `min_fps` — минимум всех instantaneous `1/dt` за lifetime процесса; это **не** p1 percentile/1% low;
- `last_inter_frame_ms` — интервал между кадрами;
- `frames_processed / service_elapsed_s` → `performance.average_fps_run`;
- публикуются `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `vision_processing_ms`, `estimated_missed_frame_periods`, `rss_mb`, `cpu_percent`;
- `vision_timing_ms`: `color_conversion`, `field_region`, `mask`, `connected_components`, `cluster`, `total`;
- resource sample через `getrusage` и `/proc/self/statm` примерно раз в секунду; CPU/RSS в status из последнего sample;
- `frames_published` увеличивается после успешного `publish_status_video`;
- `last_frame_cycle_ms` присваивается после формирования/publish JSON → проверить, не является ли опубликованное `previous_frame_cycle_ms` значением предыдущего кадра; определить точное имя по фактическому порядку;
- периодической compact performance line в stdout нет; startup log не считать терминальной телеметрией.

`docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md` и `rpi-camera-debug` требуют FPS/latency/stage times/CPU/RAM/dropped frames и sustained Pi performance.

## 3. Семантика метрик

Spec точно определяет units, sampling timestamps, smoothing window/time constant, reset/lifetime, unavailable semantics и источник:

- `PI_NOW_FPS` — последняя instantaneous rate по двум успешным frame reads; до второго кадра `unavailable`, не 0.
- `PI_EMA_FPS` — сглаженный FPS; если сохраняется alpha=0.18, документировать точную рекурсию/sample time и проверить стабильность при variable dt; time-constant EMA — только после design discussion.
- `PI_AVG_FPS` — `processed_frames / elapsed_since_service_start`; определить, нужен ли отдельно `published_frames / elapsed` и как показывать publish bottleneck.
- `PI_MIN_INTER_FRAME_FPS` — минимум `1/dt` (worst interval); **не называть 1% low**.
- `PI_1PCT_LOW_FPS` — вне scope, пока не определены percentile/window/capacity; если acceptance требует, спроектировать отдельно и не переименовывать min.
- `PI_INTER_FRAME_MS`, `PI_CYCLE_MS`, `PI_VISION_MS`, per-stage times; точно установить границы таймеров и доступность capture/decode/encode/publish.
- `PI_MISSED_PERIODS` / dropped frames: отличать estimated missed periods от известных dropped capture/publish; не выдавать estimate за hardware counter.
- `PI_CPU_PERCENT`, `PI_RSS_MB`: units, interval, sample timestamp, unavailable values.

Все status fields — аддитивно и backwards-compatible. Не менять/удалять legacy root `fps` без отдельного согласования; M1 предполагает, что его семантика пока legacy.

## 4. Терминальная строка

Компактный stdout report не чаще 1 Гц, например:

`PI fps now=... ema=... avg=... min-if=... frame_ms=... vision_ms=... missed_est=... cpu=...% rss=...MB`

Требования:

- `steady_clock`, без per-frame I/O, без flush/stdout lock на каждом кадре;
- aggregate/format/print вне critical frame processing и вне held mutexes;
- no unbounded buffers, no logging every frame, no excessive string/JSON allocations in hot path;
- первая строка до достаточных samples показывает `n/a`;
- no divide-by-zero, non-finite, negative или stale metrics как healthy zero;
- quiet/disabled option — только если пользователь согласен; default полезен для foreground test.

## 5. JSON/M1 dependency

M1 parser уже разбирает `performance`, `field_region`, `vision_timing_ms`; M4 должен согласовать точные имена и optional typed parse contract. Если M1 spec формально не утверждён, M4 может определить producer additions как proposal, но обязан указать dependency и не хардкодить конфликтующую схему.

Предпочтительно nested `performance` additive keys с явными именами, preserve existing keys. `metrics_version` — только если schema review докажет пользу; не вводить по привычке. Missing metric ≠ measured 0.

## 6. Тесты

Чистый deterministic metrics accumulator с инъекцией timestamps/samples, без sleep:

1. First frame: instant/EMA/min unavailable или initialized по явной семантике.
2. Constant 30 Hz: now/EMA/average сходятся по определениям.
3. Variable cadence/pauses/resumed stream: EMA, missed periods, min.
4. Min inter-frame ≠ p1; пример, где min и percentile различаются, проверяет labels.
5. Processed vs published counters различны.
6. CPU/RSS unavailable (`-1` или optional) не рендерится как 0%/0 MB.
7. Timing boundaries неотрицательны и не включают следующий кадр; проверить previous-frame lag.
8. Terminal reporter ≤1 Гц и вне per-frame hot path; injectable clock/sink.
9. Backward compatibility: старые JSON keys сохранены; M1 parser понимает новые значения как optional/unavailable.
10. Overflow/saturation и long-running counters.

Запускать `status_builder`, `pi_zmq_loopback`, `capture_config`, `downscale_reuse`, Pi service tests и новые metrics tests; смотреть strict `pi-release`.

## 7. Границы

- M4 не реализует UI display; M5 consumes fields.
- M4 не оптимизирует камеру и не заявляет 24+ FPS.
- Не переименовывать legacy `fps`; не смешивать PI и PC namespaces.
- Не ставить label `1% low`, пока percentile реально не считается.
- No Pi deploy/live terminal без отдельного разрешения; future field run — `--no-serial`.
- No serial/UART, motors, firmware, persistent service.

## 8. Координация планов

M4 пересекается с `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` Task 3 (profiling), reliability и resource measurements. Показать точное пересечение и спросить: датированный addendum или отдельный `pi-performance-telemetry` plan. Не переписывать старые checkboxes/history.

## 9. Приёмка M4

Spec success: точные definitions, units, timing boundaries, terminal frequency/overhead, additive JSON contract, failure semantics, deterministic tests, полные команды и hardware measurement protocol. Implementation acceptance позже: подтверждённая сборка/тесты и отсутствие измеримого adverse hot-path effect. Фактический FPS и 24+ — только отдельный разрешённый Pi run с фиксированными условиями.

## 10. Результат текущего промпта

Создать только `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md`. Сверить M1 status contract. В финале перечислить legacy metrics, proposed names, open schema decisions, plan overlap; SHA-256; попросить approval. Остановиться до Plan/Tasks/Implementation.

Главный вопрос: требуется ли для приёмки настоящий 1% low (тогда определить percentile/window/capacity), или достаточно честного `minimum_inter_frame_fps_run`?
