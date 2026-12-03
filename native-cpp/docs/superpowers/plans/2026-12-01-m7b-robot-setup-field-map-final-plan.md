# M7B — Robot Setup Console and Field Map: Final Implementation Plan

> **Status:** USER APPROVED — IMPLEMENTATION IN PROGRESS (2026-12-01). Hardware/runtime actions remain separately gated. It supersedes the earlier M7B Field Radar View plan.

## 1. Goal

Convert the existing Windows OpenCV/HighGUI `camera_ui` into a **pre-match Robot Setup Console**. It configures and validates the robot before the match, displays the Pi-published pose and Field Map, permits optional manual starting-pose correction, and requests the desired pose publication rate. Once Pi validates and saves the configuration and the operator locks the match snapshot, Windows may disconnect or shut down completely.

The new top-down **FIELD MAP replaces the old user-facing RADAR panel** in `camera_ui`. It is not a second map/radar mode. Old backend status fields may be retained until all consumers have been audited; the old RADAR UI itself is retired after migrating its references and tests.

Windows never computes pose or performs in-match re-localization. At cold boot and after out-of-bounds return to an unknown location, the Pi performs global camera localization autonomously.

## 2. Product boundaries

- Target only `camera_ui` / OpenCV HighGUI (`src/laptop/opencv_main.cpp`, `opencv_app.*`); do not change `camera_laptop_ui` SDL2/ImGui.
- Read pose/localization state from Pi. Do not use PC LOCAL tracking, legacy `dist_cm`, pixel radius or the old RADAR as field pose.
- Persist configuration on Pi only after Pi ACK/commit. The UI must never show `SAVED` optimistically.
- Persist field profile, camera/IMU calibration references, estimator settings and requested pose rate. Do **not** persist current physical X/Y/Heading or EKF state as a future startup pose.
- Manual point correction and full pose set are pre-match only. Pi accepts them only in `SETUP` and rejects them after the match snapshot is locked in `MATCH_ARMED` or during `MATCH_ACTIVE`.
- The setup/control API is not a drive API. No motor commands, velocity setpoints, `T_DRIVE`/`T_STOP` or Mega transport controls belong in Windows.
- Disconnecting Windows must not stop or change Pi autonomy.

## 3. Architecture

```text
Windows camera_ui (SETUP only)
  ├─ Field Map / status view
  ├─ field/camera/profile settings
  ├─ optional manual X/Y or X/Y/Heading setup
  └─ pose-rate request
           │ versioned request_id / expected revision
           ▼
Pi Setup/Configuration API
  ├─ schema/profile/range validation
  ├─ atomic config commit + revision/hash
  ├─ ACK/reject with reason
  └─ local SETUP / MATCH_ARMED / MATCH_ACTIVE lock

Pi match runtime is independent of this connection.
```

Existing M1 video/status transport may remain useful for preview/status, but it does not provide transactional config-write semantics by itself. Existing ports 5557 and 5559 are specialized legacy settings channels; do not silently repurpose them as the new generic setup API.

## 4. Work breakdown and order

### Phase 0 — upstream contract and layout freeze

#### Task 0.1 — freeze the M7A consumer contract

- Freeze exact `robot_pose` v1 schema including profile_id + profile_revision + profile_content_sha256, frame, source ages, lifecycle states, provenance and nullability.
- Add explicit Pi localization lifecycle states to the UI model: `POSE NOT INITIALIZED`, `AUTO LOCALIZING`, `LOCALIZATION AMBIGUOUS`, `RELOCALIZATION REQUIRED`, `LOCALIZED`, `DEGRADED`, `UNAVAILABLE`, `INVALID`.
- Freeze status/pose freshness policy separately from M1 transport stale policy.

#### Task 0.2 — approve Field Map layout

- Inspect current M5 logical canvas 1280×720 and all active panels.
- Replace old RADAR area with one Field Map layout, not two simultaneous radar/map panes.
- Write exact integer rectangles, z-order, visibility, fit-all/zoom control positions in `docs/reports/m7b/layout-decision.md`.
- Verify 1024×576 and 1600×900 through existing M5 letterbox transform.

