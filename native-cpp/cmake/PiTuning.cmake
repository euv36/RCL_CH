# Optional, architecture-specific tuning for the Raspberry Pi 4 (BCM2711 /
# Cortex-A72). It is enabled by the pi-release preset and remains off for
# Windows/laptop builds. Never use -march=native: it describes the build host,
# not necessarily the Raspberry Pi target.
if(CAMERA_CPP_PI_NATIVE_TUNING)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "CAMERA_CPP_PI_NATIVE_TUNING requires GCC or Clang.")
  elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|arm|armv[0-9].*)$")
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-mcpu=cortex-a72" CAMERA_CPP_HAS_CORTEX_A72_FLAG)
    if(NOT CAMERA_CPP_HAS_CORTEX_A72_FLAG)
      message(FATAL_ERROR "The active ARM compiler does not accept -mcpu=cortex-a72.")
    endif()
    target_compile_options(camera_warnings INTERFACE -mcpu=cortex-a72)
    message(STATUS "Raspberry Pi 4 tuning enabled: -mcpu=cortex-a72")
  else()
    message(WARNING
      "CAMERA_CPP_PI_NATIVE_TUNING is ON, but CMAKE_SYSTEM_PROCESSOR is "
      "'${CMAKE_SYSTEM_PROCESSOR}'. ARM Cortex-A72 flags were not applied. "
      "Configure this preset natively on the Pi or with an ARM64 toolchain file.")
  endif()
endif()
