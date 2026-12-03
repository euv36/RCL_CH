#pragma once

#include "robot_pose/field_geometry_profile.hpp"

namespace camera_cpp::laptop {

struct FieldMapPoint {
    double x = 0.0;
    double y = 0.0;
};

struct FieldMapViewport {
    int x = 0;
    int y = 0;
    int width = 900;
    int height = 620;
};

struct FieldMapLayout {
    FieldMapViewport viewport{};
    double pixels_per_cm = 1.0;
    FieldMapPoint world_center{};
    FieldMapPoint pan_pixels{};
    double zoom = 1.0;
    bool fit_valid = false;
};

[[nodiscard]] FieldMapLayout fit_field_map(const robot_pose::FieldGeometryProfile& profile,
                                           FieldMapViewport viewport,
                                           double margin_pixels = 36.0);
[[nodiscard]] FieldMapPoint field_map_world_to_screen(const FieldMapLayout& layout,
                                                      const robot_pose::Point2Cm& world) noexcept;
[[nodiscard]] robot_pose::Point2Cm field_map_screen_to_world(const FieldMapLayout& layout,
                                                             const FieldMapPoint& screen) noexcept;
[[nodiscard]] FieldMapLayout field_map_zoom_at(const FieldMapLayout& layout,
                                               double factor,
                                               FieldMapPoint anchor) noexcept;
[[nodiscard]] FieldMapLayout field_map_pan(const FieldMapLayout& layout,
                                           double delta_x_pixels,
                                           double delta_y_pixels) noexcept;
[[nodiscard]] FieldMapLayout field_map_return_to_fit(const robot_pose::FieldGeometryProfile& profile,
                                                      FieldMapViewport viewport,
                                                      double margin_pixels = 36.0);

} // namespace camera_cpp::laptop
