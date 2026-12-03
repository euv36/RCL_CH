# Architecture of `camera_cpp`

This document describes the structure that is actually present in the source tree and CMake files. It is not a proposal for unimplemented modules.

## 1. System boundary

The native project has two runtime sides:

- **Raspberry Pi side** — camera capture, camera-control application, status production and robot-facing serial/network interfaces.
- **Laptop side** — incoming video/status client and the operator UI for viewing and configuring the camera/tracking pipeline.

Shared configuration, persistence and vision primitives are factored into reusable libraries. The exact runtime feature set remains subject to the current implementation plan and verification matrix.

## 2. Source layout

| Directory | Responsibility |
|---|---|
| `src/common/` | Shared contracts, JSON/config handling, paths, logging, atomic file operations, gate store, field map and camera-settings config. |
| `src/vision/` | Color conversion, gate clustering, distance estimation, self-mask, tracking and calibration. OpenCV-dependent algorithms are built separately from the basic vision library. |
| `src/pi_camera/` | V4L2 capture, camera engine, settings application/readback, status building, serial link, color listener and Pi service entry point. |
| `src/laptop/` | Client state and source parsing, clipboard text handling, panels/help/theme, M7B Field Map model/layout/renderer, legacy gate measurements, HSV, widgets, video/status clients and OpenCV application entry point. |
| `tests/common/` | Tests for shared persistence and configuration. |
| `tests/vision/` | Tests for vision algorithms. |
| `tests/pi_camera/` | Tests for Pi camera/service logic. |
| `tests/laptop/` | Tests for client state, widgets and UI components. |
| `tests/integration/` | Process/network smoke and ZMQ loopback integration tests. |
| `tests/parity/` | Cross-implementation parity runners and fixed test vectors. |
| `tools/` | Manual local camera probe and preview executables; not all requireable tools are registered as automated tests. |
| `third_party/` | Vendored ImGui and nlohmann/json sources. |

## 3. CMake library boundaries

The top-level `CMakeLists.txt` configures dependencies and warning policy, then adds `src/`. `src/CMakeLists.txt` defines the concrete build graph.

```text
camera_common
   ├── camera_robot_pose_types [header-only M7A contracts]
   │      └── camera_robot_pose [headless M7A core]
   ├── camera_vision
   │      └── camera_vision_cv      [when OpenCV is available]
   ├── camera_pi_logic
   │      └── camera_pi_zmq          [when ZeroMQ is available]
   ├── camera_laptop_status
   └── camera_laptop_core
          ├── camera_laptop_hsv     [when OpenCV is available]
          ├── camera_laptop_widgets [when OpenCV is available]
          └── camera_laptop_preview [when OpenCV is available]

camera_pi_camera                    [when OpenCV is available]
camera_laptop_video                 [when OpenCV + ZeroMQ are available]
camera_laptop_app                   [when OpenCV + ZeroMQ are available]
camera_service                      [when OpenCV + ZeroMQ are available]
camera_ui                           [when OpenCV + ZeroMQ are available]
```

The diagram is a responsibility overview; the authoritative include/link relationships are the `target_link_libraries` and `target_include_directories` declarations in `src/CMakeLists.txt`.

## 4. Build configuration

- CMake minimum: 3.25.
- Language standard currently set by the root `CMakeLists.txt`: **C++20** (production baseline).
- Presets: `windows-debug`, `windows-release`, `msys2-release`, `pi-release`.
- Dependency discovery and warning settings: `cmake/Dependencies.cmake`, `cmake/LaptopDependencies.cmake`, `cmake/Warnings.cmake`.
- The OpenCV and ZeroMQ feature groups are conditional. A successful partial build without those dependencies does not prove the Pi service or full laptop UI was built.

Historical design/plan documents originally mentioned C++17. The active root CMake configuration and presets resolve that discrepancy: production is C++20; optional C++23 is feature-probed. The current build files are authoritative for the language setting.

## 5. Test strategy

- Component tests live beside their subsystem under `tests/`.
- `tests/parity/` covers selected behavioral parity vectors.
- `tests/integration/` contains integration-level process and transport checks.
- `ctest` is the registered test runner. Run it using the same preset/toolchain used for configuration.
- Hardware tests are distinct: local compilation and CTest do not prove that V4L2 controls apply to the live camera, that CAM SET changes the image, or that target FPS is met on the Pi.

## 6. Runtime and deployment files

- `scripts/deploy_pi_temp.sh` and `scripts/stop_pi_temp.sh` are explicit operator-run scripts, not automatic build steps.
- Their default `PI_HOST` differs from the address recorded in the task prompt. Verify the current address and pass `PI_HOST` explicitly before any real invocation.
- The intended remote scratch directory in the current task context is `/tmp/camera_cpp_smoke`.
- `saved_gates.json` and `imgui.ini` are runtime-state files at the project root; they are intentionally not moved into source subdirectories because application defaults and ignore rules refer to their root-level names.

## 7. Non-goals of this document

This document does not declare the system production-ready, does not certify the current network protocol, and does not claim performance or hardware verification. Refer to the current plan and `docs/VERIFICATION.md` for what must be proven next.


## 8. Windows / Pi runtime topology

- `camera_service` runs on Raspberry Pi and publishes multipart JPEG + status JSON on TCP 5555 (Pi PUB bind; PC SUB connect).
- `camera_ui` runs natively on Windows. It publishes gate RGB/LAB/role settings to TCP 5557 and CAM SET JSON to TCP 5559 (PC PUB bind; Pi SUB connect).
- The GUI must not be run through PuTTY X11 forwarding. See `docs/PC_UI_WORKFLOW.md` for the current documented direction, firewall and startup details.
- In a combined deployment where `robot_core` owns `/dev/serial0`, run the camera service with `--no-serial`; verify that integration profile before any hardware action.
- This topology is documented, not proof of current reachability or hardware operation.

## M3 user calibration backup — 2026-11-27

`saved_gates.json` remains the authoritative local gate config. `saved_gates.json.bak` is a one-level previous-file backup next to it, written before each successful gate mutation; it is runtime user data, not source, and is excluded from archives. UNDO restores only the selected G1/G2 slot from this backup.

## M4 Pi performance telemetry — 2026-11-28

`PerformanceMetrics` in `src/pi_camera/performance_metrics.{hpp,cpp}` (`camera_pi_logic`) owns all run-performance state: inter-frame `dt`, `fps_now`, frame-sampled `fps_ema` (0.82/0.18), lifetime `average_fps_run`, lifetime `minimum_inter_frame_fps_run`, 1%-low over the last 3000 intervals (`p1_low_fps_window`, requires at least 100 samples), missed-period estimate, capture/vision/publish stage times, processed/published counters and Linux CPU/RSS samples. `PerformanceReporter` formats the `PI fps ...` terminal line at most once per second; `--no-perf-line` disables only that line. The 1% low is cached and recomputed at most once per second (spec §4.1), so per-frame `snapshot()` is O(1); no pre-M4 host baseline exists for a before/after comparison.

`service_main` publishes an additive `performance` object. Unavailable measurements are omitted from JSON, not sent as `0` or `-1`; the legacy root `fps` and `vision_timing_ms` are unchanged. `camera_read_ms` covers grab+retrieve+downscale (`CameraEngine::read_reusing`), `vision_processing_ms` is `TrackingEngine::last_stage_ms().total_ms`, `previous_publish_ms` covers JPEG encode plus both ZMQ sends and is exposed one frame later. Pi build/runtime, hardware camera, thermal behaviour and 24+ FPS remain unverified.