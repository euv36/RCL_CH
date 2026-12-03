# Спецификация M6: `camera-optimization-acceptance` — оптимизация и приёмка камеры

| Поле | Значение |
|---|---|
| Стабильный ID модуля | `camera-optimization-acceptance` |
| Алиас | M6 |
| Версия | V1 |
| Дата подготовки | 2026-11-30 |
| Статус | **APPROVED — одобрено пользователем 2026-11-30** |
| Зависимости | Реализованные slices M1–M5; существующие контракты M1/M4 и отображение M5 |
| Активное дерево | `native-cpp/` из `RCL_CH-for-recording.zip` |
| Связанные документы | `docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md`; `docs/GATE_FEATURE_EXECUTION_PROMPT_RU.md`; `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md`; `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md`; `docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md`; `M6_CAMERA_OPTIMIZATION_ACCEPTANCE_RU.md`; `rpi-camera-debug/SKILL.md` |

> Эта спецификация задаёт процесс измерения, оптимизации и приёмки. Она не является планом реализации и не разрешает изменение исходников, runtime-конфигурации, калибровок, сетевой конфигурации или аппаратного окружения. Следующие артефакты создаются отдельными этапами после одобрения этой спецификации.

## 1. Принятые решения и исходные ограничения

### 1.1. Обязательные пороги производительности

По прямому решению пользователя от **2026-11-30** обязательны оба критерия:

| Метрика | Критерий |
|---|---:|
| Sustained average | `average_fps_run >= 24.0 FPS` |
| True 1% low | `p1_low_fps_window >= 22.0 FPS` |
| Длительность одного формального прогона | не менее 60 секунд фактического elapsed time |

Оба порога должны быть выполнены. Один показатель не компенсирует провал другого. Значения из PC UI, `fps_ema`, короткого smoke или fake-camera loopback не заменяют эти два критерия.

### 1.2. Источник истины для `1% low`

Не вводить новый алгоритм. Использовать утверждённое определение M4, §4.1, и уже реализованное поле `performance.p1_low_fps_window`:

- вход — последние `N = 3000` валидных межкадровых интервалов `dt` в миллисекундах;
- `M` — фактическое количество валидных `dt` в текущем окне;
- для расчёта требуется `M >= 100`; иначе p1-поля отсутствуют и критерий не может получить `PASS`;
- `k = max(1, ceil(0.01 * M))`;
- выбираются `k` наибольших `dt`, считается их среднее `mean_ms`;
- `p1_low_fps_window = 1000 / mean_ms`;
- `p1_low_window_samples` показывает фактическое количество валидных интервалов, а не `frames_processed - 1`.

Это скользящий показатель окна, а не минимум и не обязательно перцентиль всего запуска. Для длительного прогона, в котором накопилось больше 3000 интервалов, отчёт обязан указывать, что p1 относится к последнему окну. Перерасчёт не чаще 1 Гц уже разрешён M4 и не меняет семантику.

`minimum_inter_frame_fps_run` остаётся отдельной диагностической метрикой худшего одиночного интервала. Её нельзя называть или подставлять вместо `1% low`.

### 1.3. Общие правила

1. M6 — обязательный optimization/verification gate после каждого нового feature slice M1–M5 и итоговый acceptance protocol для camera stack; это не разовая косметическая оптимизация в конце.
2. Сначала измеряется baseline полного доступного пути. Если полноценного baseline нет, сначала выполняется только необходимая instrumentation/baseline work; оптимизация вслепую запрещена.
3. Оптимизируется одна подтверждённая узкая функция за раз. Если измеримого безопасного выигрыша нет, код не меняется, а причина и результаты фиксируются.
4. Производительность не может улучшаться за счёт снижения качества field/gate detection, потери boundary fragments, false-positive rejection, G1/G2 identity, G3 semantics, confidence, provenance или разделения источников.
5. Host/x86, synthetic frames и fake-camera loopback не считаются Pi build, real-camera run или sustained performance evidence.
6. Для аппаратного прогона будущая команда запускает camera service с `--no-serial`; serial, моторы и робот не задействуются.
7. Отсутствующие или нестабильные метрики — `N/A`/`UNVERIFIED`, не `0`, не `PASS`.
8. Production language baseline — C++20. Фактические build targets определяются текущими CMake-файлами; Windows UI target — `camera_ui`, не optional `camera_laptop_ui`.