**Acceptance:** schema/profile/layout dependencies are identified. Do not hardcode missing fields or rectangles.

### Phase 1 — typed read-only status consumer

#### Task 1.1 — extend M1 status parser

Planned files:
- `src/laptop/status_panel_client.hpp/.cpp`
- `tests/laptop/status_panel_client_test.cpp`
- `src/CMakeLists.txt`

Add a typed optional `ParsedStatus::robot_pose` matching the shared M7A DTO. It must parse overall state plus `localization.phase` and nullable `localization.reason_code`; use the exact seven phase values in M7A v1. Keep parser envelope validity separate from nested pose parse status. Missing, invalid and unsupported schema are distinguishable; null is not confused with numeric zero. Reject wrong profile_id/revision/content hash, frame or schema. Missing profile revision/hash must not be accepted as an exact match. Preserve all M1/M4 root status fields and existing M5 PI/PC separation.

**CMake dependency:** M7A Task 1.2 creates the header-only `camera_robot_pose_types` INTERFACE target. Link `camera_laptop_status` PUBLIC to this target and expose its include directories. Do not create a duplicate M7B pose DTO or a separate `camera_robot_pose_types` target. The compiled estimator library `camera_robot_pose` is not a parser dependency.

**Tests:** missing member, valid v1, malformed object, null vs zero, NaN/Inf, invalid overall state, invalid localization phase/reason, unsupported version, stale/future age, wrong profile hash, wrong frame, sequence restart, all seven localization phases and all UI labels, current camera/IMU source health. No current W0–W3 parser cases are required.

### Phase 2 — Field Map model, geometry, layout and renderer

#### Task 2.1 — pure Field Map view model

Planned files:
- `src/laptop/field_map_model.hpp/.cpp`
- `tests/laptop/field_map_model_test.cpp`

The model consumes only validated Pi pose + exact matching field profile_id/revision/content hash. A standard-field preview is labeled PREVIEW and cannot display a robot pose or safety claim. It derives display state and deterministic geometry only; it does not estimate/fuse robot pose.

Display: robot marker, heading, G1/G2/G3, object distances when valid, pose/source freshness, uncertainty, localization lifecycle, nearest boundary and boundary-risk state. Historical `LAST KNOWN` may be dashed only for the current UI session and matching profile; never use it for present distances, clearance, `SAFE` or re-initialization.

#### Task 2.2 — boundary geometry labels

Keep distinct:
- `center_to_boundary_distance`: distance from approved robot reference point to playable boundary;
- `robot_edge_clearance`: body-edge gap only when robot footprint and robot-frame origin are validated;
- conservative clearance after uncertainty/safety margin.

If footprint, profile, pose or uncertainty is missing, show `SAFETY UNKNOWN`; never imply the body is clear. M7B display is not the movement interlock; that belongs in M7C.

#### Task 2.3 — layout and renderer

Planned files:
- `src/laptop/field_map_layout.hpp/.cpp`
- `src/laptop/field_map_view.hpp/.cpp`
- corresponding model/layout/renderer tests under `tests/laptop/`.

Implement fit-all, zoom/pan, one-action return to fit-all, heading convention, goal mapping and non-overlapping labels. The entire playable boundary must always be recoverable in the view. Renderer transforms must not alter world coordinates/profile.

#### Task 2.4 — retire old RADAR UI and integrate FIELD MAP

- Audit `AppState`, `opencv_app`, `radar_panel`, draw/toggle call sites, help text and all tests.
- Replace the old user-facing RADAR toggle/render path with one FIELD MAP entry.
- Retain `radar_gates`/legacy status production only if a separate consumer still depends on it. Do not break M1–M5 status contract by deleting keys before consumer audit.
- Remove the OpenCV `camera_ui` RADAR window/toggle/render path and its OpenCV-only UI state. Keep shared legacy `RadarGate` measurements and the pure `radar_gate_visible` backend helper while the separate SDL2/ImGui `camera_laptop_ui` consumes them.
- Keep the `radar_panel` CTest target because it verifies that backend gating helper; it is not the retired OpenCV RADAR window test.

