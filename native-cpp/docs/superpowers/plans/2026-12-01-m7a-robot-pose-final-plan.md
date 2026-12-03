# M7A — Robot Pose / Autonomous Global Localization: Final Implementation Plan

> **Status:** USER APPROVED — IMPLEMENTATION IN PROGRESS (2026-12-01). Hardware/runtime actions remain separately gated; unresolved Gate A0 decisions block only the dependent localization/EKF tasks.
>
> **Supersedes:** `2026-11-30-m7a-robot-pose.md` (earlier draft plan). That file is retained for traceability only.

## 1. Goal and operating contract

Implement a C++20 headless pose/localization subsystem on Raspberry Pi. The robot may be placed at an arbitrary X/Y/Heading at cold start and may be removed from the field and returned by a referee to another unknown point/course after leaving the boundary. In both cases the Pi must determine a fresh global pose autonomously from the current camera view and the validated field profile. It must not restore a persisted/last-known pose as the current pose and must not require Windows during a match.

The selected estimator is an EKF. The current sensor scope is:

- **Primary absolute field reference:** calibrated metric camera observations of goals G1/G2, playable boundary/white lines, and other validated landmarks.
- **Auxiliary heading input:** MPU6050, subject to physical mounting/calibration verification. It can support angular continuity but is not a global field-position source.
- **Wheel odometry W0–W3:** explicitly postponed. The current plan reserves a typed interface only; it does not implement ADS7828/PCF8574 readers, SIN/COS/INDEX acquisition or wheel kinematics.

Without wheel odometry, IMU-only data cannot provide translational X/Y dead reckoning. If absolute camera localization is lost and no separately validated short-term visual prediction is available, current X/Y becomes `UNAVAILABLE`; the estimator must not publish a fictitious `DR` position.

M7A provides the typed Pi-side pose, lifecycle, uncertainty and provenance contract to downstream autonomy and M7B. It does not control motors or write to Mega/UART.

## 2. Confirmed user-level requirements

- Field origin: geometric center `(0,0)`.
- `+X`: G1 → G2 along the long axis.
- Heading: `0°` points along `+Y`; `+90°` points G1 → G2 (`+X`); `−90°` points G2 → G1 (`−X`); `±180°` points `−Y`; clockwise-positive in the selected top-down display; normalize to `[-180°, +180°)`.
- The physical side of the field designated `+Y`, and the exact physical/color mapping of G1/G2, must be frozen in the field profile before metric use.
- Reference playing area: 219 × 158 cm; goals 60 cm wide, centered on short sides. Local tournament profiles may differ and take precedence.
- EKF is the chosen fusion family. Numeric accuracy thresholds are measured in tests, not guessed now.
- Camera uses every verified metric landmark; uncalibrated pixels and legacy `dist_cm` are not metric observations.
- Primary localization and re-localization are autonomous on Pi.
- Manual X/Y correction (preserving current heading) and full X/Y/Heading set remain available only in the pre-match Setup Console. They are not in-match recovery tools.
- Output target is 30 Hz by default. Windows may request 10/20/30/50 Hz before match; Pi reports the effective accepted rate.
- The practical priority is not leaving the playable boundary. M7A supplies honest pose/uncertainty; actual movement gating is planned in M7C.

## 3. Architecture

```text
Camera metric observations ─┐
                            ├─> GlobalFieldLocalizer ─> EKF PoseEstimator
MPU6050 heading observations ┘                              │
                                                           ▼
                                                LocalizationLifecycle
                                                           │
                                                           ▼
                                             RobotPoseStatus / Pi status

Future only: WheelOdometrySource ────────────────────────┘
```

The estimator and global localizer are independent headless libraries. Camera frame acquisition, sensor I/O, status publication and the selected Pi runtime process are adapters around these libraries. The concrete runtime owner is not selected until the actual `robot_core` source and deployed service topology are supplied and audited.

## 4. Work breakdown and order

### Phase 0 — decision gate and evidence freeze

#### Task 0.1 — close the software contract decisions

Record and approve:
1. physical `+Y` side and exact G1/G2 end/color identity;
2. field profile schema/version, boundary line edge/polygon semantics and content identity;
3. camera observation frame, image transform chain, camera-to-robot extrinsics and calibration IDs;
4. camera global-localization hypothesis/result interface and ambiguity criteria;
5. EKF state vector, process/measurement models, covariance initialization/propagation and innovation gating for camera+IMU only;
6. localization lifecycle and `robot_pose` v1 status fields/reason codes;
7. requested/effective pose rate semantics;
8. setup-only manual pose command semantics and Pi-side `SETUP`/`MATCH_ARMED`/`MATCH_ACTIVE` lock; writes are accepted only in `SETUP`.

