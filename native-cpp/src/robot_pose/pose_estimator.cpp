#include "pose_estimator.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace camera_cpp::robot_pose {
namespace {

using Matrix3 = PoseCovariance3;
using Vector3 = std::array<double, 3>;

bool finite_positive(double value) noexcept {
    return std::isfinite(value) && value > 0.0;
}

bool finite_matrix(const Matrix3& m) noexcept {
    return std::all_of(m.begin(), m.end(), [](double value) { return std::isfinite(value); });
}

bool positive_definite(const Matrix3& m) noexcept {
    if (!finite_matrix(m)) return false;
    constexpr double eps = 1e-12;
    if (std::abs(m[1] - m[3]) > eps || std::abs(m[2] - m[6]) > eps ||
        std::abs(m[5] - m[7]) > eps) return false;
    const double minor2 = m[0] * m[4] - m[1] * m[3];
    const double determinant = m[0] * (m[4] * m[8] - m[5] * m[7]) -
                               m[1] * (m[3] * m[8] - m[5] * m[6]) +
                               m[2] * (m[3] * m[7] - m[4] * m[6]);
    return m[0] > 0.0 && minor2 > 0.0 && determinant > 0.0;
}

bool invert(const Matrix3& m, Matrix3& inverse) noexcept {
    if (!positive_definite(m)) return false;
    const double det = m[0] * (m[4] * m[8] - m[5] * m[7]) -
                       m[1] * (m[3] * m[8] - m[5] * m[6]) +
                       m[2] * (m[3] * m[7] - m[4] * m[6]);
    if (!finite_positive(det)) return false;
    const double inv_det = 1.0 / det;
    inverse = {
        (m[4] * m[8] - m[5] * m[7]) * inv_det,
        (m[2] * m[7] - m[1] * m[8]) * inv_det,
        (m[1] * m[5] - m[2] * m[4]) * inv_det,
        (m[5] * m[6] - m[3] * m[8]) * inv_det,
        (m[0] * m[8] - m[2] * m[6]) * inv_det,
        (m[2] * m[3] - m[0] * m[5]) * inv_det,
        (m[3] * m[7] - m[4] * m[6]) * inv_det,
        (m[1] * m[6] - m[0] * m[7]) * inv_det,
        (m[0] * m[4] - m[1] * m[3]) * inv_det};
    return finite_matrix(inverse);
}

Matrix3 multiply(const Matrix3& a, const Matrix3& b) noexcept {
    Matrix3 out{};
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                out[r * 3 + c] += a[r * 3 + k] * b[k * 3 + c];
    return out;
}

Matrix3 transpose(const Matrix3& a) noexcept {
    return {a[0], a[3], a[6], a[1], a[4], a[7], a[2], a[5], a[8]};
}

Vector3 multiply(const Matrix3& a, const Vector3& x) noexcept {
    return {a[0] * x[0] + a[1] * x[1] + a[2] * x[2],
            a[3] * x[0] + a[4] * x[1] + a[5] * x[2],
            a[6] * x[0] + a[7] * x[1] + a[8] * x[2]};
}

bool valid_config(const PoseEstimatorConfig& c, std::string& error) {
    if (c.profile_id.empty() || c.profile_revision.empty() || c.profile_content_sha256.size() != 64 ||
        c.camera_source_id.empty() || c.camera_calibration_id.empty() || c.camera_frame_id.empty()) {
        error = "profile ID/revision/content hash and camera source/calibration/frame identities are required";
        return false;
    }
    if (!finite_positive(c.process_noise_x_cm2_per_s) ||
        !finite_positive(c.process_noise_y_cm2_per_s) ||
        !finite_positive(c.process_noise_heading_deg2_per_s) ||
        !finite_positive(c.maximum_camera_age_s) ||
        !finite_positive(c.maximum_imu_age_s) ||
        !finite_positive(c.maximum_position_sigma_cm) ||
        !finite_positive(c.maximum_heading_sigma_deg) ||
        !finite_positive(c.maximum_camera_innovation_mahalanobis2) ||
        !finite_positive(c.maximum_imu_innovation_mahalanobis2)) {
        error = "process noise, freshness, uncertainty and innovation gates must be finite and positive";
        return false;
    }
    const bool any_imu = !c.imu_source_id.empty() || !c.imu_calibration_id.empty() ||
                         !c.imu_frame_id.empty() || !c.imu_reference_epoch_id.empty();
    const bool all_imu = !c.imu_source_id.empty() && !c.imu_calibration_id.empty() &&
                         !c.imu_frame_id.empty() && !c.imu_reference_epoch_id.empty();
    if (any_imu && !all_imu) {
        error = "IMU identities must either all be configured or all be disabled";
        return false;
    }
    return true;
}

} // namespace

