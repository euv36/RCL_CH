#pragma once

#include "global_field_localizer.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace camera_cpp::robot_pose {

enum class GlobalConsensusStatus { Collecting, Accepted, Ambiguous, Unavailable, Invalid, OutOfOrder };

struct GlobalLocalizationConsensusOptions {
    std::size_t required_consecutive_frames = 0;
    std::uint64_t maximum_inter_frame_gap_ns = 0;
    double maximum_position_disagreement_cm = 0.0;
    double maximum_heading_disagreement_deg = 0.0;
};

struct GlobalLocalizationConsensusResult {
    GlobalConsensusStatus status = GlobalConsensusStatus::Collecting;
    std::size_t consistent_frames = 0;
    std::optional<GlobalPoseHypothesis> accepted_solution;
};

// Collects consecutive, unique camera-frame solutions before allowing a global
// initialization. It never accepts a previous pose as a prior and must be
// reset on cold start, out-of-bounds return or unknown relocation.
class GlobalLocalizationConsensus {
public:
    explicit GlobalLocalizationConsensus(GlobalLocalizationConsensusOptions options);

    [[nodiscard]] bool configuration_valid() const noexcept;
    void reset() noexcept;
    [[nodiscard]] GlobalLocalizationConsensusResult observe(
        const GlobalLocalizationResult& frame_result,
        std::uint64_t frame_sequence,
        MonotonicTime captured_at) noexcept;

private:
    GlobalLocalizationConsensusOptions options_;
    std::vector<GlobalPoseHypothesis> candidates_;
    std::uint64_t last_sequence_ = 0;
    std::uint64_t last_capture_ns_ = 0;
    bool config_valid_ = false;
};

} // namespace camera_cpp::robot_pose
