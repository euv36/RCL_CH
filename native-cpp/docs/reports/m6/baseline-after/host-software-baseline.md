# M6 Host Software Baseline — 2026-11-30

## 1. Identity and scope

- Report ID: `m6-host-software-baseline-2026-11-30`
- Date: 2026-11-30
- M6 slice: pre-optimization baseline / software readiness
- Report role: `BASELINE`
- Scope: source and test audit; supplementary Linux x86_64 Release build; available host CTest and focused ASan/UBSan tests; static three-frame ROI diagnostic.
- Source tree manifest: `docs/reports/m6/source-manifest.sha256` (172 sorted file entries; SHA-256 `55ab3e654ca9c94305ecc53d109c147db08a1373f9dbb41b541b9c7b686b05eb`).
- Approved inputs as they stood at execution start: `docs/reports/m6/approved-inputs.sha256` (SHA-256 of manifest file `b7f976856d26f2329f81795f494065a28e3918bd4006562c032e20fc1ebc5223`).
- Input fixtures: three static JPEGs in `tests/data/gate_field_samples/`; per-file hashes are recorded in `benchmark-readiness.md` and the source manifest.
- Git identity: unavailable; source archive contains no `.git` metadata. The supplied snapshot is not identified solely by the historical `89546af` reference.

## 2. Environment

| Field | Value |
|---|---|
| OS | Linux x86_64, kernel `6.18.57` |
| Architecture | x86_64 |
| Compiler | GNU g++ 14.2.0 |
| CMake | 3.31.6 |
| Configure generator | Unix Makefiles |
| Build configuration | Release |
| C++ standard | C++20 (CMake feature probe PASS) |
| Python | 3.13.5 |
| Python OpenCV | 4.13.0 wheel |
| Native OpenCV C++ development package | unavailable |
| libzmq development package | unavailable |
| clang-tidy | unavailable |

This is not the plan's required Windows MSYS2 UCRT64 `windows-release` environment. Results below are supplementary Linux host results, not Windows UI or Pi evidence.

## 3. Workload and comparability

- Native full-pipeline frame-sequence replay: unavailable.
- Existing Python evaluator workload: three static 1920×1080 JPEG fixtures; it performs field ROI diagnostics and returns coverage/retention figures only.
- The evaluator's inputs, annotations and hashes are fixed and repeatable, but it does not execute the native `camera_service` / `TrackingEngine` pipeline and does not expose frame-stage timing distributions.
- Comparable native before/after profile: `NO`.
- Result: `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`.

## 4. Existing timing boundaries (source-reviewed)

| Boundary | Source | Current meaning / limitation |
|---|---|---|
| Frame interval | `PerformanceMetrics::on_frame_read()` | `dt` from successive successful reads using `steady_clock` |
| `camera_read_ms` | `service_main.cpp` around `engine.read_reusing()` | Aggregate includes capture backend read plus `downscale_and_rotate()`; it is not separate capture/decode/resize/rotate timing |
| Vision total | `TrackingEngine::last_stage_ms().total_ms` | Total tracking duration |
| Vision stages | `TrackStageTimes` and `service_main.cpp` JSON | Exact published JSON keys: `color_conversion`, `field_region`, `mask`, `connected_components`, `cluster`, `total`; do not infer finer stages |
| `previous_publish_ms` | `service_main.cpp` around `publish_status_video()` | Aggregate includes JPEG encode, `status.dump()`, and ZMQ send; sub-stages are not independently measured |
| `previous_frame_cycle_ms` | `service_main.cpp` from `read_start` to publish end | Last completed read-to-publish cycle; status JSON carries the previous completed cycle |
| PC receive/process/render | no separate trace found | `PC UI NOW/AVG` are not Pi frame throughput or end-to-end latency |
| Actual hardware dropped frames | no direct counter found | `estimated_missed_frame_periods` is an estimate based on negotiated FPS, not an actual dropped-frame count |

All unsupported finer stages remain `N/A`.

## 5. FPS and telemetry source-review result

- `average_fps_run`: `frames_processed / elapsed since service_started`; a fresh service process is required for independent run counters.
- `minimum_inter_frame_fps_run`: lifetime minimum of instantaneous `1/dt`; diagnostic only.
- `p1_low_fps_window`: last at most 3000 valid `dt_ms`; no value before 100 samples; `k=max(1, ceil(0.01*M))`; mean of the largest `k` intervals; reciprocal `1000/mean(worst k dt_ms)`.
- p1 recalculation is cached at a maximum of once per second; its sample-count field is the sample count used for that cached p1 calculation.
- JSON inserts optional fields only when present; parser represents absent/invalid values as absent; M5 UI formatter reads PI metrics from `status.performance` and PC FPS from independent PC values.
- Deterministic M4 tests passed, including 100-sample gate, 3000-sample eviction, p1-vs-min case and cache cadence.

No profile indicates a specific production function to optimize.

## 6. Performance values

| Metric | Value | Evidence |
|---|---:|---|
| `fps_now` | N/A | No sustained native camera workload |
| `fps_ema` | N/A | No sustained native camera workload |
| `average_fps_run` | N/A | Linux CTest timing is not camera FPS |
| `minimum_inter_frame_fps_run` | N/A | No native camera frame sequence |
| `p1_low_fps_window` | N/A | No native camera frame sequence |
| `p1_low_window_samples` | N/A | No native camera frame sequence |
| Stage timing distributions | N/A | No frame-pipeline profile |
| Actual frame drops | N/A | No camera runtime counter |
| CPU/RSS/temperature/throttling | N/A | No camera service process on Pi |

## 7. Verification evidence

- Focused Release CTest (`status_builder`, `performance_metrics`, `status_panel_client`): 3/3 PASS.
- Full configured Linux Release CTest: 26 PASS, 1 SKIPPED of 27. The skipped test is `laptop_dependency_gate`; OpenCV/libzmq/SDL2/OpenGL development dependencies are absent and related targets were not configured.
- Full configured Linux Release build: PASS for all targets generated under the available dependency set.
- Focused ASan/UBSan build and CTest for the same three suites: 3/3 PASS. Full sanitizer suite not completed.
- `clang-tidy`: NOT RUN; executable absent.
- Windows UCRT64 `windows-release`: NOT RUN; operating environment is Linux.
- Pi `pi-release`, camera and real hardware: BLOCKED / UNVERIFIED.

Exact configure/build/test logs are in `docs/reports/m6/evidence/`.

## 8. Detection quality

`FIELD ROI FIXTURE DIAGNOSTIC: PASS` for the limited Python evaluator on the three provided frames. The complete M6 §5.3 metrics are not labelled: `DETECTION QUALITY: UNVERIFIED`. See `benchmark-readiness.md`.

## 9. Decision

- Comparable offline full-pipeline profile: `UNAVAILABLE`.
- Comparable narrower native component profile: `UNAVAILABLE`.
- Optimization decision: `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`.
- Performance before/after comparison: `NOT MEASURED`.
- This no-change outcome is permitted by approved M6 plan Task 6; it is not a hardware performance claim and does not block Task 7 by itself.
- No production source, C++ test, CMake configuration, runtime configuration or calibration file was changed.
