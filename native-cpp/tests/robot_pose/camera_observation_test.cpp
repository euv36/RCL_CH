#include "robot_pose/camera_observation.hpp"
#include "test_profile_factory.hpp"

#include "../test_checks.hpp"

using namespace camera_cpp::robot_pose;

int main() {
    const auto profile = test::valid_profile();
    CameraMetricObservation observation;
    observation.metadata = {"camera-front", profile.profile_id, "cal-17", "camera-to-robot-v2", 1, {1000000}, true};
    observation.profile_revision = profile.revision;
    observation.profile_content_sha256 = profile.content_sha256;
    observation.measurement_frame_id = kRobotBodyMetricFrameId;
    observation.landmarks.push_back({"G1", {80.0, 12.0}, 1.0, 0.0, 1.5});
    observation.landmarks.push_back({"G2", {-75.0, 10.0}, 1.2, 0.1, 1.6});

    const auto valid = validate_camera_metric_observation(observation, profile);
    CAMERA_TEST_CHECK(valid.valid);

    auto wrong_profile = observation;
    wrong_profile.metadata.profile_id = "other-profile";
    CAMERA_TEST_CHECK(!validate_camera_metric_observation(wrong_profile, profile).valid);

    auto bad_covariance = observation;
    bad_covariance.landmarks.front().covariance_xy = 10.0;
    CAMERA_TEST_CHECK(!validate_camera_metric_observation(bad_covariance, profile).valid);

    auto duplicate = observation;
    duplicate.landmarks.push_back(duplicate.landmarks.front());
    CAMERA_TEST_CHECK(!validate_camera_metric_observation(duplicate, profile).valid);

    auto pixel_only = observation;
    pixel_only.metadata.calibration_id.clear();
    CAMERA_TEST_CHECK(!validate_camera_metric_observation(pixel_only, profile).valid);

    auto unknown_landmark = observation;
    unknown_landmark.landmarks.front().landmark_id = "G3";
    CAMERA_TEST_CHECK(!validate_camera_metric_observation(unknown_landmark, profile).valid);
    return 0;
}
