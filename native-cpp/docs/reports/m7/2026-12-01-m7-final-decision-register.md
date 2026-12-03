# M7 Final Decision Register — 2026-12-01

## User-confirmed requirements

1. Field origin at geometric center `(0,0)`; G1/G2 opposite ends of long X axis; G1→G2=`+X`.
2. Base RoboCupJunior field profile 219×158 cm; 60 cm goals centered on short sides; actual local profiles are configurable.
3. Heading: 0°=`+Y`; +90°=`+X`/G1→G2; −90°=`−X`/G2→G1; ±180°=`−Y`; clockwise-positive; normalize `[-180°, +180°)`. Physical +Y side must be explicitly configured.
4. EKF is selected. Manual setup actions: map point X/Y preserving heading and full X/Y/Heading.
5. Numeric accuracy threshold is determined by measurement. Main practical aim is remaining inside the playable field.
6. Camera uses every validated metric landmark: gates, white lines/boundaries and additional validated markers.
7. Continue from remaining valid data only if observable. IMU-only does not provide translation; without wheel odometry, camera loss means XY unavailable unless separately validated visual prediction exists.
8. 30 Hz default target. Pre-match UI may request 10/20/30/50 Hz; Pi reports effective accepted rate.
9. Field Map must provide fit-all, zoom/pan and return-to-full-field.
10. Map includes robot/course, G1/G2/G3, distances, uncertainty, source/freshness, degraded state, nearest boundary and risk warning.
11. Historical `LAST KNOWN` is dashed/diagnostic only; never current, never used for current clearance/control.
12. First audit Pi runtime; EKF remains headless; process owner is selected only after current source/deployment audit.

## Later clarifications (controlling)

- Windows `camera_ui` is only pre-match setup/diagnostics and can be disconnected after Pi ACK/commit and match configuration lock.
- Pi must automatically determine an arbitrary start position/course and repeat global localization after out-of-bounds return/repositioning at an unknown place/course. Windows/manual input is not the in-match recovery path.
- Manual point/full-pose correction is pre-match only.
- W0–W3 physical encoder integration is postponed. Do not implement ADS7828/PCF8574/SIN/COS/INDEX readers or wheel kinematics now. Reserve only a future typed source interface.
- Without wheel odometry, IMU cannot maintain XY translation DR; after loss of metric camera localization, current XY becomes unavailable unless a separately implemented/validated visual prediction exists.
- Field Map replaces the visible old RADAR panel. Remove old UI after call-site/test migration; preserve backend legacy status keys until consumer audit.
- Future data/drive direction is Pi autonomy/controller → safety supervisor → one Mega transport owner → Arduino Mega → motor drivers. EKF must never issue motor/UART commands.

## Current approved conceptual boundaries

- Pi owns persistent configuration; physical robot pose is session-only and never restored as next boot truth.
- The Pi owns `SETUP`/`MATCH_ACTIVE` phase. Config/manual pose/rate writes are accepted only in setup and rejected after match lock.
- Setup API is separate from status/video and from drive control; use request IDs, revision, validation, atomic commit and ACK/reject. Existing 5557/5559 are not assumed as generic transactional endpoints.
- Boundary metrics distinguish center-to-boundary distance, body-edge clearance and conservative uncertainty/braking margin. No `SAFE` without measured geometry and limits.
- Future Mega protocol details require exact current `robot_core` and firmware source; do not guess packet bytes, baud, PWM units or watchdog.

## Open gates

- Physical +Y side and G1/G2 identity/color mapping.
- Complete field geometry/profile schema and local field survey.
- Camera intrinsics/distortion, ray-LUT, camera-to-robot extrinsics, image transform chain, line/goal metric observation provider.
- EKF state/process/noise/covariance, ambiguity/uniqueness and freshness thresholds.
- Pi configuration API and lifecycle runtime owner.
- Actual `robot_core` source/deployment, actual Mega firmware and UART ownership.
- Robot footprint/reference origin and measured brake response for body-edge safety.
- W0–W3 wiring/geometry/INDEX evidence when the postponed wheel milestone is resumed.
- M6 Native readiness remains `SOFTWARE READINESS: BLOCKED` in the supplied report; close or explicitly waive applicable gates before live acceptance.

## Source package limitation

The supplied archive contains current native-cpp camera service and Windows UI sources but not current `robot_core` or Mega firmware. It also lacks the referenced `SKILLS/project/writing-plans/SKILL.md` and `SKILLS/project/planning-and-task-breakdown/SKILL.md`. This is recorded rather than guessed.
