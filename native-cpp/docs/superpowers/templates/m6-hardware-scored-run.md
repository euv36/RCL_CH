# M6 Hardware Scored Run

> Create exactly one copy per scored run: `run-01.md`, `run-02.md`, `run-03.md`. Each report is a separate `camera_service` process and a separate `PerformanceMetrics` instance. Never merge FPS results across runs. Missing fields are `N/A` / `UNVERIFIED`, not zero.

## 1. Run identity and process independence

- Run ID: `run-01` / `run-02` / `run-03`
- Date/time and timezone:
- Source tree SHA-256 manifest:
- Build artifact SHA-256:
- Fresh `camera_service` PID:
- Exact `service_started` timestamp:
- Evidence that this process constructed a fresh `PerformanceMetrics` instance:
- Previous scored-run process stopped before this run: `YES` / `NO` / `N/A` (run-01)
- `--no-serial` present: `YES` / `NO`
- Command line (redact no relevant runtime options; do not include secrets):

## 2. Hardware and camera identity

| Field | Value |
|---|---|
| Raspberry Pi model | N/A |
| Architecture / OS / kernel | N/A |
| Firmware | N/A |
| Camera model | N/A |
| Device node | `/dev/video0` / other: N/A |
| Negotiated resolution | N/A |
| FourCC / pixel format | N/A |
| Negotiated FPS | N/A |
| Transform / orientation | N/A |
| Exposure / gain | N/A |
| White balance / auto-manual modes | N/A |
| Lighting / field conditions | N/A |
| Windows `camera_ui` version and load | N/A |
| Network/link conditions | N/A |

## 3. Scored interval

- Wall-clock start:
- Wall-clock end:
- `service_started` monotonic/converted timestamp:
- Measured elapsed time (seconds):
- At least 60 seconds: `PASS` / `FAIL` / `UNVERIFIED`.
- Warm-up excluded, if any (must be outside the fresh scored process interval or explicitly documented):
- Any interruption, reconnect, configuration change or process restart during the interval:
- Comparable with run-01/run-02/run-03: `YES` / `NO`; reason:

## 4. Mandatory FPS criteria (this run alone)

| Metric | Measured value | Required | Result |
|---|---:|---:|---|
| `average_fps_run` | N/A | ≥24.0 FPS | `UNVERIFIED` |
| `p1_low_fps_window` | N/A | ≥22.0 FPS | `UNVERIFIED` |
| `p1_low_window_samples` | N/A | ≥100 | `UNVERIFIED` |
| Actual elapsed time | N/A | ≥60 s | `UNVERIFIED` |

- p1 window scope: latest at most 3000 valid `dt_ms` samples.
- M4 computation verified: `k = max(1, ceil(0.01 * M))`; mean of the largest `k` intervals; reciprocal `1000 / mean(worst k dt_ms)`.
- `minimum_inter_frame_fps_run` (diagnostic, not p1): N/A.
- `fps_now` / `fps_ema` (diagnostic): N/A / N/A.
- `average_publish_fps_run` (diagnostic): N/A.
- Per-run verdict: `PASS` / `FAIL` / `UNVERIFIED` / `NON-COMPARABLE`.

## 5. Frame, publish, and timing evidence

| Metric | Value | Unit / source |
|---|---:|---|
| Frames read | N/A | count |
| Frames processed | N/A | count |
| Frames published | N/A | count |
| Publish failures | N/A | count |
| `estimated_missed_frame_periods` | N/A | estimated periods, not actual drops |
| Actual dropped frames | N/A | count or `NOT MEASURED` |
| `camera_read_ms` | N/A | ms; includes current `read_reusing()` work |
| `vision_processing_ms` | N/A | ms |
| `vision_timing_ms` (`color_conversion`/`field_region`/`mask`/`connected_components`/`cluster`/`total`) | N/A | ms; only fields actually published |
| `previous_publish_ms` | N/A | ms |
| `previous_frame_cycle_ms` | N/A | ms; last completed cycle |
| CPU / RSS / resource age | N/A / N/A / N/A | % / MB / ms |

## 6. Thermal and system evidence

- `vcgencmd measure_temp` raw output:
- `vcgencmd get_throttled` raw output:
- Other system/thermal data and sampling interval:
- Missing commands/values and reason:
- Errors/warnings and complete log link:

## 7. Detection quality (separate from FPS)

- Dataset ID/version and SHA-256 manifest:
- Labelled ground truth coverage:
- Field mask precision/recall/coverage:
- Boundary fragment retention:
- Wall/background false positives:
- Gate precision/recall and missed/false gates:
- G1/G2 identity stability / switches:
- Occlusion / prediction / observed semantics:
- Confidence / provenance / source separation:
- G3 / ball semantics (when in scope):
- `DETECTION QUALITY`: `PASS` / `FAIL` / `UNVERIFIED`.
- Evidence:

## 8. CAM SET device readback (cross-run hardware evidence)

- Separate evidence report/link:
- Device-side readback confirmed: `YES` / `NO` / `BLOCKED` / `UNVERIFIED`.
- Method and measured latency:
- UI value alone is not device readback.

## 9. Final evidence and verdict

- Run log:
- Terminal performance line(s):
- Final Pi status/performance snapshot:
- Process/PID proof:
- Source/build/input hashes:
- Independent reviewer:
- Reviewer findings:
- Final run verdict: `PASS` / `FAIL` / `UNVERIFIED` / `NON-COMPARABLE`.
- Residual risks / notes:
