#include "robot_pose/robot_pose_status_serializer.hpp"

#include "../test_checks.hpp"

using namespace camera_cpp::robot_pose;

int main() {
    RobotPoseStatus cold;
    cold.state = PoseState::Unavailable;
    cold.localization_phase = LocalizationPhase::NotInitialized;
    cold.reason = LocalizationReason::ColdBoot;
    const auto cold_json = RobotPoseStatusSerializer::to_json(cold);
    CAMERA_TEST_CHECK(cold_json.at("schema_version") == 1);
    CAMERA_TEST_CHECK(cold_json.at("state") == "unavailable");
    CAMERA_TEST_CHECK(cold_json.at("localization").at("phase") == "not_initialized");
    CAMERA_TEST_CHECK(cold_json.at("localization").at("reason_code") == "cold_boot");
    CAMERA_TEST_CHECK(cold_json.at("pose").at("x_cm").is_null());
    CAMERA_TEST_CHECK(cold_json.at("pose").at("y_cm").is_null());
    CAMERA_TEST_CHECK(cold_json.at("pose").at("heading_deg").is_null());
    CAMERA_TEST_CHECK(cold_json.at("sources").at("camera").at("age_ms").is_null());
    CAMERA_TEST_CHECK(cold_json.at("objects").at("G3").at("state") == "unavailable");

    cold.localization_phase = LocalizationPhase::Unavailable;
    cold.reason = LocalizationReason::PoseUncertaintyExceeded;
    const auto uncertainty_json = RobotPoseStatusSerializer::to_json(cold);
    CAMERA_TEST_CHECK(uncertainty_json.at("localization").at("reason_code") == "pose_uncertainty_exceeded");

    RobotPoseStatus localized;
    localized.state = PoseState::Valid;
    localized.mode = PoseMode::Fused;
    localized.profile_id = "field-r1";
    localized.profile_revision = "rev-2";
    localized.profile_content_sha256 = std::string(64, 'a');
    localized.sequence = 4;
    localized.age_ms = 8;
    localized.localization_phase = LocalizationPhase::Tracking;
    localized.pose = Pose2CmDeg{0.0, -12.5, 180.0};
    localized.uncertainty.position_sigma_cm = 1.2;
    localized.uncertainty.heading_sigma_deg = 2.5;
    localized.camera_source = {SourceState::Valid, 8};
    localized.imu_source = {SourceState::Stale, 120};
    localized.g1 = {ObjectState::Configured, -109.5, 0.0, 20.0, std::nullopt};
    const auto json = RobotPoseStatusSerializer::to_json(localized);
    CAMERA_TEST_CHECK(json.at("profile_revision") == "rev-2");
    CAMERA_TEST_CHECK(json.at("profile_content_sha256") == std::string(64, 'a'));
    CAMERA_TEST_CHECK(json.at("pose").at("x_cm") == 0.0);
    CAMERA_TEST_CHECK(json.at("pose").at("y_cm") == -12.5);
    CAMERA_TEST_CHECK(json.at("pose").at("heading_deg") == -180.0);
    CAMERA_TEST_CHECK(json.at("objects").at("G1").at("x_cm") == -109.5);
    CAMERA_TEST_CHECK(json.at("objects").at("G1").at("age_ms").is_null());
    CAMERA_TEST_CHECK(json.at("objects").at("G2").at("x_cm").is_null());

    localized.g2 = {ObjectState::Measured, 10.0, 20.0, 22.0, std::nullopt};
    localized.g3 = {ObjectState::Configured, 1.0, 2.0, 3.0, std::nullopt};
    const auto invalid_objects = RobotPoseStatusSerializer::to_json(localized);
    CAMERA_TEST_CHECK(invalid_objects.at("objects").at("G2").at("state") == "invalid");
    CAMERA_TEST_CHECK(invalid_objects.at("objects").at("G2").at("x_cm").is_null());
    CAMERA_TEST_CHECK(invalid_objects.at("objects").at("G3").at("state") == "invalid");

    localized.state = PoseState::Unavailable;
    const auto unavailable = RobotPoseStatusSerializer::to_json(localized);
    CAMERA_TEST_CHECK(unavailable.at("pose").at("x_cm").is_null());

    localized.state = PoseState::Valid;
    localized.localization_phase = LocalizationPhase::RelocalizationRequired;
    const auto relocalizing = RobotPoseStatusSerializer::to_json(localized);
    CAMERA_TEST_CHECK(relocalizing.at("pose").at("x_cm").is_null());
    CAMERA_TEST_CHECK(relocalizing.at("mode").is_null());

    // Non-finite optional uncertainty never escapes to JSON as NaN/Inf.
    localized.uncertainty.position_sigma_cm = std::numeric_limits<double>::quiet_NaN();
    const auto non_finite = RobotPoseStatusSerializer::to_json(localized);
    CAMERA_TEST_CHECK(non_finite.at("uncertainty").at("position_sigma_cm").is_null());
    return 0;
}
