> **Historical status:** superseded by the reviewed 2026-12-01 final documents. Retained for traceability; do not use as the implementation baseline.

# M7A — Robot Pose Implementation Plan

> **SUPERSEDED — 2026-12-01.** This historical plan is retained for traceability and is not an execution source. Use `2026-12-01-m7a-robot-pose-final-plan.md` and the cross-slice `2026-12-01-m7-master-implementation-plan.md` instead.

> **Status:** PLAN DRAFT — создан по прямому запросу пользователя 2026-11-30; ожидает отдельного review/approval.
>
> **Required workflow:** follow `SKILLS/project/writing-plans/SKILL.md` and `SKILLS/project/planning-and-task-breakdown/SKILL.md` from the handoff bundle. Keep this plan self-contained; do not create or overwrite a global `tasks/todo.md`.

## Goal

Добавить headless C++20 подсистему оценки planar pose робота на Pi, которая выдаёт аддитивный `robot_pose` status contract v1 и явно сообщает quality/degradation/uncertainty. Реализация должна быть детерминированно тестируемой без Pi, камеры и сенсорного оборудования; аппаратные адаптеры и field acceptance остаются отдельными заблокированными задачами.

M7A не является motion control и не отправляет команды роботу.

## Architecture

**Предлагаемая, но пока не утверждённая архитектура:** отдельный headless core (candidate target `camera_robot_pose`) с чистыми типами и алгоритмами; один выбранный Pi runtime adapter получает encoder/IMU/camera observations и передаёт их в core; один владелец публикации добавляет top-level `robot_pose` в существующий status JSON. Gate 0A фиксирует программные семантики (frame, profile/schema, filter и uncertainty) до pure-core implementation; Gate 0B фиксирует runtime owner, фактическую Pi-owned I²C wiring/acquisition topology и concrete sensor readers до hardware/runtime integration. I²C master selection уже закрыт пользователем: Pi читает устройства непосредственно; Nano/USB `T_ENC` не используется для этих I²C samples.

Порядок потоков:

1. Source adapters produce timestamped, sequenced, validity-tagged observations.
2. Input validation and time alignment reject duplicate, late, future, non-finite and out-of-order samples.
3. Encoder/IMU/camera observations are normalized to the approved robot/field frames.
4. Selected fusion estimator updates pose and uncertainty; source health drives explicit `valid/degraded/unavailable/invalid` state.
5. Serializer publishes the additive M7A contract without changing M1/M4 legacy fields.
6. Replay fixtures exercise the same core and serializer without touching physical devices.

## Tech Stack

- C++20; existing CMake project and CTest conventions.
- Existing `camera_common`, `camera_pi_logic`, `StatusBuilder`, `camera_service` and JSON contract as integration points to inspect, not to assume as final owner.
- Pure deterministic tests under `tests/robot_pose/` and `tests/common/`.
- Candidate files under `src/robot_pose/`; `pose_types.hpp` is header-only and gets a small `INTERFACE` target; the compiled `camera_robot_pose` `STATIC` library is created with the first `.cpp` implementation in Task 4. Concrete drivers only after wiring and bus ownership are verified.
- Windows host tests and `windows-debug` / `windows-release` presets where dependencies permit; Pi build uses `pi-release` only when hardware/toolchain and explicit authorization are available.

## Spec

`docs/superpowers/specs/2026-11-30-m7a-robot-pose.md` — **DRAFT, corrected 2026-11-30**. The spec is not marked approved by this plan. See its blocking decisions §14.1 and the M6 dependency §14.2.

## Global Constraints

