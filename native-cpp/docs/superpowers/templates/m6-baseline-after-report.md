# M6 Baseline / After Report

> Copy once per measured optimization slice. Do not combine independent slices or scored Pi runs in this report. Use `N/A` / `UNVERIFIED` / `NOT RUN` / `BLOCKED` for missing evidence; do not encode missing values as numeric zero.

## 1. Identity and scope

- Report ID:
- Date/time (with timezone):
- M6 slice ID / component:
- Report role: `BASELINE` / `AFTER` / `NO-CHANGE`
- Scope and single question being measured:
- Source tree SHA-256 manifest: `docs/reports/m6/source-manifest.sha256` (or immutable external artifact URI):
- Changed source files (after report; exact paths):
- Changed-file SHA-256 values:
- Approved M6 spec SHA-256:
- Approved M6 plan SHA-256:
- Input frame/sequence dataset ID and version:
- Input frame/sequence SHA-256 manifest:

## 2. Environment identity

| Field | Recorded value |
|---|---|
| OS / version | N/A |
| Architecture | N/A |
| CPU / model | N/A |
| Compiler / version | N/A |
| CMake version | N/A |
| Build preset / generator | N/A |
| Build type | N/A |
| C++ standard | N/A |
| OpenCV version / origin | N/A |
| libzmq version / origin | N/A |
| Relevant environment variables | N/A |
| Camera / negotiated mode (if applicable) | N/A |
| Process and load conditions | N/A |

## 3. Workload and comparability

- Exact command / entry point:
- Input ordering and repetition policy:
- Warm-up policy:
- Measurement start/end and elapsed time:
- Configuration affecting the measured path:
- Before/after environment equivalence checked by:
- `COMPARABLE` / `NON-COMPARABLE`:
- If non-comparable, exact reason and affected metrics:

## 4. Timing distributions

Record milliseconds. Leave unavailable cells as `N/A`; do not infer sub-stage values from an aggregate.

| Measured boundary | Samples | Mean ms | Median ms | p95 ms | p99 ms | Max ms | Evidence / method |
|---|---:|---:|---:|---:|---:|---:|---|
| Full frame interval | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `camera_read_ms` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_processing_ms` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.color_conversion` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.field_region` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.mask` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.connected_components` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.cluster` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `previous_publish_ms` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `vision_timing_ms.total` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| `previous_frame_cycle_ms` | N/A | N/A | N/A | N/A | N/A | N/A | N/A |
| Decode / resize / rotate | N/A | N/A | N/A | N/A | N/A | N/A | Separate measurement required |
| JSON / encode / network / UI receive / process / render | N/A | N/A | N/A | N/A | N/A | N/A | Separate measurement required |

## 5. FPS, frame and publish counters

| Metric | Baseline | After | Unit / source | Notes |
|---|---:|---:|---|---|
| `fps_now` | N/A | N/A | FPS | |
| `fps_ema` | N/A | N/A | FPS | |
| `average_fps_run` | N/A | N/A | FPS | Do not label host as Pi |
| `minimum_inter_frame_fps_run` | N/A | N/A | FPS | Diagnostic; not p1 |
| `p1_low_fps_window` | N/A | N/A | FPS | M4 algorithm; last up to 3000 valid intervals |
| `p1_low_window_samples` | N/A | N/A | count | p1 value only meaningful with sample count |
| `average_publish_fps_run` | N/A | N/A | FPS | Diagnostic |
| Frames read / processed / published | N/A | N/A | count | Identify actual source counters |
| Publish failures | N/A | N/A | count | |
| `estimated_missed_frame_periods` | N/A | N/A | estimated periods | Not an actual dropped-frame counter |
| Actual dropped frames | N/A | N/A | count | N/A unless independently measured |

## 6. Resource and runtime observations

| Metric | Baseline | After | Evidence / sampling interval |
|---|---:|---:|---|
| CPU | N/A | N/A | |
| RSS | N/A | N/A | |
| Resource age | N/A | N/A | |
| Temperature | N/A | N/A | |
| Throttling / voltage flags | N/A | N/A | |
| Runtime errors / warnings | N/A | N/A | |

## 7. Detection quality (independent of FPS)

| Quality dimension (M6 §5.3) | Baseline | After | Status `AVAILABLE` / `PARTIAL` / `MISSING` | Evidence / annotation version |
|---|---|---|---|---|
| Field mask precision / recall / coverage | N/A | N/A | MISSING | |
| Boundary fragment retention | N/A | N/A | MISSING | |
| Wall/background false positives | N/A | N/A | MISSING | |
| Gate precision / recall; missed / false gates | N/A | N/A | MISSING | |
| G1/G2 identity stability / switches | N/A | N/A | MISSING | |
| Occlusion / prediction / observed semantics | N/A | N/A | MISSING | |
| Confidence / provenance / source separation | N/A | N/A | MISSING | |
| G3 / ball semantics (when in scope) | N/A | N/A | MISSING | |

- Dataset is versioned and labelled: `YES` / `NO` / `PARTIAL`.
- `DETECTION QUALITY`: `PASS` / `FAIL` / `UNVERIFIED`.
- Known coverage gaps:

## 8. Verification and review

| Check | Status | Exact command / version | Result / evidence |
|---|---|---|---|
| Source inspection | N/A | N/A | |
| Targeted tests | N/A | N/A | |
| Broader CTest | N/A | N/A | |
| Host build | N/A | N/A | |
| Windows UI build/runtime | N/A | N/A | |
| Pi ARM64 build/runtime | N/A | N/A | |
| ASan | N/A | N/A | |
| UBSan | N/A | N/A | |
| clang-tidy | N/A | N/A | |
| Independent review | N/A | Reviewer: N/A | |

## 9. Outcome

- Performance result: `PASS` / `FAIL` / `UNVERIFIED` / `NOT RUN` / `BLOCKED`.
- Quality result: `PASS` / `FAIL` / `UNVERIFIED` / `NOT RUN` / `BLOCKED`.
- Overall comparison: `IMPROVED` / `NO MATERIAL CHANGE` / `REGRESSED` / `NON-COMPARABLE` / `NOT MEASURED`.
- Optimization decision: `PERFORMED` / `NOT PERFORMED — NO COMPARABLE PROFILE`.
- Reviewer and date:
- Residual risks / next evidence needed:
- Artifact links and hashes:
