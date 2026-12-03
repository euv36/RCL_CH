# Camera Audit, Refactor, Optimization and Debug Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make `camera_cpp` a reliable, modular, real-time camera stack: all original `camera` features work without regressions, `cam set` changes the live picture, stable >= 24 FPS on Raspberry Pi under match load, clean build with `-Wall -Wextra -Wpedantic`, clang-tidy, and ASan/UBSan.

**Architecture:** Keep the existing split between Pi service (`src/pi_camera`), vision core (`src/vision`), shared config (`src/common`), and laptop client (`src/laptop`). Do not rewrite modules that already pass tests; instead audit boundaries, fix the `cam set` apply/readback path, profile the hot loop, remove avoidable allocations/copies, and add hardware-verified measurements. Every change goes through tests first, then Pi smoke.

**Tech Stack:** C++20/23, CMake (MSYS2 MinGW on Windows, system GCC on Pi), OpenCV 4/5, libzmq, GoogleTest/Catch2, SDL2/ImGui (laptop only), V4L2 (Pi).

**Spec:** `docs/spec.md`, `docs/implementation_plan.md`, original reference `C:\Users\sweetener\Desktop\camera`.

**Execution priority (per user):** FPS optimization → Sanitizers/static analysis → `cam set` correctness (after baseline in Task 1). Subagent-driven execution: cpp-pro, debugger, performance-engineer, code-reviewer.

**Global Constraints:**
- No raw owning pointers; RAII; `std::unique_ptr`/`shared_ptr`/`span`/`string_view`.
- C++20/23 idioms (`std::expected`/`optional`, ranges, concepts) where applicable.
- `-Wall -Wextra -Wpedantic` clean; clang-tidy clean; ASan/UBSan clean.
- Tests before implementation (TDD).
- Pi safety: only `/tmp/camera_cpp_smoke`, `--no-serial`, no systemd, no firmware flash.
- Do not modify original `camera` project (read-only reference).
- Record every change in `TASKS_LOG.md`.

## Review Focus

Five input classes most likely to bite a user, most likely first:

1. **CAM SET with a non-numeric or out-of-range value** — Pi must reject it, not silently clamp to 0 and darken the image.
2. **Stale Pi status on laptop** — UI must show STALE and stop trusting held/found after timeout, not render stale gates as live.
3. **Empty frame / no gates in view** — tracking must keep last held position for `lost_frames`, then drop; no crash on zero components.
4. **Hot-loop allocation under load** — repeated `cv::Mat` allocations in capture/tracking must not cause frame drops below 24 FPS.
5. **Config file corruption on power loss** — atomic write + fsync must keep `saved_gates.json`/`camera_settings.json` valid.

For each line above, the owning task adds a test that pins the behavior.

## Feature parity (original `camera` vs `camera_cpp`)

| Feature | Original | Native | Status |
|---|---|---|---|
| Capture 1920x1080 MJPG -> rotate -> 720x1280 | rpi_elp_cam.py | v4l2_capture + camera_engine | Implemented, needs HW verify |
| Gate detection (HSV/LAB, clustering, shape guard) | gate_cluster.py | vision/gate_cluster + tracking | Implemented + tests |
| Gate tracking with hold on loss | tracking (Python) | vision/tracking (GateStability) | Implemented + tests |
| Distance estimation | distance.py | vision/distance | Implemented + tests |
| Self mask | self_mask.py | vision/self_mask | Implemented + tests |
| Gate persistence | gate_store.py | common/gate_store | Implemented + tests |
| Field map / bind | field_map.py | common/field_map | Implemented + tests |
| Camera settings config + ranges | cam_settings.py | common/cam_settings_config | Implemented + tests |
| V4L2 cam apply + readback | rpi_cam_ctl.py | pi_camera/cam_settings | Implemented, HW unverified |
| Status JSON (gates, fps, self_mask) | rpi_elp_cam.py | pi_camera/status_builder | Implemented + tests |
| ZMQ 5555/5557/5559 | rpi_elp_cam.py | pi_camera/service_main | Implemented + loopback test |
| Serial to Arduino | rpi_elp_cam.py | pi_camera/serial_link | Implemented, HW unverified |
| Laptop UI (video, gates, save, radar, HSV, info) | cv_kostyl.py | laptop/opencv_app | Implemented + tests |
| CAM SET panel | cv_kostyl.py | laptop/cam_settings_panel | Implemented + tests |
| HSV mask view | hsv_view.py | laptop/hsv_panel | Implemented + tests |
| Radar panel | radar_panel.py | laptop/radar_panel | Implemented + tests |
| Clipboard paste | cv_kostyl.py | laptop/clipboard | Implemented |
| Fisheye stretch/ring | fisheye.py | pass-through (documented) | Known gap, optional |
| Mirror unwrap tool | mirror_unwrap.py | not ported | Out of scope (offline tool) |
| Robot core / Mega firmware | separate | not started | Out of scope (user: only camera) |

