# Windows UCRT64 M7B host verification — 2026-12-03

Host-only verification of the merged M7A/M7B tree on Windows. It closes the
checkpoint gap where the OpenCV renderer and `camera_ui` target had only been
syntax-checked, not compiled or tested. It does not cover visual approval,
live Pi runtime or hardware.

## Environment

- Windows, MSYS2 UCRT64: `C:\msys64\ucrt64`
- GCC 16.2.0, CMake 4.5.1, Ninja 1.13.2
- OpenCV 5.0.0, libzmq 4.3.5, vendored Dear ImGui
- C++20, Release

## Commands

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake -S native-cpp -B native-cpp/build-m7b-verify -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON `
  -DCAMERA_CPP_WERROR=ON
cmake --build native-cpp/build-m7b-verify --parallel 8
ctest --output-on-failure
```

`CAMERA_CPP_WERROR=ON` configure passed and found OpenCV 5.0.0 and libzmq.
The full build then stopped at `tests/laptop/gate_publisher_test.cpp:48` with a
pre-existing GCC 16.2 `-Werror=missing-field-initializers` warning. That test is
not part of M7. The build was reconfigured with `-DCAMERA_CPP_WERROR=OFF` and
the same runtime dependencies; `build.log` is the resulting successful build.

## Result

- Configure with runtime dependencies and WERROR=ON: exit 0.
- WERROR=ON build: failed on the pre-existing `gate_publisher_test.cpp` warning;
  M7 sources compiled before that point.
- WERROR=OFF build: exit 0, 220/220 targets, including `camera_ui.exe`,
  `field_map_view`, `opencv_app`, `camera_laptop_ui.exe`, all robot-pose and
  setup-control targets.
- CTest: exit 0, **63/63 passed**, 0 skipped, 28.71 s. Includes
  `field_map_view`, `opencv_app`, `layout_smoke`, `pi_zmq_loopback`, `tracking`,
  `robot_pose_status_parser`, `field_map_model`, `field_map_layout`,
  `setup_control_protocol` and the M7A suite.
- Four warnings appear in the WERROR=OFF build: the pre-existing
  `gate_publisher_test.cpp` missing-initializer warning and three `-Wshadow`
  warnings in `tests/laptop/opencv_app_test.cpp` (GCC 16.2). None became an
  error because WERROR was off; the three M7 test warnings are not covered by
  the checkpoint's GCC 14.2 WERROR result.

## Files and SHA-256

| File | SHA-256 |
|---|---|
| `configure.log` | `7F2AC14607663E7E1114CC0B02415878D6D6438E1E43443FF5B0DC280AF4487B` |
| `build.log` | `21EDB303F9C39612BDF4DFFBE70A8A4B4571DECCBB6E073BE64DE06774011249` |
| `build-werror.log` | `21E027102D950C3CB76D531B208A5F0FA5B46C1C951E925A96AE337E84977CF1` |
| `ctest.log` | `DD76982C88ADFF7422C398036491ACD07CAB913C7EFFAF913129F19AA2BB307B` |

## Limits

This verifies the Windows host build and test suite only. It does not verify
HighGUI visual layout at 1024x576, 1280x720 or 1600x900, live Pi setup/runtime,
real camera or IMU input, CAM SET device readback, thermal behavior or sustained
24+ FPS. `camera_ui` was not opened interactively; mouse-wheel zoom, drag pan and
`F` fit-all are covered by tests and source review, not by manual visual
acceptance.
