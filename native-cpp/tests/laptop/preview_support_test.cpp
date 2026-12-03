#include "laptop/preview_support.hpp"

#include "../test_checks.hpp"

#include <cstdint>
#include <iostream>

using camera_cpp::laptop::RgbaImage;
using camera_cpp::laptop::bgr_to_rgba;
using camera_cpp::laptop::fit_rect;
using camera_cpp::laptop::map_preview_selection;
using camera_cpp::laptop::preview_point_to_image;

int main() {
    cv::Mat bgr(1, 2, CV_8UC3);
    bgr.at<cv::Vec3b>(0, 0) = cv::Vec3b(10, 20, 30);  // B, G, R
    bgr.at<cv::Vec3b>(0, 1) = cv::Vec3b(40, 50, 60);

    const RgbaImage image = bgr_to_rgba(bgr);
    CAMERA_TEST_CHECK(image.width == 2);
    CAMERA_TEST_CHECK(image.height == 1);
    CAMERA_TEST_CHECK(image.pixels.size() == 8U);
    CAMERA_TEST_CHECK(image.pixels[0] == 30U);
    CAMERA_TEST_CHECK(image.pixels[1] == 20U);
    CAMERA_TEST_CHECK(image.pixels[2] == 10U);
    CAMERA_TEST_CHECK(image.pixels[3] == 255U);
    CAMERA_TEST_CHECK(image.pixels[4] == 60U);
    CAMERA_TEST_CHECK(image.pixels[6] == 40U);

    const RgbaImage empty = bgr_to_rgba(cv::Mat{});
    CAMERA_TEST_CHECK(empty.width == 0);
    CAMERA_TEST_CHECK(empty.height == 0);
    CAMERA_TEST_CHECK(empty.pixels.empty());

    const camera_cpp::laptop::PreviewRect wide = fit_rect(800, 600, 720, 1280);
    CAMERA_TEST_CHECK(wide.w > 0 && wide.h > 0);
    CAMERA_TEST_CHECK(wide.x >= 0 && wide.y >= 0);
    CAMERA_TEST_CHECK(wide.x + wide.w <= 800);
    CAMERA_TEST_CHECK(wide.y + wide.h <= 600);
    CAMERA_TEST_CHECK(wide.h == 600);
    CAMERA_TEST_CHECK(wide.w > 330 && wide.w < 345);

    const camera_cpp::laptop::PreviewRect tall = fit_rect(400, 800, 720, 1280);
    CAMERA_TEST_CHECK(tall.w > 0 && tall.h > 0);
    CAMERA_TEST_CHECK(tall.x >= 0 && tall.y >= 0);
    CAMERA_TEST_CHECK(tall.x + tall.w <= 400);
    CAMERA_TEST_CHECK(tall.y + tall.h <= 800);
    CAMERA_TEST_CHECK(tall.w == 400);

    const camera_cpp::laptop::PreviewRect fitted = fit_rect(468, 520, 720, 1280);
    int ix = -1, iy = -1;
    CAMERA_TEST_CHECK(preview_point_to_image(fitted, fitted.x, fitted.y, 720, 1280, ix, iy));
    CAMERA_TEST_CHECK(ix == 0 && iy == 0);
    CAMERA_TEST_CHECK(!preview_point_to_image(fitted, fitted.x - 1, fitted.y, 720, 1280, ix, iy));
    CAMERA_TEST_CHECK(preview_point_to_image(fitted, fitted.x + fitted.w - 1, fitted.y + fitted.h - 1, 720, 1280, ix, iy));
    CAMERA_TEST_CHECK(ix >= 0 && ix < 720);
    CAMERA_TEST_CHECK(iy >= 0 && iy < 1280);

    const auto forward = map_preview_selection(
        fitted, cv::Point{fitted.x + 10, fitted.y + 20},
        cv::Point{fitted.x + 50, fitted.y + 60}, 720, 1280);
    const auto reverse = map_preview_selection(
        fitted, cv::Point{fitted.x + 50, fitted.y + 60},
        cv::Point{fitted.x + 10, fitted.y + 20}, 720, 1280);
    CAMERA_TEST_CHECK(forward.ok);
    CAMERA_TEST_CHECK(reverse.ok);
    CAMERA_TEST_CHECK((forward.rect == reverse.rect));
    CAMERA_TEST_CHECK(forward.rect.width > 0 && forward.rect.height > 0);

    const auto full = map_preview_selection(
        camera_cpp::laptop::PreviewRect{0, 0, 720, 1280},
        cv::Point{0, 0}, cv::Point{719, 1279}, 720, 1280);
    CAMERA_TEST_CHECK(full.ok);
    CAMERA_TEST_CHECK((full.rect == cv::Rect{0, 0, 720, 1280}));

    const auto real = map_preview_selection(
        fitted, cv::Point{fitted.x, fitted.y},
        cv::Point{fitted.x + fitted.w - 1, fitted.y + fitted.h - 1}, 720, 1280);
    CAMERA_TEST_CHECK(real.ok);
    CAMERA_TEST_CHECK(real.rect.x == 0 && real.rect.y == 0);
    CAMERA_TEST_CHECK(real.rect.width > 0 && real.rect.height > 0);
    CAMERA_TEST_CHECK(real.rect.x + real.rect.width <= 720);
    CAMERA_TEST_CHECK(real.rect.y + real.rect.height <= 1280);

    const auto clipped = map_preview_selection(
        camera_cpp::laptop::PreviewRect{0, 0, 100, 100},
        cv::Point{80, 80}, cv::Point{99, 99}, 50, 50);
    CAMERA_TEST_CHECK(clipped.ok);
    CAMERA_TEST_CHECK((clipped.rect == cv::Rect{40, 40, 10, 10}));

    const auto outside = map_preview_selection(
        fitted, cv::Point{fitted.x - 1, fitted.y},
        cv::Point{fitted.x + 20, fitted.y + 20}, 720, 1280);
    CAMERA_TEST_CHECK(!outside.ok);
    CAMERA_TEST_CHECK(outside.reason == "outside_preview");

    const auto zero = map_preview_selection(
        fitted, cv::Point{fitted.x + 10, fitted.y + 10},
        cv::Point{fitted.x + 10, fitted.y + 10}, 720, 1280);
    CAMERA_TEST_CHECK(zero.ok);
    CAMERA_TEST_CHECK(zero.rect.width == 1 && zero.rect.height == 1);

    const auto empty_image = map_preview_selection(
        fitted, cv::Point{fitted.x, fitted.y},
        cv::Point{fitted.x + 10, fitted.y + 10}, 0, 1280);
    CAMERA_TEST_CHECK(!empty_image.ok);
    CAMERA_TEST_CHECK(empty_image.reason == "empty");

    return 0;
}
