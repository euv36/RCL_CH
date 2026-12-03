#pragma once

#include "robot_pose/boundary_clearance.hpp"
#include "robot_pose/field_geometry_profile.hpp"
#include "robot_pose/pose_types.hpp"
#include "laptop/robot_pose_status_parser.hpp"

#include <array>
#include <optional>
#include <string>

namespace camera_cpp::laptop {

enum class FieldMapDisplayState {
    ProfileMissing,
    ProfilePreviewOnly,
    ProfileInvalid,
    PoseMissing,
    PoseInvalid,
    PoseStale,
    ProfileMismatch,
    NotInitialized,
    Localizing,
    Ambiguous,
    RelocalizationRequired,
    Tracking,
    Degraded,
    Unavailable
};

struct FieldMapObjectView {
    robot_pose::ObjectState state = robot_pose::ObjectState::Unavailable;
    std::optional<robot_pose::Point2Cm> position;
    std::optional<double> distance_cm;
    std::optional<std::uint64_t> age_ms;
};

struct FieldMapModelInput {
    const robot_pose::FieldGeometryProfile* profile = nullptr;
    const robot_pose::RobotFootprintProfile* footprint = nullptr;
    RobotPosePayloadState payload_state = RobotPosePayloadState::Missing;
    const robot_pose::RobotPoseStatus* pose_status = nullptr;
    bool transport_available = false;
    bool transport_stale = false;
    bool profile_preview_only = false;
    std::uint64_t maximum_pose_age_ms = 2000;
    std::uint64_t maximum_object_age_ms = 2000;
    robot_pose::BoundaryClearanceOptions clearance_options{};
};

struct FieldMapModel {
    FieldMapDisplayState state = FieldMapDisplayState::PoseMissing;
    std::string state_label = "POSE UNAVAILABLE";
    std::string profile_id;
    std::string profile_revision;
    std::string profile_hash;
    std::optional<robot_pose::Pose2CmDeg> robot_pose;
    robot_pose::PoseUncertainty uncertainty{};
    std::array<FieldMapObjectView, 3> objects{};
    robot_pose::SourceState camera_source_state = robot_pose::SourceState::Missing;
    robot_pose::SourceState imu_source_state = robot_pose::SourceState::Missing;
    std::optional<std::uint64_t> camera_source_age_ms;
    std::optional<std::uint64_t> imu_source_age_ms;
    std::optional<robot_pose::LocalizationReason> localization_reason;
    std::optional<double> center_to_boundary_cm;
    std::optional<double> body_edge_clearance_cm;
    std::optional<double> conservative_clearance_cm;
    bool safety_unknown = true;
    bool profile_matches_pose = false;
    bool pose_is_current = false;
};

[[nodiscard]] robot_pose::FieldGeometryProfile make_rcj_2026_field_preview_profile();
[[nodiscard]] FieldMapModel build_field_map_model(const FieldMapModelInput& input);
[[nodiscard]] const char* field_map_state_label(FieldMapDisplayState state) noexcept;

} // namespace camera_cpp::laptop