**Acceptance:** decision register contains an owner/status for every item; unresolved items remain explicit blockers rather than implicit defaults.

**Blocked by:** none. No implementation starts for a contract whose required details are still open.

### Phase 1 — shared field geometry and typed contracts

#### Task 1.1 — implement immutable field geometry profile model

Planned files:
- `src/common/field_geometry_profile.hpp/.cpp`
- `tests/common/field_geometry_profile_test.cpp`
- `src/CMakeLists.txt`

Requirements:
- schema version, `profile_id`, content hash/revision, coordinate-frame identity and explicit G1/G2 mapping;
- playable polygon/line-edge convention, goal centers/openings, center circle and configured landmarks;
- units are explicit centimeters/degrees;
- local profile takes precedence over official reference dimensions;
- profile validation rejects missing axes, duplicate IDs, non-finite/out-of-range geometry and unsupported schema;
- profile is immutable for one localization session; updates produce a new revision.

**Tests:** center origin, G1/G2 on opposite ends, signed axes, line boundary convention, invalid/partial profile, revision/hash mismatch, local dimensions differing from reference.

**Acceptance:** existing `field_map.json` v1 is not silently treated as a full metric profile; no runtime calibration files are overwritten.

#### Task 1.2 — define headless pose and observation types + header-only CMake target

Planned files:
- `src/robot_pose/pose_types.hpp`
- `src/robot_pose/camera_observation.hpp`
- `src/robot_pose/imu_observation.hpp`
- `src/robot_pose/wheel_odometry_source.hpp` (pure interface/extension seam only; optional/future; no W0–W3 per-wheel samples or hardware DTOs)
- `tests/robot_pose/pose_types_test.cpp`
- `tests/robot_pose/wheel_odometry_source_interface_test.cpp`
- `src/CMakeLists.txt`

CMake action (current/in-scope): create `camera_robot_pose_types` as a CMake `INTERFACE` library in `src/CMakeLists.txt` with public include directories `${CMAKE_CURRENT_SOURCE_DIR}/robot_pose` and `${CMAKE_CURRENT_SOURCE_DIR}`. It carries the header-only M7A DTO API and does not compile sensor/encoder code. This target exists before M7B parser integration.

Requirements:
- every observation has monotonic timestamp, sequence, source identity, profile/calibration/frame identity, validity and age;
- camera observation distinguishes image-space detection from calibrated metric field observation;
- IMU heading/angular observation cannot be mistaken for XY measurement;
- `WheelOdometrySource` is optional and absent in the current production configuration. Do not add hardware drivers or wheel kinematics now.
- missing values are optional/null, never zero-filled.

**Acceptance:** the shared header-only DTO target builds and tests; a fake optional source can compile against the future wheel interface, but current production has no wheel samples, ADS7828/PCF8574 drivers or W0–W3 dependency.

### Phase 2 — autonomous camera global localization

#### Task 2.1 — define calibrated camera metric observation input and create the compiled core target

Planned files:
- `src/robot_pose/camera_observation.hpp/.cpp`
- `tests/robot_pose/camera_observation_test.cpp`
- `src/CMakeLists.txt`

**This is the first in-scope compiled M7A `.cpp` task.** Create `camera_robot_pose` as a CMake `STATIC` library here, with `camera_observation.cpp` as its initial source. Link it `PUBLIC` to `camera_robot_pose_types`, `camera_common` and `camera_warnings`; publish `${CMAKE_CURRENT_SOURCE_DIR}/robot_pose` and `${CMAKE_CURRENT_SOURCE_DIR}` include directories. Tasks 2.2, 2.3 and 3.1/3.2 add their `.cpp` sources to this same target. No target creation depends on a deferred encoder task.

Inputs may include G1/G2 detections, white boundary/line segments, goal geometry and additional landmarks, but only after camera intrinsics/distortion, ray-LUT, image resize/rotation transforms and camera-to-robot extrinsics are validated. Every observation carries its `profile_id`, calibration ID, timestamp and uncertainty.

Do not use legacy `dist_cm`, raw fisheye pixels, pixel-radius formulas or PC-local tracking as metric field pose.

