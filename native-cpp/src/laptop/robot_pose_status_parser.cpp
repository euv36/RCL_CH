#include "robot_pose_status_parser.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <string_view>

namespace camera_cpp::laptop {
namespace {
using json = nlohmann::json;
using namespace robot_pose;

void error(RobotPosePayloadParseResult& out, std::string message) {
    out.errors.push_back(std::move(message));
}

std::optional<double> nullable_finite(const json& obj, const char* key,
                                     bool non_negative = false) {
    const auto it = obj.find(key);
    if (it == obj.end() || it->is_null()) return std::nullopt;
    if (!it->is_number()) return std::nullopt;
    const double value = it->get<double>();
    if (!std::isfinite(value) || (non_negative && value < 0.0)) return std::nullopt;
    return value;
}

bool nullable_number_field_valid(const json& object, const char* key,
                                 bool non_negative,
                                 RobotPosePayloadParseResult& result,
                                 const std::string& path) {
    const auto it = object.find(key);
    if (it == object.end()) {
        error(result, path + " missing");
        return false;
    }
    if (it->is_null()) return true;
    if (!it->is_number()) {
        error(result, path + " must be null or number");
        return false;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value) || (non_negative && value < 0.0)) {
        error(result, path + " must be finite and in range");
        return false;
    }
    return true;
}

std::optional<std::uint64_t> nullable_uint(const json& obj, const char* key) {
    const auto it = obj.find(key);
    if (it == obj.end() || it->is_null()) return std::nullopt;
    if (!it->is_number_integer()) return std::nullopt;
    if (it->is_number_unsigned()) return it->get<std::uint64_t>();
    const auto value = it->get<std::int64_t>();
    if (value < 0) return std::nullopt;
    return static_cast<std::uint64_t>(value);
}

std::optional<std::string> nullable_string(const json& obj, const char* key) {
    const auto it = obj.find(key);
    if (it == obj.end() || it->is_null()) return std::nullopt;
    if (!it->is_string()) return std::nullopt;
    return it->get<std::string>();
}

template <typename Enum>
std::optional<Enum> token_enum(std::string_view token);

template <> std::optional<PoseState> token_enum(std::string_view s) {
    if (s == "valid") return PoseState::Valid;
    if (s == "degraded") return PoseState::Degraded;
    if (s == "unavailable") return PoseState::Unavailable;
    if (s == "invalid") return PoseState::Invalid;
    return std::nullopt;
}
template <> std::optional<PoseMode> token_enum(std::string_view s) {
    if (s == "fused") return PoseMode::Fused;
    if (s == "camera_corrected") return PoseMode::CameraCorrected;
    return std::nullopt;
}
template <> std::optional<LocalizationPhase> token_enum(std::string_view s) {
    if (s == "not_initialized") return LocalizationPhase::NotInitialized;
    if (s == "localizing") return LocalizationPhase::Localizing;
    if (s == "tracking") return LocalizationPhase::Tracking;
    if (s == "relocalization_required") return LocalizationPhase::RelocalizationRequired;
    if (s == "ambiguous") return LocalizationPhase::Ambiguous;
    if (s == "unavailable") return LocalizationPhase::Unavailable;
    if (s == "invalid") return LocalizationPhase::Invalid;
    return std::nullopt;
}
template <> std::optional<LocalizationReason> token_enum(std::string_view s) {
    if (s == "cold_boot") return LocalizationReason::ColdBoot;
    if (s == "awaiting_observations") return LocalizationReason::AwaitingObservations;
    if (s == "out_of_bounds") return LocalizationReason::OutOfBounds;
    if (s == "field_context_lost") return LocalizationReason::FieldContextLost;
    if (s == "ambiguous_field_solution") return LocalizationReason::AmbiguousFieldSolution;
    if (s == "insufficient_landmarks") return LocalizationReason::InsufficientLandmarks;
    if (s == "profile_mismatch") return LocalizationReason::ProfileMismatch;
    if (s == "calibration_mismatch") return LocalizationReason::CalibrationMismatch;
    if (s == "camera_stale") return LocalizationReason::CameraStale;
    if (s == "pose_uncertainty_exceeded") return LocalizationReason::PoseUncertaintyExceeded;
    if (s == "innovation_rejected") return LocalizationReason::InnovationRejected;
    if (s == "source_unavailable") return LocalizationReason::SourceUnavailable;
    return std::nullopt;
}
template <> std::optional<SourceState> token_enum(std::string_view s) {
    if (s == "missing") return SourceState::Missing;
    if (s == "valid") return SourceState::Valid;
    if (s == "stale") return SourceState::Stale;
    if (s == "invalid") return SourceState::Invalid;
    if (s == "rejected") return SourceState::Rejected;
    return std::nullopt;
}
template <> std::optional<ObjectState> token_enum(std::string_view s) {
    if (s == "configured") return ObjectState::Configured;
    if (s == "measured") return ObjectState::Measured;
    if (s == "estimated") return ObjectState::Estimated;
    if (s == "unavailable") return ObjectState::Unavailable;
    if (s == "invalid") return ObjectState::Invalid;
    return std::nullopt;
}

bool parse_source(const json& sources, const char* key, PoseSourceStatus& out,
                  RobotPosePayloadParseResult& result) {
    const auto it = sources.find(key);
    if (it == sources.end() || !it->is_object()) {
        error(result, std::string("sources.") + key + " must be an object");
        return false;
    }
    const auto state = nullable_string(*it, "state");
    if (!state) {
        error(result, std::string("sources.") + key + ".state missing/invalid");
        return false;
    }
    const auto parsed = token_enum<SourceState>(*state);
    if (!parsed) {
        error(result, std::string("sources.") + key + ".state unknown");
        return false;
    }
    out.state = *parsed;
    const auto age_it = it->find("age_ms");
    if (age_it == it->end() || age_it->is_null()) out.age_ms.reset();
    else {
        const auto age = nullable_uint(*it, "age_ms");
        if (!age) {
            error(result, std::string("sources.") + key + ".age_ms invalid");
            return false;
        }
        out.age_ms = *age;
    }
    return true;
}

bool parse_object(const json& objects, const char* key, PoseObjectStatus& out,
                  RobotPosePayloadParseResult& result, bool ball) {
    const auto it = objects.find(key);
    if (it == objects.end() || !it->is_object()) {
        error(result, std::string("objects.") + key + " must be an object");
        return false;
    }
    const auto state_text = nullable_string(*it, "state");
    if (!state_text) {
        error(result, std::string("objects.") + key + ".state missing/invalid");
        return false;
    }
    const auto state = token_enum<ObjectState>(*state_text);
    if (!state) {
        error(result, std::string("objects.") + key + ".state unknown");
        return false;
    }
    out.state = *state;
    const std::string object_path = std::string("objects.") + key;
    nullable_number_field_valid(*it, "x_cm", false, result, object_path + ".x_cm");
    nullable_number_field_valid(*it, "y_cm", false, result, object_path + ".y_cm");
    nullable_number_field_valid(*it, "distance_cm", true, result, object_path + ".distance_cm");
    out.x_cm = nullable_finite(*it, "x_cm");
    out.y_cm = nullable_finite(*it, "y_cm");
    out.distance_cm = nullable_finite(*it, "distance_cm", true);
    const auto age_it = it->find("age_ms");
    if (age_it == it->end() || age_it->is_null()) out.age_ms.reset();
    else {
        const auto age = nullable_uint(*it, "age_ms");
        if (!age) {
            error(result, std::string("objects.") + key + ".age_ms invalid");
            return false;
        }
        out.age_ms = *age;
    }
    const bool coordinates_required = out.state == ObjectState::Configured ||
                                     out.state == ObjectState::Measured ||
                                     out.state == ObjectState::Estimated;
    if (coordinates_required && (!out.x_cm || !out.y_cm)) {
        error(result, std::string("objects.") + key + " state requires finite coordinates");
        return false;
    }
    if ((out.state == ObjectState::Measured || out.state == ObjectState::Estimated) && !out.age_ms) {
        error(result, std::string("objects.") + key + " measured state requires age_ms");
        return false;
    }
    if (ball && out.state == ObjectState::Configured) {
        error(result, "objects.G3 cannot be configured without a measurement");
        return false;
    }
    return true;
}

} // namespace