## 2. Цель и ожидаемые результаты

M6 должна сделать доказуемыми следующие утверждения:

- какое состояние camera pipeline измерялось;
- на каких исходниках, кадрах/sequences и аппаратно-программных настройках;
- сколько времени занимает каждый измеримый участок пути от получения кадра до Pi publish и Windows display;
- достигаются ли оба обязательных FPS-порога на реальном Raspberry Pi 4 с реальной камерой;
- сохраняется ли detection quality при каждом оптимизационном изменении;
- кто независимо проверил изменение и какими командами оно подтверждено.

Итог M6 — воспроизводимый набор baseline/after reports, результаты quality regression, независимый review, build/test evidence, hardware acceptance report и полный source checkpoint.

## 3. Рассмотренные варианты процесса

| Вариант | Преимущество | Недостаток | Решение |
|---|---|---|---|
| A. Отложить весь M6 до появления Pi и камеры | Не возникает риска принять host-показатели за аппаратные | Сейчас нельзя подготовить измерительный протокол, проверить контракты и выявить software blockers | Не выбран |
| B. Выполнить host/fake-camera проверки и объявить M6 принятой | Можно быстро получить локальный результат | Ложно приравнивает x86/synthetic к Pi/real camera; запрещено проектными правилами | Запрещён |
| C. Разделить подготовку и hardware acceptance | Сейчас можно проверить software basis и подготовить протокол; аппаратные утверждения остаются открытыми до появления устройств | M6 нельзя объявить полностью принятой без второй стадии | **Рекомендуется и принято как структура V1** |

### 3.1. Стадия Software Preparation / Readiness

Допускается без оборудования:

- review источников метрик M4, их формул, sampling и M5 consumption;
- проверка targeted/full host tests и Windows Release build;
- ASan/UBSan и clang-tidy, если соответствующие инструменты и toolchain доступны;
- аудит доступных fixtures/sequences и выявление недостающей ground truth;
- offline/host profiling на неизменном наборе данных, если он позволяет измерить исследуемый участок;
- создание и проверка шаблона baseline/after report;
- фиксация bottleneck candidates как гипотез, не как доказанных Pi bottlenecks.

Результат этой стадии может быть только `READY_FOR_HARDWARE`, если все программные условия действительно выполнены. Это не `SUSTAINED PERFORMANCE VERIFIED` и не финальный `M6 PASS`.

### 3.2. Стадия Hardware Acceptance

Требует Raspberry Pi 4 Model B, реальную камеру на `/dev/video0`, активный camera pipeline и Windows `camera_ui` как подключённый status/video consumer. До появления оборудования и отдельного текущего разрешения эту стадию не запускать.

## 4. Фактическая база M4/M5 и текущие пробелы

### 4.1. Уже реализованные измерения

В активном source archive подтверждены:

- `src/pi_camera/performance_metrics.hpp/.cpp` — `fps_now`, `fps_ema`, `average_fps_run`, `minimum_inter_frame_fps_run`, `p1_low_fps_window`, `p1_low_window_samples`, `inter_frame_ms`, `camera_read_ms`, `previous_frame_cycle_ms`, `previous_publish_ms`, счётчики processed/published/failures, estimated missed periods, CPU/RSS и resource age;
- `tests/pi_camera/performance_metrics_test.cpp` — детерминированные проверки формулы p1, окна 3000, порога 100 samples, вытеснения старых samples, различия p1 и min, отсутствующих значений и кэширования p1;
- `src/pi_camera/service_main.cpp` — подключение `PerformanceMetrics` к циклу camera service;
- `src/vision/tracking.hpp/.cpp` — stage timings внутри `TrackingEngine`;
- `src/laptop/status_panel_client.*` и M5 UI — typed Pi metrics, включая `PI P1 LOW`, с разделением PI и PC и явными `N/A`/stale semantics.