- The user has confirmed direct Pi I²C acquisition: Pi is the sole I²C master/controller for the M7A I²C sensor path; no Nano/USB `T_ENC` relay is used for ADS7828, PCF8574 or MPU6050 samples. Do not infer the physical wiring from the ledger alone. Older notes say GPIO ticks; later notes describe analog SIN/COS via ADS7828 `0x48` and INDEX via PCF8574 `0x20`. The actual schematic, BOM, channel map, voltage levels/level shifter and pulse-capture path must be confirmed before a concrete reader is designed.
- A PCF8574 polled level is not automatically an edge-latched INDEX event. If pulse capture is not proven, report the edge as unavailable; never fabricate it.
- Never assume simultaneous ADC samples if acquisition is multiplexed/sequential. Record per-channel timestamps or a measured scan offset.
- Do not use legacy `distance.cpp` `dist_cm` as metric pose ground truth; do not infer geometry from `field_map.json` v1, unknown `boundary`, or `FieldMap` constructor parameters (the current constructor ignores them).
- Official 2026 reference dimensions (158×219 cm field, 60×10×7.4 cm goal, 20 mm lines) are reference data only. Local organizers may adapt them; do not auto-activate them as the installed field profile.
- Pi and Windows must use the same validated immutable field geometry profile identity. A mismatch disables metric pose/map use; no fallback scale.
- Preserve the existing M1/M4 status contract. Add only a top-level `robot_pose` member; do not rename/change legacy `fps`, `src`, `frame_wh`, `gates`, `performance` or M5 PI/PC semantics.
- Missing/stale/invalid inputs remain null/unavailable, never zero or last-known-as-current. No `PC LOCAL` pose fallback.
- Keep hardware I/O out of unit tests. Do not touch I²C/GPIO, V4L2/live camera, USB/serial, `/dev/serial0`, Pi deployment, motors or robot motion without a separate explicit permission and hardware runbook.
- Do not overwrite `field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini`, calibration files or other user runtime data.
- M6 Native Software Readiness supplement (30.11.2026) says `SOFTWARE READINESS: BLOCKED`; it does not prove Windows MSYS2 UCRT64 build/CTest or independent M6 review. Historical M4/M5 `42/42` is not current M6 evidence. Host-only deterministic M7A work may be prepared separately; camera-backed correction, Pi runtime and hardware acceptance require applicable M6 gates or an explicit user-approved exception.
- No motion/drive control, no UART ownership changes, no firmware changes.

## Review Focus

1. **Hardware ledger treated as verified wiring.** Gate 0B requires the real schematic, Pi-direct I²C electrical path, ADC/INDEX acquisition and proof that one Pi runtime owns polling. The Pi-vs-Nano master choice is already decided in favour of Pi.
2. **Lost INDEX pulses.** A polled input level is not a guaranteed edge event; tests and hardware evidence must distinguish `edge_latched` from `polled_level`.
3. **Wheel model guessed.** Kinematic matrix, signs, wheel placement and scale must come from an approved robot geometry profile, not assumptions.
4. **Yaw treated as absolute.** MPU6050 has no magnetometer and drifts; camera corrections, DR uncertainty growth and heading wrap must be tested.
5. **False camera metric.** Legacy `dist_cm`, uncalibrated fisheye pixels and unverified transforms cannot correct field pose; profile mismatch/outliers must fail safe.

## Decision Gates 0A and 0B — separate software decisions from hardware facts

The project currently has no Pi/robot/sensor hardware available. Do not make all host-only core work wait for physical access, but do not use synthetic assumptions as hardware facts.

### Gate 0A — software contract decisions (required before implementing the pure core)

- [ ] **Core boundary:** approve the headless estimator library boundary and its typed input/output API. This does not select the runtime process that owns physical I/O.
- [ ] **Field frame/profile contract:** approve origin, axes, handedness, heading convention, G1/G2 identity semantics, profile schema/version, profile identity and the Pi↔Windows profile consistency rule. Actual field dimensions remain a profile input, not a global constant.
- [ ] **M7A wire contract:** approve v1 field names, enum/null semantics, sequence/age rules and uncertainty definitions.
- [ ] **Fusion design:** select one production filter (EKF or complementary) using a written comparison of complexity, observability and fault behavior; approve state vector, parameterization and outlier handling. Do not implement two competing production paths.
- [ ] **Software thresholds:** define parameter names and semantics for freshness, source loss, uncertainty and correction rejection. Values that require measured device rates remain unset/profile-supplied until measurement.
- [ ] **Camera observation API:** approve an input contract with frame/calibration/profile IDs and uncertainty. This does not claim that ray-LUT or field-line detector exists.

