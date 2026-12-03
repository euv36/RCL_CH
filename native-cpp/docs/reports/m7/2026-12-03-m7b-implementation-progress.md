# M7B implementation progress — 2026-12-03

## Implemented

- Layout proposal and verification boundary: `docs/reports/m7b/layout-decision.md`.
- Setup protocol v1 envelope/command/response contract: `docs/reports/m7b/setup-control-protocol-v1.md`.

### Typed Pi pose status consumer

- `src/laptop/robot_pose_status_parser.hpp/.cpp` parses nested `robot_pose` v1 into the shared M7A DTO.
- Nested state is independently `Missing`, `Valid`, `Invalid`, or `UnsupportedSchema`; malformed pose does not invalidate the M1 root status envelope.
- Exact pose profile identity is now represented by `profile_id`, `profile_revision`, and `profile_content_sha256` in the shared DTO and serializer. M7B rejects missing or mismatched identity rather than matching by ID alone.
- Lifecycle phase/reason, nullable values, finite numeric values, source states/ages, object states/ages, and all-null vs all-finite pose coordinates are validated.

### Field Map model and geometry

- Pure `FieldMapModel` derives display state from Pi pose + validated exact field profile; it does not estimate pose.
- Lifecycle labels include not initialized, auto localizing, ambiguous, relocalization required, localized, degraded, unavailable and invalid.
- Signed center-to-boundary distance distinguishes inside/boundary/outside.
- Gate/ball object status is freshness-aware. No stale object distance is treated as current.
- Body-edge/conservative clearance is only computed with validated footprint and uncertainty; otherwise `SAFETY UNKNOWN`.
- `FieldMapLayout` implements fit-all including goal depth, world/screen transforms, anchored zoom, pan and fit reset.

### OpenCV camera_ui source integration

- Replaced OpenCV `camera_ui` RADAR button/window source path with one FIELD MAP entry/window.
- Field Map draws field polygon, center line/circle, G1/G2 goal geometry, profile landmarks, robot heading marker and fresh G3 marker.
- Mouse wheel zoom, drag pan and F fit-all are wired in source.
- Optional `field_geometry_profile.json` is read-only. Without it, the standard 2026 field is shown only as a labeled preview; no robot pose is drawn and no preview profile is persisted.
- Legacy `RadarGate` measurement helper/test remains because the separate SDL2/ImGui app still uses it. That app is outside the approved M7B target and was not changed.

### Pi setup-control protocol contract

- Added shared `camera_cpp::setup_control` request/response DTO and JSON parser/serializer in `src/common/setup_control_protocol.*`.
- Allowed command tokens are exactly `read_configuration`, `validate_configuration`, `commit_configuration`, `set_initial_point`, `set_initial_pose`, and `set_pose_rate`.
- `set_initial_point` requires finite X/Y and forbids heading so current heading is preserved. Full pose is a separate command. Rate is restricted to 10/20/30/50 Hz.
- Unknown commands (including drive/motor command names) reject. ACK requires committed revision/hash; REJECT requires machine-readable reason and runtime phase. Stale-revision enforcement/idempotency/timeout remain service/client work.
- This is a pure protocol contract; no socket, live Pi process, or config write was added.

## Verification

Host build command:

```bash
cmake -S . -B build-m7b \
  -DCAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF \
  -DCAMERA_CPP_PI_NATIVE_TUNING=OFF \
  -DCAMERA_CPP_WERROR=ON
cmake --build build-m7b --parallel 2
ctest --test-dir build-m7b --output-on-failure
```

- GNU C++ 14.2.0, C++20, CMake host build: PASS.
- CTest: 47 registered, 46 passed, 1 skipped (`laptop_dependency_gate`). OpenCV and libzmq are absent, so laptop dependency gate is intentionally skipped.
- ASan+UBSan targeted build/tests: 5/5 passed (`setup_control_protocol`, `status_panel_client`, `robot_pose_status_parser`, `field_map_model`, `field_map_layout`).
- `field_map_view.cpp` passed a C++20 `-Wall -Wextra -Werror -fsyntax-only` check against a minimal OpenCV API stub; this checks syntax only, not OpenCV ABI.
- The real OpenCV renderer, `camera_ui` app target, app tests, HighGUI resizing/mouse behavior and screenshots were not compiled/run due missing OpenCV development headers and libzmq. They remain a visual verification gate.

## Remaining M7B work

- Compile/run the OpenCV target on Windows with dependencies installed; verify 1024×576, 1280×720 and 1600×900, and approve layout screenshots.
- Implement the Setup client request/ACK/reject state model and UI (no optimistic SAVED state).
- Implement read-only fixture runtime.
- Bind the protocol to the single Pi runtime owner only after `robot_core`/deployment topology audit; live Pi setup and hardware test remain separately gated.
- Add actual local profile editor/orientation confirmation and Pi-committed profile distribution; current local profile loading is read-only.

## Safety boundary

No Pi, network, camera, I²C/GPIO, serial/UART, Mega, motors, firmware, or robot motion was accessed. No user calibration/runtime config was written. No current physical pose is persisted.
