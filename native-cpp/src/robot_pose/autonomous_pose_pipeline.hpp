#pragma once

#include "global_field_localizer.hpp"
#include "global_localization_consensus.hpp"
#include "localization_lifecycle.hpp"
#include "pose_estimator.hpp"
#include "robot_pose_status_serializer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

struct AutonomousPosePipelineConfig {
    FieldGeometryProfile field_profile;
    GlobalFieldLocalizerOptions localizer;
    GlobalLocalizationConsensusOptions consensus;
    PoseEstimatorConfig estimator;
};

struct AutonomousPoseFrameResult {
    GlobalLocalizationStatus frame_status = GlobalLocalizationStatus::Insufficient;
    GlobalConsensusStatus consensus_status = GlobalConsensusStatus::Collecting;
    PoseEstimatorUpdateCode estimator_code = PoseEstimatorUpdateCode::NotInitialized;
    LocalizationLifecycleSnapshot lifecycle;
};

// Pure orchestration layer for host/replay and the future Pi adapter. It owns
// no camera, I2C, network or serial handles. Cold-start and re-localization
// events clear both the estimator and temporal consensus, so an old pose cannot
// be reused as a prior after an unknown physical move.
class AutonomousPosePipeline {
public:
    explicit AutonomousPosePipeline(AutonomousPosePipelineConfig config);

    [[nodiscard]] bool configuration_valid() const noexcept;
    [[nodiscard]] const std::string& configuration_error() const noexcept;

    void begin_cold_start() noexcept;
    void begin_out_of_bounds_relocalization() noexcept;
    void begin_unknown_move_relocalization() noexcept;

    [[nodiscard]] AutonomousPoseFrameResult process_camera_frame(
        const std::vector<CameraMetricObservation>& alternatives,
        std::uint64_t frame_sequence,
        MonotonicTime captured_at,
        MonotonicTime received_at);

    // The IMU adapter must first align sensor yaw to the approved field frame.
    // Raw MPU6050 yaw is never interpreted as an absolute field heading here.
    [[nodiscard]] PoseEstimatorUpdateResult process_field_heading(
        const FieldHeadingMeasurement& measurement, MonotonicTime received_at);

    [[nodiscard]] RobotPoseStatus status(MonotonicTime now);

private:
    [[nodiscard]] bool validate_configuration();
    void invalidate_current_pose(LocalizationEvent event) noexcept;

    AutonomousPosePipelineConfig config_;
    GlobalLocalizationConsensus consensus_;
    PoseEstimator estimator_;
    LocalizationLifecycle lifecycle_;
    std::string configuration_error_;
    std::uint64_t status_sequence_ = 0;
    PoseSourceStatus last_camera_source_{};
    PoseSourceStatus last_imu_source_{};
};

} // namespace camera_cpp::robot_pose
