# M6 Camera Optimization & Acceptance Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Подготовить воспроизводимую software readiness-проверку и затем доказать аппаратную производительность camera stack на Raspberry Pi 4: три независимых scored runs по ≥60 секунд, каждый отдельно выполняет sustained average ≥24.0 FPS и true 1% low ≥22.0 FPS без регрессии качества detection.

**Architecture:** M6 использует существующие контракты M1/M4 и отображение M5 как источники истины; алгоритм `p1_low_fps_window` не дублируется и не меняется. Работа разделена на Software Preparation / Readiness, доступную без Pi, и Hardware Acceptance, заблокированную до появления оборудования и отдельного разрешения на аппаратные/runtime-действия. Оптимизируется только подтверждённое профилем узкое место, по одной функции за раз.

**Tech Stack:** C++20; CMake presets `windows-release` и `pi-release`; OpenCV; libzmq; существующие CTest test targets с assertion macro `CAMERA_TEST_CHECK` из `tests/test_checks.hpp` (это не отдельный benchmark harness); Python 3 + OpenCV для текущего field-sample evaluator; ASan/UBSan и clang-tidy, если доступны в активном toolchain.

**Spec:** `docs/superpowers/specs/2026-11-30-m6-camera-optimization-acceptance.md` — **APPROVED 2026-11-30**. Спецификация включает подтверждённое пользователем решение: три независимых scored runs, каждый ≥60 секунд и каждый отдельно проходит оба FPS-порога.

## Global Constraints

