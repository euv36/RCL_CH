#pragma once

#include "global_field_localizer.hpp"
#include "imu_heading.hpp"
#include "pose_types.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace camera_cpp::robot_pose {

using PoseCovariance3 = std::array<double, 9>; // Row-major; x, y, heading (cm, cm, deg).

struct CameraPoseMeasurement {
    SourceMetadata metadata;
    std::string profile_revision;
    std::string profile_content_sha256;
    Pose2CmDeg pose;
    PoseCovariance3 covariance{};
};

struct PoseEstimatorConfig {
    std::string profile_id;
    std::string profile_revision;
    std::string profile_content_sha256;
    std::string camera_source_id;
    std::string camera_calibration_id;
    std::string camera_frame_id;
    std::string imu_source_id;
    std::string imu_calibration_id;
    std::string imu_frame_id;
    std::string imu_reference_epoch_id;

    double process_noise_x_cm2_per_s = 0.0;
    double process_noise_y_cm2_per_s = 0.0;
    double process_noise_heading_deg2_per_s = 0.0;
    double maximum_camera_age_s = 0.0;
    double maximum_imu_age_s = 0.0;
    double maximum_position_sigma_cm = 0.0;
    double maximum_heading_sigma_deg = 0.0;
    double maximum_camera_innovation_mahalanobis2 = 0.0;
    double maximum_imu_innovation_mahalanobis2 = 0.0;
    std::uint64_t maximum_future_skew_ns = 0;
};

enum class PoseEstimatorUpdateCode {
    Applied,
    NotInitialized,
    InvalidConfiguration,
    InvalidMeasurement,
    SourceMismatch,
    OutOfOrder,
    Stale,
    InnovationRejected,
    OutsidePlayableArea,
    SingularInnovationCovariance
};

struct PoseEstimatorUpdateResult {
    PoseEstimatorUpdateCode code = PoseEstimatorUpdateCode::InvalidMeasurement;
    double innovation_mahalanobis_squared = 0.0;
};

struct PoseEstimatorSnapshot {
    bool initialized = false;
    bool current_xy_valid = false;
    std::optional<Pose2CmDeg> pose;
    std::optional<double> heading_diagnostic_deg;
    std::optional<double> position_sigma_cm;
    std::optional<double> heading_sigma_deg;
    std::optional<std::uint64_t> camera_age_ms;
    std::optional<std::uint64_t> imu_age_ms;
    PoseCovariance3 covariance{};
};

// Camera+IMU EKF for the current M7A slice. It has no translation motion model:
// process noise grows covariance, but the mean X/Y is never advanced from IMU
// alone. A later wheel source can add a separately reviewed motion prediction.
class PoseEstimator {
public:
    explicit PoseEstimator(PoseEstimatorConfig config);

    [[nodiscard]] bool configuration_valid() const noexcept;
    [[nodiscard]] const std::string& configuration_error() const noexcept;

    [[nodiscard]] PoseEstimatorUpdateResult initialize_from_camera(
        const CameraPoseMeasurement& measurement, MonotonicTime received_at);
    [[nodiscard]] PoseEstimatorUpdateResult update_camera(
        const CameraPoseMeasurement& measurement, MonotonicTime received_at);
    [[nodiscard]] PoseEstimatorUpdateResult update_imu_heading(
        const FieldHeadingMeasurement& measurement, MonotonicTime received_at);

    void reset() noexcept;
    [[nodiscard]] PoseEstimatorSnapshot snapshot(MonotonicTime now) const noexcept;

private:
    [[nodiscard]] PoseEstimatorUpdateResult validate_camera_measurement(
        const CameraPoseMeasurement& measurement, MonotonicTime received_at) const noexcept;
    [[nodiscard]] bool advance_covariance_to(std::uint64_t timestamp_ns,
                                             PoseCovariance3& covariance) const noexcept;

    PoseEstimatorConfig config_;
    std::string configuration_error_;
    bool initialized_ = false;
    Pose2CmDeg state_{};
    PoseCovariance3 covariance_{};
    std::uint64_t state_time_ns_ = 0;
    std::uint64_t last_camera_time_ns_ = 0;
    std::uint64_t last_camera_sequence_ = 0;
    std::uint64_t last_imu_time_ns_ = 0;
    std::uint64_t last_imu_sequence_ = 0;
};

[[nodiscard]] CameraPoseMeasurement make_camera_pose_measurement(
    const SourceMetadata& metadata,
    const GlobalPoseHypothesis& hypothesis) noexcept;

} // namespace camera_cpp::robot_pose
