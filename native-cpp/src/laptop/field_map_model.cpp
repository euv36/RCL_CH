#include "field_map_model.hpp"

#include "robot_pose/field_geometry_profile.hpp"
#include "robot_pose/field_geometry_profile_json.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

namespace camera_cpp::laptop {
namespace {
using namespace robot_pose;

bool profile_hash_valid(const FieldGeometryProfile& profile) {
    return profile.content_sha256.size() == 64 &&
           compute_field_geometry_profile_content_sha256(profile) == profile.content_sha256;
}

double segment_distance(const Point2Cm& p, const Point2Cm& a, const Point2Cm& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double length2 = dx * dx + dy * dy;
    if (length2 <= 1e-12) return std::hypot(p.x - a.x, p.y - a.y);
    const double t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length2, 0.0, 1.0);
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

std::optional<double> signed_boundary_distance(const FieldGeometryProfile& profile,
                                              const Point2Cm& point) {
    if (profile.playable_polygon.size() < 3 || !finite(point)) return std::nullopt;
    double minimum = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < profile.playable_polygon.size(); ++i) {
        minimum = std::min(minimum, segment_distance(
            point, profile.playable_polygon[i],
            profile.playable_polygon[(i + 1) % profile.playable_polygon.size()]));
    }
    if (!std::isfinite(minimum)) return std::nullopt;
    const auto location = locate_point_in_playable_polygon(profile, point);
    if (location == PlayablePointLocation::Invalid) return std::nullopt;
    if (location == PlayablePointLocation::Outside) return -minimum;
    return minimum;
}

FieldMapObjectView object_view(const PoseObjectStatus& object, std::uint64_t max_age) {
    FieldMapObjectView view;
    view.state = object.state;
    view.distance_cm = object.distance_cm;
    view.age_ms = object.age_ms;
    const bool coordinate_state = object.state == ObjectState::Configured ||
                                 object.state == ObjectState::Measured ||
                                 object.state == ObjectState::Estimated;
    const bool fresh = object.age_ms && *object.age_ms <= max_age;
    if (coordinate_state && object.x_cm && object.y_cm && finite(Point2Cm{*object.x_cm, *object.y_cm}) &&
        (object.state == ObjectState::Configured || fresh)) {
        view.position = Point2Cm{*object.x_cm, *object.y_cm};
    }
    if (object.state == ObjectState::Measured || object.state == ObjectState::Estimated) {
        if (!fresh) view.distance_cm.reset();
    }
    return view;
}

} // namespace

const char* field_map_state_label(FieldMapDisplayState state) noexcept {
    switch (state) {
    case FieldMapDisplayState::ProfileMissing: return "FIELD PROFILE REQUIRED";
    case FieldMapDisplayState::ProfilePreviewOnly: return "FIELD PROFILE PREVIEW ONLY";
    case FieldMapDisplayState::ProfileInvalid: return "FIELD PROFILE INVALID";
    case FieldMapDisplayState::PoseMissing: return "POSE NOT INITIALIZED";
    case FieldMapDisplayState::PoseInvalid: return "POSE INVALID";
    case FieldMapDisplayState::PoseStale: return "POSE STALE";
    case FieldMapDisplayState::ProfileMismatch: return "PROFILE MISMATCH";
    case FieldMapDisplayState::NotInitialized: return "POSE NOT INITIALIZED";
    case FieldMapDisplayState::Localizing: return "AUTO LOCALIZING";
    case FieldMapDisplayState::Ambiguous: return "LOCALIZATION AMBIGUOUS";
    case FieldMapDisplayState::RelocalizationRequired: return "RELOCALIZATION REQUIRED";
    case FieldMapDisplayState::Tracking: return "LOCALIZED";
    case FieldMapDisplayState::Degraded: return "DEGRADED";
    case FieldMapDisplayState::Unavailable: return "UNAVAILABLE";
    }
    return "POSE INVALID";
}

robot_pose::FieldGeometryProfile make_rcj_2026_field_preview_profile() {
    using namespace robot_pose;
    FieldGeometryProfile profile;
    profile.schema_version = 1;
    profile.profile_id = "rcj-soccer-2026-standard-preview";
    profile.revision = "factory-preview-1";
    profile.coordinate_frame_id = "field-center-g1-to-g2-x-v1";
    profile.positive_y_physical_side = "UNMAPPED: select physical +Y side during setup";
    profile.g1_physical_identity = "G1 at negative X; physical identity to confirm";
    profile.g2_physical_identity = "G2 at positive X; physical identity to confirm";
    profile.playing_length_x_cm = 219.0;
    profile.playing_width_y_cm = 158.0;
    // Preview only: exact boundary-line convention must be confirmed for the local mat.
    profile.boundary_line_convention = BoundaryLineConvention::Centerline;
    profile.playable_polygon = {{-109.5, -79.0}, {109.5, -79.0},
                                {109.5, 79.0}, {-109.5, 79.0}};
    profile.g1 = {"G1", {-109.5, 0.0}, 60.0, 10.0, 7.4};
    profile.g2 = {"G2", {109.5, 0.0}, 60.0, 10.0, 7.4};
    profile.center_circle_radius_cm = 30.0;
    profile.line_width_cm = 2.0;
    profile.landmarks = {{"center", {0.0, 0.0}}};
    refresh_field_geometry_profile_content_sha256(profile);
    return profile;
}