## Task 1 — Baseline measurement on Raspberry Pi

**Files:**
- Modify: `docs/VERIFICATION.md`
- Create: `local/pi_smoke_summary.json` (ignored)

- [ ] **Step 1: Deploy current source to Pi and build.**
  Run: `PI_HOST=10.90.163.51 bash scripts/deploy_pi_temp.sh` (or tar+ssh equivalent).
  Expected: build succeeds, `camera_service` binary exists.

- [ ] **Step 2: Start service with `--no-serial`, bind host 10.90.163.51.**
  Run: `nohup ./build/src/camera_service --no-serial --bind-host 10.90.163.51 --port-video 5555 --port-colors 5557 --cam-settings-port 5559 > service.log 2>&1 & echo $! > service.pid`
  Expected: ports 5555/5557/5559 listening.

- [ ] **Step 3: Run smoke and record FPS.**
  Run: `python tests/integration/pi_service_smoke.py --host 10.90.163.51 --duration 10 --output local/pi_smoke_summary.json`
  Expected: `ok=true`, `valid_jpeg>=1`, `valid_json>=1`, record `fps`.

- [ ] **Step 4: Probe CAM SET.**
  Run: `python tests/integration/pi_service_smoke.py --host 10.90.163.51 --duration 5 --probe-cam-set`
  Expected: log shows apply attempt; readback status in `service.log`.

- [ ] **Step 5: Document baseline in `docs/VERIFICATION.md` and `TASKS_LOG.md`.**
  Include: fps, negotiation (width/height/fourcc), cam set result, any warnings.

## Task 2 — Reproduce and fix `cam set` not changing picture

**Files:**
- Modify: `src/pi_camera/cam_settings.cpp`, `src/pi_camera/color_listener.cpp`, `src/pi_camera/service_main.cpp`
- Modify: `src/laptop/cam_settings_panel.cpp`, `src/laptop/opencv_app.cpp`
- Test: `tests/pi_camera/cam_settings_test.cpp`, `tests/integration/pi_zmq_loopback_test.cpp`

Hypotheses to verify:
1. Laptop sends CAM SET but value not parsed (non-numeric -> dropped) — check `color_listener` parse path.
2. Pi applies via `v4l2-ctl` but readback reports `unconfirmed`/`mismatch` — check `cam_settings.cpp`.
3. Laptop UI never re-reads applied values; shows stale slider.
4. Auto-exposure not forced to manual, so exposure/gain ignored by driver.

- [ ] **Step 1: Write failing test for numeric CAM SET applying and readback status.**
  Test: send `{"exposure": 120}` over ZMQ 5559 in loopback; expect service log/apply report status `ok` or `mismatch` (not `unconfirmed`), and stored `camera_settings.json` updated.
- [ ] **Step 2: Run test to verify it fails.**
- [ ] **Step 3: Implement fix in apply path (force manual AE before exposure, honest readback, update local config).**
- [ ] **Step 4: Run tests.**
  Run: `ctest --test-dir build-msys2 -R 'cam_settings|pi_zmq_loopback'`
  Expected: PASS.