### 4.2. Границы текущей телеметрии

M6 использует существующие метрики и не дублирует M1/M4 wire-contract. Текущие измерения не покрывают каждый этап отдельным таймером:

| Участок | Текущее состояние | Ограничение |
|---|---|---|
| Camera capture/read + `CameraEngine::read_reusing()` | `camera_read_ms` | Совокупный интервал: `capture_.read()` плюс `downscale_and_rotate()`; отдельные capture/decode/resize/rotate times не публикуются |
| Vision | `vision_processing_ms`, `vision_timing_ms` | Есть `cvt`, `roi`, `mask`, `ccl`, `clust`, `total`; границы брать из `TrackStageTimes`, не переименовывать |
| Status JSON preparation | Отдельный таймер отсутствует | Не отделён от общей работы цикла |
| JPEG encode + status serialization + ZMQ publish | `previous_publish_ms` | Измеряется общий `publish_status_video()` интервал; подэтапы не разделены |
| PC receive/process/render | Отдельный end-to-end/per-stage trace отсутствует | PC UI NOW/AVG не является Pi camera FPS и не заменяет измерения latency |
| Actual hardware dropped frames | Не публикуются как hardware counter | `estimated_missed_frame_periods` — оценка относительно negotiated FPS, не счётчик реально dropped frames |
| Temperature/throttling | В M4 JSON не измеряются | На Pi фиксируются отдельными системными показаниями, если доступны |

Если для поиска подтверждённого bottleneck нужны новые таймеры, их минимальный scope и overhead должны быть описаны в отдельном implementation plan. Новые поля M1/M4 JSON, изменение M5 UI или смена семантики метрик не входят в M6 автоматически и требуют отдельного согласования.

### 4.3. Зафиксированная исходная проверка

По `TASKS_LOG.md` активного архива (M4 также отражён в `docs/VERIFICATION.md`):

- M4 host build и полный CTest — 42/42; targeted M4 tests — 6/6; review fix pass — 42/42;
- M5 host build и полный CTest — 42/42; в `TASKS_LOG.md` описаны layout screenshots для 1280×720, 1024×576 и 1600×900, включая повторную проверку после layout fix; отдельной секции M5 в `docs/VERIFICATION.md` нет;
- M5 manual checklist не полностью подписан;
- `PI BUILD`, `PI RUNTIME`, real camera, thermal/throttling и sustained FPS остаются `UNVERIFIED`;
- до M4 не было исполняемого baseline, поэтому честного исторического before/after для самого ввода M4 instrumentation нет;
- три JPEG в `tests/data/gate_field_samples/` и Python evaluator — smoke/приближённая диагностика, не полноценный precision/recall benchmark с ground truth.

Архив исходников не содержит `.git`; поэтому для последующих baseline records фиксировать file list и SHA-256 manifest исходников/fixtures, не ссылаться на предполагаемый текущий Git commit как на проверенную идентичность дерева.

## 5. Нормативный baseline/after protocol

До каждого оптимизационного изменения и после него сохраняется сопоставимая запись.

### 5.1. Идентичность и среда

Обязательно записывать:

- дата и M/feature slice;
- SHA-256 manifest исходного дерева и список затронутых файлов;
- OS, архитектура, compiler/version, CMake version, build preset, C++ standard, OpenCV/libzmq versions;
- тип проверки: source / unit / host / Windows UI / Pi build / real camera / sustained performance;
- для camera run: модель Pi, OS/kernel/firmware, camera model, `/dev/video0`, negotiated resolution, FourCC, FPS, transforms/orientation, exposure/gain/WB и auto/manual modes, освещение и конфигурация поля;
- используемые frames/sequences и их версия/hash; пользовательские calibration/runtime файлы не копировать в отчёт или checkpoint.

