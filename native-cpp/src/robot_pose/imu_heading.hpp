#pragma once

#include "imu_observation.hpp"

#include <optional>
#include <string>

namespace camera_cpp::robot_pose {

struct ImuFieldHeadingAlignment {
    std::string profile_id;
    std::string calibration_id;
    std::string source_frame_id;
    std::string reference_epoch_id;
    double imu_yaw_at_reference_deg = 0.0;
    double field_heading_at_reference_deg = 0.0;
    // Must be exactly +1 or -1; sign is measured during calibration.
    double yaw_sign = 0.0;
};

struct FieldHeadingMeasurement {
    SourceMetadata metadata;
    double heading_deg = 0.0;
    double variance_deg2 = 0.0;
    std::string reference_epoch_id;
};

enum class ImuHeadingStatus {
    Valid,
    InvalidSample,
    InvalidAlignment,
    ProfileMismatch,
    CalibrationMismatch,
    FrameMismatch,
    EpochMismatch,
    InvalidVariance
};

struct ImuHeadingResult {
    ImuHeadingStatus status = ImuHeadingStatus::InvalidSample;
    std::optional<FieldHeadingMeasurement> measurement;
};

[[nodiscard]] ImuHeadingResult align_imu_yaw_to_field_heading(
    const ImuYawObservation& sample,
    const ImuFieldHeadingAlignment& alignment,
    double measurement_variance_deg2) noexcept;

} // namespace camera_cpp::robot_pose
