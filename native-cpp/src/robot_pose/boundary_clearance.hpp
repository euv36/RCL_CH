#pragma once

#include "field_geometry_profile.hpp"
#include "pose_types.hpp"
#include "robot_footprint.hpp"

#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

enum class BoundaryClearanceStatus { Valid, InvalidFieldProfile, InvalidFootprint, InvalidPose, InvalidOptions };

struct BoundaryClearanceOptions {
    // All uncertainty inputs and margins must come from an approved estimator
    // and robot setup profile. Missing sigma means conservative clearance is unknown.
    std::optional<double> position_sigma_cm;
    std::optional<double> heading_sigma_deg;
    double position_sigma_multiplier = 0.0;
    double heading_sigma_multiplier = 0.0;
    double additional_safety_margin_cm = 0.0;
};

struct BoundaryClearanceResult {
    BoundaryClearanceStatus status = BoundaryClearanceStatus::InvalidOptions;
    PlayablePointLocation reference_point_location = PlayablePointLocation::Invalid;
    std::optional<double> center_to_boundary_cm; // positive inside, zero boundary, negative outside
    std::optional<double> body_edge_clearance_cm; // positive contained, zero touching/intersecting, negative wholly outside
    std::optional<double> uncertainty_margin_cm;
    std::optional<double> conservative_clearance_cm;
    bool footprint_fully_inside = false;
    bool conservative_clearance_available = false;
    std::vector<std::string> errors;
};

// Geometry only. This function never returns SAFE/ALLOW and is not a motion
// controller. A caller must apply independently approved warning/safety rules.
[[nodiscard]] BoundaryClearanceResult calculate_boundary_clearance(
    const FieldGeometryProfile& field,
    const RobotFootprintProfile& footprint,
    const Pose2CmDeg& pose,
    const BoundaryClearanceOptions& options);

} // namespace camera_cpp::robot_pose
