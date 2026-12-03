# RCL M7 Native Implementation Checkpoint — revision 2 — 2026-12-01

## Scope delivered

This is a second host-only implementation checkpoint in `native-cpp`, not a claim that M7A/M7B/M7C are complete.

### M7A — field/profile, global localization and estimator core

- `camera_robot_pose_types` INTERFACE target and `camera_robot_pose` STATIC headless library.
- Field geometry model, polygon validation, point-in-playable-area classification, strict versioned profile JSON, canonical SHA-256 and Pi-owned atomic profile store.
- Typed camera metric landmark observations and mandatory profile/revision/hash/source/calibration/frame identity.
- Weighted global pose hypothesis solver with explicit G1/G2/symmetry ambiguity, freshness, residual, baseline and uncertainty gates.
- Bounded consecutive-frame consensus requiring the same profile revision/hash and source/calibration/frame identities.
- Calibrated IMU heading adapter with explicit reference epoch; raw DMP yaw is not treated as absolute field heading.
- 3-state covariance/Kalman measurement update core (camera full pose + IMU heading), with innovation gates and wrap-safe custom heading convention. No translation motion model or IMU-only XY DR is present while W0–W3 are deferred.
- Autonomous lifecycle/pipeline for cold start, unknown relocation and out-of-bounds re-localization; prior physical pose is cleared, not restored.
- `robot_pose v1` JSON serializer and a tested additive `StatusBuilder::attach_robot_pose` bridge. The live `camera_service` does not yet invoke the bridge.

### M7C geometry foundation

- `RobotFootprintProfile` with validated robot-frame polygon; no assumed robot dimensions.
- Boundary clearance utility returns center-to-line distance, body-edge clearance and uncertainty-adjusted conservative clearance. It is geometry-only and never authorizes motion or labels the robot `SAFE`.

## Verification

Environment: Linux x86_64, GCC 14.2.0, CMake 3.31.6, C++20, Ninja.

- Full available Debug build with `CAMERA_CPP_WERROR=ON`: PASS.
- Full CTest: **42 passed, 1 skipped, 0 failed (43 registered)**. The skipped test is `laptop_dependency_gate` because OpenCV/libzmq are unavailable.
- M7 safety/localization/setup ASan+UBSan suite: **13/13 passed**, leak detection enabled.
- No Windows UCRT64/Pi build, live UI, hardware or camera test was run.

## Not yet implemented / not verified

- Real image-pixel-to-metric camera provider (fisheye calibration, ray-LUT, extrinsics, line/goal detector).
- Full motion/process model for translational EKF prediction; wheel input is deliberately deferred.
- Physical MPU6050 reader and mounting/DMP calibration.
- Live Pi runtime ownership, camera-independent service lifecycle and invocation of StatusBuilder robot_pose attachment.
- M7B Windows Field Map / Setup Console and Pi-side setup-control protocol.
- M7C BoundarySafetySupervisor command gate, MotionIntent, DriveCommandSink, actual MegaTransport and firmware mapping.
- W0–W3 acquisition/kinematics remain deferred.

The source archive lacks current `robot_core` and Mega firmware sources. The supplied M6 report remains `SOFTWARE READINESS: BLOCKED`.

## Safety boundary

No Pi/SSH/deployment, live camera/V4L2, I²C/GPIO, serial/UART, Mega firmware, motor or robot movement operations were performed. No runtime configuration or user calibration data was accessed or changed. The source archive has no `.git` metadata; no branch or commit is claimed.

See `native-cpp/docs/reports/m7/implementation-progress-2026-12-01.md` for detailed module and gate information.
