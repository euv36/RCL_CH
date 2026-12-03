#include "field_map_layout.hpp"

#include "robot_pose/field_geometry_profile.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace camera_cpp::laptop {
namespace {
struct Bounds { double min_x, min_y, max_x, max_y; };

Bounds profile_bounds(const robot_pose::FieldGeometryProfile& profile) {
    Bounds b{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(),
             -std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
    const auto include = [&b](double x, double y) {
        b.min_x = std::min(b.min_x, x); b.max_x = std::max(b.max_x, x);
        b.min_y = std::min(b.min_y, y); b.max_y = std::max(b.max_y, y);
    };
    for (const auto& p : profile.playable_polygon) include(p.x, p.y);
    // Goal depth is along the X axis, away from the playable polygon.
    include(profile.g1.center.x - profile.g1.depth_cm, profile.g1.center.y - profile.g1.opening_width_cm / 2.0);
    include(profile.g1.center.x, profile.g1.center.y + profile.g1.opening_width_cm / 2.0);
    include(profile.g2.center.x, profile.g2.center.y - profile.g2.opening_width_cm / 2.0);
    include(profile.g2.center.x + profile.g2.depth_cm, profile.g2.center.y + profile.g2.opening_width_cm / 2.0);
    for (const auto& landmark : profile.landmarks) include(landmark.position.x, landmark.position.y);
    if (!std::isfinite(b.min_x) || !std::isfinite(b.min_y) ||
        !std::isfinite(b.max_x) || !std::isfinite(b.max_y)) return {0.0, 0.0, 0.0, 0.0};
    return b;
}
} // namespace

FieldMapLayout fit_field_map(const robot_pose::FieldGeometryProfile& profile,
                             FieldMapViewport viewport, double margin_pixels) {
    FieldMapLayout layout;
    layout.viewport = viewport;
    if (viewport.width <= 0 || viewport.height <= 0 || !std::isfinite(margin_pixels) || margin_pixels < 0.0)
        return layout;
    const auto bounds = profile_bounds(profile);
    const double world_w = bounds.max_x - bounds.min_x;
    const double world_h = bounds.max_y - bounds.min_y;
    if (!(world_w > 0.0) || !(world_h > 0.0)) return layout;
    const double usable_w = std::max(1.0, static_cast<double>(viewport.width) - 2.0 * margin_pixels);
    const double usable_h = std::max(1.0, static_cast<double>(viewport.height) - 2.0 * margin_pixels);
    layout.pixels_per_cm = std::min(usable_w / world_w, usable_h / world_h);
    layout.world_center = {(bounds.min_x + bounds.max_x) / 2.0,
                          (bounds.min_y + bounds.max_y) / 2.0};
    layout.zoom = 1.0;
    layout.fit_valid = std::isfinite(layout.pixels_per_cm) && layout.pixels_per_cm > 0.0;
    return layout;
}

FieldMapPoint field_map_world_to_screen(const FieldMapLayout& layout,
                                         const robot_pose::Point2Cm& world) noexcept {
    const double scale = layout.pixels_per_cm * layout.zoom;
    return {layout.viewport.x + layout.viewport.width / 2.0 + layout.pan_pixels.x +
                (world.x - layout.world_center.x) * scale,
            layout.viewport.y + layout.viewport.height / 2.0 + layout.pan_pixels.y -
                (world.y - layout.world_center.y) * scale};
}

robot_pose::Point2Cm field_map_screen_to_world(const FieldMapLayout& layout,
                                                const FieldMapPoint& screen) noexcept {
    const double scale = layout.pixels_per_cm * layout.zoom;
    if (!(scale > 0.0) || !std::isfinite(scale)) return {};
    return {layout.world_center.x + (screen.x - layout.viewport.x - layout.viewport.width / 2.0 -
                                    layout.pan_pixels.x) / scale,
            layout.world_center.y - (screen.y - layout.viewport.y - layout.viewport.height / 2.0 -
                                    layout.pan_pixels.y) / scale};
}

FieldMapLayout field_map_zoom_at(const FieldMapLayout& layout, double factor,
                                 FieldMapPoint anchor) noexcept {
    if (!std::isfinite(factor) || factor <= 0.0 || !layout.fit_valid) return layout;
    auto result = layout;
    const auto world_before = field_map_screen_to_world(layout, anchor);
    result.zoom = std::clamp(layout.zoom * factor, 0.35, 8.0);
    const auto screen_after = field_map_world_to_screen(result, world_before);
    result.pan_pixels.x += anchor.x - screen_after.x;
    result.pan_pixels.y += anchor.y - screen_after.y;
    return result;
}

FieldMapLayout field_map_pan(const FieldMapLayout& layout, double dx, double dy) noexcept {
    if (!std::isfinite(dx) || !std::isfinite(dy)) return layout;
    auto result = layout;
    result.pan_pixels.x += dx;
    result.pan_pixels.y += dy;
    return result;
}

FieldMapLayout field_map_return_to_fit(const robot_pose::FieldGeometryProfile& profile,
                                       FieldMapViewport viewport, double margin_pixels) {
    return fit_field_map(profile, viewport, margin_pixels);
}

} // namespace camera_cpp::laptop
