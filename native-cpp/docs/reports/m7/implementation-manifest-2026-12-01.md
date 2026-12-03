# M7 Native implementation manifest — checkpoint revision 3 — 2026-12-01

**Baseline:** `RCL_M7_NATIVE_IMPLEMENTATION_CHECKPOINT_2026-12-01.zip` (SHA-256 `9301f9afc42c2abb4297964f6aa285c0e741daac61502fe2cf52121e164b804e`).

Byte-level comparison against that checkpoint:
- Existing files changed: **20**.
- Files added: **46**.
- Files removed: **0**.
- Final project snapshot: **353 files**.
- Named runtime/user configuration files (`field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini`) changed/added/removed: **0**.
- No production field calibration or real field profile was created/modified.

## Existing files changed (20)

- `M7_NATIVE_IMPLEMENTATION_CHECKPOINT_2026-12-01.md`
- `native-cpp/README.md`
- `native-cpp/TASKS_LOG.md`
- `native-cpp/docs/reports/m7/implementation-manifest-2026-12-01.md`
- `native-cpp/docs/reports/m7/implementation-progress-2026-12-01.md`
- `native-cpp/src/CMakeLists.txt`
- `native-cpp/src/pi_camera/status_builder.cpp`
- `native-cpp/src/pi_camera/status_builder.hpp`
- `native-cpp/src/robot_pose/camera_observation.cpp`
- `native-cpp/src/robot_pose/camera_observation.hpp`
- `native-cpp/src/robot_pose/field_geometry_profile.cpp`
- `native-cpp/src/robot_pose/field_geometry_profile.hpp`
- `native-cpp/src/robot_pose/localization_lifecycle.cpp`
- `native-cpp/src/robot_pose/localization_lifecycle.hpp`
- `native-cpp/src/robot_pose/pose_types.hpp`
- `native-cpp/src/robot_pose/robot_pose_status_serializer.cpp`
- `native-cpp/tests/pi_camera/status_builder_test.cpp`
- `native-cpp/tests/robot_pose/camera_observation_test.cpp`
- `native-cpp/tests/robot_pose/field_geometry_profile_test.cpp`
- `native-cpp/tests/robot_pose/robot_pose_status_serializer_test.cpp`

## Files added (46)

- `native-cpp/docs/reports/m7/2026-12-01-boundary-clearance-design.md`
- `native-cpp/docs/reports/m7/2026-12-01-setup-session-policy.md`
- `native-cpp/docs/reports/m7/evidence/final-asan-build.log`
- `native-cpp/docs/reports/m7/evidence/final-asan-ctest.log`
- `native-cpp/docs/reports/m7/evidence/final-clean-build-part1.log`
- `native-cpp/docs/reports/m7/evidence/final-clean-build-part2.log`
- `native-cpp/docs/reports/m7/evidence/final-clean-configure.log`
- `native-cpp/docs/reports/m7/evidence/final-clean-ctest.log`
- `native-cpp/docs/reports/m7/evidence/final2-asan-build.log`
- `native-cpp/docs/reports/m7/evidence/final2-asan-configure.log`
- `native-cpp/docs/reports/m7/evidence/final2-asan-ctest.log`
- `native-cpp/docs/reports/m7/evidence/final2-clean-build.log`
- `native-cpp/docs/reports/m7/evidence/final2-clean-configure.log`
- `native-cpp/docs/reports/m7/evidence/final2-clean-ctest.log`
- `native-cpp/src/common/sha256.cpp`
- `native-cpp/src/common/sha256.hpp`
- `native-cpp/src/robot_pose/autonomous_pose_pipeline.cpp`
- `native-cpp/src/robot_pose/autonomous_pose_pipeline.hpp`
- `native-cpp/src/robot_pose/boundary_clearance.cpp`
- `native-cpp/src/robot_pose/boundary_clearance.hpp`
- `native-cpp/src/robot_pose/field_geometry_profile_json.cpp`
- `native-cpp/src/robot_pose/field_geometry_profile_json.hpp`
- `native-cpp/src/robot_pose/field_geometry_profile_store.cpp`
- `native-cpp/src/robot_pose/field_geometry_profile_store.hpp`
- `native-cpp/src/robot_pose/global_field_localizer.cpp`
- `native-cpp/src/robot_pose/global_field_localizer.hpp`
- `native-cpp/src/robot_pose/global_localization_consensus.cpp`
- `native-cpp/src/robot_pose/global_localization_consensus.hpp`
- `native-cpp/src/robot_pose/imu_heading.cpp`
- `native-cpp/src/robot_pose/imu_heading.hpp`
- `native-cpp/src/robot_pose/pose_estimator.cpp`
- `native-cpp/src/robot_pose/pose_estimator.hpp`
- `native-cpp/src/robot_pose/robot_footprint.cpp`
- `native-cpp/src/robot_pose/robot_footprint.hpp`
- `native-cpp/src/robot_pose/robot_setup_session.cpp`
- `native-cpp/src/robot_pose/robot_setup_session.hpp`
- `native-cpp/tests/common/sha256_test.cpp`
- `native-cpp/tests/robot_pose/autonomous_pose_pipeline_test.cpp`
- `native-cpp/tests/robot_pose/boundary_clearance_test.cpp`
- `native-cpp/tests/robot_pose/field_geometry_profile_json_test.cpp`
- `native-cpp/tests/robot_pose/field_geometry_profile_store_test.cpp`
- `native-cpp/tests/robot_pose/global_field_localizer_test.cpp`
- `native-cpp/tests/robot_pose/global_localization_consensus_test.cpp`
- `native-cpp/tests/robot_pose/imu_heading_test.cpp`
- `native-cpp/tests/robot_pose/pose_estimator_test.cpp`
- `native-cpp/tests/robot_pose/robot_setup_session_test.cpp`

## Build and test evidence

- Clean Linux x86_64 Debug configure/build, `CAMERA_CPP_WERROR=ON`: PASS. CMake 3.31.6, GCC 14.2.0, Ninja 1.12.1, C++20.
- Full CTest: 43 registered, 42 passed, 1 skipped, 0 failed. Skipped test: `laptop_dependency_gate` because OpenCV/libzmq are unavailable.
- M7 ASan+UBSan suite: 13/13 passed with leak detection/halt-on-error enabled.
- Full and sanitizer logs are under `docs/reports/m7/evidence/final2-*.log`.

## Known limitations

- GlobalFieldLocalizer consumes already calibrated metric body-frame landmarks; no image-pixel-to-metric vision provider, fisheye ray-LUT or camera-to-robot extrinsics are implemented/verified.
- PoseEstimator currently has camera full-pose and IMU heading measurement updates, but no translation motion model. W0–W3 physical integration and wheel kinematics remain deferred; no IMU-only XY DR.
- Boundary clearance is pure 2D geometry only. It does not predict braking/swept path and does not issue SAFE/ALLOW or motor commands.
- RobotSetupSession is a pure runtime phase/authorization policy. The Pi network Setup API, atomic transaction ACK/reject envelope and Windows Setup Console are not implemented.
- `StatusBuilder::attach_robot_pose` is additive and tested but is not invoked from live `camera_service`.
- M7B Field Map UI, Pi setup-control transport, Pi runtime owner and M7C autonomy/drive/Mega integration are not complete.
- OpenCV/libzmq absence means actual Windows/Pi UI targets and runtime paths were not built or tested. No Pi/Windows native build, hardware camera/IMU, I²C/GPIO, serial, Mega, motors or robot motion were tested.
- Supplied M6 readiness remains `SOFTWARE READINESS: BLOCKED`.
