# Self-review: adaptive field ROI and fragment preservation

**Date:** 2026-11-23  
**Scope:** `tracking.*`, `service_main.cpp`, PC UI diagnostic overlay, tests and field sample evaluator.  
**Review type:** self-review by implementation agent. **Independent reviewer was not available; independent review gate remains OPEN.**

## Positive findings

1. G1/G2 are not hard-bound to blue/yellow or left/right; the field mask is independent of gate colour.
2. Pi and PC input channels are explicit (`BGR` Pi, `RGB` PC), avoiding ambiguous conversion selection.
3. The field mask is applied before connected components. All connected colour fragments are copied out before legacy grouping.
4. Existing JSON keys remain. New diagnostics are additive, reducing the risk of breaking the legacy PC status parser or other consumers.
5. Invalid field detection fails closed and clears tracker state rather than publishing stale held results outside a valid field mask.
6. The 24 px boundary margin is based on the actual user samples; it preserved the annotated colour pixels better than the first 12 px candidate.
7. Hot-path cleanup kernels and connected-components outputs/component vectors are now cached/reused; PC overlay runs edge diagnostics at half resolution.
8. Runtime metrics include field region and stage timings, process average/min inter-frame FPS, estimated missed periods, RSS and CPU.

## Findings and limitations

### F-01 — OpenCV source not compiled in this environment — BLOCKER

The modified translation units `tracking.cpp`, `opencv_app.cpp` and `service_main.cpp`, and the new C++ tracking test, could not be compiled here because OpenCV development headers/libraries and libzmq are absent. Host build success covers only dependency-available targets. Required action: compile `camera_service` and run OpenCV tests on Pi or a matching dev environment before treating this source increment as accepted.

### F-02 — No independent code review — OPEN

Only a self-review was possible in this environment. The user required a review after every function; the written review exists, but a second reviewer still needs to review the final diff.

### F-03 — Field Lab prior can drift — MEDIUM

The A-channel search interval 96..127 and tolerance values are empirical for the three current user frames. A different field material, white balance or lighting may invalidate the prior. The implementation reports `field_surface_not_found` or coverage invalid and fails closed. Field parameters should later be configured/calibrated rather than introducing gate-colour constants.

### F-04 — Border margin admits a strip outside boards — MEDIUM

Dilation by 24 px deliberately includes a narrow area beyond the detected carpet so goal pixels at the edge survive. A wall object located inside that band could still be accepted if it also matches the gate colour threshold. The supplied images show no acceptance in four outer corners, but not the entire wall perimeter. Live visual inspection is required.

### F-05 — Existing gate thresholds are stale for current field — HIGH for field trial

The bundled `saved_gates.json` contains older gate colours/Lab ranges. It must be recalibrated from a solid interior patch of each current goal using PC UI `TARGET`/drag selection/`SAVE G1`/`SAVE G2`. Do not assess detector recall before recalibration. Do not change G3.

### F-06 — Full geometry gate detector remains incomplete — EXPECTED

This slice does not implement ray-LUT, physical gate model fitting, left/right boundaries, centre reconstruction, multi-hypothesis association, occlusion recovery or confidence. The existing legacy aggregate detector remains the current `found/angle` oracle while fragments are preserved for the next slice.

### F-07 — Performance effect unverified on Pi — OPEN

Kernel/buffer reuse reduces repeated allocations, but no actual C++ FPS/latency before-after measurement was possible. Service JSON exports metrics for the field trial. Do not claim 24+ FPS or a performance improvement until measured on Pi under matching camera conditions.

### F-08 — Sanitizers and clang-tidy — OPEN

`clang-tidy` is unavailable. ASan/UBSan were not run for the OpenCV/Pi runtime code because it was not compiled here.

## Tests/evidence executed

- Python sample evaluator: PASS on all 3 user images; blue pixel retention 100% each; yellow retention 97.225% on frame 3; outer-corner occupancy 0%.
- Python syntax check: PASS.
- Dependency-available C++20 host build with `-Wall -Wextra -Wpedantic`: 75/75 targets/steps built.
- CTest: 23 passed, 1 expected skipped, 0 failed.
- OpenCV C++ regression, Pi service build, live field test: not run / blocked by missing dependencies and no direct device access.

## Review decision

**Do not label the entire gate detection feature or deployment as complete.** This checkpoint contains the first source increment for field-boundary filtering and fragment preservation, with the above blockers recorded. It is a candidate for user-side Pi build/live validation after transfer. Independent code review and target-runtime build/test remain required.
