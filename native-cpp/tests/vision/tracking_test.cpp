#include "vision/tracking.hpp"

#include <cmath>
#include <string>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "../test_checks.hpp"

using camera_cpp::GateThreshold;
using camera_cpp::PixelColorOrder;
using camera_cpp::TrackInput;
using camera_cpp::TrackingEngine;
using camera_cpp::track_gates;

namespace {

cv::Vec3b lab_for_rgb(cv::Vec3b rgb) {
    cv::Mat pixel(1, 1, CV_8UC3, rgb);
    cv::cvtColor(pixel, pixel, cv::COLOR_RGB2Lab);
    return pixel.at<cv::Vec3b>(0, 0);
}

GateThreshold threshold_for_rgb(cv::Vec3b rgb) {
    const cv::Vec3b lab = lab_for_rgb(rgb);
    GateThreshold threshold;
    threshold.l_min = std::max(0, static_cast<int>(lab[0]) - 30);
    threshold.l_max = std::min(255, static_cast<int>(lab[0]) + 30);
    threshold.a_min = std::max(0, static_cast<int>(lab[1]) - 40);
    threshold.a_max = std::min(255, static_cast<int>(lab[1]) + 40);
    threshold.b_min = std::max(0, static_cast<int>(lab[2]) - 40);
    threshold.b_max = std::min(255, static_cast<int>(lab[2]) + 40);
    threshold.configured = true;
    return threshold;
}

cv::Mat synthetic_yellow_gate() {
    cv::Mat image(720, 1280, CV_8UC3, cv::Scalar(25, 25, 30));
    cv::rectangle(image, cv::Rect(900, 285, 110, 150), cv::Scalar(255, 255, 0), cv::FILLED);
    return image;
}

cv::Mat synthetic_field_with_boundary_gate() {
    // BGR image: green field ellipse, a blue gate straddling its edge, and a
    // same-colour distractor outside the wall/field region.
    cv::Mat image(360, 640, CV_8UC3, cv::Scalar(18, 18, 18));
    cv::ellipse(image, cv::Point(320, 180), cv::Size(250, 140), 0.0, 0.0, 360.0,
                cv::Scalar(102, 153, 145), cv::FILLED);
    cv::rectangle(image, cv::Rect(62, 130, 58, 72), cv::Scalar(191, 158, 116), cv::FILLED);
    cv::rectangle(image, cv::Rect(12, 135, 28, 60), cv::Scalar(191, 158, 116), cv::FILLED);
    return image;
}

void test_field_diagnostics_metadata() {
    cv::Mat scene = synthetic_field_with_boundary_gate();
    TrackingEngine engine;
    TrackInput input;
    input.portrait_rgb = &scene;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    engine.track(input);
    const auto diag = engine.last_field_region();
    CAMERA_TEST_CHECK(diag.valid);
    CAMERA_TEST_CHECK(diag.candidate_pixels > 0);
    CAMERA_TEST_CHECK(diag.processing_width == 160);
    CAMERA_TEST_CHECK(diag.processing_height == 90);
    CAMERA_TEST_CHECK(std::string(diag.color_order) == "BGR");
}

void test_invalid_input_after_valid_frame() {
    cv::Mat scene = synthetic_field_with_boundary_gate();
    TrackingEngine engine;
    TrackInput field_input;
    field_input.portrait_rgb = &scene;
    field_input.color_order = PixelColorOrder::BGR;
    field_input.field_region.enabled = true;
    field_input.field_region.boundary_margin_px = 24;
    field_input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));
    engine.track(field_input);
    CAMERA_TEST_CHECK(engine.last_field_region().valid);

    const auto expect_invalid = [&](const cv::Mat& frame) {
        TrackInput invalid = field_input;
        invalid.portrait_rgb = &frame;
        const auto results = engine.track(invalid);
        const auto diag = engine.last_field_region();
        CAMERA_TEST_CHECK(!diag.valid);
        CAMERA_TEST_CHECK(std::string(diag.reason) == "invalid_input");
        CAMERA_TEST_CHECK(diag.candidate_pixels == 0);
        CAMERA_TEST_CHECK(diag.processing_width == 0);
        CAMERA_TEST_CHECK(diag.processing_height == 0);
        CAMERA_TEST_CHECK(engine.field_candidate_mask().empty());
        CAMERA_TEST_CHECK(engine.component_mask(0).empty());
        CAMERA_TEST_CHECK(results[0].fragments.empty());
        CAMERA_TEST_CHECK(!results[0].held);
    };

    const cv::Mat empty;
    expect_invalid(empty);
    const cv::Mat gray(360, 640, CV_8UC1, cv::Scalar(80));
    expect_invalid(gray);
    TrackInput null_input = field_input;
    null_input.portrait_rgb = nullptr;
    const auto null_results = engine.track(null_input);
    CAMERA_TEST_CHECK(std::string(engine.last_field_region().reason) == "invalid_input");
    CAMERA_TEST_CHECK(null_results[0].fragments.empty());

    TrackInput disabled = field_input;
    disabled.field_region.enabled = false;
    engine.track(disabled);
    const auto disabled_diag = engine.last_field_region();
    CAMERA_TEST_CHECK(disabled_diag.valid);
    CAMERA_TEST_CHECK(std::string(disabled_diag.reason) == "disabled");
    CAMERA_TEST_CHECK(engine.field_candidate_mask().empty());
}

