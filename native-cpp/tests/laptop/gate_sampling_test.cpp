#include "../test_checks.hpp"
#include "hsv_color.hpp"
#include "laptop/gate_sampling.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <opencv2/core.hpp>

namespace {

using camera_cpp::laptop::GateSample;

int clamp_int(long value, int low, int high) {
    return static_cast<int>(std::clamp(value, static_cast<long>(low), static_cast<long>(high)));
}

std::array<int, 6> expected_lab_range(const std::array<int, 3>& rgb) {
    const RgbLab lab = rgb_to_lab_u8(static_cast<uint8_t>(rgb[0]),
                                     static_cast<uint8_t>(rgb[1]),
                                     static_cast<uint8_t>(rgb[2]));
    const int l = static_cast<int>(std::lround(lab.L));
    const int a = static_cast<int>(std::lround(lab.A));
    const int b = static_cast<int>(std::lround(lab.B));
    return {
        clamp_int(l - 10, 0, 100),
        clamp_int(l + 10, 0, 100),
        clamp_int(a - 15, -128, 127),
        clamp_int(a + 15, -128, 127),
        clamp_int(b - 15, -128, 127),
        clamp_int(b + 15, -128, 127),
    };
}

std::array<int, 3> expected_lab_center(const std::array<int, 3>& rgb) {
    const RgbLab lab = rgb_to_lab_u8(static_cast<uint8_t>(rgb[0]),
                                     static_cast<uint8_t>(rgb[1]),
                                     static_cast<uint8_t>(rgb[2]));
    return {
        static_cast<int>(std::lround(lab.L)),
        static_cast<int>(std::lround(lab.A)),
        static_cast<int>(std::lround(lab.B)),
    };
}

cv::Mat uniform_patch(int width, int height, const cv::Vec3b& color) {
    return cv::Mat(height, width, CV_8UC3, cv::Scalar(color[0], color[1], color[2]));
}

GateSample sample_uniform(int width, int height, const cv::Vec3b& color) {
    const cv::Mat image = uniform_patch(width, height, color);
    return camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, width, height));
}

void test_uniform_patch_exact() {
    const cv::Vec3b color{200, 10, 10};
    const GateSample sample = sample_uniform(20, 20, color);

    CAMERA_TEST_CHECK(sample.valid);
    CAMERA_TEST_CHECK(sample.reason.empty());
    CAMERA_TEST_CHECK(sample.roi == cv::Rect(0, 0, 20, 20));
    CAMERA_TEST_CHECK(sample.total_pixels == 400);
    CAMERA_TEST_CHECK(sample.valid_pixels == 400);
    CAMERA_TEST_CHECK(sample.rejected_pixels == 0);
    CAMERA_TEST_CHECK((sample.median_rgb == std::array<int, 3>{200, 10, 10}));
    CAMERA_TEST_CHECK((sample.mean_rgb == std::array<int, 3>{200, 10, 10}));
    CAMERA_TEST_CHECK(sample.lab_center == expected_lab_center(sample.mean_rgb));
    CAMERA_TEST_CHECK(sample.lab_range == expected_lab_range(sample.mean_rgb));
}

void test_seventy_thirty_ignores_background() {
    cv::Mat image(10, 10, CV_8UC3);
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            image.at<cv::Vec3b>(y, x) = (y * 10 + x < 70)
                ? cv::Vec3b{200, 10, 10}
                : cv::Vec3b{10, 10, 200};
        }
    }

    const GateSample sample = camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 10, 10));
    CAMERA_TEST_CHECK(sample.valid);
    CAMERA_TEST_CHECK(sample.total_pixels == 100);
    CAMERA_TEST_CHECK(sample.valid_pixels == 70);
    CAMERA_TEST_CHECK(sample.rejected_pixels == 30);
    CAMERA_TEST_CHECK((sample.mean_rgb == std::array<int, 3>{200, 10, 10}));
}

void test_half_half_rejected() {
    cv::Mat image(10, 10, CV_8UC3);
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            image.at<cv::Vec3b>(y, x) = (y * 10 + x < 50)
                ? cv::Vec3b{200, 10, 10}
                : cv::Vec3b{10, 10, 200};
        }
    }

    const GateSample sample = camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 10, 10));
    CAMERA_TEST_CHECK(!sample.valid);
    CAMERA_TEST_CHECK(sample.reason == "non_uniform");
}

void test_sixty_forty_boundary() {
    cv::Mat sixty(10, 10, CV_8UC3);
    cv::Mat fifty_nine(10, 10, CV_8UC3);
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            const int index = y * 10 + x;
            sixty.at<cv::Vec3b>(y, x) = index < 60
                ? cv::Vec3b{200, 10, 10}
                : cv::Vec3b{10, 10, 200};
            fifty_nine.at<cv::Vec3b>(y, x) = index < 59
                ? cv::Vec3b{200, 10, 10}
                : cv::Vec3b{10, 10, 200};
        }
    }

    const GateSample accepted = camera_cpp::laptop::sample_gate_roi(
        sixty, cv::Rect(0, 0, 10, 10));
    CAMERA_TEST_CHECK(accepted.valid);
    CAMERA_TEST_CHECK(accepted.valid_pixels == 60);

    const GateSample rejected = camera_cpp::laptop::sample_gate_roi(
        fifty_nine, cv::Rect(0, 0, 10, 10));
    CAMERA_TEST_CHECK(!rejected.valid);
    CAMERA_TEST_CHECK(rejected.reason == "mixed_region");
}

