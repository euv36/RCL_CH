#pragma once

// Future extension seam only. No wheel channels, device addresses, drivers,
// polling loops, encoder acquisition or kinematics are part of current M7A.
#include "pose_types.hpp"

#include <optional>

namespace camera_cpp::robot_pose {

struct WheelOdometryDelta {
    SourceMetadata metadata;
    double body_delta_x_cm = 0.0;
    double body_delta_y_cm = 0.0;
    double delta_heading_deg = 0.0;
};

class WheelOdometrySource {
public:
    virtual ~WheelOdometrySource() = default;
    [[nodiscard]] virtual std::optional<WheelOdometryDelta> latest_delta() const = 0;
};

} // namespace camera_cpp::robot_pose