void test_invalid_roi_clears_held_gate_on_same_engine() {
    cv::Mat field_scene = synthetic_field_with_boundary_gate();
    // Pure grey wall: no A-range candidates, so the ROI fails with
    // field_surface_not_found; the gate-coloured wall case is covered by T2.
    cv::Mat wall(360, 640, CV_8UC3, cv::Scalar(80, 80, 80));

    TrackingEngine engine;
    TrackInput input;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    std::array<camera_cpp::GateTrackResult, 3> found{};
    for (int i = 0; i < 3; ++i) {
        input.portrait_rgb = &field_scene;
        found = engine.track(input);
    }
    CAMERA_TEST_CHECK(engine.last_field_region().valid);
    CAMERA_TEST_CHECK(found[0].found || found[0].held);

    input.portrait_rgb = &wall;
    const auto cleared = engine.track(input);
    CAMERA_TEST_CHECK(!engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(engine.last_field_region().reason) ==
                      "field_surface_not_found");
    CAMERA_TEST_CHECK(cleared[0].fragments.empty());
    CAMERA_TEST_CHECK(!cleared[0].found);
    CAMERA_TEST_CHECK(!cleared[0].held);
}

void test_field_coverage_bounds() {
    TrackInput input;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    cv::Mat low(360, 640, CV_8UC3, cv::Scalar(18, 18, 18));
    cv::ellipse(low, cv::Point(320, 180), cv::Size(40, 30), 0, 0, 360,
                cv::Scalar(102, 153, 145), cv::FILLED);
    TrackingEngine low_engine;
    input.portrait_rgb = &low;
    low_engine.track(input);
    CAMERA_TEST_CHECK(!low_engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(low_engine.last_field_region().reason) ==
                      "field_surface_coverage_out_of_range");

    cv::Mat high(360, 640, CV_8UC3, cv::Scalar(102, 153, 145));
    TrackingEngine high_engine;
    input.portrait_rgb = &high;
    high_engine.track(input);
    CAMERA_TEST_CHECK(!high_engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(high_engine.last_field_region().reason) ==
                      "field_surface_coverage_out_of_range");
}

void test_histogram_contract_failure_is_reported() {
    cv::Mat scene = synthetic_field_with_boundary_gate();
    TrackingEngine engine;
    TrackInput input;
    input.portrait_rgb = &scene;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    std::array<camera_cpp::GateTrackResult, 3> found{};
    for (int i = 0; i < 3; ++i) found = engine.track(input);
    CAMERA_TEST_CHECK(engine.last_field_region().valid);
    CAMERA_TEST_CHECK(found[0].found || found[0].held);

    // inRange saturates high=300 to 255, but the histogram contract only
    // accepts [0,255]; the engine must fail closed on the contract, not track.
    input.field_region.a_search_max = 300;
    const auto results = engine.track(input);
    const auto diag = engine.last_field_region();
    CAMERA_TEST_CHECK(!diag.valid);
    CAMERA_TEST_CHECK(std::string(diag.reason) == "field_surface_histogram_invalid");
    CAMERA_TEST_CHECK(engine.field_candidate_mask().empty());
    CAMERA_TEST_CHECK(engine.component_mask(0).empty());
    CAMERA_TEST_CHECK(results[0].fragments.empty());
    CAMERA_TEST_CHECK(!results[0].found);
    CAMERA_TEST_CHECK(!results[0].held);
}

