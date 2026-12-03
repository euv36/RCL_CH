#include "imu_heading.hpp"

#include <cmath>

namespace camera_cpp::robot_pose {

ImuHeadingResult align_imu_yaw_to_field_heading(
    const ImuYawObservation& sample,
    const ImuFieldHeadingAlignment& alignment,
    double measurement_variance_deg2) noexcept {
    ImuHeadingResult result;
    if (!valid_imu_yaw_observation(sample)) {
        result.status = ImuHeadingStatus::InvalidSample;
        return result;
    }
    if (alignment.profile_id.empty() || alignment.calibration_id.empty() ||
        alignment.source_frame_id.empty() || alignment.reference_epoch_id.empty() ||
        !std::isfinite(alignment.imu_yaw_at_reference_deg) ||
        !std::isfinite(alignment.field_heading_at_reference_deg) ||
        (alignment.yaw_sign != 1.0 && alignment.yaw_sign != -1.0)) {
        result.status = ImuHeadingStatus::InvalidAlignment;
        return result;
    }
    if (sample.metadata.profile_id != alignment.profile_id) {
        result.status = ImuHeadingStatus::ProfileMismatch;
        return result;
    }
    if (sample.metadata.calibration_id != alignment.calibration_id) {
        result.status = ImuHeadingStatus::CalibrationMismatch;
        return result;
    }
    if (sample.metadata.frame_id != alignment.source_frame_id) {
        result.status = ImuHeadingStatus::FrameMismatch;
        return result;
    }
    if (sample.reference_epoch_id != alignment.reference_epoch_id) {
        result.status = ImuHeadingStatus::EpochMismatch;
        return result;
    }
    if (!std::isfinite(measurement_variance_deg2) || measurement_variance_deg2 <= 0.0) {
        result.status = ImuHeadingStatus::InvalidVariance;
        return result;
    }

    const auto relative_yaw = normalize_heading_deg(
        sample.yaw_deg - alignment.imu_yaw_at_reference_deg);
    if (!relative_yaw) {
        result.status = ImuHeadingStatus::InvalidSample;
        return result;
    }
    const auto field_heading = normalize_heading_deg(
        alignment.field_heading_at_reference_deg + alignment.yaw_sign * *relative_yaw);
    if (!field_heading) {
        result.status = ImuHeadingStatus::InvalidAlignment;
        return result;
    }

    result.status = ImuHeadingStatus::Valid;
    result.measurement = FieldHeadingMeasurement{sample.metadata, *field_heading,
                                                   measurement_variance_deg2,
                                                   sample.reference_epoch_id};
    return result;
}

} // namespace camera_cpp::robot_pose
