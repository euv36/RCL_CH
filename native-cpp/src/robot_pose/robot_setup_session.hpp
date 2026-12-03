#pragma once

#include "field_geometry_profile.hpp"
#include "pose_types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

enum class RobotRuntimePhase { Boot, Setup, MatchArmed, MatchActive, Fault };

enum class SetupOperationStatus {
    Allowed,
    InvalidPhase,
    InvalidProfile,
    RevisionMismatch,
    ProfileHashMismatch,
    InvalidPose,
    PoseOutsidePlayableArea,
    UnsupportedPoseRate,
    InvalidTransition
};

struct RobotRuntimeSnapshot {
    RobotRuntimePhase phase = RobotRuntimePhase::Boot;
    std::uint64_t configuration_revision = 0;
    std::string profile_id;
    std::string profile_content_sha256;
    std::optional<std::uint64_t> armed_revision;
    std::optional<std::string> armed_profile_content_sha256;
    std::optional<std::string> fault_reason;
    std::uint64_t transition_sequence = 0;
};

struct ManualSetupPoseResult {
    SetupOperationStatus status = SetupOperationStatus::InvalidPhase;
    std::optional<Pose2CmDeg> normalized_pose;
    std::vector<std::string> errors;
};

// Pure Pi-owned match/setup lifecycle gate. It does not open a network socket,
// persist a config, initialize the EKF or send drive commands. The actual Pi
// runtime must be the single owner and call this gate before applying any
// Windows Setup Console mutation. Localization lifecycle remains independent.
class RobotSetupSession {
public:
    [[nodiscard]] SetupOperationStatus enter_setup(
        const FieldGeometryProfile& profile, std::uint64_t configuration_revision);

    // Called only after the external Pi profile store has atomically committed
    // the new profile. This updates the runtime's accepted revision/hash.
    [[nodiscard]] SetupOperationStatus accept_committed_profile(
        const FieldGeometryProfile& profile,
        std::uint64_t expected_current_revision,
        std::uint64_t new_configuration_revision);

    [[nodiscard]] SetupOperationStatus arm_match(
        std::uint64_t expected_configuration_revision,
        const std::string& expected_profile_content_sha256);

    [[nodiscard]] SetupOperationStatus activate_match();
    [[nodiscard]] SetupOperationStatus finish_match();
    void enter_fault(std::string reason);
    void reset_to_boot() noexcept;

    [[nodiscard]] SetupOperationStatus authorize_configuration_write() const noexcept;
    [[nodiscard]] ManualSetupPoseResult validate_manual_setup_pose(
        const Pose2CmDeg& pose) const;
    [[nodiscard]] SetupOperationStatus validate_requested_pose_rate(int rate_hz) const noexcept;

    [[nodiscard]] RobotRuntimeSnapshot snapshot() const;

private:
    void set_phase(RobotRuntimePhase phase);

    RobotRuntimePhase phase_ = RobotRuntimePhase::Boot;
    std::uint64_t configuration_revision_ = 0;
    std::optional<FieldGeometryProfile> active_profile_;
    std::string profile_id_;
    std::string profile_content_sha256_;
    std::optional<std::uint64_t> armed_revision_;
    std::optional<std::string> armed_profile_content_sha256_;
    std::optional<std::string> fault_reason_;
    std::uint64_t transition_sequence_ = 0;
};

} // namespace camera_cpp::robot_pose
