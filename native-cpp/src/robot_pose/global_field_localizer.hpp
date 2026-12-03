#pragma once

#include "camera_observation.hpp"
#include "field_geometry_profile.hpp"
#include "pose_types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

enum class GlobalLocalizationStatus { Unique, Ambiguous, Insufficient, Invalid };

enum class GlobalLocalizationRejectReason {
    NoHypotheses,
    InsufficientLandmarks,
    DegenerateLandmarkGeometry,
    ResidualTooLarge,
    UncertaintyTooLarge,
    StaleObservation,
    FutureObservation,
    ProfileMismatch,
    CalibrationMismatch,
    FrameMismatch,
    InconsistentHypothesisMetadata,
    InvalidProfile,
    InvalidOptions
};

struct GlobalFieldLocalizerOptions {
    // These identities are intentionally mandatory: the localizer must not
    // accept a measurement merely because it has some non-empty calibration ID.
    std::string expected_source_id;
    std::string expected_calibration_id;
    std::string expected_source_frame_id;

    MonotonicTime now{};
    std::uint64_t maximum_observation_age_ns = 0;
    std::uint64_t maximum_future_skew_ns = 0;

    std::size_t minimum_landmark_count = 2;
    double minimum_landmark_baseline_cm = 0.0;
    double maximum_weighted_rms_cm = 0.0;
    double maximum_position_sigma_cm = 0.0;
    double maximum_heading_sigma_deg = 0.0;
    double equivalent_pose_position_tolerance_cm = 0.0;
    double equivalent_pose_heading_tolerance_deg = 0.0;
};

struct GlobalPoseHypothesis {
    Pose2CmDeg pose;
    double weighted_rms_cm = 0.0;
    double maximum_residual_cm = 0.0;
    // First-order, isotropic approximation from input landmark covariance.
    // It is a candidate gate/diagnostic, not the EKF posterior covariance.
    double approximate_position_sigma_cm = 0.0;
    double approximate_heading_sigma_deg = 0.0;
    std::vector<std::string> matched_landmark_ids;
    std::string profile_id;
    std::string profile_revision;
    std::string profile_content_sha256;
    std::string camera_source_id;
    std::string calibration_id;
    std::string source_frame_id;
    std::string measurement_frame_id;
};

struct GlobalLocalizationResult {
    GlobalLocalizationStatus status = GlobalLocalizationStatus::Insufficient;
    std::optional<GlobalPoseHypothesis> unique_solution;
    std::vector<GlobalPoseHypothesis> accepted_hypotheses;
    std::vector<GlobalLocalizationRejectReason> reject_reasons;
    std::vector<std::string> errors;
};

// Each CameraMetricObservation represents one interpretation/assignment of the
// same captured frame. Multiple alternatives allow the vision provider to
// preserve G1/G2 or field-symmetry ambiguity instead of guessing an identity.
class GlobalFieldLocalizer {
public:
    [[nodiscard]] static GlobalLocalizationResult localize(
        const FieldGeometryProfile& profile,
        const std::vector<CameraMetricObservation>& alternative_observations,
        const GlobalFieldLocalizerOptions& options);
};

} // namespace camera_cpp::robot_pose