**Acceptance:** one FIELD MAP entry/window in OpenCV `camera_ui`, no duplicate RADAR panel in that app; legacy backend and the separate SDL2/ImGui app remain unchanged until their own migration is approved.

### Phase 3 — Pi-authoritative pre-match setup API

#### Task 3.1 — define versioned setup-control protocol

Separate API from video/status publish and from motor control. Request envelope must include protocol version, request ID, command type, expected configuration revision, profile/calibration identity and payload. Response must contain `ACK` or `REJECT`, committed revision/hash or machine-readable reason, and Pi lifecycle state.

Implemented as a shared host-only DTO/parser/validator in `src/common/setup_control_protocol.*`; wire contract is in `docs/reports/m7b/setup-control-protocol-v1.md`. Current pure tests cover valid/invalid envelopes, unsupported version, unknown commands, exact profile hash, command payload shape, point-vs-pose semantics, allowed rate values and ACK/REJECT schema. Stale revision comparison, duplicate-request idempotency, timeout, and fake-endpoint behavior remain service/client integration tests; they are not claimed as implemented by the DTO validator.

Allowed pre-match operations:
- read configuration/status;
- validate proposed field/camera/estimator settings;
- commit configuration atomically;
- set initial point X/Y preserving heading;
- set full X/Y/Heading pose for setup only;
- request pose publication rate (10/20/30/50 Hz).

No movement commands. Pi accepts writes only in `SETUP`; it rejects all mutations/manual pose changes from `MATCH_ARMED` onward. Match lock is owned locally by Pi, not by whether Windows remains connected.

#### Task 3.2 — implement Pi configuration persistence

The final runtime path/process owner is a blocker until actual `robot_core` source/deployment topology is supplied. Implement the API only in the selected single Pi owner after that audit. Use temp-write/validate/commit or equivalent atomic persistence; retain previous valid config on failure. Add host-side transaction tests against a fake config store for interrupted writes, rollback, hash/revision stability and match-lock rejection; live runtime binding remains blocked by the process-owner audit. Never write current physical pose as boot-time pose. Never overwrite unrelated user calibration files without explicit migration and backup.

#### Task 3.3 — Windows setup client and UI

Add request/ACK/reject model and visible state `PENDING`, `SAVED (revision/hash)`, `REJECTED (reason)`, `CONNECTION LOST`. The UI never claims success before Pi ACK. Duplicate request IDs are idempotent; stale revision rejects; incomplete request timeout is not assumed applied.

### Phase 4 — read-only fixture runtime and verification

#### Task 4.1 — fixture-only `camera_ui` runtime

- Replays recorded/synthetic status/profile only.
- No network, Pi, camera device, I²C/GPIO, serial, config writes or hardware side effects.
- Test all lifecycle states, random start examples, re-localization required, ambiguous solution, camera-loss XY unavailable, profile mismatch and last-known ghost rules.
- Label evidence `WINDOWS UI FIXTURE RUNTIME`; it is not live Pi setup acceptance.

#### Task 4.2 — live pre-match setup test (blocked until M6/software/runtime gates and separate permission)

- Connect Windows, read exact Pi profile revision/hash.
- Submit valid and invalid config; verify atomic ACK/reject.
- Submit manual pose/rate only while Pi is in SETUP.
- Transition to `MATCH_ARMED`; verify mutations are rejected before match start. Verify they remain rejected in `MATCH_ACTIVE`.
- Disconnect Windows completely; verify Pi continues startup/relocalization/autonomy without UI.
- Reboot/unknown relocation; verify old physical pose is not restored.

### Phase 5 — final regression and evidence

