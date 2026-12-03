# M7 — Final Master Implementation Plan (M7A → M7B → M7C)

**Date:** 2026-12-01  
**Status:** USER APPROVED — IMPLEMENTATION IN PROGRESS (2026-12-01). Hardware/runtime actions remain separately gated.

## 1. Executive architecture

**Raspberry Pi is the autonomous match-time computer. Windows is only a pre-match Setup Console. Arduino Mega is the future low-level motor executor.**

```text
PRE-MATCH ONLY
Windows camera_ui / Robot Setup Console
  - field/camera/IMU configuration
  - Field Map and localization diagnostics
  - optional manual initial X/Y or X/Y/Heading
  - requested update rate
             │ versioned setup requests + ACK/reject
             ▼
Pi configuration owner (validate / atomic commit / revision / match lock)
             │
             ▼
AUTONOMOUS PI RUNTIME (Windows may be OFF)
Camera + IMU → Global Field Localizer → EKF RobotPoseProvider
                                        │
                                        ▼
                              Autonomy / MotionIntent (future)
                                        │
                                        ▼
                              BoundarySafetySupervisor (future)
                                        │
                                        ▼
                                 DriveCommandSink
                                        │
                                  MegaTransport
                                        │
                                        ▼
                                   Arduino Mega
                                        │
                                  Motor Drivers
```

Windows never estimates pose, performs match-time recovery, controls motors or provides autonomy. The Pi persists configuration, not physical pose. On every cold boot and every unknown relocation/out-of-bounds return, the Pi must determine a fresh pose from current camera observations. If the camera solution is ambiguous, current position is unavailable; no old pose or guessed center is used.

## 2. Confirmed decisions

- Field origin `(0,0)` at geometric center; G1→G2=`+X`; heading `0°=+Y`, `+90°=+X`, `−90°=−X`, `±180°=−Y`, clockwise-positive, output `[-180°, +180°)`.
- Base RoboCupJunior reference geometry 219×158 cm playing area and 60 cm centered goals on short sides; local measured profile overrides it.
- EKF is the selected filter; numeric accuracy thresholds are measured.
- Camera uses all verified metric landmarks.
- Windows manual X/Y correction and full X/Y/Heading are pre-match setup only.
- Pi autonomous global localization is the primary cold-start and post-out-of-bounds recovery path.
- W0–W3 wheel encoder integration is deferred. Do not implement ADS7828/PCF8574, SIN/COS/INDEX or wheel kinematics now. Reserve a typed optional wheel source interface only.
- MPU6050 can support heading; without wheel odometry it cannot supply XY translation. No translational DR on IMU alone.
- Field Map replaces the old visible RADAR UI in `camera_ui`.
- Pose target 30 Hz default; pre-match UI can request 10/20/30/50 Hz; Pi confirms effective rate.
- Future motion path is Pi → safety supervisor → one Mega adapter → Arduino Mega → motors. EKF never sends motor commands.

## 3. M7A — autonomous Robot Pose

### Current sensor availability note

MPU6050 is an intended auxiliary heading source, not a verified available input. Its physical mounting/axes, I²C electrical path, DMP setup, reader and sampling rate remain unverified until Gate B. The current plan permits host-side normalization/tests first; it does not claim that a working IMU driver or hardware is present.

### M7A deliverables
- immutable versioned field profile model;
- typed camera/IMU observation and pose status DTOs;
- GlobalFieldLocalizer with ambiguity handling;
- headless EKF for current camera+IMU source set;
- autonomous startup/re-localization lifecycle;
- additive `robot_pose` status contract;
- deterministic random-placement and re-entry replay tests.

