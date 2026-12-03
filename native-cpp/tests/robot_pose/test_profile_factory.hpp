#pragma once

#include "robot_pose/field_geometry_profile.hpp"

namespace camera_cpp::robot_pose::test {
inline FieldGeometryProfile valid_profile() {
    FieldGeometryProfile p;
    p.schema_version = 1;
    p.profile_id = "local-field-2026";
    p.revision = "r1";
    p.content_sha256 = std::string(64, 'a');
    p.coordinate_frame_id = "field-center-g1-to-g2-x";
    p.positive_y_physical_side = "explicitly-measured-north-side";
    p.g1_physical_identity = "physical-goal-west";
    p.g2_physical_identity = "physical-goal-east";
    p.playing_length_x_cm = 219.0;
    p.playing_width_y_cm = 158.0;
    p.boundary_line_convention = BoundaryLineConvention::InnerEdge;
    p.playable_polygon = {{-109.5, -79.0}, {109.5, -79.0},
                          {109.5, 79.0}, {-109.5, 79.0}};
    p.g1 = {"G1", {-109.5, 0.0}, 60.0, 10.0, 7.4};
    p.g2 = {"G2", {109.5, 0.0}, 60.0, 10.0, 7.4};
    p.center_circle_radius_cm = 30.0;
    p.line_width_cm = 2.0;
    p.landmarks = {{"center", {0.0, 0.0}}};
    return p;
}
}
