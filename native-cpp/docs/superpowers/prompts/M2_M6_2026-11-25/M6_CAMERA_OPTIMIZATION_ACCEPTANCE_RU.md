# PROMPT M6 — Camera Optimization & Acceptance

**Stable module ID:** `camera-optimization-acceptance`  
**Alias:** M6  
**Зависимости:** каждый реализованный slice M1–M5  
**Статус:** архитектурное направление утверждено; spec M6 не создана; hardware/runtime actions запрещены.

> Читать вместе с `00_COMMON_PROTOCOL_RU.md`. M6 — обязательный gate после каждого feature slice и финальный acceptance protocol, а не «оптимизация в конце».

## 1. Принцип

Не оптимизировать вслепую и не принимать «стало быстрее» без замера. Сначала baseline и профиль полного camera path, затем минимальное измеренное изменение, затем повторный замер качества и производительности, независимый review, тесты, документы, checkpoint.

## 2. Цикл после каждого slice

### A. Baseline до изменения

Зафиксировать:

- source hash/список файлов; какие frames/sequences использованы; калибровки — без копирования пользовательских данных;
- resolution, FourCC, negotiated fps, transforms, освещение, exposure/WB;
- targeted tests;
- тайминги по стадиям: capture/read, decode, resize, rotate, color conversion, Field ROI, masks, connected components, fragments, cluster, status JSON, encode, publish, PC receive/process/render;
- mean/median/p95/p99/max, instant/EMA/average FPS, min inter-frame, true 1% low только если реально реализован, dropped/estimated missed, CPU/RSS/temp/throttling;
- качество: field mask precision/recall/coverage, fragment retention у борта, background/wall false positives, gate precision/recall, identity stability, occlusion semantics.

Сравнивать только одинаковые условия. Если baseline нет — сначала instrumentation, не «оптимизация».

### B. Optimization pass после одной функции

- Найти фактическое узкое место полного пути, а не предполагаемое.
- Проверить copies/allocations, OpenCV calls, buffer reuse, queue/backpressure, decode/encode, ZMQ, threads, stale frames, thermal/power.
- Делать только измеренные изменения в одобренном scope.
- Повторно проверить detection quality, geometry, state/stale, drops, latency.
- Не жертвовать recall/false-positive rejection, boundary fragments, G1/G2 identity, G3 semantics, confidence, provenance, source separation ради FPS.
- Если безопасного выигрыша нет — оставить код и записать причину.

### C. Независимый review

Reviewer — не автор изменения. Передать diff/SHA-256, spec/plan, затронутые файлы, тесты, профиль, риски. Self-review — только дополнительно. Critical/Important findings исправлять по одному через RED/GREEN. Если независимый review недоступен — `INDEPENDENT REVIEW: NOT PERFORMED`; gate не завершён.

### D. Сборка и тесты

- Strict TDD: RED → GREEN → REFACTOR.
- Targeted tests → broader CTest → full suite.
- Windows `windows-release`; Pi `pi-release` со strict OpenCV/libzmq, если доступен.
- Host x86 не выдавать за Pi.
- `-Wall -Wextra -Wpedantic`; ASan/UBSan, clang-tidy — когда доступны.
- Проверять фактический target `camera_ui`, не путать с optional `camera_laptop_ui`.
- C++20 baseline.

### E. Документы и checkpoint

После каждой функции:

- обновить `TASKS_LOG.md` (что сделано/проверено);
- append-only `FIX_LOG.md`;
- `docs/VERIFICATION.md` — команды, результаты, категории;
- статус spec/plan без перезаписи несвязанной работы;
- README/MANIFEST/CHECKSUMS;
- полный standalone ZIP: active source/docs/tests/licenses/build instructions; исключить build outputs, secrets, пользовательские runtime calibration без разрешения;
- проверить CRC/SHA-256; не смешивать старые/новые архивы без review diff.

## 3. Протокол производительности

