# C++ standard and Raspberry Pi 4 build profile

## Decision

The supported production baseline is **C++20**. The project may be configured in C++23 mode for experiments and compatibility testing, but C++23-only library facilities must not enter the production code until the exact compiler and standard-library support on the target Pi has been verified.

All project targets inherit the selected standard from the root CMake configuration. Compiler extensions are disabled (`CMAKE_CXX_EXTENSIONS=OFF`), so the generated language mode is standard `c++20` or `c++23`, not the GNU extension dialect.

## Why C++20 is the baseline

The camera service is deployed on Raspberry Pi 4 Model B, not only on desktop Windows. Raspberry Pi 4 uses the 64-bit Cortex-A72 / BCM2711 processor. Current Raspberry Pi OS generations can use different compiler toolchains: Debian Bookworm packages GCC 12.2, while Debian Trixie packages GCC 14.2. C++20 provides the more conservative common baseline; C++23 support varies more by compiler and standard-library implementation.

Recommended deployment environment:

- Raspberry Pi OS 64-bit (AArch64);
- GCC/G++ from the OS repositories, with C++20 support;
- CMake 3.25 or newer;
- system OpenCV and libzmq packages that match the OS architecture.

On Raspberry Pi OS, install the native build dependencies with:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libopencv-dev libzmq3-dev
```

The CMake configure step compiles and links a feature probe for `concepts`, `std::span`, `std::ranges::sort`, `std::numbers`, `std::jthread` and `std::stop_token`. The optional C++23 profile additionally checks `if consteval`. If a probe fails, configuration stops before compiling the camera application.

## Raspberry Pi 4 optimization

The `pi-release` preset enables:

- `CMAKE_BUILD_TYPE=Release`;
- `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON` (configuration fails if OpenCV or libzmq is missing);
- `CAMERA_CPP_CXX_STANDARD=20`;
- `CAMERA_CPP_PI_NATIVE_TUNING=ON`;
- `-mcpu=cortex-a72` for GCC/Clang when the configured target processor is ARM.

This tuning is deliberately specific to the Pi 4. The project does not use `-march=native`, because a build machine's CPU may differ from the deployment board. When `pi-release` is configured on an x86 PC without an ARM toolchain, CMake prints a warning and does not apply ARM-only flags; use it natively on the Pi or configure a suitable cross-compilation toolchain.

The Pi preset sets `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON`; configuration stops if OpenCV or libzmq is missing, so a partial dependency-free build cannot be mistaken for a deployable camera service. For portable host-side tests on a PC without Pi dependencies, use a separate build directory with the default `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF` and `CAMERA_CPP_PI_NATIVE_TUNING=OFF` instead of the Pi preset.

To limit memory pressure during native builds, start with two parallel compile jobs. The commands below build the full test suite before running CTest. For a deployment-only binary build, the temporary deploy script intentionally uses `--target camera_service` and does not build all test executables:

```bash
cmake --preset pi-release
cmake --build --preset pi-release --parallel 2
ctest --preset pi-release
```

## Optional C++23 profile

C++23 can be checked independently on a newer toolchain:

```bash
cmake --preset pi-cxx23-release
cmake --build --preset pi-cxx23-release --parallel 2
ctest --preset pi-cxx23-release
```

Or for a custom build directory:

```bash
cmake -S . -B build-cxx23 \
  -DCMAKE_BUILD_TYPE=Release \
  -DCAMERA_CPP_CXX_STANDARD=23 \
  -DCAMERA_CPP_PI_NATIVE_TUNING=ON
```

CMake checks the C++23 core-language feature `if consteval`. Passing this check does **not** imply that every C++23 standard-library component is available. Avoid making the production camera path depend on facilities such as `std::expected`, `std::print` or newer ranges adaptors until verified against the Pi's actual libstdc++.

## Compiler and generated flags verification

After configuration, check the compiler and flags recorded by CMake:

```bash
c++ --version
cmake -LA -N build | grep -E 'CAMERA_CPP_CXX_STANDARD|CAMERA_CPP_PI_NATIVE_TUNING|CMAKE_BUILD_TYPE'
grep -m 1 -- '-std=c++20' build/compile_commands.json
```

On ARM64 Pi 4 builds, the command line should also contain `-mcpu=cortex-a72`. `CMAKE_EXPORT_COMPILE_COMMANDS=ON` is enabled in the root project.

## Verification boundary

A successful x86 build only verifies the source with the host compiler. It does not prove ARM ABI compatibility, camera-device operation, thermal stability, or the target of 24+ FPS under match load. Those require a native build and timed run on the Raspberry Pi 4 with the actual camera and surrounding robot workload. Record OS release, `uname -m`, `g++ --version`, OpenCV/libzmq versions, RAM size and measured FPS in `docs/VERIFICATION.md`.
