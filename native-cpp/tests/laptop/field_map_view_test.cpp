#include "laptop/field_map_view.hpp"
#include "laptop/field_map_model.hpp"

#include "../test_checks.hpp"

#include <opencv2/core.hpp>

using namespace camera_cpp::laptop;

int main() {
    const auto profile = make_rcj_2026_field_preview_profile();
    FieldMapModelInput input;
    input.profile = &profile;
    input.profile_preview_only = true;
    const auto model = build_field_map_model(input);
    const auto layout = fit_field_map(profile, {0, 0, 960, 720});
    cv::Mat canvas(720, 960, CV_8UC3, cv::Scalar(0, 0, 0));
    render_field_map(canvas, profile, model, layout, true);
    CAMERA_TEST_CHECK(!canvas.empty());
    CAMERA_TEST_CHECK(canvas.cols == 960 && canvas.rows == 720);
    CAMERA_TEST_CHECK(canvas.at<cv::Vec3b>(360, 480) != cv::Vec3b(0, 0, 0));
    return 0;
}