void test_gradient_rejected_non_uniform() {
    cv::Mat image(20, 20, CV_8UC3);
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            const auto value = static_cast<uint8_t>(x * 12);
            image.at<cv::Vec3b>(y, x) = cv::Vec3b{value, 0, 0};
        }
    }

    const GateSample sample = camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 20, 20));
    CAMERA_TEST_CHECK(!sample.valid);
    CAMERA_TEST_CHECK(sample.reason == "non_uniform");
}

void test_tiny_and_outside() {
    const cv::Mat image = uniform_patch(100, 100, cv::Vec3b{200, 10, 10});

    CAMERA_TEST_CHECK(camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 7, 8)).reason == "too_small");
    CAMERA_TEST_CHECK(camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 8, 7)).reason == "too_small");
    CAMERA_TEST_CHECK(camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 9, 7)).reason == "too_small");
    CAMERA_TEST_CHECK(camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(-20, -20, 10, 10)).reason == "outside_frame");
    CAMERA_TEST_CHECK(camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 8, 8)).valid);
}

void test_clip_roi() {
    const cv::Mat image = uniform_patch(100, 100, cv::Vec3b{200, 10, 10});
    const GateSample sample = camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(90, 90, 20, 20));
    CAMERA_TEST_CHECK(sample.valid);
    CAMERA_TEST_CHECK(sample.roi == cv::Rect(90, 90, 10, 10));
    CAMERA_TEST_CHECK(sample.total_pixels == 100);
    CAMERA_TEST_CHECK(sample.valid_pixels == 100);
}

void test_bad_type() {
    const cv::Mat image(10, 10, CV_8UC1, cv::Scalar(10));
    const GateSample sample = camera_cpp::laptop::sample_gate_roi(
        image, cv::Rect(0, 0, 10, 10));
    CAMERA_TEST_CHECK(!sample.valid);
    CAMERA_TEST_CHECK(sample.reason == "bad_type");
}

void test_even_median_average() {
    cv::Mat even(8, 8, CV_8UC3);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int index = y * 8 + x;
            const int value = index < 32 ? 10 : 20;
            even.at<cv::Vec3b>(y, x) = cv::Vec3b{
                static_cast<uint8_t>(value),
                static_cast<uint8_t>(value),
                static_cast<uint8_t>(value)};
        }
    }
    const GateSample even_sample = camera_cpp::laptop::sample_gate_roi(
        even, cv::Rect(0, 0, 8, 8));
    CAMERA_TEST_CHECK(even_sample.valid);
    CAMERA_TEST_CHECK((even_sample.median_rgb == std::array<int, 3>{15, 15, 15}));
    CAMERA_TEST_CHECK((even_sample.mean_rgb == std::array<int, 3>{15, 15, 15}));
    CAMERA_TEST_CHECK(even_sample.valid_pixels == 64);

    cv::Mat odd(9, 9, CV_8UC3);
    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 9; ++x) {
            const int index = y * 9 + x;
            const int value = index < 27 ? 10 : (index < 54 ? 20 : 30);
            odd.at<cv::Vec3b>(y, x) = cv::Vec3b{
                static_cast<uint8_t>(value),
                static_cast<uint8_t>(value),
                static_cast<uint8_t>(value)};
        }
    }
    const GateSample odd_sample = camera_cpp::laptop::sample_gate_roi(
        odd, cv::Rect(0, 0, 9, 9));
    CAMERA_TEST_CHECK(odd_sample.valid);
    CAMERA_TEST_CHECK((odd_sample.median_rgb == std::array<int, 3>{20, 20, 20}));
    CAMERA_TEST_CHECK((odd_sample.mean_rgb == std::array<int, 3>{20, 20, 20}));
    CAMERA_TEST_CHECK(odd_sample.valid_pixels == 81);
}

void test_lab_range_from_mean() {
    const std::array<int, 3> rgb{200, 10, 10};
    const GateSample sample = sample_uniform(20, 20, cv::Vec3b{200, 10, 10});
    CAMERA_TEST_CHECK(sample.lab_center == expected_lab_center(rgb));
    CAMERA_TEST_CHECK(sample.lab_range == expected_lab_range(rgb));
}

} // namespace

int main() {
    test_uniform_patch_exact();
    test_seventy_thirty_ignores_background();
    test_half_half_rejected();
    test_sixty_forty_boundary();
    test_gradient_rejected_non_uniform();
    test_tiny_and_outside();
    test_clip_roi();
    test_bad_type();
    test_even_median_average();
    test_lab_range_from_mean();
    return 0;
}
