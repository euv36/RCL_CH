# M7 implementation progress — 2026-12-01 (checkpoint revision 2)

## Authorization and source baseline

The user approved the reviewed M7 plans and authorized implementation in `native-cpp` on 2026-12-01. Work is limited to the supplied source snapshot. The archive has no `.git` metadata, so no branch, commit, or clean-working-tree claim is made.

The project `AGENTS.md` was read. Referenced workflow supplements not present in the archive are not inferred. No Pi/network/camera/serial/Mega/firmware/robot operations were performed.

## Implemented M7A host-only core

### Field and data contracts

- `camera_robot_pose_types` INTERFACE target: shared headless DTO headers.
- `camera_robot_pose` STATIC target: no OpenCV, ZeroMQ, Pi device, UI or motor dependency.
- Typed pose, status, source/object states, profile identity, source sequence/timestamps, optional future wheel-odometry seam.
- Field geometry profile model/validator, playable polygon classification, explicit G1/G2 and physical `+Y` mapping requirements.
- Strict versioned JSON profile parser/serializer; rejects legacy `field_map.json` because its gates/angles/distance fields are not a metric field profile.
- Canonical SHA-256 content identity; semantic tampering is rejected even if the embedded hash is unchanged.
- Pi-owned single-writer `FieldGeometryProfileStore` with atomic replacement, create-only semantics and expected-hash compare-and-set. It persists field configuration only, never current physical pose. Cross-process locking is not provided; one service must own commits.
- Pure SHA-256 implementation with known-vector tests.

### Global localization and estimator

- `GlobalFieldLocalizer`: weighted planar rigid alignment from **already calibrated metric body-frame landmarks** to profile landmarks; checks source/profile/revision/hash/calibration/frame identity, freshness, residual, baseline and uncertainty constraints.
- Alternative G1/G2 or field-symmetry assignments are preserved as separate hypotheses. Ambiguous solutions are rejected; no old pose is used as a prior.
- `GlobalLocalizationConsensus`: requires multiple fresh consistent observations matching the same field-profile revision/content hash and source/calibration/frame identity. Uses a bounded rolling frame window.
- `ImuHeadingAdapter`: converts calibrated DMP yaw relative to a known reference epoch into field heading; no unreferenced yaw is treated as an absolute field direction.
- `PoseEstimator`: current 3-state `[x,y,heading]` covariance/Kalman measurement-update core with camera full-pose and IMU heading updates, wrap-safe heading, innovation gates, source identity/freshness checks and Joseph covariance update. It has **no translation motion model** in this stage. Because W0–W3 are deferred, IMU-only translation DR is not provided; after camera XY becomes stale, current position is unavailable.
- `AutonomousPosePipeline`: connects localizer, consensus, estimator and lifecycle; cold start and out-of-bounds/unknown relocation clear old pose, then require a fresh camera global solution. It detects a reference point outside the playable polygon and enters re-localization-required.
- `robot_pose v1` serializer emits lifecycle phase/reason, nullable pose, uncertainty, source health and G1/G2/G3 state.
- `StatusBuilder::attach_robot_pose(...)` is an additive bridge hook. It is tested, but **not yet called by live `camera_service`**; no production runtime owner/publisher integration is claimed.

### Pi-owned pre-match session policy (new in revision 2)

- `RobotSetupSession` models distinct runtime phases: `Boot`, `Setup`, `MatchArmed`, `MatchActive`, `Fault`; these are explicitly separate from the M7A localization lifecycle.
- Pi enters `Setup` only after a validated, canonical-hash-sealed field profile and non-zero config revision are loaded.
- A committed profile can advance only through expected-current-revision compare-and-set; match arming requires exact profile hash and revision.
- Configuration writes, manual initial pose and requested rate are locked from `MatchArmed` onward. `MATCH_ACTIVE` can continue without Windows; returning to `Setup` requires explicit `finish_match()`.
- Manual X/Y/Heading is validated only as a setup candidate, normalizes heading to the signed convention and rejects non-finite/out-of-field reference points. Requested rates are limited to 10/20/30/50 Hz.
- This is a pure policy component, not a network protocol, persistent config manager, UI or scheduler. It does not emit ACK packets or write a config; the later Pi Setup API must wrap it.

### Boundary geometry (new in revision 2)

