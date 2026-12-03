#include "global_field_localizer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace camera_cpp::robot_pose {
namespace {

constexpr double kPi = 3.141592653589793238462643383279502884;

struct Correspondence {
    Point2Cm body;
    Point2Cm field;
    double weight = 0.0;
    std::string id;
};

struct FitResult {
    std::optional<GlobalPoseHypothesis> candidate;
    GlobalLocalizationRejectReason rejection = GlobalLocalizationRejectReason::InsufficientLandmarks;
    std::string error;
};

bool finite_positive(double value) noexcept {
    return std::isfinite(value) && value > 0.0;
}

bool valid_options(const GlobalFieldLocalizerOptions& o, std::string& error) {
    if (o.expected_source_id.empty()) {
        error = "expected_source_id is required";
        return false;
    }
    if (o.expected_calibration_id.empty()) {
        error = "expected_calibration_id is required";
        return false;
    }
    if (o.expected_source_frame_id.empty()) {
        error = "expected_source_frame_id is required";
        return false;
    }
    if (o.now.nanoseconds_since_boot == 0 || o.maximum_observation_age_ns == 0) {
        error = "now and maximum_observation_age_ns must be non-zero";
        return false;
    }
    if (o.minimum_landmark_count < 2) {
        error = "minimum_landmark_count must be at least two";
        return false;
    }
    if (!finite_positive(o.minimum_landmark_baseline_cm) ||
        !finite_positive(o.maximum_weighted_rms_cm) ||
        !finite_positive(o.maximum_position_sigma_cm) ||
        !finite_positive(o.maximum_heading_sigma_deg) ||
        !finite_positive(o.equivalent_pose_position_tolerance_cm) ||
        !finite_positive(o.equivalent_pose_heading_tolerance_deg)) {
        error = "all geometric and uncertainty thresholds must be finite and positive";
        return false;
    }
    return true;
}

std::optional<Point2Cm> field_point_for_id(const FieldGeometryProfile& profile,
                                           std::string_view id) {
    if (id == "G1") return profile.g1.center;
    if (id == "G2") return profile.g2.center;
    const auto it = std::find_if(profile.landmarks.begin(), profile.landmarks.end(),
                                 [id](const FieldLandmark& landmark) {
                                     return landmark.id == id;
                                 });
    if (it == profile.landmarks.end()) return std::nullopt;
    return it->position;
}

bool same_capture(const SourceMetadata& a, const SourceMetadata& b) noexcept {
    return a.source_id == b.source_id && a.profile_id == b.profile_id &&
           a.calibration_id == b.calibration_id && a.frame_id == b.frame_id &&
           a.sequence == b.sequence &&
           a.captured_at.nanoseconds_since_boot == b.captured_at.nanoseconds_since_boot &&
           a.valid == b.valid;
}

Point2Cm body_to_field(const Point2Cm& body, double heading_rad) noexcept {
    const double c = std::cos(heading_rad);
    const double s = std::sin(heading_rad);
    // User heading is clockwise from field +Y. Body +X is right, +Y forward.
    return {c * body.x + s * body.y, -s * body.x + c * body.y};
}

FitResult fit_one(const FieldGeometryProfile& profile,
                  const CameraMetricObservation& observation,
                  const GlobalFieldLocalizerOptions& options) {
    FitResult result;
    const auto validation = validate_camera_metric_observation(observation, profile);
    if (!validation.valid) {
        result.rejection = GlobalLocalizationRejectReason::InvalidProfile;
        result.error = validation.errors.empty() ? "invalid camera observation" : validation.errors.front();
        for (const auto& error : validation.errors) {
            if (error == "profile_id mismatch") result.rejection = GlobalLocalizationRejectReason::ProfileMismatch;
            if (error == "measurement_frame_id must be robot_body_right_forward_cm_v1")
                result.rejection = GlobalLocalizationRejectReason::FrameMismatch;
        }
        return result;
    }
    if (observation.metadata.source_id != options.expected_source_id) {
        result.rejection = GlobalLocalizationRejectReason::FrameMismatch;
        result.error = "camera source ID does not match the approved localizer input";
        return result;
    }
    if (observation.metadata.calibration_id != options.expected_calibration_id) {
        result.rejection = GlobalLocalizationRejectReason::CalibrationMismatch;
        result.error = "camera calibration ID does not match the approved localizer input";
        return result;
    }
    if (observation.metadata.frame_id != options.expected_source_frame_id) {
        result.rejection = GlobalLocalizationRejectReason::FrameMismatch;
        result.error = "camera source frame ID does not match the approved localizer input";
        return result;
    }

    const std::uint64_t captured = observation.metadata.captured_at.nanoseconds_since_boot;
    const std::uint64_t now = options.now.nanoseconds_since_boot;
    if (captured > now) {
        if (captured - now > options.maximum_future_skew_ns) {
            result.rejection = GlobalLocalizationRejectReason::FutureObservation;
            result.error = "camera observation timestamp is too far in the future";
            return result;
        }
    } else if (now - captured > options.maximum_observation_age_ns) {
        result.rejection = GlobalLocalizationRejectReason::StaleObservation;
        result.error = "camera observation is stale";
        return result;
    }

    std::vector<Correspondence> pairs;
    pairs.reserve(observation.landmarks.size());
    for (const auto& landmark : observation.landmarks) {
        const auto field = field_point_for_id(profile, landmark.landmark_id);
        if (!field) {
            result.rejection = GlobalLocalizationRejectReason::InvalidProfile;
            result.error = "landmark is not present in the field profile";
            return result;
        }
        const double mean_variance = 0.5 * (landmark.covariance_xx + landmark.covariance_yy);
        if (!finite_positive(mean_variance)) {
            result.rejection = GlobalLocalizationRejectReason::InvalidProfile;
            result.error = "landmark covariance is not usable";
            return result;
        }
        pairs.push_back({landmark.point, *field, 1.0 / mean_variance, landmark.landmark_id});
    }

    if (pairs.size() < options.minimum_landmark_count) {
        result.rejection = GlobalLocalizationRejectReason::InsufficientLandmarks;
        result.error = "not enough metric landmarks";
        return result;
    }

    double maximum_baseline_squared = 0.0;
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        for (std::size_t j = i + 1; j < pairs.size(); ++j) {
            const double dx = pairs[i].body.x - pairs[j].body.x;
            const double dy = pairs[i].body.y - pairs[j].body.y;
            maximum_baseline_squared = std::max(maximum_baseline_squared, dx * dx + dy * dy);
        }
    }
    if (maximum_baseline_squared < options.minimum_landmark_baseline_cm *
                                    options.minimum_landmark_baseline_cm) {
        result.rejection = GlobalLocalizationRejectReason::DegenerateLandmarkGeometry;
        result.error = "landmark baseline is below the configured minimum";
        return result;
    }

