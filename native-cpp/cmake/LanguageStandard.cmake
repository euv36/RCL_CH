# Verify that the selected compiler + standard library really support the
# language/library baseline. This catches stale or incorrectly configured
# toolchains during CMake configure instead of much later in a source build.
include(CheckCXXSourceCompiles)

unset(CAMERA_CPP_CXX_STANDARD_FEATURE_CHECK CACHE)
set(CMAKE_REQUIRED_LIBRARIES Threads::Threads)

if(CAMERA_CPP_CXX_STANDARD STREQUAL "20")
  check_cxx_source_compiles([=[
    #include <algorithm>
    #include <array>
    #include <concepts>
    #include <numbers>
    #include <ranges>
    #include <span>
    #include <stop_token>
    #include <thread>

    template <typename T>
    concept Addable = requires(T left, T right) { left + right; };

    static_assert(Addable<int>);

    int main() {
      std::array<int, 2> values{2, 1};
      std::span<int> view{values};
      std::ranges::sort(view);
      std::jthread worker([](std::stop_token token) {
        (void)token.stop_requested();
      });
      worker.request_stop();
      return view.front() == 1 && std::numbers::pi_v<double> > 3.0 ? 0 : 1;
    }
  ]=] CAMERA_CPP_CXX_STANDARD_FEATURE_CHECK)
elseif(CAMERA_CPP_CXX_STANDARD STREQUAL "23")
  check_cxx_source_compiles([=[
    #include <algorithm>
    #include <array>
    #include <numbers>
    #include <ranges>
    #include <span>
    #include <stop_token>
    #include <thread>

    #if !defined(__cpp_if_consteval) || __cpp_if_consteval < 202106L
    #error "The selected compiler does not implement the C++23 if consteval feature"
    #endif

    consteval int compile_time_value() { return 42; }

    constexpr int selected_value() {
      if consteval {
        return compile_time_value();
      } else {
        return 0;
      }
    }

    static_assert(selected_value() == 42);

    int main() {
      std::array<int, 2> values{2, 1};
      std::span<int> view{values};
      std::ranges::sort(view);
      std::jthread worker([](std::stop_token token) {
        (void)token.stop_requested();
      });
      worker.request_stop();
      return selected_value() == 42 && std::numbers::pi_v<double> > 3.0
                 && view.front() == 1 ? 0 : 1;
    }
  ]=] CAMERA_CPP_CXX_STANDARD_FEATURE_CHECK)
endif()

unset(CMAKE_REQUIRED_LIBRARIES)

if(NOT CAMERA_CPP_CXX_STANDARD_FEATURE_CHECK)
  if(CAMERA_CPP_CXX_STANDARD STREQUAL "20")
    message(FATAL_ERROR
      "The selected compiler/standard library does not pass the C++20 feature check. "
      "Use a newer GCC/Clang toolchain or select a compatible compiler.")
  else()
    message(FATAL_ERROR
      "The selected compiler does not pass the C++23 feature check. "
      "Use a newer GCC/Clang toolchain or configure with -DCAMERA_CPP_CXX_STANDARD=20.")
  endif()
endif()

message(STATUS "camera_cpp language standard: C++${CAMERA_CPP_CXX_STANDARD}")
