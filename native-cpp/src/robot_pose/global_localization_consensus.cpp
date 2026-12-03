#include "global_localization_consensus.hpp"

#include <cmath>
#include <set>
#include <utility>

namespace camera_cpp::robot_pose {
namespace {
constexpr double kPi = 3.141592653589793238462643383279502884;

bool finite_positive(double value) noexcept {
    return std::isfinite(value) && value > 0.0;
}

std::optional<GlobalPoseHypothesis> combine(const std::vector<GlobalPoseHypothesis>& items) {
    if (items.empty()) return std::nullopt;
    GlobalPoseHypothesis out;
    double sin_sum = 0.0;
    double cos_sum = 0.0;
    double position_variance_x = 0.0;
    double position_variance_y = 0.0;
    double heading_variance = 0.0;
    double rms_sum = 0.0;
    out.maximum_residual_cm = 0.0;
    out.matched_landmark_ids = items.front().matched_landmark_ids;
    out.profile_id = items.front().profile_id;
    out.profile_revision = items.front().profile_revision;
    out.profile_content_sha256 = items.front().profile_content_sha256;
    out.camera_source_id = items.front().camera_source_id;
    out.calibration_id = items.front().calibration_id;
    out.source_frame_id = items.front().source_frame_id;
    out.measurement_frame_id = items.front().measurement_frame_id;

    for (const auto& item : items) {
        if (item.profile_id != out.profile_id || item.profile_revision != out.profile_revision ||
            item.profile_content_sha256 != out.profile_content_sha256 ||
            item.camera_source_id != out.camera_source_id ||
            item.calibration_id != out.calibration_id || item.source_frame_id != out.source_frame_id ||
            item.measurement_frame_id != out.measurement_frame_id) return std::nullopt;
        if (!finite(item.pose) || !finite_positive(item.approximate_position_sigma_cm) ||
            !finite_positive(item.approximate_heading_sigma_deg)) return std::nullopt;
        out.pose.x_cm += item.pose.x_cm;
        out.pose.y_cm += item.pose.y_cm;
        const double h = item.pose.heading_deg * kPi / 180.0;
        sin_sum += std::sin(h);
        cos_sum += std::cos(h);
        position_variance_x += item.approximate_position_sigma_cm * item.approximate_position_sigma_cm;
        position_variance_y += item.approximate_position_sigma_cm * item.approximate_position_sigma_cm;
        heading_variance += item.approximate_heading_sigma_deg * item.approximate_heading_sigma_deg;
        rms_sum += item.weighted_rms_cm;
        out.maximum_residual_cm = std::max(out.maximum_residual_cm, item.maximum_residual_cm);
        std::set<std::string> current(item.matched_landmark_ids.begin(), item.matched_landmark_ids.end());
        std::vector<std::string> intersection;
        for (const auto& id : out.matched_landmark_ids) {
            if (current.contains(id)) intersection.push_back(id);
        }
        out.matched_landmark_ids = std::move(intersection);
    }

    const double count = static_cast<double>(items.size());
    out.pose.x_cm /= count;
    out.pose.y_cm /= count;
    if (std::hypot(sin_sum, cos_sum) <= 1e-12) return std::nullopt;
    const auto heading = normalize_heading_deg(std::atan2(sin_sum, cos_sum) * 180.0 / kPi);
    if (!heading) return std::nullopt;
    out.pose.heading_deg = *heading;

    double position_spread = 0.0;
    double heading_spread = 0.0;
    for (const auto& item : items) {
        const double dx = item.pose.x_cm - out.pose.x_cm;
        const double dy = item.pose.y_cm - out.pose.y_cm;
        const auto dh = normalize_heading_deg(item.pose.heading_deg - out.pose.heading_deg);
        if (!dh) return std::nullopt;
        position_spread += dx * dx + dy * dy;
        heading_spread += *dh * *dh;
    }
    out.approximate_position_sigma_cm = std::sqrt(
        0.5 * (position_variance_x + position_variance_y) / count + position_spread / count);
    out.approximate_heading_sigma_deg = std::sqrt(heading_variance / count + heading_spread / count);
    out.weighted_rms_cm = rms_sum / count;
    if (!finite(out.pose) || !finite_positive(out.approximate_position_sigma_cm) ||
        !finite_positive(out.approximate_heading_sigma_deg)) return std::nullopt;
    return out;
}
} // namespace

GlobalLocalizationConsensus::GlobalLocalizationConsensus(GlobalLocalizationConsensusOptions options)
    : options_(options) {
    config_valid_ = options_.required_consecutive_frames >= 2 &&
                    options_.maximum_inter_frame_gap_ns > 0 &&
                    finite_positive(options_.maximum_position_disagreement_cm) &&
                    finite_positive(options_.maximum_heading_disagreement_deg);
}

bool GlobalLocalizationConsensus::configuration_valid() const noexcept {
    return config_valid_;
}

void GlobalLocalizationConsensus::reset() noexcept {
    candidates_.clear();
    last_sequence_ = 0;
    last_capture_ns_ = 0;
}

GlobalLocalizationConsensusResult GlobalLocalizationConsensus::observe(
    const GlobalLocalizationResult& frame_result,
    std::uint64_t frame_sequence,
    MonotonicTime captured_at) noexcept {
    GlobalLocalizationConsensusResult output;
    if (!config_valid_ || frame_sequence == 0 || captured_at.nanoseconds_since_boot == 0) {
        output.status = GlobalConsensusStatus::Invalid;
        reset();
        return output;
    }
    if (frame_sequence <= last_sequence_ || captured_at.nanoseconds_since_boot <= last_capture_ns_) {
        output.status = GlobalConsensusStatus::OutOfOrder;
        reset();
        return output;
    }
    if (last_capture_ns_ != 0 &&
        captured_at.nanoseconds_since_boot - last_capture_ns_ > options_.maximum_inter_frame_gap_ns) {
        candidates_.clear();
    }
    last_sequence_ = frame_sequence;
    last_capture_ns_ = captured_at.nanoseconds_since_boot;

    if (frame_result.status == GlobalLocalizationStatus::Ambiguous) {
        candidates_.clear();
        output.status = GlobalConsensusStatus::Ambiguous;
        return output;
    }
    if (frame_result.status != GlobalLocalizationStatus::Unique ||
        !frame_result.unique_solution) {
        candidates_.clear();
        output.status = frame_result.status == GlobalLocalizationStatus::Invalid
                            ? GlobalConsensusStatus::Invalid
                            : GlobalConsensusStatus::Unavailable;
        return output;
    }

    const auto& candidate = *frame_result.unique_solution;
    if (!finite(candidate.pose) || !finite_positive(candidate.approximate_position_sigma_cm) ||
        !finite_positive(candidate.approximate_heading_sigma_deg)) {
        candidates_.clear();
        output.status = GlobalConsensusStatus::Invalid;
        return output;
    }

    if (candidates_.size() >= options_.required_consecutive_frames) {
        // Keep a bounded rolling window. Without this, a long-running tracker
        // would retain every frame since boot and historical poses would
        // increasingly dominate the consensus estimate.
        candidates_.erase(candidates_.begin());
    }

    if (!candidates_.empty()) {
        const auto& previous = candidates_.back();
        const double dx = candidate.pose.x_cm - previous.pose.x_cm;
        const double dy = candidate.pose.y_cm - previous.pose.y_cm;
        const auto dh = normalize_heading_deg(candidate.pose.heading_deg - previous.pose.heading_deg);
        const bool same_calibration = candidate.profile_id == previous.profile_id &&
            candidate.profile_revision == previous.profile_revision &&
            candidate.profile_content_sha256 == previous.profile_content_sha256 &&
            candidate.camera_source_id == previous.camera_source_id &&
            candidate.calibration_id == previous.calibration_id &&
            candidate.source_frame_id == previous.source_frame_id &&
            candidate.measurement_frame_id == previous.measurement_frame_id;
        if (!same_calibration || !dh ||
            std::hypot(dx, dy) > options_.maximum_position_disagreement_cm ||
            std::abs(*dh) > options_.maximum_heading_disagreement_deg) {
            candidates_.clear();
        }
    }
    candidates_.push_back(candidate);
    output.consistent_frames = candidates_.size();
    if (candidates_.size() < options_.required_consecutive_frames) {
        output.status = GlobalConsensusStatus::Collecting;
        return output;
    }

    output.accepted_solution = combine(candidates_);
    if (!output.accepted_solution) {
        candidates_.clear();
        output.consistent_frames = 0;
        output.status = GlobalConsensusStatus::Invalid;
        return output;
    }
    output.status = GlobalConsensusStatus::Accepted;
    return output;
}

} // namespace camera_cpp::robot_pose
