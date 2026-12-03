# camera_cpp

Native C++ rewrite of the camera/gate-tracking stack. This directory is the CMake project root and the only active implementation area in this bundle. The original Python implementation is kept separately at `../python-reference/` as a read-only behavioral reference.

## Target league

**RoboCupJunior Soccer Infrared** (autonomous; formerly Soccer Lightweight). The binding base is the official 2026 rules and field specification dated 2026-06-03: [rules](https://robocup-junior.github.io/soccer-rules/master/rules.html), [field specification](https://robocup-junior.github.io/soccer-rules/master/field_specification.html). Key constraints: robot ≤22 cm diameter, ≤22 cm height and ≤1500 g; 42 mm IR ball (2026); IR-emitting components such as ToF/LiDAR/IR sensors are prohibited; field 158×219 cm; goals 60×10×7.4 cm; white lines 20 mm. Target events: Belarus, Russia and Asia-Pacific, seasons 2026–2027; the 2026 global rules are the confirmed base, while 2027 local rules are not final. Local organizers may adapt these values, so treat them as a profile, not as runtime constants.

## Language standard and target hardware

- **C++20 is the production baseline** for every target.
- C++23 is an optional configure-time profile (`CAMERA_CPP_CXX_STANDARD=23`) and must pass a compiler feature check.
- The Raspberry Pi 4 Model B target is BCM2711 / Cortex-A72. The `pi-release` preset enables `-mcpu=cortex-a72` when configured with an ARM GCC/Clang toolchain.
- Use 64-bit Raspberry Pi OS (AArch64) where available. Do not use `-march=native`; it describes the build host, not the deployment board.

See `docs/CPP_STANDARD.md` for compiler requirements, build commands and the C++23 option.

## Current state

Start with:

- `docs/spec.md` — current functional/system specification;
- `docs/implementation_plan.md` — implementation plan and recorded progress;
- `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` — current audit/refactor plan;
- `HANDOFF.md`, `FIX_LOG.md` and `WORK_REPORT_AND_PROMPTS.md` — handoff and historical records.

## Build (Windows / MSYS2 or compatible MinGW)

From this directory, after installing CMake, a C++20-capable compiler and matching dependencies:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

The default standard is C++20. Set `CAMERA_CPP_TOOLCHAIN_PREFIX` to the active compiler/dependency prefix if needed. Do not mix dependencies from different compiler toolchains.

## Build (Raspberry Pi 4 Model B)

On the Pi, install the project dependencies and use:

```bash
cmake --preset pi-release
cmake --build --preset pi-release --parallel 2
ctest --preset pi-release
```

`pi-release` uses C++20, Release optimization, enables strict runtime-dependency checks (`CAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON`), and enables Cortex-A72 CPU tuning on ARM. It is intended for a native Pi build or an ARM cross-toolchain; it is not the portable x86 test profile. For a development PC without OpenCV/libzmq, configure a separate build directory with the default `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF` and `CAMERA_CPP_PI_NATIVE_TUNING=OFF`. The temporary deploy script uses the Pi preset and builds only `camera_service`. The full build above also builds test binaries before CTest. For deployment-only builds use `cmake --build --preset pi-release --target camera_service --parallel 2`. An optional `pi-cxx23-release` preset checks C++23 support separately. See `docs/CPP_STANDARD.md`, `docs/DEPLOY.md` and `docs/VERIFICATION.md`. Hardware verification is distinct from a successful local build. The documented deployment procedure is temporary under `/tmp/camera_cpp_smoke`, runs with `--no-serial`, and does not create or enable a systemd service.

## Source layout

- `src/common/` — shared contracts, configuration, logging, file and field/gate persistence.
- `src/robot_pose/` — M7A headless profile store, metric global field localizer, multi-frame consensus, IMU heading adapter, pose estimator/pipeline, lifecycle/status serialization, future wheel-odometry seam, M7C boundary-clearance geometry and Pi-owned setup-session policy. A real pixel-to-metric camera provider and live Pi runtime adapter are still absent.
- `src/vision/` — reusable vision and geometry logic.
- `src/pi_camera/` — camera capture, engine, settings and Pi-side service integrations.
- `src/laptop/` — desktop client and UI; M7B Field Map model/layout and OpenCV `camera_ui` integration (renderer requires OpenCV).
- `tests/` — unit, integration, parity and dependency checks.
- `tools/` — standalone diagnostics/preview utilities.
- `third_party/` — vendored dependencies and license notes.


## Windows GUI + Raspberry Pi

The intended deployment is to run `camera_ui` natively on Windows and only
`camera_service` on the Raspberry Pi. The Pi sends JPEG frames and status to
Windows on TCP 5555. The Windows GUI publishes gate RGB/LAB calibration on 5557
and CAM SET commands on 5559; the Pi connects SUB sockets back to the PC.

Do not run the GUI through PuTTY X11 forwarding. Full network directions,
Windows build instructions, firewall setup and startup commands are in
[`docs/PC_UI_WORKFLOW.md`](docs/PC_UI_WORKFLOW.md).

## Record the Pi video stream

`camera_record` records the existing Pi stream to a video file. It uses the
same `PiVideoClient` as the UI, so it records the processed 640x360 frame
without UI overlays. The Pi must already be running `camera_service`.

```powershell
cmake --build --preset windows-release --target camera_record --parallel 2
.\build-windows-release\src\camera_record.exe `
  --source <PI_IP> --out field_01.mp4 --seconds 60
```

`--fps` defaults to 30, `--port` defaults to 5555. A `.avi` output uses MJPG;
other extensions use OpenCV's `mp4v` encoder. `--seconds 0` or omitting it
records until Ctrl+C. For raw 1920x1080 capture, record directly from the Pi
camera instead; that bypasses `camera_service`.

User calibration files are not part of source archives. Keep `saved_gates.json` separately and copy it to the Windows project root if the desktop UI should start with the same saved gate thresholds as the Pi.

M3 (2026-11-27): `saved_gates.json.bak` is user data; exclude it from update/source archives and copy it with `saved_gates.json` when present.