- Каждый из трёх независимых scored runs должен длиться не менее 60 секунд фактического elapsed time.
- В каждом scored run отдельно обязательны `average_fps_run >= 24.0 FPS` и `p1_low_fps_window >= 22.0 FPS`; усреднение runs для сокрытия провала запрещено.
- Источник истины для `1% low` — M4: последние максимум `N = 3000` валидных `dt`, минимум `M >= 100`, `k = max(1, ceil(0.01 * M))`, `p1_low_fps_window = 1000 / mean(worst k dt_ms)`.
- `minimum_inter_frame_fps_run` — отдельная диагностическая метрика; она не заменяет `p1_low_fps_window`.
- `p1_low_window_samples` должен быть доступен и не меньше 100 для каждого scored run; отчёт указывает, что p1 относится к последнему окну до 3000 интервалов.
- Host/x86, synthetic frames и fake-camera loopback не доказывают `PI BUILD VERIFIED`, `CAMERA HARDWARE VERIFIED` или `SUSTAINED PERFORMANCE VERIFIED`.
- Отсутствующие или нестабильные значения остаются `N/A` / `UNVERIFIED`, никогда не подменяются `0`, `-1` или PASS.
- Не менять M1/M4 wire contract, алгоритм/окно p1, legacy root `fps`, M5 UI layout или семантику PI-vs-PC без отдельного согласования.
- Не оптимизировать без сопоставимого baseline и подтверждённого bottleneck; не жертвовать field/gate detection quality, boundary fragments, false-positive rejection, G1/G2 identity, G3 semantics, confidence, provenance или source separation ради FPS.
- Production C++ baseline — C++20; действующие CMake targets `camera_service` и `camera_ui` не заменять optional `camera_laptop_ui`.
- Любой будущий camera service hardware run использует `--no-serial`; serial/UART, моторы и robot-control не задействуются.
- Pi/SSH/network/firewall/deploy, live camera/V4L2/CAM SET, runtime calibration/config writes, service start/stop, serial/UART, motors и firmware запрещены без отдельного текущего разрешения пользователя.
- Не перезаписывать `saved_gates.json`, `saved_gates.json.bak`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`, `FIX_LOG.md` или существующие планы; `FIX_LOG.md` — append-only.
- Полное M6 acceptance требует Software Readiness, Hardware Acceptance и независимого review; `READY_FOR_HARDWARE` не равно `M6: ACCEPTED`.

## Review Focus

Пять наиболее вероятных ошибок и задача, которая должна их зафиксировать:

1. **Host/synthetic FPS принят за Pi performance.** Task 4 и Tasks 8–10 разделяют build/runtime/evidence categories; только реальные три Pi runs могут закрыть sustained performance.
2. **Minimum inter-frame FPS принят за true 1% low.** Task 2 проверяет p1 формулу, `p1_low_window_samples`, порог 100 и отдельность `minimum_inter_frame_fps_run` на существующих unit/wire tests.
3. **Runs share one long-lived service process or are averaged to hide a failure.** Task 11 requires a fresh `camera_service` process and counters for each run, records each verdict separately, and blocks acceptance if any run fails.
4. **Missing/stale PI metrics отображаются как нули или подменяются PC metrics.** Task 2 проверяет optional/N/A и разделение PI/PC через parser и loopback contract tests.
5. **Три JPEG smoke fixtures приняты за labelled quality benchmark.** Task 3 отдельно оценивает полноту ground truth и оставляет `DETECTION QUALITY: UNVERIFIED`, пока набор не покрывает метрики §5.3 спецификации.

## File Structure

| Path | Action | Responsibility |
|---|---|---|
| `docs/superpowers/specs/2026-11-30-m6-camera-optimization-acceptance.md` | create | Каноническая одобренная M6 specification; статус и решение о трёх runs зафиксированы 2026-11-30 |
| `docs/superpowers/plans/2026-11-30-m6-camera-optimization-acceptance.md` | create | Этот implementation plan и его checklist |
| `docs/superpowers/templates/m6-baseline-after-report.md` | create | Воспроизводимая запись source/build/input identity и сравнительных before/after метрик |
| `docs/superpowers/templates/m6-hardware-scored-run.md` | create | Отчёт одного независимого Pi scored run; копируется отдельно для run-01/02/03 |
| `docs/reports/m6/README.md` | create | Индекс артефактов и правила хранения evidence |
| `docs/reports/m6/benchmark-readiness.md` | create | Инвентаризация labelled fixtures/sequences, ground truth и границ evaluator |
| `docs/reports/m6/software-readiness.md` | create | Итог host/source/unit/static-analysis readiness с раздельными evidence states |
| `docs/reports/m6/baseline-after/` | create as needed | Сопоставимые отчёты до/после каждого реально выполненного optimization slice |
| `docs/reports/m6/hardware-runs/` | create when hardware exists | Три независимых scored-run reports и summary |
| `src/pi_camera/performance_metrics.hpp/.cpp` | inspect; modify only for proven M4-contract defect | Существующая метрика и p1 окно; не вводить вторую реализацию |
| `tests/pi_camera/performance_metrics_test.cpp` | inspect; extend only for a demonstrated coverage gap | Детерминированные tests формулы, окна, sample gate, min-vs-p1 и missing values |
| `tests/integration/pi_zmq_loopback_test.cpp` | inspect; extend only for a demonstrated wire-contract gap | Проверка Pi status/performance JSON на fake-camera loopback, не hardware FPS |
| `src/laptop/status_panel_client.cpp` and `tests/laptop/status_panel_client_test.cpp` | inspect; modify only for a proven parser defect | Optional Pi fields, N/A, stale/missing and PI/PC source separation |
| `docs/VERIFICATION.md` | append | Команды, environment, outcomes, skipped checks и evidence categories |
| `TASKS_LOG.md` | append only | История M6 выполненных шагов и evidence |
| `FIX_LOG.md` | append only, only for actual fixes | Реальные code fixes; не использовать как план работ |

**Overlap policy:** `2026-11-20-camera-audit-refactor.md`, M4 plan, M5 plan и все M1–M5 specs остаются нетронутыми. M6 ссылается на них, но не закрывает их незавершённые пункты и не переписывает их чеклисты. Task tracker — чекбоксы этого self-contained plan, как в существующих M4/M5 implementation plans; отдельный `tasks/todo.md` не создаётся.

---

# Phase 1 — Software Preparation / Readiness

## Task 1: Создать M6 evidence templates

**Execution result: COMPLETE.** Both templates and the evidence index were created and reviewed against the approved spec and exact M4 JSON timing field names.

**Files:**
- Create: `docs/superpowers/templates/m6-baseline-after-report.md`
- Create: `docs/superpowers/templates/m6-hardware-scored-run.md`
- Create: `docs/reports/m6/` (directory and initial report index as needed)

**Interfaces:**
- Consumes: M6 spec §§5, 9–11; M4 metric names and units; M1/M5 source-of-truth semantics.
- Produces: a reusable baseline/after report template and a per-run scored report template. Later tasks copy the scored-run template to exactly three independent records.

- [x] **Step 1: Create the baseline/after report template.**

  It must capture: date and slice ID; source file list and SHA-256 manifest; OS/architecture/compiler/CMake/preset/C++ standard/OpenCV/libzmq; input frame/sequence hashes; comparable environment settings; available stage timings and mean/median/p95/p99/max; FPS metrics; frame/publish counters; estimated-vs-actual drops; CPU/RSS/resource age; temperature/throttling when available; detection-quality metrics; reviewer; evidence category; `PASS` / `FAIL` / `UNVERIFIED` / `NOT RUN` / `BLOCKED`; `NON-COMPARABLE` reason. Missing measurements are written as `N/A` or `UNVERIFIED`, never numeric zero.

- [x] **Step 2: Create the independent hardware scored-run template.**

  Capture a unique run ID; fresh `camera_service` process ID and service-start timestamp (a new process per scored run); Pi 4 model/ARM64/kernel/firmware; camera model and `/dev/video0`; negotiated resolution/FourCC/FPS; transforms/orientation; exposure/gain/WB and auto/manual modes; lighting/field; Windows `camera_ui` load; `--no-serial`; wall-clock start/end and measured elapsed time; proof that the process and its `PerformanceMetrics` counters were newly initialized for this run; all M4 FPS and timing metrics; `p1_low_window_samples` and p1 window scope; read/processed/published/failure counters; CPU/RSS/resource age; `vcgencmd` temperature/throttling raw output when available; errors; independent quality result; per-run verdict and evidence links.

- [x] **Step 3: Add a short report-index README.**

  Document the file naming convention: one baseline/after report per optimization slice and exactly three separately stored scored-run reports (`run-01`, `run-02`, `run-03`). Do not combine their FPS results into an average.

- [x] **Step 4: Review templates against M6 spec §§5, 9, 10 and 11.**

  Expected: every required field is present; absent values have an explicit unavailable state; a reviewer can independently decide comparability and PASS/FAIL without guessing.

**Acceptance criteria:** reusable templates exist; no source/runtime files changed; template fields match the approved spec and the three-run decision.

**Dependencies:** None.

**Estimated scope:** Medium.

## Task 2: Проверить M4 metric semantics и M5 consumption

**Execution result: COMPLETE (2026-11-30).** Source-to-consumer audit is complete and no defect was found. Focused Linux host suites passed 3/3; the subsequent Windows MSYS2 UCRT64 Release run passed full CTest 42/42 including `pi_zmq_loopback`, `opencv_app`, `performance_metrics` and `status_panel_client` (see `docs/reports/m6/evidence/windows-ucrt64-review/`).

**Files:**
- Inspect: `src/pi_camera/performance_metrics.hpp`, `src/pi_camera/performance_metrics.cpp`
- Inspect: `src/pi_camera/service_main.cpp`
- Inspect: `tests/pi_camera/performance_metrics_test.cpp`
- Inspect: `tests/integration/pi_zmq_loopback_test.cpp`
- Inspect: `src/laptop/status_panel_client.cpp`, `src/laptop/status_panel_client.hpp`
- Inspect: `tests/laptop/status_panel_client_test.cpp`
- Modify tests only if an exact M4/M1/M5 contract assertion is missing.
- Modify production code only if a reproducible defect violates the already-approved M4 or M1 contract; do not change the contract or p1 algorithm.

**Interfaces:**
- Consumes: M4 `PerformanceMetrics::snapshot()` and `performance.p1_low_fps_window` / `performance.p1_low_window_samples`; M5 `PiPerformanceStatus` and PI UI mapping.
- Produces: a verified evidence map from metric implementation → JSON publisher → parser/UI → owning tests, or a narrowly scoped defect report.

- [x] **Step 1: Trace the p1 implementation against M4 §4.1.**

  Verify: last at most 3000 valid `dt_ms`; minimum 100 samples; `k = max(1, ceil(0.01*M))`; mean of the largest `k` intervals; reciprocal conversion to FPS; `p1_low_window_samples` counts valid intervals; recomputation is no more frequent than 1 Hz; `minimum_inter_frame_fps_run` remains a separate lifetime minimum.

- [x] **Step 2: Verify existing deterministic unit assertions.** (`performance_metrics` PASS on Linux and Windows; Windows run used equivalent Release flags, not the literal preset.)

  Run from `native-cpp/`:
  ```powershell
  ctest --preset windows-release -R '^performance_metrics$' --output-on-failure
  ```
  Expected: PASS. Existing test cases cover p1 vs one-frame minimum, 100-sample activation, 3000-sample eviction, cache cadence, invalid/non-positive `dt`, and unavailable values. Do not duplicate passing assertions.

- [x] **Step 3: Verify JSON and UI source separation.** (Parser test and source audit completed; `pi_zmq_loopback` and `status_panel_client` PASS on Windows 2026-11-30.)

  Run:
  ```powershell
  ctest --preset windows-release -R '^(pi_zmq_loopback|status_panel_client)$' --output-on-failure
  ```
  Expected: PASS. Confirm Pi `performance` JSON owns PI metrics; absent fields remain absent/`N/A`; PC-local FPS is never substituted for Pi FPS; fake-camera loopback is described only as wire/process evidence.

- [x] **Step 4: Add a failing regression assertion only for a demonstrated gap.** No contract defect or missing assertion was reproduced; no additional test was needed.

  Candidate owners: `performance_metrics_test.cpp` for formula/window/sample invariants; `pi_zmq_loopback_test.cpp` for p1 JSON fields and absence behavior; `status_panel_client_test.cpp` for optional p1/sample parsing and PI/PC separation. First run the specific test and verify RED. Do not add a new public field or alter M4 sampling.

- [x] **Step 5: Make the minimum contract-preserving fix, if Step 4 reproduced a defect.** N/A — no defect reproduced; no production/test modification.

  Change only the owning implementation file(s), keep the current API and wire schema, and run the test to GREEN. If a fix would require changing M4 semantics, stop and request a separate spec decision.

- [ ] **Step 6: Run the three focused suites together.**

  ```powershell
  ctest --preset windows-release -R '^(performance_metrics|pi_zmq_loopback|status_panel_client)$' --output-on-failure
  ```
  Expected: 100% of selected tests pass; record exact count and elapsed time rather than hardcoding a total.

- [x] **Step 7: Record evidence and residual issues.**

  Append the metric-to-consumer map, commands, results, and any `NOT RUN` checks to `docs/reports/m6/software-readiness.md` and `docs/VERIFICATION.md`.

**Acceptance criteria:** M4 formula and M5 consumption are source-reviewed and tests pass; no second p1 algorithm; no host result is labelled as Pi evidence. Any defect outside the approved contracts is separately escalated.

**Dependencies:** Task 1.

**Estimated scope:** Medium.

## Task 3: Проверить пригодность detection benchmark dataset

**Execution result: COMPLETE.** The limited ROI diagnostic passed; full M6 §5.3 detection quality remains UNVERIFIED due to missing labelled ground truth.

**Files:**
- Inspect: `tests/data/gate_field_samples/manifest.json`
- Inspect: `tests/data/gate_field_samples/*.jpg` (currently three JPEG fixtures)
- Inspect: `tools/evaluate_field_region_samples.py`
- Create: `docs/reports/m6/benchmark-readiness.md`

**Interfaces:**
- Consumes: the existing user-provided smoke fixtures and evaluator output.
- Produces: a factual inventory of available annotations/coverage and a readiness status for §5.3 quality comparisons.

- [x] **Step 1: Inventory every fixture and manifest annotation.**

  Record image dimensions, file hashes, source identity where known, approximate annotated ROIs and which quality dimensions are not labelled (field mask ground truth, gate false positives/false negatives, full gate identity sequences, boundary fragment retention, occlusion/state transitions, confidence/provenance, G3/ball semantics).

- [x] **Step 2: Run the existing field-region diagnostic.**

  ```powershell
  python tools/evaluate_field_region_samples.py --json
  ```
  Expected: machine-readable output for the three current frames. Label this result `FIELD ROI FIXTURE DIAGNOSTIC`; do not call it full detection precision/recall, long-sequence regression, or performance benchmark.

- [x] **Step 3: Compare fixture coverage with M6 §5.3.**

  Explicitly decide each quality metric as `AVAILABLE`, `PARTIAL`, or `MISSING`. The current three JPEG smoke samples must not be promoted to a complete labelled benchmark without full ground truth.

- [x] **Step 4: Save `benchmark-readiness.md`.**

  Expected current conclusion unless the archive contains additional user-authorized data: `DETECTION QUALITY: UNVERIFIED`; list the exact missing data and what future user-provided recordings/annotations must cover. Do not copy calibration or user runtime files into the report.

**Acceptance criteria:** dataset status and limitations are explicit; evaluator evidence is correctly scoped; no ungrounded quality PASS.

**Dependencies:** Task 1.

**Estimated scope:** Small.

## Task 4: Выполнить воспроизводимую Windows host verification и static-analysis pass

**Execution result: PARTIAL (2026-11-30 update).** Windows MSYS2 UCRT64 Release configure/build now PASS, full CTest 42/42 (28.86 s), including the previously missing OpenCV/libzmq/UI targets. Supplementary Linux results remain as recorded. Full sanitizer suite and clang-tidy remain NOT COMPLETED/NOT RUN; Windows UI runtime with a live source is still not verified.

**Files:**
- Inspect: `CMakePresets.json`, `README.md`, `src/CMakeLists.txt`
- Create/update: `docs/reports/m6/software-readiness.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- Modify production/test files only if an actual, reproducible defect is discovered and handled through TDD.

**Interfaces:**
- Consumes: active CMake presets and Task 2/3 evidence.
- Produces: host build, test, sanitizer and static-analysis evidence with exact environment and skipped checks.

- [x] **Step 1: Configure the supported Windows Release preset.** (2026-11-30: configure PASS with equivalent UCRT64 Release flags; binaryDir kept in Temp, not the literal preset.)

  In the project's MSYS2 UCRT64 environment, with the MinGW64 path removed from PATH:
  ```powershell
  $env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + (($env:PATH -split ';' | Where-Object { $_ -and $_ -notmatch 'msys64\\mingw64' }) -join ';')
  $env:CAMERA_CPP_TOOLCHAIN_PREFIX = 'C:/msys64/ucrt64'
  cmake --preset windows-release
  ```
  Expected: configure uses C++20 and the intended UCRT64 dependency prefix.

- [x] **Step 2: Build active application and service targets.** (2026-11-30: PASS; `camera_service.exe`, `camera_ui.exe` and all test targets built.)

  ```powershell
  cmake --build --preset windows-release --parallel 8
  ```
  Expected: active `camera_service` and `camera_ui` plus configured test targets build; `camera_laptop_ui` is not used as a substitute.

- [x] **Step 3: Run targeted tests, then the full CTest suite.** (2026-11-30: full CTest **42/42 passed**, 28.86 s; targeted `performance_metrics|pi_zmq_loopback|status_panel_client|tracking|gate_cluster` all passed.)

  ```powershell
  ctest --preset windows-release -R '^(performance_metrics|pi_zmq_loopback|status_panel_client|tracking|gate_cluster)$' --output-on-failure
  ctest --preset windows-release --output-on-failure
  ```
  Expected: all selected tests and full configured suite pass. Record current counts; do not assume the previous 42/42 remains the current count.

- [x] **Step 4: Run ASan/UBSan when supported by the active compiler/toolchain.** Targeted three-suite ASan/UBSan run PASS; full sanitizer suite NOT COMPLETED.

  ```powershell
  cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
  cmake --build build-san --parallel 8
  ctest --test-dir build-san --output-on-failure
  ```
  Expected: supported test subset passes without sanitizer findings. If the Windows toolchain cannot run a sanitizer, record exact reason and mark `NOT RUN`/`BLOCKED`; do not silently skip.

- [x] **Step 5: Run clang-tidy where installed.** Availability checked; `NOT RUN — executable not installed`.

  Use the compile database from the matching build and run only on changed translation units. Record tool version, command, warnings and skipped files. Expected: no new actionable warnings; unavailability is `NOT RUN`, not PASS.

- [x] **Step 6: Record the build matrix and evidence states.**

  Include OS, architecture, compiler, CMake, preset, dependencies, exact commands, full output summaries, skipped targets/checks and the distinction between `HOST BUILD VERIFIED` and `WINDOWS UI BUILD/RUN VERIFIED`. A build alone does not close Windows UI runtime.

**Acceptance criteria:** full current Windows host build and CTest evidence are reproducible; sanitizers/static-analysis outcomes are explicitly classified; no claim about Pi build/runtime or FPS is made.

**Dependencies:** Tasks 2–3.

**Estimated scope:** Medium.

## Task 5: Зафиксировать baseline и решить, возможен ли корректный offline profiling

**Execution result: COMPLETE.** Source/input identities and timing boundaries are recorded; no comparable native profile exists.

**Files:**
- Inspect: `src/pi_camera/performance_metrics.*`, `src/vision/tracking.*`, `src/pi_camera/camera_engine.*`, `src/pi_camera/service_main.cpp`
- Inspect: `tests/data/gate_field_samples/` and `tools/evaluate_field_region_samples.py`
- Create/update: `docs/reports/m6/baseline-after/host-software-baseline.md` (or the matching baseline report from Task 1)

**Interfaces:**
- Consumes: verified metric source map, host environment, available frames/sequences and their SHA-256 hashes.
- Produces: either a comparable offline baseline for a clearly named component, or an explicit `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE` result and a list of missing inputs.

- [x] **Step 1: Generate a source/fixture SHA-256 manifest.**

  Include active source, tests, tools, `third_party`, `cmake`, root CMake configuration and exact input fixtures; hash the approved M6 spec/plan separately. Exclude build outputs, dynamic M6 reports, secrets and user runtime/calibration files. The archive has no `.git`, so do not identify the source tree only by a presumed commit hash. On Windows, use a deterministic sorted file list and SHA-256 hashes, for example:
  ```powershell
  $files = @(
    Get-ChildItem src, tests, tools, third_party, cmake -File -Recurse
    Get-Item CMakeLists.txt, CMakePresets.json
  ) | Sort-Object FullName -Unique
  $files | ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash, $_.FullName } |
    Set-Content docs/reports/m6/source-manifest.sha256 -Encoding ascii
  ```
  Review the selected file list before publishing it; do not include local runtime/calibration data or build outputs.

- [x] **Step 2: Record the available timing boundaries without inventing sub-stages.**

  Existing boundaries include `camera_read_ms`, `vision_processing_ms` and `vision_timing_ms` (`cvt`, `roi`, `mask`, `ccl`, `clust`), plus `previous_publish_ms` and `previous_frame_cycle_ms`. Record that `camera_read_ms` combines the current `read_reusing()` work and `previous_publish_ms` combines the current publish interval; do not present them as separate decode/resize/rotate or JSON/encode/network timings.

- [x] **Step 3: Decide whether a valid repeatable offline workload exists.**

  The current three JPEG ROI fixtures are static mask diagnostics; the Python evaluator is not a full native camera pipeline replay and does not produce Pi FPS. If no versioned, repeatable frame sequence and suitable measurement entrypoint exist, record `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`. Also state whether any narrower, repeatable component profile is available; do not create benchmark code just to time the wrong workload.

- [x] **Step 4: Save the baseline report.**

  Distinguish source-reviewed, unit-tested and host-build evidence from measured offline timings. Use `N/A` for unavailable stage metrics. Mark comparisons `NON-COMPARABLE` when conditions or inputs differ. State explicitly whether Task 6 has a comparable profile for a named component; if none exists, carry forward `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE` as the permitted no-change outcome.

**Acceptance criteria:** a source/fixture manifest exists; current timing boundaries and their limitations are documented; no metric is fabricated and no host/Fake-camera value is labelled Pi performance.

**Dependencies:** Tasks 2–4.

**Estimated scope:** Medium.

## Task 6: Разрешать только одну измеренную optimization slice за раз

**Execution result: COMPLETE VIA NO-CHANGE PATH.** No comparable profile or sufficient quality regression dataset was available; no production optimization was performed. Steps 2–7 were not executed because Step 1 explicitly prohibits proceeding without a comparable profile.

**Files:**
- Determined only after a reproducible profile identifies the actual bottleneck.
- Candidate source/test files are not predeclared because selecting them before profiling would violate M6's no-blind-optimization rule.
- Each approved slice creates a separate baseline/after report using Task 1 templates.

**Interfaces:**
- Consumes: comparable baseline, a versioned quality regression set sufficient for the affected behavior, one demonstrated bottleneck, and the M6 scope approval.
- Produces: one narrowly scoped code change, targeted regression tests, comparable after-profile, quality comparison and independent review package; or a documented no-change decision.

- [x] **Step 1: Apply the profile-availability gate before selecting a hotspot.** Recorded `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`; optimization steps 2–7 are not applicable on this no-profile branch.

  If Task 5 produced a comparable, repeatable profile for a clearly named component, continue only within that measured component. If Task 5 reports `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE` and no narrower comparable component profile exists, do not perform optimization Steps 2–7. Record `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`, the missing input/measurement boundary and the reason in the baseline/readiness report; close Task 6 as a documented no-change decision. Do not invent a baseline, add a benchmark harness merely to manufacture one, or block Task 7 solely because no optimization was performed.

  Candidates may include copies/allocations, buffer reuse, OpenCV calls, color conversion, queues/backpressure, decode/encode, ZMQ/network, threads, stale frames or thermal/power — but inspect only a category supported by the profile.

- [ ] **Step 2: Confirm the quality regression set is adequate for the touched behavior.**

  If its field/gate/fragment/identity/occlusion ground truth is insufficient, do not implement a quality-affecting optimization. Keep that dimension `UNVERIFIED` and request the missing labelled data.

- [ ] **Step 3: Write the exact slice-level failing regression test(s) first.**

  The selected implementation file, test file, function and assertions must be named in a slice brief after the hotspot is known. Verify RED before implementation. This conditional task deliberately does not invent file names before evidence exists.

- [ ] **Step 4: Implement only the minimum change for that one function.**

  Preserve M1/M4 contracts, all gate/fragment/state semantics and existing C++20/build constraints. No new external dependencies. If there is no safe repeatable improvement, make no production change and record why.

- [ ] **Step 5: Repeat the exact baseline workload and quality regression set.**

  Same source inputs, configuration and environment; record before/after timing distributions and detection metrics. If conditions differ, mark `NON-COMPARABLE`, not faster.

- [ ] **Step 6: Run targeted tests, broader CTest, build, ASan/UBSan and clang-tidy when available.**

  Expected: all applicable checks pass and skipped checks are explicit.

- [ ] **Step 7: Obtain independent review before closing the slice.**

  Reviewer must not be the author. Provide diff or source SHA manifest, tests, before/after profiles, quality results and residual risks. Critical/Important findings are fixed one at a time through RED → GREEN → REFACTOR. If no independent reviewer is available, mark `INDEPENDENT REVIEW: NOT PERFORMED` and leave the slice gate open.

- [x] **Step 8: Complete the slice checkpoint, if a slice was performed.** No-profile branch followed: no code-change checkpoint created; the no-change decision was recorded in the readiness report and logs.

  For an implemented optimization slice, append `TASKS_LOG.md`, update `docs/VERIFICATION.md`, append `FIX_LOG.md` only for actual fixes, refresh documentation and create a full standalone ZIP checkpoint with manifest/SHA-256. Exclude build outputs, secrets and user runtime/calibration files. For the no-profile path from Step 1, do not create a code-change checkpoint; preserve the explicit no-change decision and carry it into Task 7.

**Acceptance criteria:** For an implemented slice, one confirmed hotspot at most; comparable repeatable evidence; no quality regression; and independent review completed. If no comparable profile or adequate quality regression set exists, no production optimization is performed and the explicit no-change/blocker reason is recorded; Task 7's independent readiness review checks that disposition. The task can close with a justified no-change decision.

**Dependencies:** Task 5; repeat the task only when a new feature slice or bottleneck is evidenced.

**Estimated scope:** Medium per individual slice; repeat the cycle for each separately evidenced hotspot, never batch independent hotspots.

## Task 7: Закрыть Software Readiness и передать hardware blockers

**Execution result: COMPLETE for the software gate (2026-11-30).** Evidence matrix, independent review and Windows host verification are complete; result is `SOFTWARE READINESS: READY_FOR_HARDWARE`. `DETECTION QUALITY` remains `UNVERIFIED`; hardware Tasks 8–12 remain `BLOCKED`.

**Files:**
- Create/update: `docs/reports/m6/software-readiness.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- Include links to: Task 1 templates, Task 2 metric evidence, Task 3 dataset audit, Task 4 build/static-analysis output, Task 5 baseline/profile feasibility and any Task 6 slice reports.

**Interfaces:**
- Consumes: outputs from Tasks 1–5 and, only if an optimization slice was actually performed, its Task 6 report; otherwise the explicit Task 6 no-profile/no-change outcome.
- Produces: a reviewed software status of `READY_FOR_HARDWARE` or `BLOCKED`, with every evidence category separately labeled.

- [x] **Step 1: Build the evidence matrix.**

  Record `SOURCE REVIEWED`, `UNIT TESTED`, `HOST BUILD VERIFIED`, `WINDOWS UI BUILD/RUN VERIFIED`, `PI BUILD VERIFIED`, `CAMERA HARDWARE VERIFIED`, `SUSTAINED PERFORMANCE VERIFIED` and `ROBOT LOAD VERIFIED` separately with `PASS` / `FAIL` / `UNVERIFIED` / `NOT RUN` / `BLOCKED` and evidence references. Record the Task 6 optimization outcome separately: a reviewed slice, or `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`. The no-profile outcome is not itself a failed software-readiness criterion; missing required software evidence remains a blocker.

- [x] **Step 2: Verify software readiness gate.** Initial result was `SOFTWARE READINESS: BLOCKED`. **2026-11-30 update:** Windows Release build/CTest closed and independent review APPROVED; result updated to `SOFTWARE READINESS: READY_FOR_HARDWARE` in `docs/reports/m6/software-readiness.md`.

  `SOFTWARE READINESS: READY_FOR_HARDWARE` is allowed only if applicable source/unit/host checks and software evidence are complete. State explicitly that detection quality remains `UNVERIFIED` if no adequate labelled dataset exists, and that hardware evidence is not implied.

- [x] **Step 3: Conduct an independent readiness review.**

  Reviewer checks traceability from each M6 requirement to report/test/evidence and verifies there is no host-to-Pi inference. Any Critical/Important issue keeps the readiness gate open until corrected and re-reviewed.

  **Result 2026-11-30:** APPROVED, 0 Critical / 0 Important / 5 Minor. Report: `docs/reports/code-reviews/2026-11-30-m6-software-readiness-review.md`.

- [x] **Step 4: Publish the software-readiness result.**

  If any required software evidence is missing, record `SOFTWARE READINESS: BLOCKED` and the specific reason. Do not relabel missing tool/hardware output as PASS.

**Acceptance criteria:** software status is supported by evidence and independently reviewed; hardware status remains `UNVERIFIED` because equipment is unavailable.

**Dependencies:** Tasks 1–5; Task 6's documented disposition (a slice review if performed, or the no-profile/no-change outcome).

**Estimated scope:** Small.

### Checkpoint: Software Preparation / Readiness

**Checkpoint result: READY_FOR_HARDWARE (software gate, 2026-11-30).** Windows Release build/full CTest and independent reviewer verdict are recorded. Hardware evidence remains outside this checkpoint.

- [x] Report templates and evidence index are complete.
- [x] M4/M5 metric and source contract source audit is complete; Windows `pi_zmq_loopback` and OpenCV UI tests passed 2026-11-30, live-source Windows UI runtime remains unverified.
- [x] Benchmark readiness and missing ground truth are explicitly documented.
- [x] Windows Release build and full current host CTest results are recorded.
- [x] Targeted ASan/UBSan result and full-suite limitation are recorded; clang-tidy is explicitly NOT RUN because it is not installed.
- [x] Baseline/source manifest and offline profiling status are recorded.
- [x] No optimization slice was performed; the approved no-profile/no-change disposition is documented.
- [x] Software readiness has an independent reviewer verdict.
- [x] No hardware, Pi runtime or sustained-performance claim has been inferred from host results.

---

# Phase 2 — Hardware Acceptance (blocked until equipment and explicit authorization)

> **Initial state:** `BLOCKED — Raspberry Pi 4 and camera unavailable`. Do not execute this phase now. Availability of equipment alone does not authorize SSH, network, V4L2, service, camera-setting or runtime actions; obtain a separate current user approval for the specific operations.

## Task 8: Подтвердить Pi ARM64 build

**Files:**
- Inspect: `CMakePresets.json`, `README.md`, `docs/DEPLOY.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- No production source changes expected.

**Interfaces:**
- Consumes: approved source tree and active `pi-release` preset.
- Produces: independent `PI BUILD VERIFIED` evidence for `camera_service` and Pi CTest.

- [ ] **Step 1: Confirm Pi 4 Model B / ARM64 build environment and dependencies.**

  Record OS, kernel, compiler, CMake, OpenCV and libzmq versions. Use only a confirmed local Pi/ARM toolchain; do not reuse stale IPs or assume SSH is permitted.

- [ ] **Step 2: Configure and build the Pi Release target.**

  ```bash
  cmake --preset pi-release
  cmake --build --preset pi-release --target camera_service --parallel 2
  ctest --preset pi-release --output-on-failure
  ```
  Expected: configure enforces strict runtime dependencies and the `camera_service` target plus configured Pi tests pass. A Windows/x86 build is not a substitute.

- [ ] **Step 3: Record exact output and evidence.**

  Mark `PI BUILD VERIFIED: PASS` only after a real ARM64 build/test in the supported environment; otherwise `UNVERIFIED` with reason.

**Acceptance criteria:** Pi build evidence is independently distinguishable from host evidence; no runtime service is started as part of this task.

**Dependencies:** Task 7 and equipment/toolchain availability.

**Estimated scope:** Small.

## Task 9: Проверить real-camera runtime на Raspberry Pi

**Files:**
- Inspect: `src/pi_camera/service_main.cpp`, `src/pi_camera/camera_engine.*`, active `camera_service` target
- Create: `docs/reports/m6/hardware-runs/camera-runtime.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- No production source changes expected unless a separately approved defect is reproduced.

**Interfaces:**
- Consumes: `PI BUILD VERIFIED`, Raspberry Pi 4, real `/dev/video0` camera and an approved temporary runtime procedure.
- Produces: `CAMERA HARDWARE VERIFIED` evidence and a documented camera mode for the later scored runs.

- [ ] **Step 1: Verify actual camera mode.**

  Record camera model, `/dev/video0`, negotiated resolution/FourCC/FPS, transforms/orientation, exposure/gain/WB and auto/manual settings, lighting and field conditions. If no real device is attached, stop and keep hardware evidence `UNVERIFIED`.

- [ ] **Step 2: Start the service only under the specific approved hardware procedure.**

  Use `--no-serial`; no UART, motors, firmware, robot-control or persistent service changes. Keep the operation foreground/temporary and use only a currently confirmed connection path. Do not execute deployment/network/firewall commands without separate approval.

- [ ] **Step 3: Confirm stable real-frame acquisition and truthful Pi status.**

  Verify successful frame reads, expected negotiated mode and Pi-owned status fields. Record service logs, final status snapshot, errors and unavailable resource metrics. This is camera runtime evidence, not a sustained FPS acceptance.

- [ ] **Step 4: Save the runtime record and classify evidence.**

  Set `CAMERA HARDWARE VERIFIED: PASS` only when an actual camera was used and its negotiated mode/read path were verified; otherwise `UNVERIFIED` with reason.

**Acceptance criteria:** real-camera capture is verified and documented independently of sustained FPS; service used `--no-serial`; no robot/serial actions occur.

**Dependencies:** Task 8; physical equipment; explicit current approval for relevant runtime/network operations.

**Estimated scope:** Medium.

## Task 10: Проверить Windows `camera_ui` как Pi consumer и CAM SET readback

**Files:**
- Inspect: `src/laptop/status_panel_client.*`, active `camera_ui` target and `src/pi_camera/cam_settings.*`
- Create: `docs/reports/m6/hardware-runs/windows-ui-runtime.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- No code changes expected unless a separately approved defect is reproduced.

**Interfaces:**
- Consumes: Task 9 live Pi status/video, the active Windows `camera_ui` build and an explicitly approved live camera-control operation for CAM SET.
- Produces: `WINDOWS UI BUILD/RUN VERIFIED` evidence, a verified Pi-to-Windows consumer path and a separate `CAM SET READBACK` evidence state.

- [ ] **Step 1: Run the real `camera_ui` against live Pi status/video.**

  Confirm PI metrics are sourced from Pi; PC metrics remain separate; unavailable values render `N/A`; stale/missing/error states do not retain trusted live values. Record screenshots/logs and exact build/runtime identity. M5 manual checklist must be signed or explicitly left open.

- [ ] **Step 2: Verify the required CAM SET device readback, only with separate approval for live camera-control changes.**

  M6 Specification §9.3 makes device readback a required hardware-evidence item, not an optional enhancement. On an explicitly approved safe parameter, record the request, actual visual change, device-side readback and measured latency; use the `rpi-camera-debug` reference of <200 ms as a measurement target, not as assumed success. A changed UI slider or echoed request alone is not evidence. If separate approval is absent, the parameter cannot be changed safely, or device readback cannot be obtained, record `CAM SET READBACK: BLOCKED` or `UNVERIFIED` with the reason. Do not infer PASS; final `HARDWARE ACCEPTANCE: PASS` remains unavailable until §9.3 is evidenced.

- [ ] **Step 3: Save Windows runtime evidence and limitations.**

  If no live Pi source is connected, keep Windows Pi-consumer runtime `UNVERIFIED`; screenshots without Pi data do not prove this task. Store CAM SET readback as a distinct evidence item; if it is blocked/unverified, preserve that status even when Windows Pi-consumer runtime passes.

**Acceptance criteria:** Windows `camera_ui` consumes real Pi video/status; PI/PC metrics and stale/missing semantics are correct. CAM SET device readback is required by M6 §9.3 for final hardware acceptance; it is `PASS` only with actual device-side evidence, otherwise `BLOCKED`/`UNVERIFIED`. Windows UI runtime may be recorded independently, but it does not waive this requirement.

**Dependencies:** Task 9; current Windows `camera_ui` build; explicit current approval for live camera-control changes.

**Estimated scope:** Medium.

## Task 11: Выполнить три независимых scored performance runs

**Files:**
- Create: `docs/reports/m6/hardware-runs/run-01.md`
- Create: `docs/reports/m6/hardware-runs/run-02.md`
- Create: `docs/reports/m6/hardware-runs/run-03.md`
- Create: `docs/reports/m6/hardware-runs/summary.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`

**Interfaces:**
- Consumes: Task 9 runtime configuration, a fresh `camera_service` process (and therefore a newly constructed `PerformanceMetrics` object) per run, the approved per-run template and comparable operating conditions.
- Produces: three independent run records and a per-run PASS/FAIL summary; no cross-run FPS averaging.

- [ ] **Step 1: Confirm the scored-run preconditions and process-isolation protocol.**

  Raspberry Pi 4 Model B / ARM64, `pi-release`, real `/dev/video0`, active camera/vision path, Windows `camera_ui` receiving video/status, service `--no-serial`, no serial/motors. Record a common protocol and all fixed camera/field/load settings. Each scored run MUST use a newly started, separate foreground `camera_service` process with its own PID and service-start timestamp. `PerformanceMetrics` is constructed once in `service_main.cpp` immediately before the service loop; `average_fps_run` is calculated from that object's `started_` time and counters/window are lifetime state, with no reset API. Use that `service_started` timestamp as the start of the scored elapsed interval; take the final snapshot no earlier than 60 seconds later, so the externally recorded duration matches the denominator used by `average_fps_run`. Do not reuse the Task 9 smoke process or one long-lived service process across scored runs. Stop the preceding temporary process and start a fresh process before each run; perform these start/stop actions only under explicit current approval covering service start/stop. No M4 API or wire-contract change is implied.

- [ ] **Step 2: Execute run 01 for at least 60 seconds.**

  Start a fresh `camera_service` process for run-01 and record its new PID and exact `service_started` timestamp; that timestamp is the beginning of the scored elapsed interval and of the existing M4 counters/p1 window. Save run-01 log, terminal performance output and final Pi status snapshot. Record `average_fps_run`, `p1_low_fps_window`, `p1_low_window_samples`, p1 window scope, `minimum_inter_frame_fps_run`, all available stage timings, frame/publish counters, estimated missed periods, CPU/RSS/resource age, temperature/throttling and errors.

- [ ] **Step 3: Execute run 02 independently for at least 60 seconds.**

  Stop the run-01 process and start a fresh `camera_service` process with a new PID and newly constructed `PerformanceMetrics`; do not attempt to zero counters within the existing process. Create separate evidence. Use the same camera mode, transforms, exposure/WB, environment and Windows UI load, or explicitly mark the run `NON-COMPARABLE`.

- [ ] **Step 4: Execute run 03 independently for at least 60 seconds.**

  Stop the run-02 process and start another fresh `camera_service` process with a new PID and newly constructed `PerformanceMetrics`. Repeat the same protocol and keep the evidence separate.

- [ ] **Step 5: Score each run separately.**

  A run passes only if elapsed time `>=60 s`, `average_fps_run >=24.0`, `p1_low_fps_window >=22.0`, `p1_low_window_samples >=100`, both FPS readings are present/valid, and the complete required run evidence exists. Use Pi metrics only. `minimum_inter_frame_fps_run`, EMA and average publish FPS are diagnostic only.

- [ ] **Step 6: Apply the three-run rule.**

  All three independent runs must pass. Verify the three distinct service PIDs/start timestamps and counter initialization evidence. Any failing or non-comparable run prevents `HARDWARE ACCEPTANCE: PASS`; never average runs to hide a failure. After a cause is corrected, repeat a complete set of three valid runs and retain the prior results.

- [ ] **Step 7: Capture resource/thermal raw output.**

  Record `vcgencmd measure_temp` and `vcgencmd get_throttled` raw output where available. Do not invent a temperature threshold; any throttling/voltage flags are reviewed and explained. Missing metrics remain `UNVERIFIED`.

**Acceptance criteria:** three independent reports exist; each individually passes 24/22 FPS and ≥60-second/sample-validity conditions; no aggregate conceals an individual failure; all required metadata and evidence are linked.

**Dependencies:** Tasks 9–10; equipment and explicit current approval.

**Estimated scope:** Large, with three separately reviewed scored runs.

## Task 12: Проверить detection quality и принять M6

**Files:**
- Create/update: `docs/reports/m6/quality-regression.md`
- Create/update: `docs/reports/m6/hardware-runs/summary.md`
- Append: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- Append `FIX_LOG.md` only for actual fixes; create final review report under `docs/reports/code-reviews/`.

**Interfaces:**
- Consumes: versioned labelled benchmark dataset, baseline/after reports, three scored runs, Task 8/9/10 evidence (including CAM SET device readback) and independent review package.
- Produces: `HARDWARE ACCEPTANCE: PASS` or `FAIL` / `UNVERIFIED`, and an overall `M6: ACCEPTED` only if all required gates pass.

- [ ] **Step 1: Compare detection quality independently of FPS.**

  On the same versioned labelled frames/sequences compare field mask precision/recall/coverage, boundary fragment retention, wall/background false positives, gate precision/recall, missed/false gates, G1/G2 identity stability, occlusion/prediction/observed semantics, confidence/provenance/source separation and G3 semantics when that path is present. If labels are absent or incomplete, set `DETECTION QUALITY: UNVERIFIED`; do not accept based on three JPEG smoke fixtures.

- [ ] **Step 2: Verify all independent evidence categories.**

  `PI BUILD VERIFIED`, `CAMERA HARDWARE VERIFIED`, Windows live Pi-consumer runtime, `SUSTAINED PERFORMANCE VERIFIED`, detection quality and independent review must each have their own evidence. Also verify the distinct `CAM SET READBACK` evidence required by §9.3; its absence or a `BLOCKED`/`UNVERIFIED` result prevents `HARDWARE ACCEPTANCE: PASS`, even if the UI accepted the request. `ROBOT LOAD VERIFIED` is not required for M6 V1 and is not run.

- [ ] **Step 3: Conduct the final independent review.**

  Reviewer must not be the author; provide spec, plan, source manifest/diff, all reports, three separate run records, test/build/static-analysis results, quality analysis and residual risks. Critical/Important findings block acceptance until fixed and re-reviewed.

- [ ] **Step 4: Finalize documentation and checkpoint.**

  Update `docs/VERIFICATION.md` and append `TASKS_LOG.md`; append `FIX_LOG.md` only for actual fixes; refresh README/MANIFEST/CHECKSUMS if checkpoint contents change; create a full standalone source ZIP with source/docs/tests/licenses/build instructions; verify ZIP CRC and SHA-256. Exclude build outputs, secrets and user runtime/calibration files.

- [ ] **Step 5: Set the final status conservatively.**

  `HARDWARE ACCEPTANCE: PASS` requires all three scored runs, quality/runtime/build gates and actual CAM SET device-readback evidence required by §9.3. A missing permission or missing device-side readback keeps this gate `BLOCKED`/`UNVERIFIED`; a changed UI control is not a substitute. `M6: ACCEPTED` additionally requires Software Readiness and independent review. If equipment or adequate labelled data is still unavailable, report the exact `UNVERIFIED`/`BLOCKED` state; do not declare full acceptance.

**Acceptance criteria:** M6 final status is traceable to individual evidence; all three runs pass independently; detection quality is verified separately; final review and archive integrity are complete.

**Dependencies:** Tasks 7–11 and sufficient labelled quality data.

**Estimated scope:** Large.

### Checkpoint: Hardware Acceptance

- [ ] `PI BUILD VERIFIED` is supported by a real ARM64 build/test.
- [ ] `CAMERA HARDWARE VERIFIED` uses the real `/dev/video0` camera.
- [ ] Windows `camera_ui` has been verified as the live Pi status/video consumer.
- [ ] Three separate scored-run reports exist, each ≥60 seconds.
- [ ] Each run individually passes average ≥24.0 FPS, true p1 low ≥22.0 FPS and p1 sample count ≥100.
- [ ] No run was made to pass by averaging results across runs.
- [ ] Detection quality is verified on a versioned labelled dataset; otherwise it is explicitly UNVERIFIED and acceptance remains blocked.
- [ ] CAM SET device readback required by M6 §9.3 is evidenced; otherwise Hardware Acceptance remains BLOCKED/UNVERIFIED.
- [ ] Independent final review is complete and no Critical/Important findings remain open.
- [ ] Documentation, standalone ZIP, CRC and SHA-256 manifest are complete.

## Risks and Mitigations

| Risk | Impact | Mitigation |
|---|---|---|
| Pi 4/camera unavailable | Hardware phase cannot run | Complete Software Readiness only; leave Pi/camera/FPS evidence `UNVERIFIED` |
| Three existing JPEGs lack complete ground truth | Quality acceptance cannot be claimed | Record exact coverage gap; request a versioned labelled dataset before quality PASS |
| Existing capture/publish timings aggregate multiple stages | Wrong bottleneck attribution | Report measured boundaries exactly; add instrumentation only after a profile proves it is needed and the scope is approved |
| A host or fake-camera loopback rate looks healthy | False Pi-performance claim | Keep evidence categories separate; only real Pi/camera scored runs count |
| One run fails while the average of three passes | Unstable field behavior is hidden | Each of three runs must pass independently; repeat the complete set after remediation |
| Additional instrumentation itself perturbs the hot path | Misleading benchmark | Measure overhead, keep it out of per-frame allocations/I/O, and compare the same Release workload |
| A quality change improves speed but loses fragments/identity | Functional regression | Require labelled before/after quality comparison and independent review for each slice |
| CAM SET is only echoed in Windows UI, or readback permission is absent | False camera-control acceptance | Require actual device-side readback; keep the evidence BLOCKED/UNVERIFIED and prevent Hardware Acceptance PASS |
| Hardware command changes live camera/runtime state | Safety/data loss | Require separate current permission; use `--no-serial`; do not write user calibration/configuration |

## Open Questions / Explicit Blockers

1. **Hardware availability:** currently absent; Tasks 8–11 are blocked. No Pi deployment, network, V4L2, service or runtime action is authorized by this plan alone.
2. **Labelled quality dataset:** current three JPEG fixtures are insufficient for complete §5.3 acceptance. Required field/gate/fragment/identity/occlusion labels must be supplied or collected under later approval.
3. **Optimization targets:** no function is preselected. Exact source files and test interfaces for a production optimization can only be named after a comparable profile identifies a bottleneck; choosing them now would be blind optimization.
4. **Historical pre-M4 baseline:** unavailable; M6 records a new baseline from the current M4-instrumented source and does not invent a historical before value.
5. **Independent reviewer:** availability must be arranged for each optimization slice and final acceptance. Missing review leaves the associated gate open.

## Execution Handoff

Plan complete and saved to `docs/superpowers/plans/2026-11-30-m6-camera-optimization-acceptance.md`. Please review the plan before implementation. No implementation, build, tests, Pi action or runtime change is performed by creating this plan.

Given the staged scope, existing metric/UI contracts, conditional optimization work and high cost of a false hardware PASS, I recommend **Subagent-driven** execution: a fresh implementer/reviewer pair can audit each independent slice, with a final whole-branch review. Native execution is possible for the documentation/host-only tasks but gives less independent review.

Does this plan capture the intended M6 scope, and which execution approach should be used after approval: **Subagent-driven** or **Native**?
