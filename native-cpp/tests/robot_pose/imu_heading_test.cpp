#include "robot_pose/imu_heading.hpp"
#include "../test_checks.hpp"

#include <cmath>

using namespace camera_cpp::robot_pose;

int main() {
    ImuYawObservation sample;
    sample.metadata = {"mpu6050", "field-r1", "imu-cal-r2", "imu-mount-r1", 4, {2000}, true};
    sample.yaw_deg = 179.0;
    sample.reference_epoch_id = "camera-aligned-epoch-9";
    sample.dmp_ready = true;

    ImuFieldHeadingAlignment alignment;
    alignment.profile_id = "field-r1";
    alignment.calibration_id = "imu-cal-r2";
    alignment.source_frame_id = "imu-mount-r1";
    alignment.reference_epoch_id = "camera-aligned-epoch-9";
    alignment.imu_yaw_at_reference_deg = -179.0;
    alignment.field_heading_at_reference_deg = 0.0;
    alignment.yaw_sign = 1.0;

    auto result = align_imu_yaw_to_field_heading(sample, alignment, 1.5);
    CAMERA_TEST_CHECK(result.status == ImuHeadingStatus::Valid);
    CAMERA_TEST_CHECK(result.measurement.has_value());
    CAMERA_TEST_CHECK(std::abs(result.measurement->heading_deg - -2.0) < 1e-9);

    alignment.yaw_sign = -1.0;
    result = align_imu_yaw_to_field_heading(sample, alignment, 1.5);
    CAMERA_TEST_CHECK(result.status == ImuHeadingStatus::Valid);
    CAMERA_TEST_CHECK(std::abs(result.measurement->heading_deg - 2.0) < 1e-9);

    alignment.yaw_sign = 0.0;
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(sample, alignment, 1.5).status ==
                      ImuHeadingStatus::InvalidAlignment);
    alignment.yaw_sign = 1.0;

    auto bad_profile = sample;
    bad_profile.metadata.profile_id = "other";
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(bad_profile, alignment, 1.5).status ==
                      ImuHeadingStatus::ProfileMismatch);
    auto bad_calibration = sample;
    bad_calibration.metadata.calibration_id = "other";
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(bad_calibration, alignment, 1.5).status ==
                      ImuHeadingStatus::CalibrationMismatch);
    auto bad_frame = sample;
    bad_frame.metadata.frame_id = "other";
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(bad_frame, alignment, 1.5).status ==
                      ImuHeadingStatus::FrameMismatch);
    auto bad_epoch = sample;
    bad_epoch.reference_epoch_id = "new-epoch";
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(bad_epoch, alignment, 1.5).status ==
                      ImuHeadingStatus::EpochMismatch);
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(sample, alignment, 0.0).status ==
                      ImuHeadingStatus::InvalidVariance);

    sample.overflow = true;
    CAMERA_TEST_CHECK(align_imu_yaw_to_field_heading(sample, alignment, 1.5).status ==
                      ImuHeadingStatus::InvalidSample);
    return 0;
}
