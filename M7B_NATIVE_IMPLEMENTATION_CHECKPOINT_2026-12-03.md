# M7B Native Implementation Checkpoint — 2026-12-03

## Implemented in this checkpoint

- Typed nested Pi `robot_pose` v1 parser and independent nested-payload validity state.
- Exact profile identity (`profile_id`, `profile_revision`, `profile_content_sha256`) added to shared pose DTO/serializer and consumer matching.
- Field Map model, lifecycle labels/reasons, source/object freshness, signed center-to-boundary distance, and fail-closed profile match.
- Field Map fit-all, world/screen transform, anchored zoom, pan and fit reset.
- OpenCV `camera_ui` source path replacing the old RADAR auxiliary window/button with one FIELD MAP window; read-only profile cache load and labeled reference preview.
- Shared host-only setup-control protocol v1 request/ACK/REJECT contract. Only read/validate/commit config, initial point, initial pose and rate request; no motor/drive command.

## Build and tests

- Host build: GNU C++ 14.2, C++20, `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF`, `CAMERA_CPP_PI_NATIVE_TUNING=OFF`, `CAMERA_CPP_WERROR=ON` — PASS.
- CTest: 47 registered, 46 passed, 1 skipped (`laptop_dependency_gate`; OpenCV/libzmq unavailable).
- ASan+UBSan targeted tests: 5/5 passed (`setup_control_protocol`, `status_panel_client`, `robot_pose_status_parser`, `field_map_model`, `field_map_layout`).
- Logs are under `native-cpp/docs/reports/m7/evidence/`.

## Verification limits

The OpenCV renderer and `camera_ui` integration source are present but were not compiled or visually tested because OpenCV development headers and libzmq are unavailable in this environment. Windows screenshots/resize behavior at 1024×576, 1280×720 and 1600×900 remain a gate. Pi Setup API, Windows ACK client/UI, live profile distribution, Pi runtime, hardware and Mega remain unimplemented/unverified.

## Safety

No Pi, network, camera, I²C/GPIO, serial/UART, Mega, motors, firmware or robot motion was accessed. No user calibration/runtime config was written. The reference profile is preview-only and never persisted. The optional `field_geometry_profile.json` read path is read-only.
