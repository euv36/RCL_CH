#pragma once

#include "camera_observation.hpp"
#include "field_geometry_profile.hpp"

#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

// Polygon vertices are expressed relative to the pose reference point, in the
// robot_body_right_forward_cm_v1 frame. No default dimensions are provided.
struct RobotFootprintProfile {
    std::string footprint_id;
    std::string revision;
    std::string robot_frame_id;
    std::vector<Point2Cm> body_polygon;
};

struct RobotFootprintValidationResult {
    bool valid = false;
    std::vector<std::string> errors;
};

[[nodiscard]] RobotFootprintValidationResult validate_robot_footprint(
    const RobotFootprintProfile& footprint);

} // namespace camera_cpp::robot_pose
