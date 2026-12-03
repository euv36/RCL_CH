#include "robot_pose_status_serializer.hpp"

#include <cmath>
#include <string_view>

namespace camera_cpp::robot_pose {
namespace {
std::string_view token(PoseState value) {
    switch (value) {
    case PoseState::Valid: return "valid";
    case PoseState::Degraded: return "degraded";
    case PoseState::Unavailable: return "unavailable";
    case PoseState::Invalid: return "invalid";
    }
    return "invalid";
}
std::string_view token(PoseMode value) {
    switch (value) {
    case PoseMode::Fused: return "fused";
    case PoseMode::CameraCorrected: return "camera_corrected";
    }
    return "camera_corrected";
}
std::string_view token(LocalizationPhase value) {
    switch (value) {
    case LocalizationPhase::NotInitialized: return "not_initialized";
    case LocalizationPhase::Localizing: return "localizing";
    case LocalizationPhase::Tracking: return "tracking";
    case LocalizationPhase::RelocalizationRequired: return "relocalization_required";
    case LocalizationPhase::Ambiguous: return "ambiguous";
    case LocalizationPhase::Unavailable: return "unavailable";
    case LocalizationPhase::Invalid: return "invalid";
    }
    return "invalid";
}
std::string_view token(LocalizationReason value) {
    switch (value) {
    case LocalizationReason::ColdBoot: return "cold_boot";
    case LocalizationReason::AwaitingObservations: return "awaiting_observations";
    case LocalizationReason::OutOfBounds: return "out_of_bounds";
    case LocalizationReason::FieldContextLost: return "field_context_lost";
    case LocalizationReason::AmbiguousFieldSolution: return "ambiguous_field_solution";
    case LocalizationReason::InsufficientLandmarks: return "insufficient_landmarks";
    case LocalizationReason::ProfileMismatch: return "profile_mismatch";
    case LocalizationReason::CalibrationMismatch: return "calibration_mismatch";
    case LocalizationReason::CameraStale: return "camera_stale";
    case LocalizationReason::PoseUncertaintyExceeded: return "pose_uncertainty_exceeded";
    case LocalizationReason::InnovationRejected: return "innovation_rejected";
    case LocalizationReason::SourceUnavailable: return "source_unavailable";
    }
    return "source_unavailable";
}
std::string_view token(SourceState value) {
    switch (value) {
    case SourceState::Missing: return "missing";
    case SourceState::Valid: return "valid";
    case SourceState::Stale: return "stale";
    case SourceState::Invalid: return "invalid";
    case SourceState::Rejected: return "rejected";
    }
    return "invalid";
}
std::string_view token(ObjectState value) {
    switch (value) {
    case ObjectState::Configured: return "configured";
    case ObjectState::Measured: return "measured";
    case ObjectState::Estimated: return "estimated";
    case ObjectState::Unavailable: return "unavailable";
    case ObjectState::Invalid: return "invalid";
    }
    return "invalid";
}

nlohmann::json optional_finite(const std::optional<double>& value) {
    if (!value || !std::isfinite(*value)) return nullptr;
    return *value;
}

nlohmann::json optional_non_negative_finite(const std::optional<double>& value) {
    if (!value || !std::isfinite(*value) || *value < 0.0) return nullptr;
    return *value;
}

nlohmann::json object_json(const PoseObjectStatus& object, bool is_ball) {
    ObjectState effective_state = object.state;
    const bool coordinates_allowed = effective_state == ObjectState::Configured ||
                                     effective_state == ObjectState::Measured ||
                                     effective_state == ObjectState::Estimated;
    const auto x = coordinates_allowed ? optional_finite(object.x_cm) : nlohmann::json(nullptr);
    const auto y = coordinates_allowed ? optional_finite(object.y_cm) : nlohmann::json(nullptr);
    const auto distance = coordinates_allowed ? optional_non_negative_finite(object.distance_cm) : nlohmann::json(nullptr);
    const bool valid_coordinates = !x.is_null() && !y.is_null();
    const bool needs_age = effective_state == ObjectState::Measured ||
                           effective_state == ObjectState::Estimated;
    if ((coordinates_allowed && !valid_coordinates) || (needs_age && !object.age_ms) ||
        (is_ball && effective_state == ObjectState::Configured)) {
        effective_state = ObjectState::Invalid;
    }
    const auto age = (effective_state == ObjectState::Measured || effective_state == ObjectState::Estimated)
                         ? nlohmann::json(*object.age_ms)
                         : nlohmann::json(nullptr);
    const bool emit_coordinates = effective_state == ObjectState::Configured ||
                                  effective_state == ObjectState::Measured ||
                                  effective_state == ObjectState::Estimated;
    return {{"state", token(effective_state)},
            {"x_cm", emit_coordinates ? x : nlohmann::json(nullptr)},
            {"y_cm", emit_coordinates ? y : nlohmann::json(nullptr)},
            {"distance_cm", emit_coordinates ? distance : nlohmann::json(nullptr)},
            {"age_ms", age}};
}

nlohmann::json source_json(const PoseSourceStatus& source) {
    return {{"state", token(source.state)},
            {"age_ms", source.age_ms ? nlohmann::json(*source.age_ms) : nlohmann::json(nullptr)}};
}

} // namespace

nlohmann::json RobotPoseStatusSerializer::to_json(const RobotPoseStatus& status) {
    const bool pose_available = status.pose && finite(*status.pose) &&
                                (status.state == PoseState::Valid || status.state == PoseState::Degraded) &&
                                status.localization_phase == LocalizationPhase::Tracking;
    const auto pose = pose_available
        ? nlohmann::json{{"x_cm", status.pose->x_cm},
                         {"y_cm", status.pose->y_cm},
                         {"heading_deg", normalize_heading_deg(status.pose->heading_deg).value_or(0.0)},
                         {"kind", "est"}}
        : nlohmann::json{{"x_cm", nullptr}, {"y_cm", nullptr},
                         {"heading_deg", nullptr}, {"kind", "est"}};

    return {
        {"schema_version", kPoseSchemaVersion},
        {"state", token(status.state)},
        {"mode", (pose_available && status.mode)
                     ? nlohmann::json(token(*status.mode)) : nlohmann::json(nullptr)},
        {"frame", kFieldFrameName},
        {"profile_id", status.profile_id.empty() ? nlohmann::json(nullptr) : nlohmann::json(status.profile_id)},
        {"profile_revision", status.profile_revision.empty() ? nlohmann::json(nullptr) : nlohmann::json(status.profile_revision)},
        {"profile_content_sha256", status.profile_content_sha256.empty() ? nlohmann::json(nullptr) : nlohmann::json(status.profile_content_sha256)},
        {"sequence", status.sequence == 0 ? nlohmann::json(nullptr) : nlohmann::json(status.sequence)},
        {"age_ms", status.age_ms ? nlohmann::json(*status.age_ms) : nlohmann::json(nullptr)},
        {"heading_convention", kHeadingConvention},
        {"localization", {
            {"phase", token(status.localization_phase)},
            {"reason_code", status.reason ? nlohmann::json(token(*status.reason)) : nlohmann::json(nullptr)}}},
        {"pose", pose},
        {"uncertainty", {
            {"position_sigma_cm", optional_non_negative_finite(status.uncertainty.position_sigma_cm)},
            {"heading_sigma_deg", optional_non_negative_finite(status.uncertainty.heading_sigma_deg)}}},
        {"sources", {{"camera", source_json(status.camera_source)},
                      {"imu", source_json(status.imu_source)}}},
        {"objects", {{"G1", object_json(status.g1, false)},
                      {"G2", object_json(status.g2, false)},
                      {"G3", object_json(status.g3, true)}}}
    };
}

} // namespace camera_cpp::robot_pose
