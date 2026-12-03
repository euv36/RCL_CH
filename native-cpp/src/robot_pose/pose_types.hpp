#pragma once

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace camera_cpp::robot_pose {

inline constexpr int kPoseSchemaVersion = 1;
inline constexpr std::string_view kFieldFrameName = "field";
inline constexpr std::string_view kHeadingConvention =
    "0=+Y,+90=+X,-90=-X,180=-Y;clockwise-positive;[-180,180)";

enum class PoseState { Valid, Degraded, Unavailable, Invalid };
enum class LocalizationPhase {
    NotInitialized,
    Localizing,
    Tracking,
    RelocalizationRequired,
    Ambiguous,
    Unavailable,
    Invalid
};

// A reason is a stable wire token. The registry remains Gate A0 controlled;
// this enum only contains reasons already named in the approved M7A contract.
enum class LocalizationReason {
    ColdBoot,
    AwaitingObservations,
    OutOfBounds,
    FieldContextLost,
    AmbiguousFieldSolution,
    InsufficientLandmarks,
    ProfileMismatch,
    CalibrationMismatch,
    CameraStale,
    PoseUncertaintyExceeded,
    InnovationRejected,
    SourceUnavailable
};

enum class PoseMode { Fused, CameraCorrected };

enum class SourceState { Missing, Valid, Stale, Invalid, Rejected };
enum class ObjectState { Configured, Measured, Estimated, Unavailable, Invalid };

struct MonotonicTime {
    std::uint64_t nanoseconds_since_boot = 0;
};

struct SourceMetadata {
    std::string source_id;
    std::string profile_id;
    std::string calibration_id;
    std::string frame_id;
    std::uint64_t sequence = 0;
    MonotonicTime captured_at{};
    bool valid = false;
};

struct Point2Cm {
    double x = 0.0;
    double y = 0.0;
};

struct Pose2CmDeg {
    double x_cm = 0.0;
    double y_cm = 0.0;
    double heading_deg = 0.0;
};

struct PoseUncertainty {
    std::optional<double> position_sigma_cm;
    std::optional<double> heading_sigma_deg;
};

struct PoseSourceStatus {
    SourceState state = SourceState::Missing;
    std::optional<std::uint64_t> age_ms;
};

struct PoseObjectStatus {
    ObjectState state = ObjectState::Unavailable;
    std::optional<double> x_cm;
    std::optional<double> y_cm;
    std::optional<double> distance_cm;
    std::optional<std::uint64_t> age_ms;
};

struct RobotPoseStatus {
    int schema_version = kPoseSchemaVersion;
    PoseState state = PoseState::Unavailable;
    std::optional<PoseMode> mode;
    std::string profile_id;
    // Exact profile identity for M7B consumers; empty means not yet supplied by runtime.
    std::string profile_revision;
    std::string profile_content_sha256;
    std::uint64_t sequence = 0;
    std::optional<std::uint64_t> age_ms;
    LocalizationPhase localization_phase = LocalizationPhase::NotInitialized;
    std::optional<LocalizationReason> reason;
    std::optional<Pose2CmDeg> pose;
    PoseUncertainty uncertainty;
    PoseSourceStatus camera_source;
    PoseSourceStatus imu_source;
    PoseObjectStatus g1;
    PoseObjectStatus g2;
    PoseObjectStatus g3;
};

[[nodiscard]] inline bool finite(const Point2Cm& point) noexcept {
    return std::isfinite(point.x) && std::isfinite(point.y);
}

[[nodiscard]] inline bool finite(const Pose2CmDeg& pose) noexcept {
    return std::isfinite(pose.x_cm) && std::isfinite(pose.y_cm) &&
           std::isfinite(pose.heading_deg);
}

// Normalize to [-180, 180). The +180 boundary is represented as -180.
[[nodiscard]] inline std::optional<double> normalize_heading_deg(double angle) noexcept {
    if (!std::isfinite(angle)) return std::nullopt;
    double normalized = std::fmod(angle + 180.0, 360.0);
    if (normalized < 0.0) normalized += 360.0;
    normalized -= 180.0;
    // Avoid returning negative zero on the wire.
    if (normalized == 0.0) normalized = 0.0;
    return normalized;
}

} // namespace camera_cpp::robot_pose
