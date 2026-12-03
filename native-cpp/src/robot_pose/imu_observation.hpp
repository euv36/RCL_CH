#pragma once

#include "pose_types.hpp"

#include <string>

namespace camera_cpp::robot_pose {

// MPU6050 DMP yaw is relative to an explicit reference epoch until camera
// alignment is established. It is not, by itself, absolute field heading.
struct ImuYawObservation {
    SourceMetadata metadata;
    double yaw_deg = 0.0;
    std::string reference_epoch_id;
    bool dmp_ready = false;
    bool overflow = false;
};

[[nodiscard]] inline bool valid_imu_yaw_observation(const ImuYawObservation& sample) noexcept {
    return sample.metadata.valid && !sample.metadata.source_id.empty() &&
           !sample.metadata.profile_id.empty() && !sample.metadata.calibration_id.empty() &&
           !sample.metadata.frame_id.empty() && sample.metadata.sequence != 0 &&
           sample.metadata.captured_at.nanoseconds_since_boot != 0 &&
           !sample.reference_epoch_id.empty() && sample.dmp_ready && !sample.overflow &&
           std::isfinite(sample.yaw_deg);
}

} // namespace camera_cpp::robot_pose