- [ ] **Step 5: Verify on Pi.**
  Run: probe cam set with safe gamma value; check `v4l2-ctl --get-ctrl` readback and `service.log`.
- [ ] **Step 6: Commit.**

## Task 3 — FPS profiling and optimization to >= 24 FPS

**Files:**
- Modify: `src/pi_camera/v4l2_capture.cpp`, `src/pi_camera/camera_engine.cpp`, `src/vision/tracking.cpp`, `src/pi_camera/service_main.cpp`
- Test: `tests/pi_camera/downscale_reuse_test.cpp`, `tests/pi_camera/capture_config_test.cpp`, `tests/vision/tracking_test.cpp`

- [ ] **Step 1: Add per-stage timing to service (capture/decode/track/encode/publish).**
  Log every N frames; no per-frame allocation.
- [ ] **Step 2: Profile on Pi at 1920x1080 MJPG -> 640x360 -> portrait.**
  Record stage times; identify bottleneck (likely decode/resize or tracking).
- [ ] **Step 3: Optimize highest-cost stage.**
  Candidates: reuse decode buffer, INTER_AREA resize, avoid color conversions, cache component mask (already), reduce gate search ROI, limit tracking to configured gates.
- [ ] **Step 4: Re-measure; require >= 24 FPS sustained 30s.**
- [ ] **Step 5: Add regression test for buffer reuse / no growth.**
- [ ] **Step 6: Commit.**

## Task 4 — Sanitizers and static analysis pass

**Files:**
- Modify: any files flagged by ASan/UBSan/clang-tidy.

- [ ] **Step 1: Build with sanitizers on MSYS2/x86.**
  Run: `cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"`; build; run ctest.
  Expected: no errors.
- [ ] **Step 2: Run clang-tidy on changed modules.**
  Expected: no warnings.
- [ ] **Step 3: Fix findings; add tests for any UB found.**
- [ ] **Step 4: Commit.**

## Task 5 — Reliability and thread-safety audit

**Files:**
- Modify: `src/pi_camera/service_main.cpp`, `src/pi_camera/color_listener.cpp`, `src/pi_camera/status_builder.cpp`, `src/laptop/opencv_app.cpp`

- [ ] **Step 1: Audit shared state between capture/tracking/network threads.**
  Verify mutex protection for GateStore, config, status buffer.
- [ ] **Step 2: Add tests for concurrent access where feasible (loopback).**
- [ ] **Step 3: Ensure graceful shutdown (no crash on window close / service stop).**
- [ ] **Step 4: Commit.**

## Task 6 — Feature parity audit and documentation

**Files:**
- Modify: `docs/VERIFICATION.md`, `TASKS_LOG.md`
- Create: `TASKS_LOG.md`

- [ ] **Step 1: Run full test suite; record count.**
- [ ] **Step 2: Live smoke on Pi with gates configured; verify found/held and serial not touched.**
- [ ] **Step 3: Create `TASKS_LOG.md` with entries for Tasks 1-5.**
- [ ] **Step 4: Final report separating build/unit/hardware/live verification.**

## Execution Handoff

Plan saved. Please review. Does it capture what you want?

Given the interdependent interfaces (cam set touches Pi + laptop + tests) and hardware verification required, I recommend **Subagent-driven** execution: cpp-pro for architecture/fixes, debugger for cam set, performance-engineer for FPS, code-reviewer per module. Then whole-branch review. Does the plan capture what you want, and which approach should we use?

## M4 addendum — 2026-11-28

M4 `pi-performance-telemetry` implements the measurement basis for Task 3 (profiling) without closing its checkboxes. Spec: `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md` (APPROVED). Plan: `docs/superpowers/plans/2026-11-28-m4-pi-performance-telemetry.md`. Task 3 steps 2 and 4 still require real Pi profiling and sustained measurement.