RobotPosePayloadParseResult parse_robot_pose_payload(const nlohmann::json& root) {
    RobotPosePayloadParseResult result;
    const auto payload_it = root.find("robot_pose");
    if (payload_it == root.end()) return result;
    if (!payload_it->is_object()) {
        result.payload_state = RobotPosePayloadState::Invalid;
        error(result, "robot_pose must be an object");
        return result;
    }
    const json& payload = *payload_it;
    const auto schema_it = payload.find("schema_version");
    if (schema_it == payload.end() || !schema_it->is_number_integer()) {
        result.payload_state = RobotPosePayloadState::Invalid;
        error(result, "robot_pose.schema_version missing/invalid");
        return result;
    }
    if (schema_it->is_number_unsigned()) {
        const auto value = schema_it->get<std::uint64_t>();
        if (value > static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {
            result.payload_state = RobotPosePayloadState::Invalid;
            error(result, "robot_pose.schema_version out of range");
            return result;
        }
    } else {
        const auto value = schema_it->get<std::int64_t>();
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            result.payload_state = RobotPosePayloadState::Invalid;
            error(result, "robot_pose.schema_version out of range");
            return result;
        }
    }
    const int schema = schema_it->get<int>();
    if (schema != kPoseSchemaVersion) {
        result.payload_state = RobotPosePayloadState::UnsupportedSchema;
        error(result, "robot_pose schema unsupported");
        return result;
    }

    RobotPoseStatus status;
    const auto state_text = nullable_string(payload, "state");
    if (!state_text || !token_enum<PoseState>(*state_text)) {
        error(result, "robot_pose.state missing/unknown");
        result.payload_state = RobotPosePayloadState::Invalid;
        return result;
    }
    status.state = *token_enum<PoseState>(*state_text);
    const auto frame = nullable_string(payload, "frame");
    if (!frame || *frame != kFieldFrameName) error(result, "robot_pose.frame must be field");
    const auto heading = nullable_string(payload, "heading_convention");
    if (!heading || *heading != kHeadingConvention) error(result, "robot_pose.heading_convention mismatch");

    for (const char* required_key : {"profile_id", "profile_revision", "profile_content_sha256",
                                    "sequence", "age_ms"}) {
        if (!payload.contains(required_key))
            error(result, std::string("robot_pose.") + required_key + " missing");
    }
    const auto profile_id_it = payload.find("profile_id");
    if (profile_id_it != payload.end() && !profile_id_it->is_null()) {
        if (!profile_id_it->is_string()) error(result, "robot_pose.profile_id must be string or null");
        else status.profile_id = profile_id_it->get<std::string>();
    }
    const auto profile_revision_it = payload.find("profile_revision");
    if (profile_revision_it != payload.end() && !profile_revision_it->is_null()) {
        if (!profile_revision_it->is_string()) error(result, "robot_pose.profile_revision must be string or null");
        else status.profile_revision = profile_revision_it->get<std::string>();
    }
    const auto profile_hash_it = payload.find("profile_content_sha256");
    if (profile_hash_it != payload.end() && !profile_hash_it->is_null()) {
        if (!profile_hash_it->is_string()) error(result, "robot_pose.profile_content_sha256 must be string or null");
        else {
            status.profile_content_sha256 = profile_hash_it->get<std::string>();
            if (status.profile_content_sha256.size() != 64 ||
                !std::all_of(status.profile_content_sha256.begin(), status.profile_content_sha256.end(),
                    [](unsigned char ch) { return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'); }))
                error(result, "robot_pose.profile_content_sha256 must be canonical SHA-256 or null");
        }
    }
    const auto sequence_it = payload.find("sequence");
    if (sequence_it != payload.end() && !sequence_it->is_null()) {
        const auto sequence = nullable_uint(payload, "sequence");
        if (!sequence) error(result, "robot_pose.sequence invalid");
        else status.sequence = *sequence;
    }
    const auto age_it = payload.find("age_ms");
    if (age_it != payload.end() && !age_it->is_null()) {
        const auto age = nullable_uint(payload, "age_ms");
        if (!age) error(result, "robot_pose.age_ms invalid");
        else status.age_ms = *age;
    }

    const auto mode_it = payload.find("mode");
    if (mode_it == payload.end()) {
        error(result, "robot_pose.mode missing");
    } else if (!mode_it->is_null()) {
        if (!mode_it->is_string()) {
            error(result, "robot_pose.mode must be string or null");
        } else {
            const auto mode = token_enum<PoseMode>(mode_it->get<std::string>());
            if (!mode) error(result, "robot_pose.mode unknown");
            else status.mode = *mode;
        }
    }

    const auto localization_it = payload.find("localization");
    if (localization_it == payload.end() || !localization_it->is_object()) {
        error(result, "robot_pose.localization must be an object");
    } else {
        const auto phase_text = nullable_string(*localization_it, "phase");
        if (!phase_text) error(result, "robot_pose.localization.phase missing");
        else {
            const auto phase = token_enum<LocalizationPhase>(*phase_text);
            if (!phase) error(result, "robot_pose.localization.phase unknown");
            else status.localization_phase = *phase;
        }
        const auto reason_it = localization_it->find("reason_code");
        if (reason_it == localization_it->end()) error(result, "robot_pose.localization.reason_code missing");
        if (reason_it != localization_it->end() && !reason_it->is_null()) {
            const auto reason_text = nullable_string(*localization_it, "reason_code");
            if (!reason_text) error(result, "robot_pose.localization.reason_code invalid");
            else {
                const auto reason = token_enum<LocalizationReason>(*reason_text);
                if (!reason) error(result, "robot_pose.localization.reason_code unknown");
                else status.reason = *reason;
            }
        }
    }

    const auto pose_it = payload.find("pose");
    if (pose_it == payload.end() || !pose_it->is_object()) {
        error(result, "robot_pose.pose must be an object");
    } else {
        std::array<std::optional<double>, 3> values{};
        const std::array<const char*, 3> keys{"x_cm", "y_cm", "heading_deg"};
        bool all_null = true;
        bool all_values = true;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const auto member = pose_it->find(keys[i]);
            if (member == pose_it->end()) {
                error(result, std::string("robot_pose.pose.") + keys[i] + " missing");
                all_null = false;
                all_values = false;
                continue;
            }
            if (member->is_null()) {
                all_values = false;
                continue;
            }
            all_null = false;
            if (!member->is_number()) {
                error(result, std::string("robot_pose.pose.") + keys[i] + " must be null or finite number");
                all_values = false;
                continue;
            }
            const double value = member->get<double>();
            if (!std::isfinite(value)) {
                error(result, std::string("robot_pose.pose.") + keys[i] + " must be finite");
                all_values = false;
                continue;
            }
            values[i] = value;
        }
        if (all_values) {
            const auto normalized = normalize_heading_deg(*values[2]);
            if (!normalized) error(result, "robot_pose.pose heading invalid");
            else status.pose = Pose2CmDeg{*values[0], *values[1], *normalized};
        } else if (!all_null) {
            error(result, "robot_pose.pose must be all-null or all-finite");
        }
    }

    const auto uncertainty_it = payload.find("uncertainty");
    if (uncertainty_it == payload.end() || !uncertainty_it->is_object()) {
        error(result, "robot_pose.uncertainty must be an object");
    } else {
        const auto position = nullable_finite(*uncertainty_it, "position_sigma_cm", true);
        const auto heading_sigma = nullable_finite(*uncertainty_it, "heading_sigma_deg", true);
        if (uncertainty_it->contains("position_sigma_cm") &&
            !uncertainty_it->at("position_sigma_cm").is_null() && !position)
            error(result, "position_sigma_cm invalid");
        if (uncertainty_it->contains("heading_sigma_deg") &&
            !uncertainty_it->at("heading_sigma_deg").is_null() && !heading_sigma)
            error(result, "heading_sigma_deg invalid");
        status.uncertainty.position_sigma_cm = position;
        status.uncertainty.heading_sigma_deg = heading_sigma;
    }

    const auto sources_it = payload.find("sources");
    if (sources_it == payload.end() || !sources_it->is_object()) {
        error(result, "robot_pose.sources must be an object");
    } else {
        parse_source(*sources_it, "camera", status.camera_source, result);
        parse_source(*sources_it, "imu", status.imu_source, result);
    }

    const auto objects_it = payload.find("objects");
    if (objects_it == payload.end() || !objects_it->is_object()) {
        error(result, "robot_pose.objects must be an object");
    } else {
        parse_object(*objects_it, "G1", status.g1, result, false);
        parse_object(*objects_it, "G2", status.g2, result, false);
        parse_object(*objects_it, "G3", status.g3, result, true);
    }

    if (status.state == PoseState::Valid &&
        (status.localization_phase != LocalizationPhase::Tracking || !status.pose ||
         !status.mode || !status.age_ms || status.sequence == 0)) {
        error(result, "valid pose requires tracking phase, finite pose, mode, age and nonzero sequence");
    }
    if (status.pose && !status.mode) error(result, "finite pose requires a non-null mode");
    if (status.state == PoseState::Unavailable && status.pose) {
        error(result, "unavailable pose must not contain coordinates");
    }
    if (result.errors.empty()) {
        result.payload_state = RobotPosePayloadState::Valid;
        result.status = std::move(status);
    } else {
        result.payload_state = RobotPosePayloadState::Invalid;
    }
    return result;
}

} // namespace camera_cpp::laptop