### Gate 0B — physical/hardware facts (required before concrete acquisition and hardware acceptance)

- [ ] **Runtime owner:** choose `camera_service`, `robot_core` (only after its source/interface is supplied), or another explicitly named runtime. Exactly one process owns physical readers, scheduling and status publication.
- [ ] **Encoder acquisition topology:** confirm GPIO quadrature versus analog SIN/COS + INDEX; supply actual circuit/wiring diagram, BOM and W0–W3 mapping.
- [x] **I²C master decision:** user confirmed direct Pi I²C acquisition on 30.11.2026. Pi is the I²C master/controller for the M7A sensor path; Nano does not poll/relay ADS7828, PCF8574 or MPU6050 samples through USB `T_ENC`.
- [ ] **Pi I²C physical topology:** inspect the actual schematic/BOM and hardware; verify level-shifter direction/voltage, addresses, bus speed, ADS7828 channel map and sequential scan timing, PCF8574 pull-ups/polarity/INDEX capture, MPU6050 wiring/configuration and a single runtime polling owner. The decision is closed; physical verification remains open.
- [ ] **INDEX capture:** confirm latch/interrupt/pulse width and required poll rate. If not demonstrable, define INDEX as diagnostic-only/unavailable for odometry.
- [ ] **Wheel geometry:** approve positions, rolling directions, wheel radius/scale, signs and robot geometry profile from CAD/measurement.
- [ ] **IMU installation:** confirm physical mounting axes, DMP configuration, sample rate and calibration procedure.
- [ ] **Camera calibration:** verify source frame/transforms, calibrated ray-LUT, camera-to-robot extrinsics and field-boundary/gate observation provider.
- [ ] **Measured acceptance thresholds:** approve numerical position/heading error, drift, source age and correction latency after the relevant hardware measurements and before hardware acceptance.

**Recommendation, not a decision:** keep the estimator core as a separate headless library; defer the concrete runtime adapter until the source repository and physical wiring are available. The direct Pi I²C master decision is confirmed; do not treat it as proof that the bus wiring, signal levels, polling schedule or INDEX capture are hardware-verified. Filter selection remains an independent software decision.

## File Structure (planned; paths are subject to Decision Gate 0)

| Path | Action | Responsibility |
|---|---|---|
| `src/common/field_geometry_profile.hpp/.cpp` | create | Immutable, versioned field geometry model/parser/validator shared by Pi and Windows |
| `tests/common/field_geometry_profile_test.cpp` | create | Profile schema, dimensions, G1/G2 mapping, frame and profile identity validation |
| `src/robot_pose/pose_types.hpp` | create | Timestamped typed sensor observations, pose/state/uncertainty types |
| `src/robot_pose/encoder_signal.hpp/.cpp` | create | Pure SIN/COS calibration and phase normalization, no bus I/O |
| `src/robot_pose/wheel_kinematics.hpp/.cpp` | create | Approved robot geometry → planar twist/odometry |
| `src/robot_pose/imu_heading.hpp/.cpp` | create | MPU heading normalization, sign/offset/wrap/validity |
| `src/robot_pose/sample_synchronizer.hpp/.cpp` | create | Monotonic time alignment, age and sequence checks |
| `src/robot_pose/camera_observation.hpp/.cpp` | create | Typed calibrated landmark/field-line observations and profile identity |
| `src/robot_pose/pose_estimator.hpp/.cpp` | create | The one approved fusion filter and uncertainty propagation |
| `src/robot_pose/pose_health.hpp/.cpp` | create | Degradation, loss, reinitialization and recovery state machine |
| `src/pi_camera/status_builder.hpp/.cpp` | inspect; modify only after Gate 0B | Existing publisher integration, only if `camera_service` is selected as owner |
| `tests/robot_pose/*_test.cpp` | create | Pure deterministic unit tests |
| `tests/robot_pose/robot_pose_status_test.cpp` | create | Additive contract and null/missing/invalid serialization tests |
| `tests/integration/robot_pose_replay_test.cpp` | create | Recorded/fixture replay; never hardware acceptance |
| `src/pi_camera/robot_pose_adapter.*` or selected owner adapter | create only after Gate 0B | Hardware/runtime integration; exact path depends on owner decision |
| `src/CMakeLists.txt` | modify | Add targets/tests after interfaces are approved |
| `docs/reports/m7a/` | create | Decision record, software evidence, replay reports, hardware evidence when available |

