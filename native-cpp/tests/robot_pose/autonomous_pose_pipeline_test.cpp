#include "robot_pose/autonomous_pose_pipeline.hpp"
#include "test_profile_factory.hpp"
#include "../test_checks.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace camera_cpp::robot_pose;

namespace {
constexpr double kPi = 3.14159265358979323846;

PoseEstimatorConfig estimator_config(const FieldGeometryProfile& p) {
    PoseEstimatorConfig c;
    c.profile_id = p.profile_id;
    c.profile_revision = p.revision;
    c.profile_content_sha256 = p.content_sha256;
    c.camera_source_id = "camera-global";
    c.camera_calibration_id = "camera-cal-r3";
    c.camera_frame_id = "camera-ray-lut-r7";
    c.imu_source_id = "mpu6050";
    c.imu_calibration_id = "imu-cal-r2";
    c.imu_frame_id = "imu-frame-r1";
    c.imu_reference_epoch_id = "epoch-4";
    c.process_noise_x_cm2_per_s = 0.05;
    c.process_noise_y_cm2_per_s = 0.05;
    c.process_noise_heading_deg2_per_s = 0.1;
    c.maximum_camera_age_s = 0.25;
    c.maximum_imu_age_s = 0.20;
    c.maximum_position_sigma_cm = 5.0;
    c.maximum_heading_sigma_deg = 10.0;
    c.maximum_camera_innovation_mahalanobis2 = 25.0;
    c.maximum_imu_innovation_mahalanobis2 = 16.0;
    c.maximum_future_skew_ns = 1'000'000ULL;
    return c;
}

AutonomousPosePipelineConfig pipeline_config() {
    AutonomousPosePipelineConfig c;
    c.field_profile = test::valid_profile();
    c.localizer.expected_source_id = "camera-global";
    c.localizer.expected_calibration_id = "camera-cal-r3";
    c.localizer.expected_source_frame_id = "camera-ray-lut-r7";
    c.localizer.now = {1'100'000'000ULL};
    c.localizer.maximum_observation_age_ns = 250'000'000ULL;
    c.localizer.maximum_future_skew_ns = 1'000'000ULL;
    c.localizer.minimum_landmark_count = 3;
    c.localizer.minimum_landmark_baseline_cm = 20.0;
    c.localizer.maximum_weighted_rms_cm = 0.5;
    c.localizer.maximum_position_sigma_cm = 1.0;
    c.localizer.maximum_heading_sigma_deg = 2.0;
    c.localizer.equivalent_pose_position_tolerance_cm = 0.05;
    c.localizer.equivalent_pose_heading_tolerance_deg = 0.05;
    c.consensus.required_consecutive_frames = 3;
    c.consensus.maximum_inter_frame_gap_ns = 100'000'000ULL;
    c.consensus.maximum_position_disagreement_cm = 2.0;
    c.consensus.maximum_heading_disagreement_deg = 2.0;
    c.estimator = estimator_config(c.field_profile);
    return c;
}

Point2Cm field_to_body(const Point2Cm& field, const Pose2CmDeg& pose) {
    const double h = pose.heading_deg * kPi / 180.0;
    const double dx = field.x - pose.x_cm;
    const double dy = field.y - pose.y_cm;
    return {std::cos(h) * dx - std::sin(h) * dy,
            std::sin(h) * dx + std::cos(h) * dy};
}

CameraMetricObservation observation(const FieldGeometryProfile& p,
                                    Pose2CmDeg truth,
                                    std::uint64_t sequence,
                                    std::uint64_t captured_ns) {
    CameraMetricObservation o;
    o.metadata = {"camera-global", p.profile_id, "camera-cal-r3", "camera-ray-lut-r7",
                  sequence, {captured_ns}, true};
    o.profile_revision = p.revision;
    o.profile_content_sha256 = p.content_sha256;
    o.measurement_frame_id = kRobotBodyMetricFrameId;
    const std::vector<std::pair<std::string, Point2Cm>> landmarks{
        {"G1", p.g1.center}, {"G2", p.g2.center}, {"center", {0.0, 0.0}}};
    for (const auto& [id, point] : landmarks)
        o.landmarks.push_back({id, field_to_body(point, truth), 0.1, 0.0, 0.1});
    return o;
}

bool close_to(double a, double b, double tolerance) {
    return std::abs(a - b) <= tolerance;
}
} // namespace

int main() {
    auto config = pipeline_config();
    AutonomousPosePipeline pipeline(config);
    CAMERA_TEST_CHECK(pipeline.configuration_valid());

    auto status = pipeline.status({1'000'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(status.localization_phase == LocalizationPhase::NotInitialized);
    CAMERA_TEST_CHECK(!status.pose.has_value());

    // Cold start at a non-centre, arbitrary heading. Three consecutive frames
    // are required before the pipeline exposes a current global pose.
    const Pose2CmDeg start{31.0, -27.0, -73.0};
    AutonomousPoseFrameResult result;
    for (std::uint64_t i = 1; i <= 3; ++i) {
        const auto captured = 1'000'000'000ULL + i * 20'000'000ULL;
        result = pipeline.process_camera_frame(
            {observation(config.field_profile, start, i, captured)},
            i, {captured}, {captured + 5'000'000ULL});
    }
    CAMERA_TEST_CHECK(result.consensus_status == GlobalConsensusStatus::Accepted);
    status = pipeline.status({1'070'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Valid);
    CAMERA_TEST_CHECK(status.localization_phase == LocalizationPhase::Tracking);
    CAMERA_TEST_CHECK(status.pose.has_value());
    CAMERA_TEST_CHECK(close_to(status.pose->x_cm, start.x_cm, 1e-6));
    CAMERA_TEST_CHECK(close_to(status.pose->y_cm, start.y_cm, 1e-6));
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(status.pose->heading_deg - start.heading_deg)) < 1e-6);

    // Aligned IMU heading can correct yaw only; it is not an XY motion source.
    FieldHeadingMeasurement imu;
    imu.metadata = {"mpu6050", config.field_profile.profile_id, "imu-cal-r2", "imu-frame-r1",
                    1, {1'075'000'000ULL}, true};
    imu.heading_deg = -72.0;
    imu.variance_deg2 = 0.5;
    imu.reference_epoch_id = "epoch-4";
    const auto imu_result = pipeline.process_field_heading(imu, {1'080'000'000ULL});
    CAMERA_TEST_CHECK(imu_result.code == PoseEstimatorUpdateCode::Applied);
    const auto after_imu = pipeline.status({1'085'000'000ULL});
    CAMERA_TEST_CHECK(after_imu.mode == PoseMode::Fused);
    CAMERA_TEST_CHECK(after_imu.pose.has_value());
    CAMERA_TEST_CHECK(close_to(after_imu.pose->x_cm, status.pose->x_cm, 1e-9));
    CAMERA_TEST_CHECK(close_to(after_imu.pose->y_cm, status.pose->y_cm, 1e-9));

    // Unknown out-of-bounds return invalidates old XY and forces a fresh global
    // solution at a different arbitrary placement, with no previous-pose prior.
    pipeline.begin_out_of_bounds_relocalization();
    status = pipeline.status({1'090'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(status.localization_phase == LocalizationPhase::RelocalizationRequired);
    CAMERA_TEST_CHECK(!status.pose.has_value());

    const Pose2CmDeg returned{-66.0, 42.0, 128.0};
    for (std::uint64_t i = 4; i <= 6; ++i) {
        const auto captured = 1'100'000'000ULL + i * 20'000'000ULL;
        result = pipeline.process_camera_frame(
            {observation(config.field_profile, returned, i, captured)},
            i, {captured}, {captured + 5'000'000ULL});
    }
    CAMERA_TEST_CHECK(result.consensus_status == GlobalConsensusStatus::Accepted);
    status = pipeline.status({1'230'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Valid);
    CAMERA_TEST_CHECK(status.pose.has_value());
    CAMERA_TEST_CHECK(close_to(status.pose->x_cm, returned.x_cm, 1e-6));
    CAMERA_TEST_CHECK(close_to(status.pose->y_cm, returned.y_cm, 1e-6));
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(status.pose->heading_deg - returned.heading_deg)) < 1e-6);

    // A globally solved pose outside the playable polygon is not reported as
    // tracking. The pipeline invalidates it and requires global relocalization.
    for (std::uint64_t i = 7; i <= 9; ++i) {
        const auto captured = 1'300'000'000ULL + i * 20'000'000ULL;
        result = pipeline.process_camera_frame(
            {observation(config.field_profile, {120.0, 0.0, 15.0}, i, captured)},
            i, {captured}, {captured + 5'000'000ULL});
    }
    CAMERA_TEST_CHECK(result.consensus_status == GlobalConsensusStatus::Accepted);
    CAMERA_TEST_CHECK(result.estimator_code == PoseEstimatorUpdateCode::OutsidePlayableArea);
    status = pipeline.status({1'490'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(status.localization_phase == LocalizationPhase::RelocalizationRequired);
    CAMERA_TEST_CHECK(status.reason == LocalizationReason::OutOfBounds);
    CAMERA_TEST_CHECK(!status.pose.has_value());

    // Ambiguous field hypotheses invalidate current pose; last known is never
    // reused as current position or a relocalization prior.
    auto a = observation(config.field_profile, returned, 10, 1'520'000'000ULL);
    auto b = a;
    std::swap(b.landmarks[0].landmark_id, b.landmarks[1].landmark_id);
    result = pipeline.process_camera_frame({a, b}, 10, {1'520'000'000ULL}, {1'525'000'000ULL});
    CAMERA_TEST_CHECK(result.consensus_status == GlobalConsensusStatus::Ambiguous);
    status = pipeline.status({1'530'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(status.localization_phase == LocalizationPhase::Ambiguous);
    CAMERA_TEST_CHECK(!status.pose.has_value());

    // New capture timestamps are passed to the localizer as its freshness
    // reference, not frozen at constructor time.
    pipeline.begin_unknown_move_relocalization();
    const auto late = observation(config.field_profile, {-12.0, 18.0, 51.0}, 11, 2'000'000'000ULL);
    result = pipeline.process_camera_frame({late}, 11, {2'000'000'000ULL}, {2'005'000'000ULL});
    CAMERA_TEST_CHECK(result.frame_status == GlobalLocalizationStatus::Unique);
    CAMERA_TEST_CHECK(result.consensus_status == GlobalConsensusStatus::Collecting);

    // A status request beyond the camera freshness window must fail closed.
    status = pipeline.status({2'400'000'000ULL});
    CAMERA_TEST_CHECK(status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(!status.pose.has_value());

    // Configuration identity must match across profile, localizer and EKF.
    auto invalid_config = pipeline_config();
    invalid_config.estimator.profile_revision = "wrong-revision";
    AutonomousPosePipeline invalid_pipeline(invalid_config);
    CAMERA_TEST_CHECK(!invalid_pipeline.configuration_valid());
    CAMERA_TEST_CHECK(invalid_pipeline.status({1'000'000'000ULL}).state == PoseState::Unavailable);

    auto uncertainty_config = pipeline_config();
    uncertainty_config.estimator.maximum_position_sigma_cm = 0.05;
    AutonomousPosePipeline uncertainty_pipeline(uncertainty_config);
    for (std::uint64_t i = 1; i <= 3; ++i) {
        const auto captured = 3'000'000'000ULL + i * 20'000'000ULL;
        (void)uncertainty_pipeline.process_camera_frame(
            {observation(uncertainty_config.field_profile, {20.0, 10.0, 40.0}, i, captured)},
            i, {captured}, {captured + 5'000'000ULL});
    }
    const auto uncertain_status = uncertainty_pipeline.status({3'070'000'000ULL});
    CAMERA_TEST_CHECK(uncertain_status.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(uncertain_status.localization_phase == LocalizationPhase::Unavailable);
    CAMERA_TEST_CHECK(uncertain_status.reason == LocalizationReason::PoseUncertaintyExceeded);
    CAMERA_TEST_CHECK(uncertain_status.camera_source.state == SourceState::Valid);
    CAMERA_TEST_CHECK(!uncertain_status.pose.has_value());
    return 0;
}
