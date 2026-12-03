#include "laptop/robot_pose_status_parser.hpp"
#include "robot_pose/robot_pose_status_serializer.hpp"

#include "../test_checks.hpp"

using namespace camera_cpp::laptop;
using namespace camera_cpp::robot_pose;

int main() {
    nlohmann::json root = nlohmann::json::object();
    CAMERA_TEST_CHECK(parse_robot_pose_payload(root).payload_state == RobotPosePayloadState::Missing);

    RobotPoseStatus source;
    source.state = PoseState::Valid;
    source.mode = PoseMode::Fused;
    source.profile_id = "profile-A";
    source.profile_revision = "rev-2";
    source.profile_content_sha256 = std::string(64, 'a');
    source.sequence = 12;
    source.age_ms = 24;
    source.localization_phase = LocalizationPhase::Tracking;
    source.pose = Pose2CmDeg{0.0, -42.5, 90.0};
    source.uncertainty.position_sigma_cm = 1.5;
    source.uncertainty.heading_sigma_deg = 2.0;
    source.camera_source = {SourceState::Valid, 24};
    source.imu_source = {SourceState::Valid, 20};
    source.g1 = {ObjectState::Configured, -109.5, 0.0, 20.0, std::nullopt};
    source.g2 = {ObjectState::Configured, 109.5, 0.0, 20.0, std::nullopt};
    source.g3 = {ObjectState::Measured, 0.0, 0.0, 42.0, 12};
    root["robot_pose"] = RobotPoseStatusSerializer::to_json(source);
    const auto parsed = parse_robot_pose_payload(root);
    CAMERA_TEST_CHECK(parsed.payload_state == RobotPosePayloadState::Valid);
    CAMERA_TEST_CHECK(parsed.status.has_value());
    CAMERA_TEST_CHECK(parsed.status->pose.has_value());
    CAMERA_TEST_CHECK(parsed.status->pose->x_cm == 0.0); // zero is not null
    CAMERA_TEST_CHECK(parsed.status->pose->y_cm == -42.5);
    CAMERA_TEST_CHECK(parsed.status->profile_content_sha256 == std::string(64, 'a'));
    CAMERA_TEST_CHECK(parsed.status->g3.age_ms == 12);

    auto unsupported = root;
    unsupported["robot_pose"]["schema_version"] = 2;
    CAMERA_TEST_CHECK(parse_robot_pose_payload(unsupported).payload_state ==
                     RobotPosePayloadState::UnsupportedSchema);

    auto wrong_frame = root;
    wrong_frame["robot_pose"]["frame"] = "camera";
    CAMERA_TEST_CHECK(parse_robot_pose_payload(wrong_frame).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto wrong_phase = root;
    wrong_phase["robot_pose"]["localization"]["phase"] = "unknown";
    CAMERA_TEST_CHECK(parse_robot_pose_payload(wrong_phase).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto missing_reason = root;
    missing_reason["robot_pose"]["localization"].erase("reason_code");
    CAMERA_TEST_CHECK(parse_robot_pose_payload(missing_reason).payload_state ==
                     RobotPosePayloadState::Invalid);
    auto missing_profile_hash = root;
    missing_profile_hash["robot_pose"].erase("profile_content_sha256");
    CAMERA_TEST_CHECK(parse_robot_pose_payload(missing_profile_hash).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto null_pose = root;
    null_pose["robot_pose"]["state"] = "unavailable";
    null_pose["robot_pose"]["localization"]["phase"] = "unavailable";
    null_pose["robot_pose"]["pose"]["x_cm"] = nullptr;
    null_pose["robot_pose"]["pose"]["y_cm"] = nullptr;
    null_pose["robot_pose"]["pose"]["heading_deg"] = nullptr;
    CAMERA_TEST_CHECK(parse_robot_pose_payload(null_pose).payload_state ==
                     RobotPosePayloadState::Valid);

    auto partial_pose = root;
    partial_pose["robot_pose"]["pose"]["x_cm"] = 0.0;
    partial_pose["robot_pose"]["pose"]["y_cm"] = nullptr;
    partial_pose["robot_pose"]["pose"]["heading_deg"] = nullptr;
    CAMERA_TEST_CHECK(parse_robot_pose_payload(partial_pose).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto nan_pose = root;
    nan_pose["robot_pose"]["pose"]["x_cm"] = std::numeric_limits<double>::quiet_NaN();
    CAMERA_TEST_CHECK(parse_robot_pose_payload(nan_pose).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto wrong_object_number = root;
    wrong_object_number["robot_pose"]["objects"]["G3"]["x_cm"] = "zero";
    CAMERA_TEST_CHECK(parse_robot_pose_payload(wrong_object_number).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto bad_mode = root;
    bad_mode["robot_pose"]["mode"] = "future_mode";
    CAMERA_TEST_CHECK(parse_robot_pose_payload(bad_mode).payload_state ==
                     RobotPosePayloadState::Invalid);

    auto bad_object = root;
    bad_object["robot_pose"]["objects"]["G3"]["state"] = "measured";
    bad_object["robot_pose"]["objects"]["G3"]["age_ms"] = nullptr;
    CAMERA_TEST_CHECK(parse_robot_pose_payload(bad_object).payload_state ==
                     RobotPosePayloadState::Invalid);
    return 0;
}