## Phase 1 — Decisions and shared data contracts

### Task 1: Close the software decision register and record hardware blockers

**Files:**
- Modify only after user approval: `docs/superpowers/specs/2026-11-30-m7a-robot-pose.md`
- Create: `docs/reports/m7a/decision-register.md`

**Steps:**
1. Record every Gate 0A item as `APPROVED`, `OPEN` or `BLOCKED`; include exact chosen schema/frame/filter/uncertainty semantics and reviewer/date.
2. Record Gate 0B hardware items separately, with evidence still required (schematic/BOM, runtime source, wheel CAD/measurements, IMU mount, sample/INDEX timing).
3. Do not convert an unverified ledger statement into a hardware fact. Mark physical wiring and measurements `BLOCKED — HARDWARE UNAVAILABLE` until evidence is supplied.
4. Record non-goals and hardware permissions separately.

**Verification:** independent review of the decision register against M7A §§3–14 and the supplied repository. No build is applicable.

**Acceptance:** Gate 0A software decisions are closed before dependent pure-core implementation; Gate 0B is transparently recorded as open/blocking hardware integration, not falsely marked complete.

**Dependencies:** user decisions for Gate 0A. Hardware documentation is required only to close Gate 0B. The register itself can be created without equipment.

### Task 2: Add immutable field geometry profile model

**Files:**
- Create: `src/common/field_geometry_profile.hpp`
- Create: `src/common/field_geometry_profile.cpp`
- Create: `tests/common/field_geometry_profile_test.cpp`
- Modify: `src/CMakeLists.txt` — add `common/field_geometry_profile.cpp` to the existing `camera_common` STATIC target and link `kCameraCppFieldGeometryProfileTest` to `camera_common`.

**Steps (TDD):**
1. Add failing tests for valid profile, missing required dimensions, non-finite/negative dimensions, duplicate/unknown frame, invalid G1/G2 mapping, missing profile id and schema-version mismatch.
2. Implement a read-only value type and validator. Keep loading/deployment policy isolated from `field_map.json`.
3. Add a stable profile identity/checksum rule and make validation errors explicit; never silently default to the 2026 reference geometry.
4. Register the library/test with CMake and CTest.

**Verification:**
`cmake --preset windows-debug`
`cmake --build --preset windows-debug --target kCameraCppFieldGeometryProfileTest`
`ctest --preset windows-debug -R '^field_geometry_profile$' --output-on-failure`

**Acceptance:** only an explicitly supplied approved profile validates; no writes to user config; same profile identity can be checked by Pi and Windows.

**Dependencies:** Gate 0A and Task 1. Can be implemented/tested without equipment once the profile contract is approved; no real field profile is created by this task.

### Task 3: Add typed timestamped pose input/output types

**Files:**
- Create: `src/robot_pose/pose_types.hpp`
- Create: `tests/robot_pose/pose_types_test.cpp`
- Modify: `src/CMakeLists.txt` — define `camera_robot_pose_types` as a CMake `INTERFACE` target with `target_include_directories(... INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})` and `target_link_libraries(... INTERFACE camera_warnings)`; link `kCameraCppRobotPoseTypesTest` to it.

