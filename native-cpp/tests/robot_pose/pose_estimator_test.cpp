#include "robot_pose/pose_estimator.hpp"
#include "../test_checks.hpp"

#include <cmath>
#include <cstdint>

using namespace camera_cpp::robot_pose;

namespace {
PoseEstimatorConfig config() {
    PoseEstimatorConfig c;
    c.profile_id = "field-r1";
    c.profile_revision = "r1";
    c.profile_content_sha256 = std::string(64, 'a');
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
    c.maximum_camera_age_s = 0.5;
    c.maximum_imu_age_s = 0.2;
    c.maximum_position_sigma_cm = 5.0;
    c.maximum_heading_sigma_deg = 10.0;
    c.maximum_camera_innovation_mahalanobis2 = 25.0;
    c.maximum_imu_innovation_mahalanobis2 = 16.0;
    c.maximum_future_skew_ns = 1'000'000ULL;
    return c;
}

CameraPoseMeasurement camera_measurement(std::uint64_t sequence, std::uint64_t timestamp,
                                         Pose2CmDeg pose, double position_variance = 1.0,
                                         double heading_variance = 4.0) {
    CameraPoseMeasurement m;
    m.metadata = {"camera-global", "field-r1", "camera-cal-r3", "camera-ray-lut-r7",
                  sequence, {timestamp}, true};
    m.profile_revision = "r1";
    m.profile_content_sha256 = std::string(64, 'a');
    m.pose = pose;
    m.covariance = {position_variance, 0.0, 0.0,
                    0.0, position_variance, 0.0,
                    0.0, 0.0, heading_variance};
    return m;
}

FieldHeadingMeasurement imu_measurement(std::uint64_t sequence, std::uint64_t timestamp,
                                        double heading, double variance) {
    SourceMetadata metadata{"mpu6050", "field-r1", "imu-cal-r2", "imu-frame-r1",
                            sequence, {timestamp}, true};
    return {metadata, heading, variance, "epoch-4"};
}
} // namespace

