#pragma once

#include <array>
#include <string>

#include <opencv2/core.hpp>

namespace camera_cpp::laptop {

inline constexpr int kMinRoiSide = 8;
inline constexpr int kMinRoiArea = 64;
inline constexpr int kMinValidPixels = 32;
inline constexpr double kMinValidFraction = 0.60;
inline constexpr int kMinTolerance = 10;
inline constexpr double kMadScale = 3.0 * 1.4826;
inline constexpr int kMaxTolerance = 48;

struct GateSample {
    bool valid = false;
    std::string reason;
    cv::Rect roi;
    int total_pixels = 0;
    int valid_pixels = 0;
    int rejected_pixels = 0;
    std::array<int, 3> median_rgb{};
    std::array<int, 3> mean_rgb{};
    std::array<int, 3> lab_center{};
    std::array<int, 6> lab_range{};
};

// RGB frame, explicit rectangle. Returns a fail-closed sample: valid=false with
// a stable reason when the selection is unusable.
GateSample sample_gate_roi(const cv::Mat& rgb, const cv::Rect& roi);

} // namespace camera_cpp::laptop
