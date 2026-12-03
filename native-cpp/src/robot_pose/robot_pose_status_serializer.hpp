#pragma once

#include "pose_types.hpp"

#include <nlohmann/json.hpp>

namespace camera_cpp::robot_pose {

class RobotPoseStatusSerializer {
public:
    [[nodiscard]] static nlohmann::json to_json(const RobotPoseStatus& status);
};

} // namespace camera_cpp::robot_pose