### M7A task order
1. Gate A0: freeze physical +Y and G1/G2 identity; profile schema/hash/line convention; camera transforms/calibration; camera observation API; EKF state/noise/covariance; localization lifecycle/wire fields; setup/match lifecycle contract.
2. Build immutable field geometry profile and validator in the existing `camera_common` target.
3. Build headless typed pose/camera/IMU contracts and create `camera_robot_pose_types` as an INTERFACE CMake target; reserve optional WheelOdometrySource interface only.
4. In the first active compiled module (camera observation input), create `camera_robot_pose` STATIC target linked to `camera_robot_pose_types`, `camera_common` and `camera_warnings`; later GlobalFieldLocalizer/lifecycle/IMU/EKF `.cpp` sources join this target. Target creation does not depend on deferred encoders.
5. Build `GlobalFieldLocalizer` hypotheses from calibrated metric field observations; reject ambiguity.
6. Build localization lifecycle for cold start, tracking, out-of-bounds, unknown re-entry and relocalization required.
7. Implement IMU heading normalization; physical reader only after Gate B.
8. Implement EKF camera+IMU. Camera loss → XY unavailable unless separately validated visual prediction; no IMU-only DR.
9. Implement source-health/time-alignment and v1 serializer including `localization.phase` and `localization.reason_code`.
10. Add synthetic/recorded replay fixtures with arbitrary X/Y/Heading and post-boundary random return.
11. Audit/select one Pi runtime owner only after actual `robot_core` and deployment sources are supplied.
12. Hardware camera/IMU validation and field accuracy measurement after separate permission.
13. Later independent wheel milestone: W0–W3 acquisition/kinematics; not in current M7 acceptance.

### M7A exit criteria
- Random cold start and random post-out-of-bounds position are autonomously resolved by Pi from current camera observations, or clearly remain unavailable if ambiguous.
- No physical pose restored from persistent config.
- Windows not required.
- No fake translational DR without wheel odometry.

## 4. M7B — pre-match Robot Setup Console / Field Map

### M7B deliverables
- one Field Map replacing old RADAR UI;
- typed Pi pose/status consumer;
- M5-compatible layout, fit-all/zoom/pan and boundary diagnostics;
- versioned Pi setup-control request/ACK/reject client;
- Pi-authoritative atomic config persistence and match lock;
- read-only UI fixture runtime and later live setup/disconnect evidence.

### M7B task order
1. Freeze M7A DTO/profile/lifecycle contract.
2. Audit current RADAR UI call sites and any legacy status consumers.
3. Define exact Field Map layout rectangles on 1280×720 M5 canvas.
4. Implement typed parser and pure view model.
5. Implement fit-all/zoom/heading/goal/distance/uncertainty/boundary rendering.
6. Remove old visible RADAR toggle/panel, retain backend status fields until consumer audit.
7. Define separate versioned setup API: request IDs, expected config revision, validation, atomic commit, ACK/reject, `SETUP`/`MATCH_ARMED`/`MATCH_ACTIVE` lock; writes are accepted only in `SETUP`. Do not silently reuse 5557/5559.
8. Implement Pi config owner only after runtime owner selection; persist profile/calibration/settings/rate, never current physical pose.
9. Implement Windows setup client for profile/camera settings, optional manual pose and rate selection.
10. Verify Pi ACK before `SAVED`; lock match config; Windows disconnects.
11. Fixture tests labelled `WINDOWS UI FIXTURE RUNTIME`; separate live Pi setup and autonomous disconnect acceptance.

### M7B exit criteria
- Windows is not required after setup.
- Pi is canonical config owner; every update is revision/hash-confirmed.
- Manual pose/config/rate writes are accepted only in `SETUP`; rejected from `MATCH_ARMED` onward.
- Field Map replaces the old RADAR UI; no stale last-known use as current.

## 5. M7C — future autonomous runtime safety and Mega integration

### M7C deliverables
- `RobotPoseProvider` / `RobotState` input boundary;
- `MotionIntent` from existing/high-level Pi autonomy;
- Pi-side `BoundarySafetySupervisor`;
- transport-independent `DriveCommandSink`;
- a single-owner `MegaTransport` derived from actual Mega firmware;
- command expiry/ACK/failsafe/watchdog and hardware acceptance tests.

