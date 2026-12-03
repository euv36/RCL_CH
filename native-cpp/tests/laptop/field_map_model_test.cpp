#include "laptop/field_map_model.hpp"
#include "robot_pose/field_geometry_profile_json.hpp"

#include "../test_checks.hpp"

using namespace camera_cpp::laptop;
using namespace camera_cpp::robot_pose;

namespace {
RobotPoseStatus status_for(const FieldGeometryProfile& profile) {
    RobotPoseStatus status;
    status.state = PoseState::Valid;
    status.mode = PoseMode::Fused;
    status.profile_id = profile.profile_id;
    status.profile_revision = profile.revision;
    status.profile_content_sha256 = profile.content_sha256;
    status.sequence = 1;
    status.age_ms = 20;
    status.localization_phase = LocalizationPhase::Tracking;
    status.pose = Pose2CmDeg{0.0, 0.0, 90.0};
    status.camera_source = {SourceState::Valid, 20};
    status.imu_source = {SourceState::Valid, 18};
    status.uncertainty.position_sigma_cm = 1.0;
    status.uncertainty.heading_sigma_deg = 2.0;
    status.g3 = {ObjectState::Measured, 20.0, 10.0, 22.36, 10};
    return status;
}
}

int main() {
    auto profile = make_rcj_2026_field_preview_profile();
    CAMERA_TEST_CHECK(validate_field_geometry_profile(profile).valid);
    CAMERA_TEST_CHECK(profile.content_sha256 == compute_field_geometry_profile_content_sha256(profile));

    FieldMapModelInput input;
    auto preview = build_field_map_model(input);
    CAMERA_TEST_CHECK(preview.state == FieldMapDisplayState::ProfileMissing);

    input.profile = &profile;
    input.profile_preview_only = true;
    preview = build_field_map_model(input);
    CAMERA_TEST_CHECK(preview.state == FieldMapDisplayState::ProfilePreviewOnly);
    CAMERA_TEST_CHECK(!preview.robot_pose);
    CAMERA_TEST_CHECK(preview.safety_unknown);

    auto status = status_for(profile);
    input.profile_preview_only = false;
    input.transport_available = true;
    input.payload_state = RobotPosePayloadState::Valid;
    input.pose_status = &status;
    auto localized = build_field_map_model(input);
    CAMERA_TEST_CHECK(localized.state == FieldMapDisplayState::Tracking);
    CAMERA_TEST_CHECK(localized.camera_source_age_ms == 20);
    CAMERA_TEST_CHECK(localized.imu_source_age_ms == 18);
    CAMERA_TEST_CHECK(localized.profile_matches_pose);
    CAMERA_TEST_CHECK(localized.pose_is_current);
    CAMERA_TEST_CHECK(localized.robot_pose.has_value());
    CAMERA_TEST_CHECK(localized.center_to_boundary_cm.has_value());
    CAMERA_TEST_CHECK(*localized.center_to_boundary_cm > 78.9 &&
                      *localized.center_to_boundary_cm < 79.1);
    CAMERA_TEST_CHECK(localized.safety_unknown); // no approved footprint
    CAMERA_TEST_CHECK(localized.objects[2].position.has_value());

    auto revision_mismatch = status;
    revision_mismatch.profile_revision = "rev-old";
    input.pose_status = &revision_mismatch;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::ProfileMismatch);

    auto mismatch = status;
    mismatch.profile_content_sha256 = std::string(64, 'b');
    input.pose_status = &mismatch;
    auto wrong_profile = build_field_map_model(input);
    CAMERA_TEST_CHECK(wrong_profile.state == FieldMapDisplayState::ProfileMismatch);
    CAMERA_TEST_CHECK(!wrong_profile.robot_pose);

    input.pose_status = &status;
    input.transport_stale = true;
    auto stale = build_field_map_model(input);
    CAMERA_TEST_CHECK(stale.state == FieldMapDisplayState::PoseStale);
    CAMERA_TEST_CHECK(!stale.robot_pose);
    input.transport_stale = false;
    auto old_pose = status;
    old_pose.age_ms = 2001;
    input.pose_status = &old_pose;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::PoseStale);
    input.pose_status = &status;

    status.camera_source.state = SourceState::Stale;
    input.pose_status = &status;
    const auto camera_stale = build_field_map_model(input);
    CAMERA_TEST_CHECK(camera_stale.state == FieldMapDisplayState::PoseStale);
    CAMERA_TEST_CHECK(!camera_stale.robot_pose); // IMU must not keep stale XY alive
    status.camera_source.state = SourceState::Valid;
    status.imu_source.state = SourceState::Stale;
    const auto imu_stale = build_field_map_model(input);
    CAMERA_TEST_CHECK(imu_stale.state == FieldMapDisplayState::Degraded);
    CAMERA_TEST_CHECK(imu_stale.robot_pose.has_value()); // fresh camera XY remains current
    status.imu_source.state = SourceState::Valid;

    status.localization_phase = LocalizationPhase::Ambiguous;
    status.state = PoseState::Unavailable;
    status.pose.reset();
    input.pose_status = &status;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::Ambiguous);
    status.localization_phase = LocalizationPhase::RelocalizationRequired;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::RelocalizationRequired);
    status.localization_phase = LocalizationPhase::Localizing;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::Localizing);
    status.localization_phase = LocalizationPhase::NotInitialized;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::NotInitialized);
    status.localization_phase = LocalizationPhase::Unavailable;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::Unavailable);
    status.localization_phase = LocalizationPhase::Invalid;
    status.state = PoseState::Invalid;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::PoseInvalid);

    input.payload_state = RobotPosePayloadState::UnsupportedSchema;
    CAMERA_TEST_CHECK(build_field_map_model(input).state == FieldMapDisplayState::PoseInvalid);
    return 0;
}