#### Task 2.2 — implement GlobalFieldLocalizer hypothesis API

Planned files:
- `src/robot_pose/global_field_localizer.hpp/.cpp`
- `tests/robot_pose/global_field_localizer_test.cpp`

Behavior:
1. Build candidate `(x_cm, y_cm, heading_deg)` hypotheses from current observations and exact field profile.
2. Consider G1/G2 physical identity, goal-color/side mapping, line orientation and field symmetry.
3. Reject candidates with wrong profile/calibration/frame, non-finite geometry, implausible residuals or insufficient landmarks.
4. Keep multiple hypotheses if the image is symmetric or insufficiently informative.
5. Return a unique candidate only after an approved geometric/temporal consistency gate; otherwise return `AMBIGUOUS`/`UNAVAILABLE`.
6. Never use the last pose or field center to break a true ambiguity.

**Fixtures:** random ground-truth X/Y/Heading throughout the playable polygon; all four cardinal headings; near-boundary and corner positions; G1/G2 identity swap; mirrored/symmetric scenes; partially occluded lines; one goal only; no valid landmarks; profile/calibration mismatch; camera transform sign errors.

**Acceptance:** unique synthetic cases resolve within a tolerance set by test design; ambiguous/no-observation cases fail closed. Numeric field accuracy acceptance remains hardware-measured later.

#### Task 2.3 — autonomous startup and re-localization lifecycle

Planned files:
- `src/robot_pose/localization_lifecycle.hpp/.cpp`
- `tests/robot_pose/localization_lifecycle_test.cpp`

States at minimum: `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid` (exact wire encoding is frozen in Task 0.1).

Triggers:
- every cold boot;
- current pose exits playable polygon or boundary/out-of-field evidence is accepted;
- camera field context is lost beyond freshness/uncertainty policy;
- impossible innovation or a global observation is inconsistent with current track;
- explicit Pi-local event indicating robot was lifted/repositioned, if such an event is later available.

On trigger, invalidate current pose for control and start global localization from current camera observations. After the referee puts the robot at an arbitrary place/course, the Pi must compute a fresh candidate. Old pose may be retained in telemetry as `LAST KNOWN` only, not as the prior that forces the new solution.

If the robot was moved while the camera sees an ambiguous scene, stay unavailable. No search movement/rotation is assumed by M7A.

**Acceptance:** cold start and post-out-of-bounds re-entry fixtures at unrelated locations do not resurrect stale pose and do not require a Windows request.

### Phase 3 — EKF and source health

#### Task 3.1 — normalize MPU6050 heading

Planned files:
- `src/robot_pose/imu_heading.*`
- `tests/robot_pose/imu_heading_test.cpp`

Test mounting-axis mapping, offset, sign, wrap at ±180°, stale samples, timestamp order and invalid values. The physical reader/DMP mounting must be separately verified. MPU6050 has no magnetometer; absolute field heading comes from camera/field observations, not uncorrected gyro yaw.

#### Task 3.2 — implement EKF for current camera+IMU stage

Planned files:
- `src/robot_pose/pose_estimator.hpp/.cpp`
- `tests/robot_pose/pose_estimator_test.cpp`

Freeze state/process/measurement model before coding. Support camera global/local updates, IMU heading aid and covariance/innovation gating. The optional future wheel input must be additive, not a required source. Do not build a parallel Complementary Filter production path.

Without W0–W3:
- no encoder prediction;
- no translational DR based on IMU;
- on loss of camera XY, publish XY unavailable unless a separate validated visual prediction module exists and its own short-term limits are explicit;
- `mode=dr` is not used for translational pose until a real validated odometry input is later integrated.

**Acceptance:** deterministic prediction/update/rejection/wrap/covariance tests pass; no fake uncertainty constants make output look healthy.

#### Task 3.3 — source health and time alignment

Reject duplicates, stale/future/out-of-order samples; keep source age per sensor; handle camera, IMU and future wheel source independently. Missing W0–W3 is a declared absent capability, not a zero-valued reading.

### Phase 4 — status contract and headless replay

#### Task 4.1 — define/serialize additive `robot_pose` v1

Planned integration points: `src/pi_camera/status_builder.hpp/.cpp` only after DTO and current runtime owner review; serializer tests under `tests/pi_camera/` or `tests/robot_pose/`.