Если условия before/after отличаются так, что сравнение некорректно, результат маркируется `NON-COMPARABLE`; нельзя заявлять ускорение.

### 5.2. Временные показатели

Собирать, если значение доступно на данном уровне:

- полный frame interval и `camera_read_ms`;
- vision total и доступные этапы `cvt`, `roi`, `mask`, `ccl`, `clust`;
- `previous_publish_ms` и `previous_frame_cycle_ms`;
- отдельные decode/resize/rotate/JSON/encode/network/UI receive/process/render timings — только если они реально измерены отдельным инструментом;
- mean, median, p95, p99 и max для каждого доступного stage duration;
- `fps_now`, `fps_ema`, `average_fps_run`, `minimum_inter_frame_fps_run`, `p1_low_fps_window`, `p1_low_window_samples`;
- frames read/processed/published, publish failures и `estimated_missed_frame_periods`;
- CPU, RSS, resource age, temperature, throttling и ошибки.

Не заполнять отсутствующие stage timings нулями. Отдельно различать estimated missed periods и actual dropped frames. Если actual drop counter недоступен, так и писать.

### 5.3. Качество detection

На одном и том же версионированном наборе labelled frames/sequences сравнивать:

- field mask precision/recall/coverage;
- retention фрагментов у границы/борта;
- background/wall false positives;
- gate precision/recall и missed/false gates;
- G1/G2 identity stability и identity switches;
- occlusion/prediction/observed semantics;
- confidence, provenance и source separation;
- G3/ball semantics, если этот путь присутствует в измеряемом feature slice.

Для сопоставимого labelled набора не допускается увеличение false positives/false negatives или потеря проверяемых fragments/identity/state guarantees относительно baseline. Все расхождения разбираются; невоспроизводимые или неразмеченные случаи не засчитываются как доказательство качества. Если ground truth отсутствует, `DETECTION QUALITY: UNVERIFIED`; нельзя объявить полное quality acceptance на основании только трёх текущих JPEG smoke fixtures.

## 6. Правила оптимизации

1. Сформулировать один измеримый вопрос: какой этап ограничивает pipeline и какое наблюдение подтверждает это.
2. Сохранить baseline и качество до изменения.
3. Изменять одну функцию/узкий участок в согласованном scope; не объединять несколько независимых оптимизаций.
4. Проверять copies/allocations, buffer reuse, OpenCV calls, color conversion, queues/backpressure, decode/encode, ZMQ/network, threads, stale frames и thermal/power — только там, где профиль указывает на соответствующую причину.
5. Повторить ровно тот же benchmark и regression set в тех же условиях.
6. Сравнить производительность и detection quality. Ускорение не принимается при ухудшении качества или честности telemetry.
7. Если безопасного, повторяемого выигрыша нет, оставить реализацию без изменений и записать обоснование.
8. Host profiling может помочь найти CPU/code inefficiencies, но не закрывает Pi bottleneck и не разрешает делать вывод о достижении 24/22 FPS на Pi.

## 7. Независимый review

Для каждого implementation slice reviewer должен быть не автором изменения. Review package включает:

- ссылку на M6 spec и одобренный plan;
- diff либо source SHA-256 manifest (если Git checkout отсутствует);
- список изменённых файлов и rationale;
- baseline/after profile и detection-quality comparison;
- targeted tests, broader CTest, build output и sanitizer/static-analysis results;
- residual risks и hardware status.

Critical/Important findings исправляются по одному через strict RED → GREEN → REFACTOR с повторной проверкой. Self-review дополняет, но не заменяет независимый review. Если reviewer не найден, фиксируется `INDEPENDENT REVIEW: NOT PERFORMED`, и соответствующий gate остаётся незавершённым.