**Steps (TDD):**
1. Test the source states, pose states/modes, object-state enum, optional values, monotonic timestamp type, sequence and null-vs-zero semantics.
2. Define immutable input records for W0–W3, IMU heading and camera observations; define output pose, uncertainty and object state types, including `RobotPoseStatus` used by the serializer/parser contract.
3. Add explicit per-wheel sample health and `index_capture_mode`; do not represent a polled level as a latched event.
4. Keep this slice header-only: `camera_robot_pose_types` is `INTERFACE`, not a STATIC library with no compiled sources. The compiled `camera_robot_pose` STATIC core target is created in Task 4 when `encoder_signal.cpp` is first added; subsequent pure `.cpp` modules join that target. Keep sensor I/O and OpenCV out of both targets.

**Verification:** build `kCameraCppRobotPoseTypesTest`; run `ctest --preset windows-debug -R '^robot_pose_types$' --output-on-failure`.

**Acceptance:** types encode absent/invalid/stale distinctly; header-only target is valid CMake `INTERFACE`; the compiled `camera_robot_pose` core target is created only when it has a source file and has no sensor I/O or OpenCV dependency.

**Dependencies:** Gate 0A; field/profile identifiers from Task 2. Host-only; no physical sensor required.

## Phase 2 — Pure sensor normalization and odometry

### Task 4: Implement encoder SIN/COS normalization

**Files:**
- Create: `src/robot_pose/encoder_signal.hpp`
- Create: `src/robot_pose/encoder_signal.cpp`
- Create: `tests/robot_pose/encoder_signal_test.cpp`
- Modify: `src/CMakeLists.txt` — create `camera_robot_pose` as a STATIC library with `robot_pose/encoder_signal.cpp`, `target_include_directories(... PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})`, and public links to `camera_warnings` and `camera_robot_pose_types`; create `kCameraCppRobotPoseEncoderSignalTest` and link it to this target. Tasks 5–11 add their `.cpp` files to this same target.

**Steps (TDD):**
1. Add vectors for quadrants, offsets, gain mismatch, phase wrap, low amplitude, saturation, NaN/Inf and reversed polarity.
2. Implement pure calibration/normalization using the approved per-wheel calibration structure.
3. Keep acquisition topology outside this module; do not add ADS7828/PCF8574/GPIO drivers here.
4. Ensure uncalibrated/invalid amplitude yields an explicit invalid sample, not angle zero.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_encoder_signal$' --output-on-failure`.

**Acceptance:** deterministic phase output and explicit invalid/drop state across the test vectors.

**Dependencies:** Gate 0A and Tasks 1–3. Pure normalization can be unit-tested with synthetic vectors; real offsets/gains and signal topology remain `UNVERIFIED` until Gate 0B.

### Task 5: Implement wheel kinematics from the approved robot profile

**Files:**
- Create: `src/robot_pose/wheel_kinematics.hpp`
- Create: `src/robot_pose/wheel_kinematics.cpp`
- Create: `tests/robot_pose/wheel_kinematics_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Add tests for straight, lateral, rotation, combined motion, reversed wheel sign and one-wheel dropout using the approved geometry oracle.
2. Implement one documented kinematic matrix and units; validate profile version and wheel mapping at construction.
3. Reject unknown geometry, incomplete samples and impossible deltas; propagate source health.
4. Do not guess radii, wheel positions or gear ratio from the number of encoder heads.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_wheel_kinematics$' --output-on-failure`.

**Acceptance:** all expected motions agree with approved reference vectors within approved tolerance; incomplete profile is rejected.

**Dependencies:** Gate 0A plus approved kinematic model; physical wheel geometry values are Gate 0B inputs. Generic solver tests may use clearly labeled synthetic profiles, but the real robot mapping/calibration remains `BLOCKED` until Gate 0B.

### Task 6: Normalize MPU6050 DMP heading samples

**Files:**
- Create: `src/robot_pose/imu_heading.hpp`
- Create: `src/robot_pose/imu_heading.cpp`
- Create: `tests/robot_pose/imu_heading_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Add tests for 359°→0° wrap, sign/axis, approved mounting offset, stale/missing, reset, overflow and non-finite values.
2. Implement pure heading normalization over typed samples; keep the I²C/DMP reader outside the core.
3. Encode that yaw without magnetometer is drift-prone and is not an absolute field reference.
4. Do not invent DMP rate, startup calibration duration or physical mounting orientation.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_imu_heading$' --output-on-failure`.