Run Windows build/CTest as per available project presets after M6 prerequisites. Baseline tests currently named `status_panel_client`, `opencv_app`, `layout_smoke` and `radar_panel` are verified against the supplied `src/CMakeLists.txt`; retain `radar_panel` as a pure legacy backend regression for the untouched SDL2/ImGui consumer. The `radar_panel` CTest remains because it covers the pure legacy gate visibility helper used by the untouched SDL2/ImGui app; it does not mean the retired OpenCV RADAR window remains. Add the new `field_map_model`, `field_map_layout` and (when OpenCV is installed) `field_map_view` test targets. The post-migration targeted command is `ctest --output-on-failure -R '^(status_panel_client|opencv_app|layout_smoke|radar_panel|cam_settings_panel|help_ru|gate_status|field_map_model|field_map_layout|field_map_view|setup_control_protocol)$'`; adjust only if the approved CMake registration names differ, and record the actual discovered test list before running. Verify three reference window sizes, legacy status consumers, all lifecycle labels, no stale-zero fallback, no old RADAR UI and no config side effects in fixture mode. Archive exact commit/source hash, executable identity, test logs and screenshots.

## 5. Acceptance criteria

- Windows is demonstrably pre-match-only; Pi autonomy has no Windows dependency.
- Pi confirms every persisted setting through revision/hash ACK; no optimistic saved indicator.
- Current physical pose is not persisted as next boot pose.
- Manual point/full pose works only in SETUP; MATCH_ARMED and MATCH_ACTIVE reject it.
- The new Field Map replaces the old RADAR UI; no duplicate mode.
- Fit-all/zoom, heading, target distances, uncertainty, boundary display and `SAFETY UNKNOWN` semantics pass tests.
- Field Map never calculates a new robot pose and never treats last-known as current.
- No drive/motor command path exists in Setup Console.

## 6. Dependencies and blockers

- User-approved M7A v1 DTO includes `localization.phase`/`reason_code`, shared `camera_robot_pose_types`, field profile and localization lifecycle. M7A Task 1.2 has been implemented in the current source checkpoint; M7B consumes that shared contract and adds exact profile revision/content hash matching.
- Exact Pi setup-control API and runtime owner are open; source archive contains `camera_service` but not current `robot_core`.
- Camera global localization pipeline/ray-LUT/extrinsics are unverified.
- Layout rectangles must be authored/approved against M5 source; do not invent exact UI coordinates.
- M6 Native report in supplied archive says `SOFTWARE READINESS: BLOCKED`. Windows UCRT64 build/CTest and independent review are not demonstrated.

## 7. Implementation progress — 2026-12-03

Implemented in the current M7B source checkpoint:

- Typed nested `robot_pose` v1 parser with Missing/Valid/Invalid/UnsupportedSchema states; overall M1 status validity remains independent.
- Exact profile identity fields (`profile_id`, `profile_revision`, `profile_content_sha256`) added to the shared M7A status DTO/serializer for M7B consumer matching.
- Pure Field Map model, signed center-to-boundary distance, object freshness and conservative `SAFETY UNKNOWN` semantics.
- Fit-all / world↔screen / anchor zoom / pan layout primitives and host tests.
- OpenCV `camera_ui` source integration replacing its RADAR window/button with FIELD MAP; read-only local profile load and preview fallback; renderer source and interaction handlers.
- Shared setup-control protocol request/ACK/REJECT DTO, validator, JSON parser/serializer and host tests. Commands are read/validate/commit config, set initial point, set initial pose and pose-rate request only; no drive/motor command exists.

Host verification: C++20 GNU 14.2, CMake host build with `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF`, `CAMERA_CPP_PI_NATIVE_TUNING=OFF`, `CAMERA_CPP_WERROR=ON`; build passed and CTest 46 passed / 1 skipped (laptop dependency gate). ASan+UBSan targeted host tests passed 5/5. OpenCV and libzmq are unavailable, so the OpenCV renderer, `camera_ui` integration, app tests and screenshot/resize verification are not compiled or run in this environment. Pi Setup API, Windows ACK/commit client, and live runtime remain unimplemented.

## 8. Authorization boundary

The user approved the M7 plans and explicitly authorized native implementation. Software-only host changes to the approved M7B source/tests/CMake are authorized. This approval does not authorize live network/Pi access, camera device access, I²C/GPIO, serial/UART, firmware, Mega, motors, or robot motion; those remain separately gated and require the runtime audit plus a safe runbook.