## 8. Build и test matrix

### 8.1. Windows host

Из корня `native-cpp/`, с согласованным MSYS2/toolchain prefix:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 8
ctest --preset windows-release
```

Для M6 обязательно сохранить targeted results по изменённым модулям, затем broader tests и полный CTest. В применимом scope проверять фактические targets `camera_service` и `camera_ui`; optional `camera_laptop_ui` не подменяет `camera_ui`.

### 8.2. Raspberry Pi build

Только в доступном ARM64/Pi toolchain environment и при наличии strict runtime dependencies:

```bash
cmake --preset pi-release
cmake --build --preset pi-release --target camera_service --parallel 2
ctest --preset pi-release
```

`pi-release` использует C++20, Release, strict OpenCV/libzmq dependencies и Pi native tuning при соответствующем ARM toolchain. Успешная Windows/x86 сборка не является `PI BUILD VERIFIED`.

### 8.3. Sanitizers и static analysis

Когда поддерживается текущим compiler/toolchain, использовать отдельный Debug build:

```bash
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
```

`clang-tidy` запускать по изменённым translation units с compile database соответствующей сборки, если инструмент установлен. Сохранять команды, версии и skipped checks. Sanitizer build не используется для FPS acceptance: измерение целевой производительности проводится на production-like Release build.

### 8.4. Runtime разделяется по платформам

- Unit/host build/CTest не доказывают запуск Windows UI или Pi runtime.
- Windows UI verification выполняется на реальном `camera_ui` и фиксирует фактическое отображение PI/PC metrics, `N/A`, stale/missing и ошибок источника. M5 manual checklist должен быть явно подписан или оставлен незакрытым.
- Pi runtime и camera hardware verification выполняются отдельно на реальном Pi/camera; fake-camera loopback годится только для проверки process/wire contract.

## 9. Pi sustained-performance acceptance

### 9.1. Условия

- Raspberry Pi 4 Model B, ARM64, production-like `pi-release` build.
- Реальная камера `/dev/video0`; зафиксированы camera model, negotiated resolution, FourCC, FPS, transforms и все применённые exposure/WB settings.
- Активный vision/camera path и работающий Windows `camera_ui`, принимающий Pi video/status; проверяется та нагрузка, под которой система должна работать.
- Camera service запускается с `--no-serial`; serial/UART и моторы отключены.
- Требуются **три независимых scored runs**, каждый длительностью не менее 60 секунд фактического elapsed time. Короткий smoke не принимается.
- Каждый прогон начинается с чистого счётчика метрик и получает отдельный run ID, отдельный отчёт, конечный status/performance snapshot и terminal performance output.
- Условия трёх прогонов должны быть сопоставимы: один и тот же Pi/camera setup, negotiated camera mode, transforms, exposure/WB, освещение/поле и Windows `camera_ui` load. Любые отличия фиксируются; если они нарушают сопоставимость, соответствующий результат маркируется `NON-COMPARABLE` и не засчитывается как scored PASS.
- Все три прогона должны пройти оба FPS-порога независимо. Усреднять результаты разных прогонов для сокрытия провала запрещено.

### 9.2. Обязательные критерии

Для каждого scored run:

1. `average_fps_run >= 24.0`.
2. `p1_low_fps_window >= 22.0`.
3. `p1_low_window_samples >= 100`, оба значения присутствуют и валидны.
4. Фактическая длительность прогона `>= 60 s`.
5. Нет подмены PI metrics на PC UI FPS, fake-camera или synthetic frame rates.
6. Отчёт содержит negotiated camera mode, frames read/processed/published, publish failures, estimated missed periods, available stage timings, CPU/RSS/resource age, temperature/throttling и errors.
7. Detection quality проверена независимо от FPS по §5.3.

`average_fps_run` — среднее за весь run по текущему определению M4. `p1_low_fps_window` — скользящее окно до 3000 valid `dt`; в отчёте всегда указывать `p1_low_window_samples` и scope этого окна. `minimum_inter_frame_fps_run`, EMA и average publish FPS — диагностические значения, не замена обязательным критериям.

Обязательны три независимых scored runs. Каждый run отдельно должен выполнить оба порога и остальные условия этого раздела; один провал означает `HARDWARE ACCEPTANCE: FAIL` до устранения причины и повторения полного набора из трёх валидных прогонов. Усреднение результатов разных прогонов для сокрытия провала запрещено. Сохраняются все исходные результаты и отдельный verdict каждого run.

### 9.3. Camera controls и ресурсы

В дополнение к FPS acceptance, при реальном hardware run проверить, что применяемый через PC `CAM SET` параметр действительно меняет изображение и подтверждается readback; ориентир `rpi-camera-debug` — визуальное изменение менее чем за 200 ms. Фиксировать метод и фактическую latency, не считать изменение значения в UI достаточным доказательством.

Фиксировать raw output `vcgencmd measure_temp` и `vcgencmd get_throttled`, когда команды доступны. M6 не вводит неподтверждённый новый температурный предел: любые throttling/voltage flags требуют разбора и должны быть явно отражены в acceptance report. Отсутствие системного измерения помечать `UNVERIFIED`.

### 9.4. Итоговое hardware решение

`SUSTAINED PERFORMANCE VERIFIED` выставляется только при выполнении двух FPS-порогов и всех условий scored run. `CAMERA HARDWARE VERIFIED` отдельно подтверждает работу с реальной камерой. `PI BUILD VERIFIED` подтверждается отдельной Pi/ARM-сборкой. Ни одна категория не выводится автоматически из другой.

`ROBOT LOAD VERIFIED` не является обязательным условием M6 V1: M6 run использует `--no-serial` и не включает моторы/robot-control. Robot-level нагрузка — отдельный разрешённый scope.

## 10. Evidence states и итоговые статусы

Используются категории из M6 prompt без объединения:

- `SOURCE REVIEWED`
- `UNIT TESTED`
- `HOST BUILD VERIFIED`
- `WINDOWS UI BUILD/RUN VERIFIED`
- `PI BUILD VERIFIED`
- `CAMERA HARDWARE VERIFIED`
- `SUSTAINED PERFORMANCE VERIFIED`
- `ROBOT LOAD VERIFIED`

Каждая категория получает отдельный статус `PASS`, `FAIL`, `UNVERIFIED`, `NOT RUN` или `BLOCKED` и ссылку на evidence.

Итоговые сводки:

- `SOFTWARE READINESS: READY_FOR_HARDWARE` — только если применимые source/unit/host checks и software evidence готовы; это не hardware acceptance.
- `HARDWARE ACCEPTANCE: PASS` — только если PI build, real camera, Windows Pi-consumer runtime, sustained run, оба FPS-порога и quality guardrails подтверждены.
- `M6: ACCEPTED` — только при наличии обоих результатов и закрытого independent review.

При отсутствии оборудования: `HARDWARE ACCEPTANCE: UNVERIFIED` (причина `hardware unavailable`), независимо от host test results.

## 11. Документация и checkpoint

После каждого feature slice, к которому применялся M6 gate, зафиксировать:

- `TASKS_LOG.md` — scope, изменения, решения, blockers;
- `docs/VERIFICATION.md` — environment, exact commands, outputs, skips и evidence categories;
- `FIX_LOG.md` — только append-only записи о реальных исправлениях; существующую историю не переписывать;
- review report с reviewer, scope, findings, fixes и residual risks;
- baseline/after performance report и quality comparison;
- актуальный README/MANIFEST/CHECKSUMS, если меняется содержимое checkpoint;
- полный standalone ZIP активного source tree с исходниками, tests, docs, licenses и build instructions.

Из checkpoint исключать build outputs, secrets и user runtime/calibration files. Не включать `saved_gates.json`, `saved_gates.json.bak`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini` и другие пользовательские runtime данные без отдельного разрешения. ZIP CRC и SHA-256 manifest проверяются после сборки архива. Старые архивы не overlay-ить без review diff.