int main() {
    PoseEstimator estimator(config());
    CAMERA_TEST_CHECK(estimator.configuration_valid());

    const auto init = estimator.initialize_from_camera(
        camera_measurement(1, 1'000'000'000ULL, {30.0, -20.0, 179.0}), {1'010'000'000ULL});
    CAMERA_TEST_CHECK(init.code == PoseEstimatorUpdateCode::Applied);
    auto snapshot = estimator.snapshot({1'100'000'000ULL});
    CAMERA_TEST_CHECK(snapshot.initialized && snapshot.current_xy_valid && snapshot.pose);
    CAMERA_TEST_CHECK(std::abs(snapshot.pose->x_cm - 30.0) < 1e-9);
    CAMERA_TEST_CHECK(std::abs(snapshot.pose->heading_deg - 179.0) < 1e-9);

    // Camera correction crosses the signed heading wrap safely.
    const auto update = estimator.update_camera(
        camera_measurement(2, 1'100'000'000ULL, {31.0, -19.0, -179.0}, 0.25, 1.0), {1'120'000'000ULL});
    CAMERA_TEST_CHECK(update.code == PoseEstimatorUpdateCode::Applied);
    snapshot = estimator.snapshot({1'120'000'000ULL});
    CAMERA_TEST_CHECK(snapshot.current_xy_valid && snapshot.pose);
    CAMERA_TEST_CHECK(snapshot.pose->x_cm > 30.0 && snapshot.pose->x_cm < 31.1);
    CAMERA_TEST_CHECK(snapshot.pose->y_cm > -20.0 && snapshot.pose->y_cm < -18.9);
    CAMERA_TEST_CHECK(std::abs(snapshot.pose->heading_deg) > 179.0);
    CAMERA_TEST_CHECK(snapshot.position_sigma_cm && *snapshot.position_sigma_cm < 1.0);

    // IMU updates only the field heading observation; it is not a translation model.
    const double x_before_imu = snapshot.pose->x_cm;
    const double y_before_imu = snapshot.pose->y_cm;
    const auto imu_update = estimator.update_imu_heading(
        imu_measurement(1, 1'130'000'000ULL, 178.0, 0.5), {1'140'000'000ULL});
    CAMERA_TEST_CHECK(imu_update.code == PoseEstimatorUpdateCode::Applied);
    snapshot = estimator.snapshot({1'140'000'000ULL});
    CAMERA_TEST_CHECK(snapshot.pose.has_value());
    CAMERA_TEST_CHECK(std::abs(snapshot.pose->x_cm - x_before_imu) < 0.01);
    CAMERA_TEST_CHECK(std::abs(snapshot.pose->y_cm - y_before_imu) < 0.01);

    // Wrong IMU epoch/source is not fused.
    auto bad_imu = imu_measurement(2, 1'150'000'000ULL, 177.0, 0.5);
    bad_imu.reference_epoch_id = "other-epoch";
    CAMERA_TEST_CHECK(estimator.update_imu_heading(bad_imu, {1'150'000'000ULL}).code == PoseEstimatorUpdateCode::SourceMismatch);

    // Gross camera innovation is rejected without changing the state.
    const auto before_reject = estimator.snapshot({1'150'000'000ULL});
    const auto rejected = estimator.update_camera(
        camera_measurement(3, 1'160'000'000ULL, {100.0, 80.0, 0.0}), {1'170'000'000ULL});
    CAMERA_TEST_CHECK(rejected.code == PoseEstimatorUpdateCode::InnovationRejected);
    const auto after_reject = estimator.snapshot({1'160'000'000ULL});
    CAMERA_TEST_CHECK(before_reject.pose && after_reject.pose);
    CAMERA_TEST_CHECK(std::abs(before_reject.pose->x_cm - after_reject.pose->x_cm) < 1e-9);

    // Stale sequence/time is rejected.
    CAMERA_TEST_CHECK(estimator.update_camera(
        camera_measurement(2, 1'170'000'000ULL, {31.0, -19.0, -179.0}), {1'180'000'000ULL}).code ==
        PoseEstimatorUpdateCode::OutOfOrder);

    CAMERA_TEST_CHECK(estimator.update_imu_heading(
        imu_measurement(2, 1'150'000'000ULL, 177.0, 0.5), {2'000'000'000ULL}).code ==
        PoseEstimatorUpdateCode::Stale);

    // Current XY becomes unavailable when the absolute camera observation ages out.
    snapshot = estimator.snapshot({2'000'000'000ULL});
    CAMERA_TEST_CHECK(snapshot.initialized);
    CAMERA_TEST_CHECK(!snapshot.current_xy_valid);
    CAMERA_TEST_CHECK(!snapshot.pose.has_value());
    CAMERA_TEST_CHECK(snapshot.heading_diagnostic_deg.has_value());

    estimator.reset();
    CAMERA_TEST_CHECK(!estimator.snapshot({2'100'000'000ULL}).initialized);
    CAMERA_TEST_CHECK(estimator.update_camera(
        camera_measurement(4, 2'200'000'000ULL, {0.0, 0.0, 0.0}), {2'210'000'000ULL}).code ==
        PoseEstimatorUpdateCode::NotInitialized);

    // Malformed covariance and source identities fail before changing state.
    auto bad_config = config();
    bad_config.process_noise_x_cm2_per_s = 0.0;
    PoseEstimator invalid_estimator(bad_config);
    CAMERA_TEST_CHECK(!invalid_estimator.configuration_valid());
    CAMERA_TEST_CHECK(invalid_estimator.initialize_from_camera(
        camera_measurement(1, 1'000'000'000ULL, {0.0, 0.0, 0.0}), {1'010'000'000ULL}).code ==
        PoseEstimatorUpdateCode::InvalidConfiguration);

    PoseEstimator malformed(config());
    auto malformed_measurement = camera_measurement(1, 1'000'000'000ULL, {0.0, 0.0, 0.0});
    malformed_measurement.covariance[0] = -1.0;
    CAMERA_TEST_CHECK(malformed.initialize_from_camera(malformed_measurement, {1'010'000'000ULL}).code ==
                      PoseEstimatorUpdateCode::InvalidMeasurement);

    const auto converted = make_camera_pose_measurement(
        camera_measurement(5, 3'000'000'000ULL, {12.0, 8.0, 45.0}).metadata,
        GlobalPoseHypothesis{{12.0, 8.0, 45.0}, 0.1, 0.2, 0.4, 0.5, {"G1", "G2"}, "field-r1", "r1", std::string(64, 'a'), "camera-global", "camera-cal-r3", "camera-ray-lut-r7", kRobotBodyMetricFrameId});
    CAMERA_TEST_CHECK(converted.pose.heading_deg == 45.0);
    CAMERA_TEST_CHECK(std::abs(converted.covariance[0] - 0.16) < 1e-12);
    CAMERA_TEST_CHECK(std::abs(converted.covariance[8] - 0.25) < 1e-12);
    return 0;
}
