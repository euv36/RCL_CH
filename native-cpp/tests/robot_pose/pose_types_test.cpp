#include "robot_pose/pose_types.hpp"
#include "robot_pose/imu_observation.hpp"

#include "../test_checks.hpp"

#include <cmath>
#include <limits>

using namespace camera_cpp::robot_pose;

int main() {
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(90.0) - 90.0) < 1e-12);
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(-90.0) + 90.0) < 1e-12);
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(180.0) + 180.0) < 1e-12);
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(-180.0) + 180.0) < 1e-12);
    CAMERA_TEST_CHECK(std::abs(*normalize_heading_deg(540.0) + 180.0) < 1e-12);
    CAMERA_TEST_CHECK(!normalize_heading_deg(std::numeric_limits<double>::infinity()));

    RobotPoseStatus cold_boot;
    CAMERA_TEST_CHECK(cold_boot.state == PoseState::Unavailable);
    CAMERA_TEST_CHECK(!cold_boot.pose.has_value());
    CAMERA_TEST_CHECK(cold_boot.localization_phase == LocalizationPhase::NotInitialized);

    ImuYawObservation imu;
    imu.metadata = {"mpu6050-dmp", "profile", "imu-mount-v1", "imu-reference", 1, {100}, true};
    imu.yaw_deg = 0.0;
    imu.reference_epoch_id = "boot-epoch-1";
    imu.dmp_ready = true;
    CAMERA_TEST_CHECK(valid_imu_yaw_observation(imu));
    imu.overflow = true;
    CAMERA_TEST_CHECK(!valid_imu_yaw_observation(imu));
    return 0;
}