## 12. Границы M6

В M6 V1 не входят:

- новая функциональность detector, новая геометрия ворот, новая модель tracking или изменение G1/G2/G3 semantics;
- M7 pose estimation / Field Radar, IMU, энкодеры, ADS7828, PCF8574, Nano или robot-core integration;
- изменение M1/M4 wire-contract, legacy `fps`, алгоритма/окна p1, M5 UI layout или PC-vs-PI semantics без отдельного решения;
- оптимизация ради цифры FPS при ухудшении качества или без сопоставимого baseline;
- новые внешние зависимости, смена C++ standard или замена активных CMake targets;
- SSH/deploy, network/firewall changes, remote service start/stop, V4L2/CAM SET runtime changes, calibration writes, serial/UART, motor/firmware/robot actions без отдельного текущего разрешения;
- использование адресов/IP из старых документов без отдельного подтверждения.

## 13. Критерии одобрения этой спецификации

Спецификация может быть одобрена, когда пользователь подтверждает:

1. staged-процесс из Software Preparation и Hardware Acceptance;
2. обязательные thresholds `average >=24.0 FPS` и M4 `p1_low_fps_window >=22.0 FPS`;
3. применение p1 sampling/window без переопределения M4;
4. baseline/after protocol и quality guardrails;
5. независимый review, build/test matrix, evidence categories и checkpoint requirements;
6. отдельное разрешение на любые будущие аппаратные/runtime действия.