void test_real_field_fixtures() {
    struct Fixture {
        const char* name;
        float expected_coverage;
    };
    const Fixture fixtures[] = {
        {"field_01_blue_gate_upper_left.jpg", 0.482895F},
        {"field_02_blue_gate_upper_right.jpg", 0.523932F},
        {"field_03_two_gates_left_right.jpg", 0.503437F},
    };

    for (const auto& fixture : fixtures) {
        const std::string path =
            std::string(CAMERA_TEST_DATA_DIR) + "/gate_field_samples/" + fixture.name;
        const cv::Mat source = cv::imread(path, cv::IMREAD_COLOR);
        CAMERA_TEST_CHECK(!source.empty());

        cv::Mat frame;
        cv::resize(source, frame, cv::Size(640, 360), 0, 0, cv::INTER_AREA);

        TrackingEngine engine;
        TrackInput input;
        input.portrait_rgb = &frame;
        input.color_order = PixelColorOrder::BGR;
        input.field_region.enabled = true;
        input.field_region.boundary_margin_px = 24;
        input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

        engine.track(input);
        const auto diag = engine.last_field_region();
        CAMERA_TEST_CHECK(diag.valid);
        CAMERA_TEST_CHECK(std::string(diag.reason) == "active");
        CAMERA_TEST_CHECK(std::abs(diag.lab_a_mode - 116) <= 1);
        CAMERA_TEST_CHECK(std::abs(diag.lab_b_mode - 154) <= 1);
        CAMERA_TEST_CHECK(std::abs(diag.coverage - fixture.expected_coverage) <= 0.02F);
        CAMERA_TEST_CHECK(diag.boundary_margin_px == 24);

        const cv::Mat& mask = engine.field_candidate_mask();
        CAMERA_TEST_CHECK(!mask.empty());
        const cv::Rect corners[] = {
            {0, 0, 30, 30}, {610, 0, 30, 30},
            {0, 330, 30, 30}, {610, 330, 30, 30},
        };
        for (const auto& corner : corners) {
            const float accepted =
                static_cast<float>(cv::countNonZero(mask(corner))) / 900.0F;
            CAMERA_TEST_CHECK(accepted <= 0.05F);
        }
    }
}

void test_bgr_rgb_parity() {
    cv::Mat bgr = synthetic_field_with_boundary_gate();
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);

    TrackingEngine bgr_engine;
    TrackingEngine rgb_engine;
    TrackInput input;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    input.portrait_rgb = &bgr;
    input.color_order = PixelColorOrder::BGR;
    bgr_engine.track(input);
    input.portrait_rgb = &rgb;
    input.color_order = PixelColorOrder::RGB;
    rgb_engine.track(input);

    const auto bgr_diag = bgr_engine.last_field_region();
    const auto rgb_diag = rgb_engine.last_field_region();
    CAMERA_TEST_CHECK(bgr_diag.valid);
    CAMERA_TEST_CHECK(rgb_diag.valid);
    CAMERA_TEST_CHECK(bgr_diag.lab_a_mode == rgb_diag.lab_a_mode);
    CAMERA_TEST_CHECK(bgr_diag.lab_b_mode == rgb_diag.lab_b_mode);
    CAMERA_TEST_CHECK(std::abs(bgr_diag.coverage - rgb_diag.coverage) <= 0.0001F);
    CAMERA_TEST_CHECK(cv::norm(bgr_engine.field_candidate_mask(),
                               rgb_engine.field_candidate_mask(),
                               cv::NORM_INF) == 0.0);
}

void test_scale_and_rotation_consistency() {
    cv::Mat bgr = synthetic_field_with_boundary_gate();
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);

    cv::Mat rotated;
    cv::rotate(rgb, rotated, cv::ROTATE_90_COUNTERCLOCKWISE);
    cv::Mat portrait;
    cv::resize(rotated, portrait, cv::Size(720, 1280), 0, 0, cv::INTER_LINEAR);

    TrackingEngine base_engine;
    TrackingEngine portrait_engine;
    TrackInput input;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    input.portrait_rgb = &bgr;
    input.color_order = PixelColorOrder::BGR;
    base_engine.track(input);
    input.portrait_rgb = &portrait;
    input.color_order = PixelColorOrder::RGB;
    portrait_engine.track(input);

    const auto base_diag = base_engine.last_field_region();
    const auto portrait_diag = portrait_engine.last_field_region();
    CAMERA_TEST_CHECK(base_diag.valid);
    CAMERA_TEST_CHECK(portrait_diag.valid);
    CAMERA_TEST_CHECK(base_diag.lab_a_mode == portrait_diag.lab_a_mode);
    CAMERA_TEST_CHECK(base_diag.lab_b_mode == portrait_diag.lab_b_mode);
    CAMERA_TEST_CHECK(portrait_diag.boundary_margin_px == 48);
    CAMERA_TEST_CHECK(std::abs(base_diag.coverage - portrait_diag.coverage) <= 0.02F);
}