PoseEstimator::PoseEstimator(PoseEstimatorConfig config) : config_(std::move(config)) {
    (void)valid_config(config_, configuration_error_);
}

bool PoseEstimator::configuration_valid() const noexcept {
    return configuration_error_.empty();
}

const std::string& PoseEstimator::configuration_error() const noexcept {
    return configuration_error_;
}

PoseEstimatorUpdateResult PoseEstimator::validate_camera_measurement(
    const CameraPoseMeasurement& measurement, MonotonicTime received_at) const noexcept {
    if (!configuration_valid()) return {PoseEstimatorUpdateCode::InvalidConfiguration, 0.0};
    const auto& m = measurement.metadata;
    if (!m.valid || m.sequence == 0 || m.captured_at.nanoseconds_since_boot == 0 ||
        !finite(measurement.pose) || !normalize_heading_deg(measurement.pose.heading_deg) ||
        !positive_definite(measurement.covariance)) {
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    }
    if (m.profile_id != config_.profile_id ||
        measurement.profile_revision != config_.profile_revision ||
        measurement.profile_content_sha256 != config_.profile_content_sha256 ||
        m.source_id != config_.camera_source_id ||
        m.calibration_id != config_.camera_calibration_id || m.frame_id != config_.camera_frame_id) {
        return {PoseEstimatorUpdateCode::SourceMismatch, 0.0};
    }
    if (received_at.nanoseconds_since_boot == 0) {
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    }
    const auto captured = m.captured_at.nanoseconds_since_boot;
    const auto now = received_at.nanoseconds_since_boot;
    if ((captured > now && captured - now > config_.maximum_future_skew_ns) ||
        (captured <= now && static_cast<double>(now - captured) > config_.maximum_camera_age_s * 1e9)) {
        return {PoseEstimatorUpdateCode::Stale, 0.0};
    }
    return {PoseEstimatorUpdateCode::Applied, 0.0};
}

PoseEstimatorUpdateResult PoseEstimator::initialize_from_camera(
    const CameraPoseMeasurement& measurement, MonotonicTime received_at) {
    const auto validation = validate_camera_measurement(measurement, received_at);
    if (validation.code != PoseEstimatorUpdateCode::Applied) return validation;
    reset();
    state_ = measurement.pose;
    state_.heading_deg = *normalize_heading_deg(state_.heading_deg);
    covariance_ = measurement.covariance;
    state_time_ns_ = measurement.metadata.captured_at.nanoseconds_since_boot;
    last_camera_time_ns_ = state_time_ns_;
    last_camera_sequence_ = measurement.metadata.sequence;
    initialized_ = true;
    return {PoseEstimatorUpdateCode::Applied, 0.0};
}

bool PoseEstimator::advance_covariance_to(std::uint64_t timestamp_ns,
                                          PoseCovariance3& covariance) const noexcept {
    if (timestamp_ns < state_time_ns_) return false;
    const double dt = static_cast<double>(timestamp_ns - state_time_ns_) / 1e9;
    covariance[0] += config_.process_noise_x_cm2_per_s * dt;
    covariance[4] += config_.process_noise_y_cm2_per_s * dt;
    covariance[8] += config_.process_noise_heading_deg2_per_s * dt;
    return positive_definite(covariance);
}

