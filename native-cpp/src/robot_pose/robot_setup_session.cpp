#include "robot_setup_session.hpp"

#include "field_geometry_profile_json.hpp"

#include <algorithm>
#include <iterator>

namespace camera_cpp::robot_pose {

void RobotSetupSession::set_phase(RobotRuntimePhase phase) {
    if (phase_ == phase) return;
    phase_ = phase;
    ++transition_sequence_;
}

SetupOperationStatus RobotSetupSession::enter_setup(
    const FieldGeometryProfile& profile, std::uint64_t configuration_revision) {
    if (phase_ != RobotRuntimePhase::Boot && phase_ != RobotRuntimePhase::Fault)
        return SetupOperationStatus::InvalidTransition;
    const auto validation = validate_field_geometry_profile(profile);
    if (!validation.valid) return SetupOperationStatus::InvalidProfile;
    if (profile.content_sha256 != compute_field_geometry_profile_content_sha256(profile))
        return SetupOperationStatus::InvalidProfile;
    if (configuration_revision == 0) return SetupOperationStatus::RevisionMismatch;

    configuration_revision_ = configuration_revision;
    active_profile_ = profile;
    profile_id_ = profile.profile_id;
    profile_content_sha256_ = profile.content_sha256;
    armed_revision_.reset();
    armed_profile_content_sha256_.reset();
    fault_reason_.reset();
    set_phase(RobotRuntimePhase::Setup);
    return SetupOperationStatus::Allowed;
}

SetupOperationStatus RobotSetupSession::accept_committed_profile(
    const FieldGeometryProfile& profile,
    std::uint64_t expected_current_revision,
    std::uint64_t new_configuration_revision) {
    if (phase_ != RobotRuntimePhase::Setup) return SetupOperationStatus::InvalidPhase;
    if (expected_current_revision != configuration_revision_ ||
        new_configuration_revision <= configuration_revision_)
        return SetupOperationStatus::RevisionMismatch;
    const auto validation = validate_field_geometry_profile(profile);
    if (!validation.valid ||
        profile.content_sha256 != compute_field_geometry_profile_content_sha256(profile))
        return SetupOperationStatus::InvalidProfile;
    active_profile_ = profile;
    profile_id_ = profile.profile_id;
    profile_content_sha256_ = profile.content_sha256;
    configuration_revision_ = new_configuration_revision;
    ++transition_sequence_;
    return SetupOperationStatus::Allowed;
}

SetupOperationStatus RobotSetupSession::arm_match(
    std::uint64_t expected_configuration_revision,
    const std::string& expected_profile_content_sha256) {
    if (phase_ != RobotRuntimePhase::Setup) return SetupOperationStatus::InvalidTransition;
    if (expected_configuration_revision != configuration_revision_)
        return SetupOperationStatus::RevisionMismatch;
    if (expected_profile_content_sha256 != profile_content_sha256_)
        return SetupOperationStatus::ProfileHashMismatch;
    armed_revision_ = configuration_revision_;
    armed_profile_content_sha256_ = profile_content_sha256_;
    set_phase(RobotRuntimePhase::MatchArmed);
    return SetupOperationStatus::Allowed;
}

SetupOperationStatus RobotSetupSession::activate_match() {
    if (phase_ != RobotRuntimePhase::MatchArmed || !armed_revision_ ||
        !armed_profile_content_sha256_) return SetupOperationStatus::InvalidTransition;
    set_phase(RobotRuntimePhase::MatchActive);
    return SetupOperationStatus::Allowed;
}

SetupOperationStatus RobotSetupSession::finish_match() {
    if (phase_ != RobotRuntimePhase::MatchActive) return SetupOperationStatus::InvalidTransition;
    armed_revision_.reset();
    armed_profile_content_sha256_.reset();
    set_phase(RobotRuntimePhase::Setup);
    return SetupOperationStatus::Allowed;
}

void RobotSetupSession::enter_fault(std::string reason) {
    fault_reason_ = std::move(reason);
    armed_revision_.reset();
    armed_profile_content_sha256_.reset();
    set_phase(RobotRuntimePhase::Fault);
}

void RobotSetupSession::reset_to_boot() noexcept {
    phase_ = RobotRuntimePhase::Boot;
    configuration_revision_ = 0;
    active_profile_.reset();
    profile_id_.clear();
    profile_content_sha256_.clear();
    armed_revision_.reset();
    armed_profile_content_sha256_.reset();
    fault_reason_.reset();
    ++transition_sequence_;
}

SetupOperationStatus RobotSetupSession::authorize_configuration_write() const noexcept {
    return phase_ == RobotRuntimePhase::Setup ? SetupOperationStatus::Allowed :
                                                SetupOperationStatus::InvalidPhase;
}

ManualSetupPoseResult RobotSetupSession::validate_manual_setup_pose(const Pose2CmDeg& pose) const {
    ManualSetupPoseResult result;
    if (phase_ != RobotRuntimePhase::Setup) {
        result.status = SetupOperationStatus::InvalidPhase;
        return result;
    }
    if (!finite(pose) || !normalize_heading_deg(pose.heading_deg)) {
        result.status = SetupOperationStatus::InvalidPose;
        result.errors.emplace_back("manual setup pose must be finite with a normalizable heading");
        return result;
    }
    if (!active_profile_) {
        result.status = SetupOperationStatus::InvalidProfile;
        return result;
    }
    const auto location = locate_point_in_playable_polygon(*active_profile_, {pose.x_cm, pose.y_cm});
    if (location == PlayablePointLocation::Outside || location == PlayablePointLocation::Invalid) {
        result.status = SetupOperationStatus::PoseOutsidePlayableArea;
        result.errors.emplace_back("manual setup pose reference point must lie in the playable polygon");
        return result;
    }
    result.status = SetupOperationStatus::Allowed;
    result.normalized_pose = pose;
    result.normalized_pose->heading_deg = *normalize_heading_deg(pose.heading_deg);
    return result;
}

SetupOperationStatus RobotSetupSession::validate_requested_pose_rate(int rate_hz) const noexcept {
    if (phase_ != RobotRuntimePhase::Setup) return SetupOperationStatus::InvalidPhase;
    constexpr int allowed_rates[]{10, 20, 30, 50};
    return std::find(std::begin(allowed_rates), std::end(allowed_rates), rate_hz) !=
                   std::end(allowed_rates)
               ? SetupOperationStatus::Allowed
               : SetupOperationStatus::UnsupportedPoseRate;
}

RobotRuntimeSnapshot RobotSetupSession::snapshot() const {
    return {phase_, configuration_revision_, profile_id_, profile_content_sha256_,
            armed_revision_, armed_profile_content_sha256_, fault_reason_, transition_sequence_};
}

} // namespace camera_cpp::robot_pose
