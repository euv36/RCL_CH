#include "robot_setup_session.hpp"
#include "field_geometry_profile_json.hpp"
#include "test_profile_factory.hpp"

#include <iostream>
#include <limits>
#include <string>

using namespace camera_cpp::robot_pose;

namespace {
int failures = 0;
void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

FieldGeometryProfile sealed_profile() {
    auto profile = test::valid_profile();
    refresh_field_geometry_profile_content_sha256(profile);
    return profile;
}

void test_setup_boot_and_profile_validation() {
    RobotSetupSession session;
    const auto profile = sealed_profile();
    check(session.snapshot().phase == RobotRuntimePhase::Boot, "initial phase is BOOT");
    check(session.authorize_configuration_write() == SetupOperationStatus::InvalidPhase,
          "writes refused before setup config is loaded");
    check(session.enter_setup(profile, 1) == SetupOperationStatus::Allowed,
          "valid Pi profile enters SETUP");
    check(session.snapshot().phase == RobotRuntimePhase::Setup, "phase changes to SETUP");
    check(session.snapshot().configuration_revision == 1, "configuration revision recorded");

    auto tampered = profile;
    tampered.playing_width_y_cm = 170.0;
    check(session.enter_setup(tampered, 2) == SetupOperationStatus::InvalidTransition,
          "SETUP cannot be silently re-entered while active");
    session.reset_to_boot();
    check(session.enter_setup(tampered, 2) == SetupOperationStatus::InvalidProfile,
          "tampered profile rejected at setup entry");
}

void test_manual_pose_and_rate_are_setup_only() {
    RobotSetupSession session;
    const auto profile = sealed_profile();
    check(session.enter_setup(profile, 3) == SetupOperationStatus::Allowed, "setup entered");
    const auto pose = session.validate_manual_setup_pose({12.0, -20.0, 180.0});
    check(pose.status == SetupOperationStatus::Allowed && pose.normalized_pose.has_value(),
          "manual pose accepted in setup");
    check(pose.normalized_pose && pose.normalized_pose->heading_deg == -180.0,
          "manual heading normalized to signed interval");
    check(session.validate_manual_setup_pose({std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}).status ==
              SetupOperationStatus::InvalidPose, "non-finite manual pose rejected");
    check(session.validate_manual_setup_pose({120.0, 0.0, 0.0}).status ==
              SetupOperationStatus::PoseOutsidePlayableArea, "manual pose outside playable polygon rejected");
    for (const int rate : {10, 20, 30, 50})
        check(session.validate_requested_pose_rate(rate) == SetupOperationStatus::Allowed,
              "approved pose rate allowed");
    check(session.validate_requested_pose_rate(15) == SetupOperationStatus::UnsupportedPoseRate,
          "unsupported pose rate rejected");
}

void test_committed_profile_updates_revision_only_in_setup() {
    RobotSetupSession session;
    const auto first = sealed_profile();
    check(session.enter_setup(first, 5) == SetupOperationStatus::Allowed, "setup entered");
    auto second = first;
    second.revision = "r2";
    second.playing_width_y_cm = 160.0;
    refresh_field_geometry_profile_content_sha256(second);
    check(session.accept_committed_profile(second, 4, 6) == SetupOperationStatus::RevisionMismatch,
          "stale expected revision rejected");
    check(session.accept_committed_profile(second, 5, 6) == SetupOperationStatus::Allowed,
          "committed profile accepted with expected current revision");
    check(session.snapshot().configuration_revision == 6, "new config revision recorded");
    check(session.snapshot().profile_content_sha256 == second.content_sha256,
          "new profile content hash recorded");
    check(session.arm_match(6, second.content_sha256) == SetupOperationStatus::Allowed,
          "match arms with committed revision");
    check(session.accept_committed_profile(first, 6, 7) == SetupOperationStatus::InvalidPhase,
          "profile cannot change after match is armed");
}

void test_match_arm_freezes_setup_mutations() {
    RobotSetupSession session;
    const auto profile = sealed_profile();
    check(session.enter_setup(profile, 9) == SetupOperationStatus::Allowed, "setup entered");
    check(session.arm_match(8, profile.content_sha256) == SetupOperationStatus::RevisionMismatch,
          "stale config revision cannot arm match");
    check(session.arm_match(9, std::string(64, 'b')) == SetupOperationStatus::ProfileHashMismatch,
          "different profile hash cannot arm match");
    check(session.arm_match(9, profile.content_sha256) == SetupOperationStatus::Allowed,
          "matching revision and hash arm match");
    check(session.snapshot().phase == RobotRuntimePhase::MatchArmed, "match armed phase set");
    check(session.authorize_configuration_write() == SetupOperationStatus::InvalidPhase,
          "configuration locked at MATCH_ARMED");
    check(session.validate_manual_setup_pose({0.0, 0.0, 0.0}).status == SetupOperationStatus::InvalidPhase,
          "manual pose locked at MATCH_ARMED");
    check(session.validate_requested_pose_rate(30) == SetupOperationStatus::InvalidPhase,
          "rate changes locked at MATCH_ARMED");
}

void test_match_active_has_no_windows_dependency() {
    RobotSetupSession session;
    const auto profile = sealed_profile();
    check(session.enter_setup(profile, 11) == SetupOperationStatus::Allowed, "setup entered");
    check(session.arm_match(11, profile.content_sha256) == SetupOperationStatus::Allowed, "match armed");
    check(session.activate_match() == SetupOperationStatus::Allowed, "match active");
    check(session.snapshot().phase == RobotRuntimePhase::MatchActive, "phase is MATCH_ACTIVE");
    check(session.authorize_configuration_write() == SetupOperationStatus::InvalidPhase,
          "match continues with setup writes disabled");
    check(session.finish_match() == SetupOperationStatus::Allowed, "explicit match finish returns to setup");
    check(session.authorize_configuration_write() == SetupOperationStatus::Allowed,
          "setup edits allowed only after match explicitly ends");
}

void test_fault_requires_explicit_recovery() {
    RobotSetupSession session;
    const auto profile = sealed_profile();
    check(session.enter_setup(profile, 4) == SetupOperationStatus::Allowed, "setup entered");
    session.enter_fault("camera subsystem fault");
    check(session.snapshot().phase == RobotRuntimePhase::Fault, "fault phase set");
    check(session.authorize_configuration_write() == SetupOperationStatus::InvalidPhase,
          "fault phase denies config mutation");
    check(session.enter_setup(profile, 4) == SetupOperationStatus::Allowed,
          "explicit profile reload recovers to setup");
}

} // namespace

int main() {
    test_setup_boot_and_profile_validation();
    test_manual_pose_and_rate_are_setup_only();
    test_committed_profile_updates_revision_only_in_setup();
    test_match_arm_freezes_setup_mutations();
    test_match_active_has_no_windows_dependency();
    test_fault_requires_explicit_recovery();
    if (failures != 0) {
        std::cerr << failures << " setup-session test(s) failed\n";
        return 1;
    }
    std::cout << "All robot setup session tests passed\n";
    return 0;
}