Implement a pure `RobotPoseStatusSerializer` that serializes the M7A DTO to a `robot_pose` JSON value and has no dependency on `StatusBuilder`. A separate, thin publisher adapter attaches exactly one top-level `robot_pose` member to the existing M1/M4 status object after the runtime owner is selected; it must not alter other root fields. Keep M1/M4 legacy fields intact. Pose payload must include schema/profile/frame identity, pose optionality, heading convention, overall `state`, separate `localization.phase` and nullable `localization.reason_code`, mode/source provenance, monotonic sequence/age, uncertainty and current camera/IMU source health. The M7A phase enum is `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid`; exact reason registry and nullability are frozen in Gate A0. Current v1 has no W0–W3 per-wheel serializer fields.

#### Task 4.2 — replay test corpus

Create fixtures for:
- arbitrary cold-start pose distribution;
- arbitrary re-entry after out-of-bounds;
- successful unique global localization;
- ambiguous G1/G2 or field symmetry;
- camera occlusion/loss with IMU only;
- profile/calibration mismatch;
- stale samples, duplicate sequence, time jump;
- out-of-field transition and recovery;
- no stale pose resurrection after restart.

**Acceptance:** same pure core/serializer path is used by tests and Pi adapter; tests are deterministic and hardware-free.

### Phase 5 — Pi runtime and hardware integration (gated)

#### Task 5.1 — choose one Pi runtime owner after source audit

Required evidence: full current `robot_core` source, service/launcher/systemd configuration, actual camera service lifecycle, UART and I²C owner map, status publication design. The supplied archive has `camera_service` but not current `robot_core` source. The current `camera_service` opens the camera before its frame/status loop; it is not automatically a valid autonomous localization process.

Choose exactly one process to own the M7 localization lifecycle and sensor scheduling. It must not depend on Windows and camera/video UI failure must not silently kill the autonomous process. Do not allow duplicate `/dev/serial0` ownership.

#### Task 5.2 — camera/IMU Pi adapters

Only after schematic/calibration/runbook and separate authorization. Verify camera transforms and IMU mounting/DMP. W0–W3 hardware remains out of scope.

#### Task 5.3 — field validation

Run ground-truth tests across random field placements/headings, boundary approaches, out-of-bounds removal/re-entry, ambiguous views, light/occlusion cases and restart. Determine actual position/heading error and pose freshness thresholds from data.

**Acceptance:** independent logs/ground-truth report, no Windows connection during the test, no stale pose returned as current. This is separate from host fixture acceptance.

## 5. Explicitly deferred work

- W0–W3 physical encoder acquisition, ADS7828, PCF8574, SIN/COS normalization, INDEX pulse capture, wheel geometry and kinematics. These form a later encoder milestone. M7A may only define the optional typed extension seam.
- Pi→Mega serial/drive packet implementation, motor drivers and movement. These belong to M7C after actual firmware audit.

## 6. Required verification commands (after implementation and environment readiness)

- Configure/build using the project-approved Windows preset and CTest for pure core/parser suites.
- Run all named tests through CTest and archive test logs.
- Run a separately authorized Pi build/device test after runtime-owner and hardware gates are closed.

Register current M7A suites under explicit CTest names `field_geometry_profile`, `robot_pose_types`, `camera_observation`, `global_field_localizer`, `localization_lifecycle`, `imu_heading`, `pose_estimator`, `robot_pose_status` and `robot_pose_replay` as their targets are introduced. The future `wheel_odometry_source_interface` test is a pure optional-interface test only; no encoder hardware suite is part of this milestone. Do not claim a preset/test passed before running it. M6 Native readiness in the supplied report is `SOFTWARE READINESS: BLOCKED`; applicable M6 prerequisites must be closed or explicitly waived before live UI/runtime acceptance.

## 7. Definition of done

- Arbitrary cold-start and arbitrary post-out-of-bounds placement are autonomously globally localized on Pi from fresh metric camera observations, or explicitly remain unavailable if ambiguous.
- Pi does not require Windows during startup, match or re-localization.
- No physical pose survives as the next boot's truth.
- Camera+IMU EKF is deterministic and honest about XY unavailability; no IMU-only translation DR.
- `robot_pose` contract is additive and backward-compatible with M1/M4.
- No W0–W3 hardware integration is performed in this scope.
- Runtime owner and physical acceptance are evidenced separately.

## 8. Authorization boundary

This plan is a work breakdown, not implementation authorization. No Pi access, camera/I²C/GPIO access, serial/UART, Mega firmware, motors, deployment or robot motion may occur without a separate explicit user instruction and an approved safe runbook.