    double weight_sum = 0.0;
    Point2Cm body_mean{};
    Point2Cm field_mean{};
    for (const auto& pair : pairs) {
        weight_sum += pair.weight;
        body_mean.x += pair.weight * pair.body.x;
        body_mean.y += pair.weight * pair.body.y;
        field_mean.x += pair.weight * pair.field.x;
        field_mean.y += pair.weight * pair.field.y;
    }
    if (!finite_positive(weight_sum)) {
        result.rejection = GlobalLocalizationRejectReason::InvalidProfile;
        result.error = "landmark weights are not finite and positive";
        return result;
    }
    body_mean.x /= weight_sum;
    body_mean.y /= weight_sum;
    field_mean.x /= weight_sum;
    field_mean.y /= weight_sum;

    double dot_sum = 0.0;
    double cross_sum = 0.0;
    double body_spread = 0.0;
    for (const auto& pair : pairs) {
        const double qx = pair.body.x - body_mean.x;
        const double qy = pair.body.y - body_mean.y;
        const double px = pair.field.x - field_mean.x;
        const double py = pair.field.y - field_mean.y;
        dot_sum += pair.weight * (qx * px + qy * py);
        cross_sum += pair.weight * (qx * py - qy * px);
        body_spread += pair.weight * (qx * qx + qy * qy);
    }

