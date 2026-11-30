# Independent Windows UCRT64 host verification — 2026-11-30

Performed during the independent M6 software-readiness review, not by the M6 author. Purpose: close the missing Windows Release build/CTest evidence for M6 Task 4 and Task 7.

## Environment

- Windows, MSYS2 UCRT64: `C:\msys64\ucrt64`
- GCC 16.2.0, CMake 4.5.1, CTest 4.5.1
- OpenCV 5.0.0, libzmq 4.3.5, vendored Dear ImGui
- C++20, Release

## Command

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake -S <active native-cpp> -B <temp build> -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_CXX_COMPILER='C:/msys64/ucrt64/bin/g++.exe' `
  -DBUILD_TESTING=ON `
  -DCAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF `
  -DCMAKE_PREFIX_PATH='C:/msys64/ucrt64'
cmake --build <temp build> --parallel 8
ctest --output-on-failure
```

`CAMERA_CPP_WERROR` was not set, so the default warning policy applied. The build directory was kept in Temp; this is equivalent to the `windows-release` preset in generator/type/prefix, not a literal `cmake --preset windows-release` invocation.

## Result

- Configure: exit 0.
- Build: exit 0; `camera_ui.exe`, `camera_service.exe` and all test targets built.
- CTest: exit 0, **42/42 passed**, 0 skipped, 28.86 s. Includes `performance_metrics`, `pi_zmq_loopback`, `status_panel_client`, `opencv_app`, `tracking`, `gate_cluster`.

## Files and SHA-256

| File | SHA-256 |
|---|---|
| `configure.log` | `480EB535318BDED4FFC9B33A185C05CE053B386EC7CC676DC35A420B1CFBF397` |
| `build.log` | `A95C3DBB7CA5387FC08D65AF6D2F8E25733819DC67193CCFA3D6342C03958524` |
| `ctest.log` | `36A1780CA60C038D073E2FF2A667C3C1C6E559B6A438DC260D8E5D6E6B264AFA` |
| `summary.txt` | `0A5D30515888E654B333DFF8EA6D86F3AB4D0A8F6CC8AC35804070CB1909788C` |

## Limits

This verifies the Windows host build and test suite only. It does not verify Windows `camera_ui` runtime with a live Pi source, Pi ARM64 build/runtime, real camera, CAM SET device readback, thermal behavior or sustained FPS. `DETECTION QUALITY` remains `UNVERIFIED`.