void test_gain_and_channel_envelope() {
    const char* files[] = {
        "field_01_blue_gate_upper_left.jpg",
        "field_02_blue_gate_upper_right.jpg",
        "field_03_two_gates_left_right.jpg",
    };
    for (const char* name : files) {
        const std::string path =
            std::string(CAMERA_TEST_DATA_DIR) + "/gate_field_samples/" + name;
        const cv::Mat source = cv::imread(path, cv::IMREAD_COLOR);
        CAMERA_TEST_CHECK(!source.empty());
        cv::Mat base;
        cv::resize(source, base, cv::Size(640, 360), 0, 0, cv::INTER_AREA);

        auto check_frame = [](const cv::Mat& frame) {
            TrackingEngine engine;
            TrackInput input;
            input.portrait_rgb = &frame;
            input.color_order = PixelColorOrder::BGR;
            input.field_region.enabled = true;
            input.field_region.boundary_margin_px = 24;
            input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));
            engine.track(input);
            const auto diag = engine.last_field_region();
            CAMERA_TEST_CHECK(diag.valid);
            CAMERA_TEST_CHECK(diag.coverage >= 0.40F);
            CAMERA_TEST_CHECK(diag.coverage <= 0.60F);
        };

        for (float gain : {0.8F, 1.2F}) {
            cv::Mat gained;
            base.convertTo(gained, -1, gain);
            check_frame(gained);
        }

        std::vector<cv::Mat> channels;
        cv::split(base, channels);
        for (int channel : {0, 2}) {
            for (float gain : {0.9F, 1.1F}) {
                std::vector<cv::Mat> modified = channels;
                cv::Mat scaled;
                modified[channel].convertTo(scaled, -1, gain);
                modified[channel] = scaled;
                cv::Mat changed;
                cv::merge(modified, changed);
                check_frame(changed);
            }
        }
    }
}

} // namespace