После одобрения этой спецификации работа останавливается на этом этапе. Implementation Plan и Tasks создаются отдельными следующими запросами/одобрениями; код в рамках фазы Spec не изменяется.

## 14. Blockers и открытые вопросы

### Подтверждённые blockers на текущую дату

- Оборудование недоступно; Pi build/runtime, real camera, temperature/throttling и sustained performance не могут быть подтверждены сейчас.
- Текущий набор из трёх JPEG smoke samples не является достаточным labelled benchmark для precision/recall и long-sequence regression.
- До M4 не было исполняемого baseline; historical before/after для появления M4 instrumentation восстановить нельзя.
- M5 manual checklist не полностью подписан, хотя host build/CTest и screenshot checks зафиксированы.
- Полная разбивка capture/decode/resize/rotate и publish sub-stages в текущих публичных метриках отсутствует; нужность и стоимость дополнительной instrumentation должны быть доказаны профилем.

### Закрытое решение пользователя от 2026-11-30

Обязательны **три независимых scored runs по не менее 60 секунд**. Каждый run должен отдельно выполнить `average_fps_run >= 24.0 FPS` и `p1_low_fps_window >= 22.0 FPS`, иметь не менее 100 валидных p1 samples и полный набор обязательных evidence. Провал одного run нельзя компенсировать средним по трём; после устранения причины полный набор из трёх валидных прогонов повторяется.

## 15. Результат фазы Specification

Документ подготовлен 2026-11-30 по M6 prompt, общему протоколу M2–M6, актуальному source tree, M4/M5 specs, camera workflow и `rpi-camera-debug`. Статус — **APPROVED 2026-11-30**.

Решение пользователя: обязательны три независимых scored runs по ≥60 секунд, каждый отдельно выполняет оба FPS-порога.

На фазе Specification:

- создана только M6 specification;
- implementation plan, task breakdown и код не создавались/не изменялись на фазе Specification;
- Pi/SSH/network/V4L2/camera/runtime/serial/robot actions не выполнялись;
- существующие M1–M5 specs, планы и runtime files не изменялись.
