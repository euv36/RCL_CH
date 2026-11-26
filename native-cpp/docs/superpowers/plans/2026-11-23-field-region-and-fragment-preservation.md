# Plan: adaptive field ROI and fragment preservation

**Date:** 2026-11-23  
**Status:** source increment implemented; Python field fixtures pass; host dependency-available C++ suite passes; OpenCV/Pi runtime build and live test still blocked/unverified.  
**Architecture approval:** user approved calibrated fisheye Ray-LUT + fragment-preserving multi-hypothesis gate detection and explicitly authorized implementation on 2026-11-23.

## 1. User-visible problem

The fisheye view includes walls and room/background outside the field boards. Gate colour pixels can be near or partially beyond the green carpet boundary. Searching all pixels creates false candidates from the room; a tight carpet mask can cut off visible gate edges.

User annotations for the only available samples today:

- frame 1: blue gate upper-left;
- frame 2: blue gate upper-right;
- frame 3: yellow gate left and blue gate right.

G1/G2 IDs are not assigned by colour or image side. G3 remains the ball and is not changed.

## 2. Scope of this increment

1. Detect the current field/carpet surface in the incoming frame using a sampled OpenCV 8-bit Lab mode.
2. Validate that the resulting field mask has plausible coverage; fail closed when no field surface is detected or coverage is outside configured bounds.
3. Expand the field mask by 24 pixels at 640×360 (scale with input resolution) to retain gate fragments at the board perimeter.
4. Apply that region mask before connected-component extraction.
5. Preserve every connected colour fragment before the legacy clusterer in `GateTrackResult.fragments`.
6. Publish additive diagnostics and fragments in Pi status JSON without removing existing keys.
7. Draw the field boundary and raw fragments on the PC UI.

This is an initial detection-enabling function, not the completed gate geometry detector.

## 3. Parameters (not gate colours)

- Downsample Lab to 1/4 for mode estimation.
- Candidate Lab A prior: 96..127.
- Estimate B mode within A mode ±4.
- Full mask: L 20..245; A mode ±10 with upper value capped at 127; B mode ±16.
- Morphology open and close: ellipse 3×3.
- Plausible field coverage: 0.12..0.92.
- Search margin: 24 working pixels at 640×360.

These are field-surface priors derived from the three supplied images; they are not RGB/HSV/LAB gate-colour defaults. G1/G2 thresholds continue to be calibrated from the actual gate surface in the PC UI. Lighting and field colour changes require live verification.

## 4. Contracts

- Pi V4L2 frame byte order is explicitly BGR; PC UI frame byte order is explicitly RGB.
- Existing gate status keys (`found`, `held`, `angle`, `r_px`, `area`, `dist_cm`, etc.) remain.
- New additive status keys:
  - root `field_region`: `enabled`, `valid`, `state`, `coverage`, `lab_a_mode`, `lab_b_mode`, `boundary_margin_px`;
  - root `vision_timing_ms`: color conversion, field mask, mask, connected components, cluster, total;
  - root `performance`: average FPS, minimum inter-frame FPS, inter-frame ms, previous cycle ms, vision processing ms, estimated missed frame periods, RSS MB, CPU percentage;
  - each `gates.{id}`: `fragments[]` and `fragment_count`; each fragment has `x/y/w/h/area_px/cx/cy`.
- When field detection is invalid, gate candidate masks are cleared and gate tracking is reset; no stale `held` gate is published from an invalid field frame.

## 5. Files changed

- `src/vision/tracking.hpp/.cpp`
- `src/pi_camera/service_main.cpp`
- `src/laptop/opencv_app.hpp/.cpp`
- `tests/vision/tracking_test.cpp`
- `tests/data/gate_field_samples/*`
- `tools/evaluate_field_region_samples.py`
- Spec/plan/task ledger/verification/deploy and agent instructions.

## 6. TDD and validation

C++ regression source contains:

- a BGR synthetic frame with a coloured gate crossing the carpet edge;
- an identical coloured distractor outside the wall/field edge, which must be rejected;
- fail-closed behaviour when no green field is present;
- all fragments retained before grouping;
- 100-frame cache-footprint stability for the active field-mask path.