- Цель проекта: sustained **≥24.0 FPS average**.
- `rpi-camera-debug` дополнительно задаёт 60-секундный прогон и true 1% low ≥22 FPS; согласовать с утверждёнными docs до acceptance и определить sampling.
- Не путать `minimum_inter_frame_fps_run` с 1% low.
- Pi 4 ARM64; точная камера и negotiated mode `/dev/video0`, FourCC, resolution, exposure/WB, освещение/поле, firmware/kernel/power.
- Формальный прогон ≥60 с, лучше несколько минут/повторов, с активным camera pipeline и Windows status/video load.
- Отчёт: frames read/processed/published; PI_NOW/EMA/AVG; true min inter-frame; true p1, если используется; mean/median/p95/p99/max; stage times; estimated vs actual drops; CPU/RSS/temp/throttling/errors.
- Missing/unstable → `UNVERIFIED`, не `PASS`.
- Field quality — отдельные метрики, не заменяются FPS.
- Hardware/perf run — только отдельное текущее разрешение; future field test `--no-serial`, без моторов/serial.

## 4. Категории доказательности

`SOURCE REVIEWED`, `UNIT TESTED`, `HOST BUILD VERIFIED`, `WINDOWS UI BUILD/RUN VERIFIED`, `PI BUILD VERIFIED`, `CAMERA HARDWARE VERIFIED`, `SUSTAINED PERFORMANCE VERIFIED`, `ROBOT LOAD VERIFIED`.

Не сворачивать и не выводить downstream из upstream. Host build ≠ Pi; synthetic ≠ camera; short smoke ≠ sustained; PC UI run ≠ Pi camera run.

## 5. Текущий baseline (2026-11-25)

- 35 тестов, 34 прошли, 1 упал — `tracking` на `tests/vision/tracking_test.cpp:177` (`field_diag.valid`).
- OpenCV 5.0.0; отдельный audit host без OpenCV/libzmq — не полноценная сборка.
- Windows UI runtime не проверен; Pi build/runtime не проверены; sustained 24+ не измерен.
- Независимый review был у M1; для field slice — только self-review; это не закрывает M6 gate.
- Три полевых кадра и Python evaluator — приблизительная диагностика, не benchmark.
- Пользовательский прогон: `camera_service` собрался, live video в Windows UI, FPS ~12–13, локальный `FIELD ROI INVALID`; точный Pi status не доказан. G1 save/reset — пользовательские данные, не трогать.

## 6. Координация планов

Пересечения: `2026-11-23-field-region-and-fragment-preservation.md`, `2026-11-20-camera-audit-refactor.md`, `2026-11-19-opencv-ui-rewrite.md`. Не перезаписывать. На plan phase пользователь выбирает addendum или отдельный plan. `FIX_LOG.md` — append-only.

## 7. Приёмка M6

Spec должна определить:

- per-feature gate и final protocol;
- baseline/after measurement template;
- optimization rules и quality guardrails;
- independent review requirements;
- build/test matrix;
- docs/checkpoint contents;
- Pi sustained protocol;
- evidence categories;
- failure/unverified semantics.

Implementation acceptance требует реальных измерений и review. Нельзя объявлять 24+ FPS по короткому smoke, host build или synthetic frames.

## 8. Результат текущего промпта

Создать только `docs/superpowers/specs/2026-11-25-m6-camera-optimization-acceptance.md` после design discussion. Согласовать с `docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md`, `docs/GATE_FEATURE_EXECUTION_PROMPT_RU.md`, `rpi-camera-debug`, `WORKING_RULES.md`, camera audit plan. Не изобретать percentile algorithm/acceptance number. Сохранить, показать SHA-256, перечислить blockers/open questions, попросить approval и остановиться. Hardware run не выполнять.

Главный вопрос: нужен ли настоящий 1% low ≥22 FPS как обязательный критерий, или достаточно sustained average ≥24 FPS + честный minimum inter-frame?