- `RobotFootprintProfile` validates a measured/configured robot-body polygon in the agreed body frame. No robot dimensions are hardcoded.
- `calculate_boundary_clearance(...)` separately calculates:
  - signed distance from the pose reference point to the playable boundary;
  - signed body-edge clearance from the transformed footprint;
  - conservative clearance after position sigma, heading uncertainty displacement and an explicit safety margin.
- Uses the approved heading convention (`0°=+Y`, `+90°=+X`) and body frame `+X=robot right`, `+Y=robot forward`.
- Missing uncertainty means conservative clearance is unavailable. Invalid footprint/frame/pose/options fail closed.
- This is **geometry only**: it does not return `SAFE`, authorize movement, predict braking or send motor commands. A future M7C `BoundarySafetySupervisor` must combine it with measured footprint, current pose, motion intent and braking evidence.

## New/updated source files in this continuation

Added:
- `src/robot_pose/robot_footprint.hpp/.cpp`
- `src/robot_pose/boundary_clearance.hpp/.cpp`
- `src/robot_pose/robot_setup_session.hpp/.cpp`
- `tests/robot_pose/boundary_clearance_test.cpp`
- `tests/robot_pose/robot_setup_session_test.cpp`
- `docs/reports/m7/2026-12-01-boundary-clearance-design.md`
- `docs/reports/m7/2026-12-01-setup-session-policy.md`

Updated:
- `src/CMakeLists.txt` — added boundary geometry, setup-session policy and corresponding CTest targets.

Earlier revision-1 files remain as documented below; current source tree is the authoritative implementation checkpoint.

## Verification

Environment: Linux x86_64 container, GCC 14.2.0, CMake 3.31.6, C++20, Ninja. No project `.git` metadata.

- Full available Debug build with `CAMERA_CPP_WERROR=ON`: **PASS**.
- Full available CTest: **43 registered; 42 passed, 1 skipped, 0 failed**.
- Skipped: `laptop_dependency_gate`, because optional OpenCV/libzmq/laptop dependencies are unavailable in this container.
- M7A/M7C safety-focused ASan+UBSan suite: **13/13 passed**, with leak detection and halt-on-error enabled. Includes field/profile JSON/store, SHA-256, global field localizer, IMU heading, pose estimator, consensus, autonomous pipeline, status serializer, status builder and boundary clearance.
- Build is host Linux only; no Windows UCRT64 or Raspberry Pi build was run.
- `clang-tidy` is not installed.

## Important implementation boundary / remaining gates

- GlobalFieldLocalizer does **not** convert image pixels into metric landmarks. It consumes already calibrated metric observations in `robot_body_right_forward_cm_v1`. Camera intrinsics/distortion, fisheye ray-LUT, image transform chain, camera-to-robot extrinsics and real field-line/goal detector remain unimplemented/unverified.
- The current `PoseEstimator` has measurement updates and covariance propagation but no motion/velocity state or translation process model. A complete production EKF process model requires a measured motion input; wheel integration is deferred.
- The pipeline uses the robot reference point to detect outside-polygon status. Full body footprint clearance is a separate geometry function; it is not yet attached to the live localization status or motion-control path.
- `FieldGeometryProfileStore` has single-writer semantics; no cross-process locking. Pi service ownership and SETUP/MATCH_ACTIVE command API remain unimplemented.
- `StatusBuilder` attachment helper is tested but is not called by `camera_service`.
- M7B Field Map / Setup Console UI, Pi setup-control network protocol (request IDs/ACK/reject/atomicity), M7C command supervisor/drive/Mega integration have not been implemented. `RobotSetupSession` is only the pure phase/authorization policy.
- Actual `robot_core` and Mega firmware sources are absent from the source snapshot; no UART/serial/motor adapter was written.
- W0–W3 physical integration remains deferred. No ADS7828/PCF8574/INDEX reader or wheel kinematics was added.
- Field `+Y` physical side, G1/G2 physical identity, installed local profile, robot footprint, camera/IMU mounting/calibration and boundary warning thresholds still require evidence.
- Supplied M6 report remains `SOFTWARE READINESS: BLOCKED`; no claim is made that M6 is closed.

## Safety / non-actions

No Pi/SSH/deployment, live V4L2/camera, I²C/GPIO, USB/serial, `/dev/serial0`, Mega firmware, motors, robot movement, runtime calibration/configuration or field profile on a real device was accessed or changed. No real camera-provider, Windows UI or Pi runtime acceptance is claimed.