### M7C task order
1. Obtain actual `robot_core`, Mega firmware and Pi deployment/service source.
2. Map all process/device owners, especially `/dev/serial0`; one runtime process owns Mega serial.
3. Reconcile existing autonomy/tactics command model before freezing MotionIntent units/frame.
4. Define BoundarySafetySupervisor and fail-closed states; require robot footprint, reference origin, uncertainty and measured braking envelope.
5. Define command sink independent of UART and estimator.
6. Derive wire protocol from actual firmware only; never guess packet bytes/baud/PWM or treat old notes as current protocol.
7. Implement host codec/fault tests.
8. Later, with separate authorization: Mega transport, watchdog/safe-stop tests on bench, lifted-wheel checks, controlled field motion.

### M7C exit criteria
- Estimator never calls motors/UART.
- All motion goes through safety supervisor and one Mega transport owner.
- Invalid/ambiguous/relocalizing pose cannot authorize normal movement.
- Mega watchdog and safe outputs are proven from current firmware/hardware.

## 6. State-machine separation (canonical)

| Domain | States | Meaning |
|---|---|---|
| Pi runtime/match phase | `BOOT`, `SETUP`, `MATCH_ARMED`, `MATCH_ACTIVE`, `FAULT` | Configuration and match lifecycle |
| M7A pose localization phase | `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid` | Global pose lifecycle, published as `robot_pose.localization.phase` |
| M7C motion authorization | `INHIBITED`, `READY`, `SAFE_HOLD`, `TRANSPORT_FAULT` | Whether a specific movement may pass the safety/transport path |

`RELOCALIZATION_REQUIRED` is a pose phase, not a runtime phase. `SAFE_HOLD` is a motion-control state, not a localization phase. `MATCH_ACTIVE` may continue while localization is unavailable and motion remains in `SAFE_HOLD`.

## 7. Boundary safety definition

Keep three quantities distinct: (1) center-to-boundary distance; (2) body-edge clearance using validated footprint/reference point; (3) conservative clearance after pose uncertainty and braking margin. Until all inputs are measured, show `SAFETY UNKNOWN`, never `SAFE`. M7B provides diagnostics; M7C enforces the real gate on Pi before a drive command is sent.

## 8. Critical dependencies and blockers

- The supplied source archive includes `camera_service` but not the current `robot_core` or Mega firmware source. The exact runtime owner and Pi↔Mega wire protocol therefore remain open.
- Current `camera_service` opens camera before its frame/status loop and has optional serial ownership; it is not automatically the autonomous runtime owner. A separate lifecycle/scheduling design is needed.
- Camera global localization needs calibrated fisheye intrinsics/distortion, image transform chain, ray-LUT, camera-to-robot extrinsics, metric goal/line observations and ambiguity tests.
- Physical `+Y` side, G1/G2 physical identity and actual local field profile must be established.
- Robot footprint/reference origin and braking envelope are required before body-edge safety claims and thresholds.
- W0–W3 integration is postponed.
- M6 Native readiness report in the supplied source says `SOFTWARE READINESS: BLOCKED`; Windows UCRT64 build/CTest and independent review are not demonstrated.

## 9. Suggested execution lanes

**Lane A — host-only software design/tests:** profile DTO, camera observation DTO, global hypothesis API, EKF math contract, state machine, serializers, Field Map model/layout, setup protocol fakes, safety and drive interfaces. Only after Gate A0 decisions are approved.

**Lane B — camera/IMU hardware:** calibration and camera/IMU adapters, Pi runtime selection, random-start/out-of-bounds field tests. Blocked until hardware, source owner and explicit authorization are available.

**Lane C — Mega/drive:** source and firmware audit, transport adapter, watchdog, lifted-wheel and controlled movement tests. Blocked until actual firmware/deployment and separate approval.

**Lane D — wheel encoders:** W0–W3 hardware acquisition, kinematics and odometry. Explicitly deferred to a later milestone.

## 10. Release and approval policy

All four plans are planning artifacts. No source, CMake, runtime config, firmware or user data changes are authorized by them. No Pi/SSH, I²C/GPIO, V4L2, serial/UART, Mega flash, motors or robot movement without a separate explicit instruction and safe runbook. Close M6 and M7 gates before claiming readiness. The provided archive lacks the referenced project planning skill files, so the existing project plan format is preserved and this limitation is recorded in the delivery report.