int main() {
    TrackInput empty;
    auto none = track_gates(empty);
    for (const auto& result : none) {
        CAMERA_TEST_CHECK(!result.enabled);
        CAMERA_TEST_CHECK(!result.found);
        CAMERA_TEST_CHECK(!result.held);
        CAMERA_TEST_CHECK(result.mask.empty());
    }

    cv::Mat image = synthetic_yellow_gate();
    TrackInput input;
    input.portrait_rgb = &image;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(255, 255, 0));

    auto results = track_gates(input);
    CAMERA_TEST_CHECK(results[0].enabled);
    CAMERA_TEST_CHECK(results[0].found);
    CAMERA_TEST_CHECK(std::abs(results[0].angle_deg) < 1.0F);
    CAMERA_TEST_CHECK(results[0].bbox.area() > 0);
    CAMERA_TEST_CHECK(results[0].bbox.x >= 880 && results[0].bbox.x <= 920);
    CAMERA_TEST_CHECK(results[0].bbox.width >= 95 && results[0].bbox.width <= 125);
    CAMERA_TEST_CHECK(!results[0].mask.empty());
    CAMERA_TEST_CHECK(results[0].mask.size() == image.size());
    CAMERA_TEST_CHECK(results[0].mask.at<unsigned char>(375, 955) != 0);
    CAMERA_TEST_CHECK(results[0].mask.at<unsigned char>(10, 10) == 0);
    CAMERA_TEST_CHECK(!results[1].enabled);
    CAMERA_TEST_CHECK(!results[2].enabled);

    // Legacy oracle (gate_cluster.angle_deg / pi_core::angle_from_center):
    // 0 deg = right, CCW, wrapped into [0, 360). In particular a gate below
    // the frame center must report ~270 deg, never -90 deg.
    const auto angle_for_gate_rect = [](cv::Rect rect) {
        cv::Mat scene(720, 1280, CV_8UC3, cv::Scalar(25, 25, 30));
        cv::rectangle(scene, rect, cv::Scalar(255, 255, 0), cv::FILLED);
        TrackInput scene_input;
        scene_input.portrait_rgb = &scene;
        scene_input.thresholds[0] = threshold_for_rgb(cv::Vec3b(255, 255, 0));
        // A fresh engine: the shared track_gates() engine keeps stability state
        // between calls, so unrelated scenes would be treated as a lost gate.
        TrackingEngine scene_engine;
        const float angle = scene_engine.track(scene_input)[0].angle_deg;
        CAMERA_TEST_CHECK(angle >= 0.0F && angle < 360.0F);
        return angle;
    };
    // Rectangles chosen so the connected-component centroid sits exactly on
    // the legacy integer frame center (640, 360) in x for up/down and in y
    // for left.
    CAMERA_TEST_CHECK(std::abs(angle_for_gate_rect(cv::Rect(585, 46, 111, 150)) - 90.0F) < 1.5F);
    CAMERA_TEST_CHECK(std::abs(angle_for_gate_rect(cv::Rect(265, 285, 111, 151)) - 180.0F) < 1.5F);
    CAMERA_TEST_CHECK(std::abs(angle_for_gate_rect(cv::Rect(585, 525, 111, 150)) - 270.0F) < 1.5F);

    // Stability must publish the last accepted position during the occlusion
    // grace period and drop it only after lost_frames empty frames.
    TrackingEngine hold_engine;
    TrackInput hold_input;
    hold_input.portrait_rgb = &image;
    hold_input.thresholds[0] = threshold_for_rgb(cv::Vec3b(255, 255, 0));
    const auto fresh = hold_engine.track(hold_input);
    CAMERA_TEST_CHECK(fresh[0].found);
    CAMERA_TEST_CHECK(!fresh[0].held);
    const float fresh_angle = fresh[0].angle_deg;
    const float fresh_radius = fresh[0].radius_px;

    cv::Mat blank(720, 1280, CV_8UC3, cv::Scalar(25, 25, 30));
    hold_input.portrait_rgb = &blank;
    for (int i = 0; i < 4; ++i) {
        const auto grace = hold_engine.track(hold_input);
        CAMERA_TEST_CHECK(grace[0].found);
        CAMERA_TEST_CHECK(grace[0].held);
        CAMERA_TEST_CHECK(std::abs(grace[0].angle_deg - fresh_angle) < 0.5F);
        CAMERA_TEST_CHECK(std::abs(grace[0].radius_px - fresh_radius) < 0.5F);
        CAMERA_TEST_CHECK(!grace[0].dist_reliable);
        CAMERA_TEST_CHECK(!grace[0].mask.empty());
    }
    const auto lost = hold_engine.track(hold_input);
    CAMERA_TEST_CHECK(!lost[0].found);
    CAMERA_TEST_CHECK(!lost[0].held);

    TrackingEngine engine;
    std::size_t previous_footprint = 0;
    for (int i = 0; i < 100; ++i) {
        auto cached = engine.track(input);
        CAMERA_TEST_CHECK(cached[0].enabled);
        const std::size_t footprint = engine.cache_footprint_bytes();
        // Buffers are allocated on the first frame; all later frames must
        // reuse them, so the cached footprint has to stay exactly constant.
        if (i > 0) {
            CAMERA_TEST_CHECK(footprint == previous_footprint);
        }
        previous_footprint = footprint;
    }
    // Маска компонента обязана переиспользовать буфер между кадрами.
    // Закреплённый заголовок удерживает старую память, поэтому новая
    // аллокация через cv::Mat::zeros изменила бы указатель данных.
    TrackingEngine mask_reuse_engine;
    const auto first_mask_frame = mask_reuse_engine.track(input);
    CAMERA_TEST_CHECK(!first_mask_frame[0].mask.empty());
    cv::Mat pinned_mask = mask_reuse_engine.component_mask(0);
    for (int i = 0; i < 30; ++i) {
        mask_reuse_engine.track(input);
        CAMERA_TEST_CHECK(mask_reuse_engine.component_mask(0).data == pinned_mask.data);
    }
    CAMERA_TEST_CHECK(mask_reuse_engine.component_mask(0).at<uchar>(375, 955) != 0);

    // Field-region regression: preserve a coloured gate that crosses the
    // detected carpet boundary, while suppressing a same-colour object beyond
    // the wall. The frame is BGR as returned by the Pi V4L2 capture backend.
    cv::Mat field_scene = synthetic_field_with_boundary_gate();
    TrackInput field_input;
    field_input.portrait_rgb = &field_scene;
    field_input.color_order = PixelColorOrder::BGR;
    field_input.field_region.enabled = true;
    field_input.field_region.boundary_margin_px = 24;
    field_input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));
    TrackingEngine field_engine;
    std::array<camera_cpp::GateTrackResult, 3> field_result{};
    for (int frame = 0; frame < 3; ++frame) {
        field_result = field_engine.track(field_input);
    }
    const auto& field_diag = field_engine.last_field_region();
    CAMERA_TEST_CHECK(field_diag.enabled);
    CAMERA_TEST_CHECK(field_diag.valid);
    CAMERA_TEST_CHECK(field_diag.coverage >= field_input.field_region.min_coverage);
    CAMERA_TEST_CHECK(field_diag.coverage <= field_input.field_region.max_coverage);
    CAMERA_TEST_CHECK(field_diag.boundary_margin_px == 24);
    CAMERA_TEST_CHECK(!field_engine.field_candidate_mask().empty());
    CAMERA_TEST_CHECK(field_result[0].found);
    CAMERA_TEST_CHECK(!field_result[0].fragments.empty());
    CAMERA_TEST_CHECK(field_result[0].mask.at<uchar>(160, 100) != 0);
    CAMERA_TEST_CHECK(field_result[0].mask.at<uchar>(160, 20) == 0);
    CAMERA_TEST_CHECK(field_result[0].fragments[0].area_px > 0);

    const cv::Mat& candidate = field_engine.field_candidate_mask();
    CAMERA_TEST_CHECK(candidate.at<uchar>(165, 26) == 0);

    const cv::Rect distractor(12, 135, 28, 60);
    const cv::Rect real_gate(62, 130, 58, 72);
    bool real_gate_fragment = false;
    for (const auto& fragment : field_result[0].fragments) {
        CAMERA_TEST_CHECK((fragment.bbox & distractor).area() == 0);
        if ((fragment.bbox & real_gate).area() > 0) real_gate_fragment = true;
    }
    CAMERA_TEST_CHECK(real_gate_fragment);

    // The field-processing path must reuse its morphology/CC buffers after the
    // first frame; a stable scene must not grow the engine cache frame-by-frame.
    std::size_t previous_field_footprint = field_engine.cache_footprint_bytes();
    for (int frame = 0; frame < 100; ++frame) {
        field_result = field_engine.track(field_input);
        CAMERA_TEST_CHECK(field_result[0].found);
        CAMERA_TEST_CHECK(field_engine.cache_footprint_bytes() == previous_field_footprint);
    }

    // A frame without green carpet must fail closed; a gate-coloured wall
    // patch must not leak through and stale tracking must not be held.
    cv::Mat wall_only(360, 640, CV_8UC3, cv::Scalar(80, 80, 80));
    cv::rectangle(wall_only, cv::Rect(100, 120, 70, 80), cv::Scalar(191, 158, 116), cv::FILLED);
    field_input.portrait_rgb = &wall_only;
    TrackingEngine wall_engine;
    const auto wall_result = wall_engine.track(field_input);
    CAMERA_TEST_CHECK(!wall_engine.last_field_region().valid);
    CAMERA_TEST_CHECK(!wall_result[0].found);
    CAMERA_TEST_CHECK(wall_result[0].fragments.empty());

    const auto timings = engine.last_stage_ms();
    CAMERA_TEST_CHECK(timings.cvt_ms >= 0.0F);
    CAMERA_TEST_CHECK(timings.field_region_ms >= 0.0F);
    CAMERA_TEST_CHECK(timings.mask_ms >= 0.0F);
    CAMERA_TEST_CHECK(timings.cc_ms >= 0.0F);
    CAMERA_TEST_CHECK(timings.cluster_ms >= 0.0F);
    CAMERA_TEST_CHECK(timings.total_ms >= 0.0F);

    test_field_diagnostics_metadata();
    test_invalid_input_after_valid_frame();
    test_invalid_roi_clears_held_gate_on_same_engine();
    test_field_coverage_bounds();
    test_histogram_contract_failure_is_reported();
    test_real_field_fixtures();
    test_bgr_rgb_parity();
    test_scale_and_rotation_consistency();
    test_gain_and_channel_envelope();

    return 0;
}