The C++ OpenCV regression could not be compiled in this build container because OpenCV development headers/libs and libzmq are absent. It must run in the Pi build or another matching OpenCV toolchain before this increment can be called fully verified.

Python sample evaluator:

```bash
python tools/evaluate_field_region_samples.py --json
python -m py_compile tools/evaluate_field_region_samples.py
```

Observed results at 640×360:

| Frame | Field coverage | Blue ROI retention | Yellow ROI retention | Outer corners |
|---|---:|---:|---:|---:|
| 1 | 48.289% | 100% | n/a | 0% |
| 2 | 52.393% | 100% | n/a | 0% |
| 3 | 50.344% | 100% | 97.225% | 0% |

These metrics use approximate user annotations and broad diagnostic HSV filters; they are not pixel-perfect ground truth or full gate detector precision/recall.

Dependency-available host build: GCC 14.2, CMake 3.31.6, C++20, `-Wall -Wextra -Wpedantic`, 75/75 build steps; CTest 23 passed, 1 expected skip, 0 failed. OpenCV/Pi service/UI targets were not compiled. clang-tidy is unavailable. No Raspberry Pi or live camera was accessed.

## 7. Camera optimization pass

- Cache 3×3 cleanup and margin dilation kernels instead of recreating them every frame.
- Reuse `connectedComponentsWithStats` label/stat/centroid matrices in `TrackingEngine`.
- Reuse per-slot `GateComponent` vectors.
- Keep downsampled Lab prior estimation at 1/4 size.
- Compute desktop diagnostic Canny edges at half resolution and reuse mats.
- Expose field/per-stage/process performance metrics in Pi JSON.

No claim of FPS improvement is made until measurements on Raspberry Pi 4 using the same resolution, FourCC, lighting and gate sample sequence.

## 8. Review findings / known limits

- The field mask currently relies on Lab field-surface priors; strong lighting changes or a different carpet may invalidate the prior. Fail-closed is intentional.
- The 24 px band can admit pixels just outside the boards near the perimeter. Three samples show 0% accepted pixels in the four 30×30 corners; the rest of outside-wall ROI requires live inspection.
- Existing `saved_gates.json` stores historical values from a different lighting/scene. The user must recalibrate G1/G2 from solid interior gate patches before assessing live fragment detections.
- Legacy clusterer still produces the current aggregate `found/angle`; multi-hypothesis geometric fitting is not implemented.
- No ray-LUT or physical gate width/height fitting is implemented in this slice.
- Independent external code reviewer is not available in this execution. A self-review report is provided; the independent review gate remains open.

## 9. Acceptance on the training field

1. Build `camera_service` with the Pi `pi-release` preset.
2. Run in foreground with `--no-serial`.
3. Confirm JSON `field_region.valid=true`, `state=active`, coverage close to the observed 0.48..0.52 range under similar setup, and `boundary_margin_px=24` at 640×360.
4. Recalibrate G1 and G2 using clean interior patches of the physical goal surfaces; keep G3 unchanged.
5. Inspect orange per-fragment boxes and JSON `fragments`; inspect green aggregate result separately.
6. Confirm background behind each board is not producing fragments; confirm both gate colors at both image sides are preserved.
7. Run a sustained test for at least 30 seconds (preferably several minutes) and record average/minimum FPS, p95/p99 latency, stage times, CPU, RSS, dropped periods, temperature/throttling and gate quality.
8. If the region mask cuts a gate or accepts a wall object, capture diagnostics by reading the overlay/logs available today; adjust one field-mask parameter only with a new regression assertion.

## 10. Next feature slices

1. Camera calibration file contract and calibration identity (resolution, crop, rotation, resize, device id).
2. Intrinsic/distortion calibration and calibrated pixel-to-ray LUT + valid ray mask.
3. Physical goal model and candidate generation using all preserved fragments.
4. Geometric boundary/centre fitting and ambiguity scoring.
5. Multi-hypothesis association and tracking through occlusion.
6. Observed/reconstructed/predicted/ambiguous state plus calibrated confidence/uncertainty.