FieldMapModel build_field_map_model(const FieldMapModelInput& input) {
    FieldMapModel model;
    model.state = FieldMapDisplayState::PoseMissing;
    if (input.profile == nullptr) {
        model.state = FieldMapDisplayState::ProfileMissing;
        model.state_label = field_map_state_label(model.state);
        return model;
    }
    const auto validation = validate_field_geometry_profile(*input.profile);
    if (!validation.valid || !profile_hash_valid(*input.profile)) {
        model.state = FieldMapDisplayState::ProfileInvalid;
        model.state_label = field_map_state_label(model.state);
        return model;
    }
    model.profile_id = input.profile->profile_id;
    model.profile_revision = input.profile->revision;
    model.profile_hash = input.profile->content_sha256;

    if (input.profile_preview_only) {
        model.state = FieldMapDisplayState::ProfilePreviewOnly;
        model.state_label = field_map_state_label(model.state);
        return model;
    }

    if (!input.transport_available) {
        model.state = FieldMapDisplayState::PoseMissing;
        model.state_label = field_map_state_label(model.state);
        return model;
    }
    if (input.transport_stale || input.payload_state == RobotPosePayloadState::Missing) {
        model.state = input.transport_stale ? FieldMapDisplayState::PoseStale
                                           : FieldMapDisplayState::PoseMissing;
        model.state_label = field_map_state_label(model.state);
        return model;
    }
    if (input.payload_state == RobotPosePayloadState::UnsupportedSchema ||
        input.payload_state == RobotPosePayloadState::Invalid || input.pose_status == nullptr) {
        model.state = FieldMapDisplayState::PoseInvalid;
        model.state_label = field_map_state_label(model.state);
        return model;
    }

    const auto& status = *input.pose_status;
    if (!status.age_ms || *status.age_ms > input.maximum_pose_age_ms) {
        model.state = FieldMapDisplayState::PoseStale;
        model.state_label = field_map_state_label(model.state);
        return model;
    }
    const bool exact_profile = status.profile_id == input.profile->profile_id &&
                               status.profile_revision == input.profile->revision &&
                               status.profile_content_sha256 == input.profile->content_sha256;
    model.profile_matches_pose = exact_profile;
    if (!exact_profile) {
        model.state = FieldMapDisplayState::ProfileMismatch;
        model.state_label = field_map_state_label(model.state);
        return model;
    }

    model.uncertainty = status.uncertainty;
    model.camera_source_state = status.camera_source.state;
    model.imu_source_state = status.imu_source.state;
    model.camera_source_age_ms = status.camera_source.age_ms;
    model.imu_source_age_ms = status.imu_source.age_ms;
    model.localization_reason = status.reason;
    model.objects[0] = object_view(status.g1, input.maximum_object_age_ms);
    model.objects[1] = object_view(status.g2, input.maximum_object_age_ms);
    model.objects[2] = object_view(status.g3, input.maximum_object_age_ms);

    switch (status.localization_phase) {
    case LocalizationPhase::NotInitialized:
        model.state = FieldMapDisplayState::NotInitialized;
        break;
    case LocalizationPhase::Localizing:
        model.state = FieldMapDisplayState::Localizing;
        break;
    case LocalizationPhase::Ambiguous:
        model.state = FieldMapDisplayState::Ambiguous;
        break;
    case LocalizationPhase::RelocalizationRequired:
        model.state = FieldMapDisplayState::RelocalizationRequired;
        break;
    case LocalizationPhase::Unavailable:
        model.state = FieldMapDisplayState::Unavailable;
        break;
    case LocalizationPhase::Invalid:
        model.state = FieldMapDisplayState::PoseInvalid;
        break;
    case LocalizationPhase::Tracking:
        if ((status.state == PoseState::Valid || status.state == PoseState::Degraded) &&
            status.pose && finite(*status.pose)) {
            const bool camera_xy_current = status.camera_source.state == SourceState::Valid &&
                status.camera_source.age_ms &&
                *status.camera_source.age_ms <= input.maximum_pose_age_ms;
            if (!camera_xy_current) {
                // IMU heading updates do not make an old camera XY estimate current.
                model.state = FieldMapDisplayState::PoseStale;
                break;
            }
            const bool imu_heading_current = status.imu_source.state == SourceState::Valid &&
                status.imu_source.age_ms &&
                *status.imu_source.age_ms <= input.maximum_pose_age_ms;
            model.robot_pose = status.pose;
            model.pose_is_current = true;
            model.state = (status.state == PoseState::Degraded || !imu_heading_current)
                              ? FieldMapDisplayState::Degraded
                              : FieldMapDisplayState::Tracking;
            model.center_to_boundary_cm = signed_boundary_distance(
                *input.profile, {status.pose->x_cm, status.pose->y_cm});
            if (input.footprint != nullptr && model.uncertainty.position_sigma_cm &&
                model.uncertainty.heading_sigma_deg) {
                auto options = input.clearance_options;
                options.position_sigma_cm = model.uncertainty.position_sigma_cm;
                options.heading_sigma_deg = model.uncertainty.heading_sigma_deg;
                const auto clearance = calculate_boundary_clearance(
                    *input.profile, *input.footprint, *status.pose, options);
                if (clearance.status == BoundaryClearanceStatus::Valid) {
                    model.body_edge_clearance_cm = clearance.body_edge_clearance_cm;
                    model.conservative_clearance_cm = clearance.conservative_clearance_cm;
                    model.safety_unknown = !clearance.conservative_clearance_available;
                }
            }
        } else {
            model.state = status.state == PoseState::Invalid ? FieldMapDisplayState::PoseInvalid
                                                            : FieldMapDisplayState::Unavailable;
        }
        break;
    }
    model.state_label = field_map_state_label(model.state);
    return model;
}

} // namespace camera_cpp::laptop