    if (!finite_positive(body_spread) ||
        std::hypot(dot_sum, cross_sum) <= std::numeric_limits<double>::epsilon()) {
        result.rejection = GlobalLocalizationRejectReason::DegenerateLandmarkGeometry;
        result.error = "landmark geometry does not constrain a planar pose";
        return result;
    }

    // Standard rigid fit angle alpha maps body coordinates to field coordinates
    // with an anticlockwise matrix. The project's heading is clockwise from +Y,
    // therefore heading = -alpha.
    const double alpha_rad = std::atan2(cross_sum, dot_sum);
    const double heading_rad = -alpha_rad;
    const double heading_deg_raw = heading_rad * 180.0 / kPi;
    const auto heading_deg = normalize_heading_deg(heading_deg_raw);
    if (!heading_deg) {
        result.rejection = GlobalLocalizationRejectReason::DegenerateLandmarkGeometry;
        result.error = "global heading is not finite";
        return result;
    }

    const Point2Cm rotated_mean = body_to_field(body_mean, heading_rad);
    GlobalPoseHypothesis candidate;
    candidate.pose = {field_mean.x - rotated_mean.x,
                      field_mean.y - rotated_mean.y,
                      *heading_deg};

    double weighted_squared_residual = 0.0;
    double maximum_residual = 0.0;
    for (const auto& pair : pairs) {
        const Point2Cm predicted = body_to_field(pair.body, heading_rad);
        const double dx = candidate.pose.x_cm + predicted.x - pair.field.x;
        const double dy = candidate.pose.y_cm + predicted.y - pair.field.y;
        const double residual = std::hypot(dx, dy);
        weighted_squared_residual += pair.weight * residual * residual;
        maximum_residual = std::max(maximum_residual, residual);
        candidate.matched_landmark_ids.push_back(pair.id);
    }
    candidate.weighted_rms_cm = std::sqrt(weighted_squared_residual / weight_sum);
    candidate.maximum_residual_cm = maximum_residual;
    candidate.profile_id = observation.metadata.profile_id;
    candidate.profile_revision = observation.profile_revision;
    candidate.profile_content_sha256 = observation.profile_content_sha256;
    candidate.camera_source_id = observation.metadata.source_id;
    candidate.calibration_id = observation.metadata.calibration_id;
    candidate.source_frame_id = observation.metadata.frame_id;
    candidate.measurement_frame_id = observation.measurement_frame_id;
    candidate.approximate_position_sigma_cm = std::sqrt(1.0 / weight_sum);
    candidate.approximate_heading_sigma_deg =
        (std::sqrt(1.0 / body_spread) * 180.0 / kPi);

    if (!std::isfinite(candidate.pose.x_cm) || !std::isfinite(candidate.pose.y_cm) ||
        !std::isfinite(candidate.weighted_rms_cm) ||
        !std::isfinite(candidate.maximum_residual_cm) ||
        !std::isfinite(candidate.approximate_position_sigma_cm) ||
        !std::isfinite(candidate.approximate_heading_sigma_deg)) {
        result.rejection = GlobalLocalizationRejectReason::DegenerateLandmarkGeometry;
        result.error = "global pose fit produced a non-finite value";
        return result;
    }
    if (candidate.weighted_rms_cm > options.maximum_weighted_rms_cm) {
        result.rejection = GlobalLocalizationRejectReason::ResidualTooLarge;
        result.error = "weighted landmark residual exceeds the configured gate";
        return result;
    }
    if (candidate.approximate_position_sigma_cm > options.maximum_position_sigma_cm ||
        candidate.approximate_heading_sigma_deg > options.maximum_heading_sigma_deg) {
        result.rejection = GlobalLocalizationRejectReason::UncertaintyTooLarge;
        result.error = "global pose uncertainty exceeds the configured gate";
        return result;
    }
    result.candidate = std::move(candidate);
    return result;
}