PoseEstimatorUpdateResult PoseEstimator::update_camera(
    const CameraPoseMeasurement& measurement, MonotonicTime received_at) {
    const auto validation = validate_camera_measurement(measurement, received_at);
    if (validation.code != PoseEstimatorUpdateCode::Applied) return validation;
    if (!initialized_) return {PoseEstimatorUpdateCode::NotInitialized, 0.0};
    const auto timestamp = measurement.metadata.captured_at.nanoseconds_since_boot;
    if (measurement.metadata.sequence <= last_camera_sequence_ || timestamp <= last_camera_time_ns_ ||
        timestamp <= state_time_ns_) return {PoseEstimatorUpdateCode::OutOfOrder, 0.0};
    if (timestamp - last_camera_time_ns_ >
        static_cast<std::uint64_t>(config_.maximum_camera_age_s * 1e9)) {
        return {PoseEstimatorUpdateCode::Stale, 0.0};
    }

    Matrix3 predicted = covariance_;
    if (!advance_covariance_to(timestamp, predicted))
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    Matrix3 innovation_covariance{};
    for (std::size_t i = 0; i < 9; ++i)
        innovation_covariance[i] = predicted[i] + measurement.covariance[i];
    Matrix3 innovation_inverse{};
    if (!invert(innovation_covariance, innovation_inverse))
        return {PoseEstimatorUpdateCode::SingularInnovationCovariance, 0.0};

    Vector3 innovation{measurement.pose.x_cm - state_.x_cm,
                       measurement.pose.y_cm - state_.y_cm,
                       *normalize_heading_deg(measurement.pose.heading_deg - state_.heading_deg)};
    const auto weighted = multiply(innovation_inverse, innovation);
    const double mahalanobis = innovation[0] * weighted[0] +
                               innovation[1] * weighted[1] +
                               innovation[2] * weighted[2];
    if (!std::isfinite(mahalanobis) || mahalanobis < 0.0 ||
        mahalanobis > config_.maximum_camera_innovation_mahalanobis2) {
        return {PoseEstimatorUpdateCode::InnovationRejected, mahalanobis};
    }

    const Matrix3 gain = multiply(predicted, innovation_inverse);
    const Vector3 correction = multiply(gain, innovation);
    Pose2CmDeg updated{state_.x_cm + correction[0], state_.y_cm + correction[1],
                       state_.heading_deg + correction[2]};
    const auto normalized_heading = normalize_heading_deg(updated.heading_deg);
    if (!finite(updated) || !normalized_heading)
        return {PoseEstimatorUpdateCode::InvalidMeasurement, mahalanobis};
    updated.heading_deg = *normalized_heading;

    Matrix3 identity_minus_gain{};
    for (std::size_t i = 0; i < 3; ++i) identity_minus_gain[i * 3 + i] = 1.0;
    for (std::size_t i = 0; i < 9; ++i) identity_minus_gain[i] -= gain[i];
    // Joseph form maintains symmetry/positive definiteness under rounding.
    Matrix3 updated_covariance = multiply(
        multiply(identity_minus_gain, predicted), transpose(identity_minus_gain));
    const Matrix3 gain_r = multiply(gain, measurement.covariance);
    const Matrix3 gain_r_gain_t = multiply(gain_r, transpose(gain));
    for (std::size_t i = 0; i < 9; ++i) updated_covariance[i] += gain_r_gain_t[i];
    if (!positive_definite(updated_covariance))
        return {PoseEstimatorUpdateCode::InvalidMeasurement, mahalanobis};

    state_ = updated;
    covariance_ = updated_covariance;
    state_time_ns_ = timestamp;
    last_camera_time_ns_ = timestamp;
    last_camera_sequence_ = measurement.metadata.sequence;
    return {PoseEstimatorUpdateCode::Applied, mahalanobis};
}

PoseEstimatorUpdateResult PoseEstimator::update_imu_heading(
    const FieldHeadingMeasurement& measurement, MonotonicTime received_at) {
    if (!configuration_valid()) return {PoseEstimatorUpdateCode::InvalidConfiguration, 0.0};
    if (!initialized_) return {PoseEstimatorUpdateCode::NotInitialized, 0.0};
    const auto& m = measurement.metadata;
    if (!std::isfinite(measurement.heading_deg) || !normalize_heading_deg(measurement.heading_deg) ||
        !finite_positive(measurement.variance_deg2) || !m.valid || m.sequence == 0 ||
        m.captured_at.nanoseconds_since_boot == 0 || measurement.reference_epoch_id.empty()) {
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    }
    if (config_.imu_source_id.empty() || m.source_id != config_.imu_source_id ||
        m.profile_id != config_.profile_id || m.calibration_id != config_.imu_calibration_id ||
        m.frame_id != config_.imu_frame_id ||
        measurement.reference_epoch_id != config_.imu_reference_epoch_id) {
        return {PoseEstimatorUpdateCode::SourceMismatch, 0.0};
    }
    const std::uint64_t timestamp = m.captured_at.nanoseconds_since_boot;
    if (received_at.nanoseconds_since_boot == 0)
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    if (timestamp > received_at.nanoseconds_since_boot &&
        timestamp - received_at.nanoseconds_since_boot > config_.maximum_future_skew_ns)
        return {PoseEstimatorUpdateCode::Stale, 0.0};
    if (timestamp <= received_at.nanoseconds_since_boot &&
        static_cast<double>(received_at.nanoseconds_since_boot - timestamp) > config_.maximum_imu_age_s * 1e9)
        return {PoseEstimatorUpdateCode::Stale, 0.0};
    if (m.sequence <= last_imu_sequence_ || timestamp <= last_imu_time_ns_ || timestamp <= state_time_ns_)
        return {PoseEstimatorUpdateCode::OutOfOrder, 0.0};

    Matrix3 predicted = covariance_;
    if (!advance_covariance_to(timestamp, predicted))
        return {PoseEstimatorUpdateCode::InvalidMeasurement, 0.0};
    const double innovation_variance = predicted[8] + measurement.variance_deg2;
    if (!finite_positive(innovation_variance))
        return {PoseEstimatorUpdateCode::SingularInnovationCovariance, 0.0};
    const double innovation = *normalize_heading_deg(measurement.heading_deg - state_.heading_deg);
    const double mahalanobis = innovation * innovation / innovation_variance;
    if (!std::isfinite(mahalanobis) ||
        mahalanobis > config_.maximum_imu_innovation_mahalanobis2) {
        return {PoseEstimatorUpdateCode::InnovationRejected, mahalanobis};
    }

    Vector3 gain{};
    for (std::size_t i = 0; i < 3; ++i) gain[i] = predicted[i * 3 + 2] / innovation_variance;
    Pose2CmDeg updated{state_.x_cm + gain[0] * innovation,
                       state_.y_cm + gain[1] * innovation,
                       state_.heading_deg + gain[2] * innovation};
    const auto heading = normalize_heading_deg(updated.heading_deg);
    if (!finite(updated) || !heading)
        return {PoseEstimatorUpdateCode::InvalidMeasurement, mahalanobis};
    updated.heading_deg = *heading;

    Matrix3 a{};
    for (std::size_t i = 0; i < 3; ++i) a[i * 3 + i] = 1.0;
    for (std::size_t r = 0; r < 3; ++r) a[r * 3 + 2] -= gain[r];
    Matrix3 updated_covariance = multiply(multiply(a, predicted), transpose(a));
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 3; ++c)
            updated_covariance[r * 3 + c] += gain[r] * measurement.variance_deg2 * gain[c];
    if (!positive_definite(updated_covariance))
        return {PoseEstimatorUpdateCode::InvalidMeasurement, mahalanobis};

    state_ = updated;
    covariance_ = updated_covariance;
    state_time_ns_ = timestamp;
    last_imu_time_ns_ = timestamp;
    last_imu_sequence_ = m.sequence;
    return {PoseEstimatorUpdateCode::Applied, mahalanobis};
}