**Acceptance:** wrap-safe normalized heading and explicit invalid/stale state; hardware mounting remains unverified.

**Dependencies:** Gate 0A for coordinate semantics; physical mounting/sign validation remains Gate 0B. Pure wrap/validity logic can be tested without an IMU.

### Task 7: Add monotonic sample synchronization and source health

**Files:**
- Create: `src/robot_pose/sample_synchronizer.hpp`
- Create: `src/robot_pose/sample_synchronizer.cpp`
- Create: `tests/robot_pose/sample_synchronizer_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Test duplicate, out-of-order, future, late, sequence gap, long gap and cross-source skew samples.
2. Implement bounded-age and ordering validation with thresholds supplied by an approved runtime profile; do not embed guessed rates.
3. Preserve per-wheel ages and distinguish aggregate encoder source state from W0–W3 channel state.
4. Never compare Pi monotonic timestamps directly to Windows clock.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_sample_synchronizer$' --output-on-failure`.

**Acceptance:** all invalid-order/age cases rejected with reason codes; no synthetic timestamps.

**Dependencies:** Gate 0A; use explicit parameter inputs rather than guessed production rates. Real rate/latency values remain Gate 0B measurements.

## Phase 3 — Camera observations, fusion and status publication

### Task 8: Define and validate calibrated camera observation input

**Files:**
- Create: `src/robot_pose/camera_observation.hpp`
- Create: `src/robot_pose/camera_observation.cpp`
- Create: `tests/robot_pose/camera_observation_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Add tests for observation timestamp/frame/profile/calibration identity, G1/G2 ambiguity, field-edge observations, invalid projection and missing G3.
2. Implement typed input validation only; require explicit source frame, approved field profile, calibration id and uncertainty.
3. Reject legacy pixel-radius `dist_cm`, raw pixel angles and frame transforms without verified calibration.
4. Keep ray-LUT/field-line detector implementation as an explicit upstream dependency unless its design/plan is separately approved; do not claim camera corrections from synthetic inputs.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_camera_observation$' --output-on-failure`.

**Acceptance:** only calibrated, profile-matched metric observations can enter fusion; all other observations are rejected with reason codes.

**Dependencies:** Gate 0A and Tasks 1–3. Contract validation can be host-tested with synthetic metric observations; real camera readiness, ray-LUT and transforms remain blocked by Gate 0B and applicable M6/hardware gates.

### Task 9: Implement the single approved pose fusion estimator

**Files:**
- Create: `src/robot_pose/pose_estimator.hpp`
- Create: `src/robot_pose/pose_estimator.cpp`
- Create: `tests/robot_pose/pose_estimator_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Before coding, compare the selected EKF or complementary-filter design against the M7A state/noise/measurement requirements and record the choice; do not build two production filters.
2. Add deterministic tests for encoder-only DR, IMU heading, accepted camera correction, rejected outlier, ambiguous gate, yaw wrap and covariance/uncertainty behavior.
3. Implement predict/update and explicit correction rejection reasons using approved noise/threshold inputs.
4. Ensure absolute camera correction reduces uncertainty only when valid; DR without absolute correction increases uncertainty over time.
5. Do not use fake quality/uncertainty constants to make the filter appear healthy.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_estimator$' --output-on-failure`.

**Acceptance:** approved filter passes deterministic vectors; no teleport on outlier; uncertainty is finite and traceable or null.

**Dependencies:** Gate 0A and Tasks 1–8; the selected filter must be approved before implementation. Synthetic trajectory tests are host-only and cannot tune or prove real sensor noise.

### Task 10: Implement pose availability, degradation and recovery state machine

