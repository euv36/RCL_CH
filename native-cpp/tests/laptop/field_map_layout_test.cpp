#include "laptop/field_map_layout.hpp"
#include "laptop/field_map_model.hpp"

#include "../test_checks.hpp"

#include <array>
#include <cmath>

using namespace camera_cpp::laptop;

int main() {
    const auto profile = make_rcj_2026_field_preview_profile();
    const FieldMapViewport viewport{20, 40, 900, 600};
    auto layout = fit_field_map(profile, viewport, 36.0);
    CAMERA_TEST_CHECK(layout.fit_valid);

    for (const auto& p : profile.playable_polygon) {
        const auto screen = field_map_world_to_screen(layout, p);
        CAMERA_TEST_CHECK(screen.x >= viewport.x && screen.x <= viewport.x + viewport.width);
        CAMERA_TEST_CHECK(screen.y >= viewport.y && screen.y <= viewport.y + viewport.height);
        const auto roundtrip = field_map_screen_to_world(layout, screen);
        CAMERA_TEST_CHECK(std::abs(roundtrip.x - p.x) < 1e-8);
        CAMERA_TEST_CHECK(std::abs(roundtrip.y - p.y) < 1e-8);
    }
    const std::array<camera_cpp::robot_pose::Point2Cm, 2> goal_depth_points{{
        {profile.g1.center.x - profile.g1.depth_cm, profile.g1.center.y},
        {profile.g2.center.x + profile.g2.depth_cm, profile.g2.center.y}}};
    for (const auto& p : goal_depth_points) {
        const auto screen = field_map_world_to_screen(layout, p);
        CAMERA_TEST_CHECK(screen.x >= viewport.x && screen.x <= viewport.x + viewport.width);
        CAMERA_TEST_CHECK(screen.y >= viewport.y && screen.y <= viewport.y + viewport.height);
    }

    const FieldMapPoint anchor{viewport.x + 450.0, viewport.y + 300.0};
    auto zoomed = field_map_zoom_at(layout, 1.5, anchor);
    CAMERA_TEST_CHECK(zoomed.zoom > layout.zoom);
    const auto before = field_map_screen_to_world(layout, anchor);
    const auto after = field_map_screen_to_world(zoomed, anchor);
    CAMERA_TEST_CHECK(std::abs(before.x - after.x) < 1e-8);
    CAMERA_TEST_CHECK(std::abs(before.y - after.y) < 1e-8);
    const auto panned = field_map_pan(layout, 20.0, -10.0);
    CAMERA_TEST_CHECK(panned.pan_pixels.x == 20.0);
    CAMERA_TEST_CHECK(panned.pan_pixels.y == -10.0);
    const auto reset = field_map_return_to_fit(profile, viewport, 36.0);
    CAMERA_TEST_CHECK(reset.zoom == 1.0);
    CAMERA_TEST_CHECK(reset.pan_pixels.x == 0.0 && reset.pan_pixels.y == 0.0);
    CAMERA_TEST_CHECK(!fit_field_map(profile, {0, 0, 0, 0}).fit_valid);
    return 0;
}