void PoseEstimator::reset() noexcept {
    initialized_ = false;
    state_ = {};
    covariance_ = {};
    state_time_ns_ = 0;
    last_camera_time_ns_ = 0;
    last_camera_sequence_ = 0;
    last_imu_time_ns_ = 0;
    last_imu_sequence_ = 0;
}

PoseEstimatorSnapshot PoseEstimator::snapshot(MonotonicTime now) const noexcept {
    PoseEstimatorSnapshot out;
    if (!initialized_ || now.nanoseconds_since_boot < state_time_ns_) return out;
    out.initialized = true;
    out.heading_diagnostic_deg = state_.heading_deg;
    const std::uint64_t age_ns = now.nanoseconds_since_boot - last_camera_time_ns_;
    out.camera_age_ms = age_ns / 1'000'000ULL;
    if (last_imu_time_ns_ != 0 && now.nanoseconds_since_boot >= last_imu_time_ns_)
        out.imu_age_ms = (now.nanoseconds_since_boot - last_imu_time_ns_) / 1'000'000ULL;

    Matrix3 projected = covariance_;
    if (!advance_covariance_to(now.nanoseconds_since_boot, projected)) return out;
    out.covariance = projected;
    const double position_eigenvalue_max = 0.5 * (projected[0] + projected[4] +
        std::sqrt((projected[0] - projected[4]) * (projected[0] - projected[4]) +
                  4.0 * projected[1] * projected[1]));
    out.position_sigma_cm = std::sqrt(position_eigenvalue_max);
    out.heading_sigma_deg = std::sqrt(projected[8]);

    const double max_age_ns = config_.maximum_camera_age_s * 1e9;
    const bool camera_fresh = static_cast<double>(age_ns) <= max_age_ns;
    const bool uncertainty_ok = out.position_sigma_cm && out.heading_sigma_deg &&
        *out.position_sigma_cm <= config_.maximum_position_sigma_cm &&
        *out.heading_sigma_deg <= config_.maximum_heading_sigma_deg;
    if (camera_fresh && uncertainty_ok) {
        out.current_xy_valid = true;
        out.pose = state_;
    }
    return out;
}

CameraPoseMeasurement make_camera_pose_measurement(
    const SourceMetadata& metadata,
    const GlobalPoseHypothesis& hypothesis) noexcept {
    CameraPoseMeasurement measurement;
    measurement.metadata = metadata;
    measurement.profile_revision = hypothesis.profile_revision;
    measurement.profile_content_sha256 = hypothesis.profile_content_sha256;
    measurement.pose = hypothesis.pose;
    const double position_variance = hypothesis.approximate_position_sigma_cm *
                                     hypothesis.approximate_position_sigma_cm;
    const double heading_variance = hypothesis.approximate_heading_sigma_deg *
                                    hypothesis.approximate_heading_sigma_deg;
    measurement.covariance = {position_variance, 0.0, 0.0,
                              0.0, position_variance, 0.0,
                              0.0, 0.0, heading_variance};
    return measurement;
}

} // namespace camera_cpp::robot_pose