**Files:**
- Create: `src/robot_pose/pose_health.hpp`
- Create: `src/robot_pose/pose_health.cpp`
- Create: `tests/robot_pose/pose_health_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Test startup, no sources, encoders only, IMU loss, camera loss, all sources stale, invalid profile, estimator reset and source recovery.
2. Implement `valid/degraded/unavailable/invalid` and `fused/dr/camera_corrected` according to M7A spec.
3. Gate state transitions by approved source-age and uncertainty thresholds.
4. Verify that recovery requires valid samples; old values do not instantly become current.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_health$' --output-on-failure`.

**Acceptance:** every transition has a deterministic test; missing values never become zero or stale-current pose.

**Dependencies:** Gate 0A and Tasks 2, 7 and 9.

### Task 11: Add a pure `robot_pose` v1 status serializer

**Files:**
- Create: `src/robot_pose/robot_pose_status.hpp`
- Create: `src/robot_pose/robot_pose_status.cpp`
- Create: `tests/robot_pose/robot_pose_status_test.cpp`
- Modify: `src/CMakeLists.txt`

The runtime owner and status publisher integration are not selected yet. Keep the v1 serializer pure and detached from `StatusBuilder` until Gate 0B selects the publication owner.

**Steps (TDD):**
1. Add failing tests for valid, degraded, unavailable, invalid, null-vs-zero, per-wheel source health, object ages, every object-state enum value (`configured`, `measured`, `estimated`, `unavailable`, `invalid`), G1/G2/G3 applicability, illegal combinations, unknown object-state token, unknown version and profile mismatch.
2. Add one top-level `robot_pose` member only; preserve all current root and M1/M4 fields byte/semantic-compatible where existing tests require.
3. Serialize the exact M7A v1 wire enum (lowercase); UI labels are not part of this producer contract.
4. Keep `distance_cm` Pi-computed and null if either pose or object coordinate is unavailable.
5. Verify serialization can be embedded as one top-level `robot_pose` object without changing existing status keys. Do not edit `StatusBuilder` until runtime ownership is selected.

**Verification:** build the M7A status serializer test and run `ctest --preset windows-debug -R '^robot_pose_status$' --output-on-failure`.

**Acceptance:** serializer produces the exact M7A v1 JSON fragment; all absent values remain null/unavailable; integration with the existing M1/M4 status publisher is deferred.

**Dependencies:** Gate 0A and Tasks 2, 9 and 10; status contract frozen. Publisher/process integration remains Gate 0B.

### Task 12: Add headless replay and evidence reports

**Files:**
- Create: `tests/integration/robot_pose_replay_test.cpp`
- Create: `tests/fixtures/robot_pose/README.md`
- Create: `docs/reports/m7a/software-readiness.md`
- Create: `docs/reports/m7a/replay-results.md`
- Modify: `src/CMakeLists.txt`

**Steps:**
1. Create explicitly labeled synthetic fixtures for deterministic logic coverage; do not call them hardware recordings or ground truth.
2. Add replay harness that feeds timestamped samples through the same normalizer, synchronizer, estimator and serializer.
3. Add a recorded-data manifest format for future hardware captures; keep the real-recording status `UNAVAILABLE` until genuine records and independent reference trajectory exist.
4. Record commands, environment, test counts, skipped checks and evidence links separately for host and hardware categories.

**Verification:** `ctest --preset windows-debug -R '^robot_pose_replay$' --output-on-failure`; inspect generated report/manifest.

**Acceptance:** synthetic replay deterministic; evidence explicitly distinguishes `SYNTHETIC`, `RECORDED`, `HOST`, `PI` and `HARDWARE`.

**Dependencies:** Gate 0A and Tasks 2–11. Synthetic replay is host-only and does not close hardware acceptance.

## Phase 4 — Hardware adapters and field acceptance (blocked until hardware is available)

### Task 13: Implement the selected Pi runtime adapter and sensor readers

**Files (exact paths to be frozen after Decision Gate 0 and physical inspection):**
- selected runtime adapter under `src/pi_camera/` or the explicitly approved runtime component;
- selected Pi-owned I²C/GPIO reader files for ADS7828, PCF8574 and MPU6050;
- no USB `T_ENC` reader for these I²C samples (other pre-existing Arduino↔Pi interfaces remain out of scope unless separately specified);
- selected status publisher adapter (e.g. `src/pi_camera/status_builder.*` only if `camera_service` is the approved owner);
- corresponding driver and adapter tests;
- `src/CMakeLists.txt`.

