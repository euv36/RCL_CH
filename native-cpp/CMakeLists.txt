cmake_minimum_required(VERSION 3.25)
project(camera_cpp LANGUAGES CXX)

# C++20 is the production baseline for the Raspberry Pi 4 camera service.
# C++23 is available as an explicit opt-in for compilers that pass the feature check.
set(CAMERA_CPP_CXX_STANDARD "20" CACHE STRING "C++ language standard (20 or 23)")
set_property(CACHE CAMERA_CPP_CXX_STANDARD PROPERTY STRINGS 20 23)
if(NOT CAMERA_CPP_CXX_STANDARD STREQUAL "20" AND NOT CAMERA_CPP_CXX_STANDARD STREQUAL "23")
  message(FATAL_ERROR "CAMERA_CPP_CXX_STANDARD must be 20 or 23 (got '${CAMERA_CPP_CXX_STANDARD}').")
endif()

set(CMAKE_CXX_STANDARD "${CAMERA_CPP_CXX_STANDARD}")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CAMERA_CPP_REQUIRE_RUNTIME_DEPS "Fail configuration when OpenCV or libzmq is missing" OFF)
option(CAMERA_CPP_PI_NATIVE_TUNING "Tune generated code for Raspberry Pi 4 Cortex-A72" OFF)
option(BUILD_TESTING "Build the test suite" ON)
include(GNUInstallDirs)
find_package(Threads REQUIRED)

# Find the thread runtime before probing std::jthread in the standard library.
include(cmake/LanguageStandard.cmake)

include(cmake/Warnings.cmake)
include(cmake/PiTuning.cmake)
include(cmake/Dependencies.cmake)
include(cmake/LaptopDependencies.cmake)

if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(src)

  add_executable(kCameraCppLaptopDependencyGateTest tests/laptop/dependency_gate_test.cpp)
  target_link_libraries(kCameraCppLaptopDependencyGateTest PRIVATE camera_warnings)
  target_compile_definitions(kCameraCppLaptopDependencyGateTest PRIVATE
    CAMERA_CPP_HAS_LAPTOP_DEPS=${CAMERA_CPP_LAPTOP_DEPS_VALUE}
    CAMERA_CPP_HAS_VENDORED_IMGUI=${CAMERA_CPP_HAS_VENDORED_IMGUI})
  if(CAMERA_CPP_HAS_LAPTOP_DEPS AND TARGET camera_imgui)
    target_link_libraries(kCameraCppLaptopDependencyGateTest PRIVATE camera_imgui)
  endif()
  add_test(NAME laptop_dependency_gate COMMAND kCameraCppLaptopDependencyGateTest)
  set_tests_properties(laptop_dependency_gate PROPERTIES SKIP_RETURN_CODE 77)
else()
  add_subdirectory(src)
endif()

if(TARGET camera_service)
  install(TARGETS camera_service RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
