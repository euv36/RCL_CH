#pragma once

#include <array>
#include <string>
#include <string_view>

#include "nlohmann/json.hpp"
#include "robot_pose/pose_types.hpp"

namespace camera_cpp {

struct GateStatus {
    int id = 0;
    bool enabled = false;
    bool found = false;
    float angle_deg = 0.0F;
    float radius_px = 0.0F;
    float dist_cm = 0.0F;
    bool dist_reliable = true;
    bool held = false;
    float area_px = 0.0F;
    std::string role = "unset";
};

class StatusBuilder {
public:
    static nlohmann::json build(const std::array<GateStatus, 3>& gates,
                                float fps,
                                std::array<int, 2> frame_size,
                                std::string_view source);

    // Additive M7A attachment point. Existing M1/M4 status fields remain
    // unchanged; callers attach a pose only when a Pi runtime owner supplies
    // a current RobotPoseStatus. The current camera_service does not yet own
    // the M7A pipeline, so this is not invoked by its legacy frame loop.
    static void attach_robot_pose(nlohmann::json& status,
                                  const robot_pose::RobotPoseStatus& pose);
};

} // namespace camera_cpp