**Steps:**
1. Re-open the approved schematic/BOM and confirm signal levels, channel map, poll ownership and INDEX capture mechanism.
2. Implement Pi-owned direct I²C acquisition for the approved devices; do not add Nano polling or USB `T_ENC` relaying for ADS7828, PCF8574 or MPU6050. Keep one process/runtime as the sole polling owner.
3. Add sequence, per-channel monotonic timestamps, overflow/drop detection, reconnect and explicit `unavailable` states.
4. Integrate exactly one process owner and one status publisher.
5. Use the approved Pi preset and run only after separate permission for Pi, I²C/GPIO, camera and USB/serial operations.

**Verification:** unit tests first; then `cmake --preset pi-release`, build selected production target, and a separately authorized sensor smoke. No command is run by this planning phase.

**Acceptance:** physical mapping and sample loss verified against the actual board; no unapproved serial/UART or user-config writes.

**Dependencies:** Tasks 1–12, hardware, M6 applicable gates and explicit user permission. **BLOCKED — equipment is currently unavailable.**

### Task 14: Complete M7A hardware calibration and acceptance

**Files:**
- Create: `docs/reports/m7a/hardware/` runbook and per-source evidence;
- Create: `docs/reports/m7a/hardware/acceptance-summary.md`.

**Steps:**
1. Verify W0–W3 channel/phase/sign and actual INDEX capture on the physical robot fixture.
2. Calibrate/verify wheel geometry and IMU mounting/heading sign; document repeatability and drift.
3. Verify camera intrinsics, ray-LUT, transforms, extrinsics and G1/G2/field-line correction against independent field references.
4. Run controlled movement/reference-trajectory cases: straight, lateral, rotation, combined, slip, dropout, camera loss/recovery, startup/restart.
5. Compare x/y/heading error and drift to the thresholds approved before the run; record raw data and independent review.

**Verification:** a signed hardware report with raw evidence, profile/calibration ids and pre-approved thresholds. Host/synthetic tests cannot replace this.

**Acceptance:** all M7A hardware gates pass; otherwise remain `HARDWARE UNVERIFIED/BLOCKED` with reasons.

**Dependencies:** Task 13, physical robot, Pi/camera/sensors, independent ground truth and separate explicit run permission. **BLOCKED — equipment is currently unavailable.**

## Final acceptance gates

- [ ] Gate 0A software contract decisions closed and M7A spec approved.
- [ ] Gate 0B hardware/wiring decisions closed before any concrete sensor reader or Pi runtime integration.
- [ ] Shared field profile approved, validated and identical on Pi/Windows.
- [ ] Pure encoder/kinematic/IMU/time/camera input tests pass.
- [ ] One approved fusion filter and uncertainty model pass deterministic/replay tests.
- [ ] `robot_pose` v1 is additive; M1/M4/M5 regression suite passes.
- [ ] Host evidence clearly distinguishes synthetic from recorded measurements.
- [ ] Pi build/runtime and physical source acquisition verified under separate permission.
- [ ] Camera correction, independent trajectory error and recovery behavior pass hardware criteria.
- [ ] Independent review completed; no unresolved Critical/Important findings.

**Execution mode:** not selected for M7. The earlier Native choice was explicitly made for M6; it is not assumed to carry over. This plan is not authorization to implement or access hardware.


---

## Supersession notice — 2026-12-01

This earlier draft plan is retained for traceability only. The controlling final work breakdown is `2026-12-01-m7a-robot-pose-final-plan.md`. It supersedes this draft on autonomous Pi operation, random-start/re-entry localization, W0–W3 deferral, Windows pre-match-only use, and Field Map replacement of the old RADAR UI. Do not execute tasks from this older draft where they conflict with the final plan.
