#include "gate_sampling.hpp"

#include "hsv_color.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

namespace camera_cpp::laptop {
namespace {

int median_channel(std::vector<int> values) {
    if (values.empty()) {
        return 0;
    }
    const std::size_t middle = values.size() / 2;
    std::nth_element(values.begin(), values.begin() + middle, values.end());
    const int upper = values[middle];
    if (values.size() % 2 != 0) {
        return upper;
    }
    std::nth_element(values.begin(), values.begin() + middle - 1, values.end());
    const int lower = values[middle - 1];
    return static_cast<int>(std::lround((lower + upper) / 2.0));
}

int mad_channel(const std::vector<int>& values, int median) {
    std::vector<int> deviations;
    deviations.reserve(values.size());
    for (const int value : values) {
        deviations.push_back(std::abs(value - median));
    }
    return median_channel(std::move(deviations));
}

int rounded_mean(long long sum, int count) {
    if (count <= 0) {
        return 0;
    }
    const auto value = static_cast<int>(std::lround(
        static_cast<double>(sum) / static_cast<double>(count)));
    return std::clamp(value, 0, 255);
}

} // namespace

GateSample sample_gate_roi(const cv::Mat& rgb, const cv::Rect& roi) {
    GateSample sample;
    if (rgb.type() != CV_8UC3) {
        sample.reason = "bad_type";
        return sample;
    }

    const cv::Rect frame_bounds(0, 0, rgb.cols, rgb.rows);
    const cv::Rect clipped = roi & frame_bounds;
    sample.roi = clipped;
    if (clipped.width <= 0 || clipped.height <= 0) {
        sample.reason = "outside_frame";
        return sample;
    }

    sample.total_pixels = clipped.width * clipped.height;
    if (clipped.width < kMinRoiSide || clipped.height < kMinRoiSide ||
        sample.total_pixels < kMinRoiArea) {
        sample.reason = "too_small";
        return sample;
    }

    std::vector<int> red;
    std::vector<int> green;
    std::vector<int> blue;
    red.reserve(static_cast<std::size_t>(sample.total_pixels));
    green.reserve(static_cast<std::size_t>(sample.total_pixels));
    blue.reserve(static_cast<std::size_t>(sample.total_pixels));
    for (int y = clipped.y; y < clipped.y + clipped.height; ++y) {
        for (int x = clipped.x; x < clipped.x + clipped.width; ++x) {
            const cv::Vec3b pixel = rgb.at<cv::Vec3b>(y, x);
            red.push_back(pixel[0]);
            green.push_back(pixel[1]);
            blue.push_back(pixel[2]);
        }
    }

    sample.median_rgb = {
        median_channel(red),
        median_channel(green),
        median_channel(blue),
    };

    const std::array<int, 3> tolerances{
        std::max(kMinTolerance, static_cast<int>(std::lround(
            kMadScale * mad_channel(red, sample.median_rgb[0])))),
        std::max(kMinTolerance, static_cast<int>(std::lround(
            kMadScale * mad_channel(green, sample.median_rgb[1])))),
        std::max(kMinTolerance, static_cast<int>(std::lround(
            kMadScale * mad_channel(blue, sample.median_rgb[2])))),
    };
    if (tolerances[0] > kMaxTolerance || tolerances[1] > kMaxTolerance ||
        tolerances[2] > kMaxTolerance) {
        sample.reason = "non_uniform";
        sample.rejected_pixels = sample.total_pixels;
        return sample;
    }

    std::array<long long, 3> sums{0, 0, 0};
    for (std::size_t index = 0; index < red.size(); ++index) {
        if (std::abs(red[index] - sample.median_rgb[0]) > tolerances[0] ||
            std::abs(green[index] - sample.median_rgb[1]) > tolerances[1] ||
            std::abs(blue[index] - sample.median_rgb[2]) > tolerances[2]) {
            continue;
        }
        sums[0] += red[index];
        sums[1] += green[index];
        sums[2] += blue[index];
        ++sample.valid_pixels;
    }

    sample.rejected_pixels = sample.total_pixels - sample.valid_pixels;
    if (sample.valid_pixels < kMinValidPixels) {
        sample.reason = "not_enough_valid_pixels";
        return sample;
    }
    if (sample.valid_pixels * 100 <
        static_cast<int>(std::lround(kMinValidFraction * sample.total_pixels * 100.0))) {
        sample.reason = "mixed_region";
        return sample;
    }

    sample.mean_rgb = {
        rounded_mean(sums[0], sample.valid_pixels),
        rounded_mean(sums[1], sample.valid_pixels),
        rounded_mean(sums[2], sample.valid_pixels),
    };

    const RgbLab lab = rgb_to_lab_u8(static_cast<uint8_t>(sample.mean_rgb[0]),
                                     static_cast<uint8_t>(sample.mean_rgb[1]),
                                     static_cast<uint8_t>(sample.mean_rgb[2]));
    sample.lab_center = {
        static_cast<int>(std::lround(lab.L)),
        static_cast<int>(std::lround(lab.A)),
        static_cast<int>(std::lround(lab.B)),
    };
    sample.lab_range = {
        std::clamp(sample.lab_center[0] - 10, 0, 100),
        std::clamp(sample.lab_center[0] + 10, 0, 100),
        std::clamp(sample.lab_center[1] - 15, -128, 127),
        std::clamp(sample.lab_center[1] + 15, -128, 127),
        std::clamp(sample.lab_center[2] - 15, -128, 127),
        std::clamp(sample.lab_center[2] + 15, -128, 127),
    };
    sample.valid = true;
    return sample;
}

} // namespace camera_cpp::laptop