bool equivalent_pose(const GlobalPoseHypothesis& a, const GlobalPoseHypothesis& b,
                     const GlobalFieldLocalizerOptions& options) noexcept {
    const double dx = a.pose.x_cm - b.pose.x_cm;
    const double dy = a.pose.y_cm - b.pose.y_cm;
    const double distance = std::hypot(dx, dy);
    const auto heading_delta = normalize_heading_deg(a.pose.heading_deg - b.pose.heading_deg);
    return distance <= options.equivalent_pose_position_tolerance_cm && heading_delta &&
           std::abs(*heading_delta) <= options.equivalent_pose_heading_tolerance_deg;
}

void add_rejection(GlobalLocalizationResult& result, GlobalLocalizationRejectReason reason,
                   std::string error) {
    result.reject_reasons.push_back(reason);
    if (!error.empty()) result.errors.push_back(std::move(error));
}

} // namespace

GlobalLocalizationResult GlobalFieldLocalizer::localize(
    const FieldGeometryProfile& profile,
    const std::vector<CameraMetricObservation>& alternatives,
    const GlobalFieldLocalizerOptions& options) {
    GlobalLocalizationResult result;

    std::string options_error;
    if (!valid_options(options, options_error)) {
        result.status = GlobalLocalizationStatus::Invalid;
        add_rejection(result, GlobalLocalizationRejectReason::InvalidOptions, std::move(options_error));
        return result;
    }
    const auto profile_validation = validate_field_geometry_profile(profile);
    if (!profile_validation.valid) {
        result.status = GlobalLocalizationStatus::Invalid;
        add_rejection(result, GlobalLocalizationRejectReason::InvalidProfile,
                      profile_validation.errors.empty() ? "field profile is invalid" : profile_validation.errors.front());
        return result;
    }
    if (alternatives.empty()) {
        result.status = GlobalLocalizationStatus::Insufficient;
        add_rejection(result, GlobalLocalizationRejectReason::NoHypotheses,
                      "no camera landmark interpretation was supplied");
        return result;
    }

    const SourceMetadata& baseline = alternatives.front().metadata;
    for (const auto& observation : alternatives) {
        if (!same_capture(baseline, observation.metadata)) {
            result.status = GlobalLocalizationStatus::Invalid;
            add_rejection(result, GlobalLocalizationRejectReason::InconsistentHypothesisMetadata,
                          "alternative interpretations do not describe the same camera capture");
            return result;
        }
    }

    for (const auto& observation : alternatives) {
        FitResult fit = fit_one(profile, observation, options);
        if (fit.candidate) {
            const auto duplicate = std::find_if(result.accepted_hypotheses.begin(),
                                                result.accepted_hypotheses.end(),
                [&fit, &options](const GlobalPoseHypothesis& existing) {
                    return equivalent_pose(existing, *fit.candidate, options);
                });
            if (duplicate == result.accepted_hypotheses.end()) {
                result.accepted_hypotheses.push_back(std::move(*fit.candidate));
            } else if (fit.candidate->weighted_rms_cm < duplicate->weighted_rms_cm) {
                *duplicate = std::move(*fit.candidate);
            }
        } else {
            add_rejection(result, fit.rejection, std::move(fit.error));
        }
    }

    if (result.accepted_hypotheses.size() == 1) {
        result.status = GlobalLocalizationStatus::Unique;
        result.unique_solution = result.accepted_hypotheses.front();
    } else if (result.accepted_hypotheses.size() > 1) {
        result.status = GlobalLocalizationStatus::Ambiguous;
        result.unique_solution.reset();
    } else {
        const bool only_stale = !result.reject_reasons.empty() &&
            std::all_of(result.reject_reasons.begin(), result.reject_reasons.end(),
                        [](GlobalLocalizationRejectReason r) {
                            return r == GlobalLocalizationRejectReason::StaleObservation;
                        });
        result.status = only_stale ? GlobalLocalizationStatus::Insufficient
                                   : GlobalLocalizationStatus::Insufficient;
    }
    return result;
}

} // namespace camera_cpp::robot_pose
