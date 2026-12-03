#pragma once

#include "robot_pose/pose_types.hpp"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::laptop {

enum class RobotPosePayloadState { Missing, Valid, Invalid, UnsupportedSchema };

struct RobotPosePayloadParseResult {
    RobotPosePayloadState payload_state = RobotPosePayloadState::Missing;
    std::optional<robot_pose::RobotPoseStatus> status;
    std::vector<std::string> errors;
};

// Parses only the M7A robot_pose v1 object. The enclosing M1 status may remain
// valid when this nested payload is missing/invalid/unsupported.
[[nodiscard]] RobotPosePayloadParseResult parse_robot_pose_payload(
    const nlohmann::json& root);

} // namespace camera_cpp::laptop
