#pragma once

#include "pose_types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

enum class BoundaryLineConvention {
    Unspecified,
    InnerEdge,
    Centerline,
    OuterEdge
};

struct GoalGeometry {
    std::string id; // Must be exactly G1 or G2; physical identity is profile-owned.
    Point2Cm center;
    double opening_width_cm = 0.0;
    double depth_cm = 0.0;
    double height_cm = 0.0;
};

struct FieldLandmark {
    std::string id;
    Point2Cm position;
};

// A profile is copied into a session as shared_ptr<const FieldGeometryProfile>.
// This type deliberately has no implicit official-field defaults: a local
// tournament profile and physical +Y/G1/G2 mapping must be explicit.
struct FieldGeometryProfile {
    int schema_version = 1;
    std::string profile_id;
    std::string revision;
    std::string content_sha256;
    std::string coordinate_frame_id;
    std::string positive_y_physical_side;
    std::string g1_physical_identity;
    std::string g2_physical_identity;
    double playing_length_x_cm = 0.0;
    double playing_width_y_cm = 0.0;
    BoundaryLineConvention boundary_line_convention = BoundaryLineConvention::Unspecified;
    std::vector<Point2Cm> playable_polygon;
    GoalGeometry g1;
    GoalGeometry g2;
    double center_circle_radius_cm = 0.0;
    double line_width_cm = 0.0;
    std::vector<FieldLandmark> landmarks;
};

struct ProfileValidationResult {
    bool valid = false;
    std::vector<std::string> errors;
};

enum class PlayablePointLocation { Inside, Boundary, Outside, Invalid };

[[nodiscard]] ProfileValidationResult validate_field_geometry_profile(
    const FieldGeometryProfile& profile);

// Classifies a field-frame point against an already validated playable polygon.
// The official white boundary line is part of the playing area, so points on
// the polygon edge are returned as Boundary, not Outside.
[[nodiscard]] PlayablePointLocation locate_point_in_playable_polygon(
    const FieldGeometryProfile& profile, const Point2Cm& point) noexcept;

} // namespace camera_cpp::robot_pose
