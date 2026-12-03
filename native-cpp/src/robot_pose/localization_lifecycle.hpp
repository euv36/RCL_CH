#pragma once

#include "pose_types.hpp"

#include <cstdint>

namespace camera_cpp::robot_pose {

enum class GlobalSolutionQuality { Unique, Ambiguous, Insufficient, Invalid };

enum class LocalizationEvent {
    BeginColdStart,
    BeginRelocalizationOutOfBounds,
    BeginRelocalizationFieldContextLost,
    BeginRelocalizationUnknownMove,
    ObservationsAvailable,
    CameraStale,
    PoseUncertaintyExceeded,
    InnovationRejected,
    InvalidInput
};

struct GlobalSolutionDecision {
    GlobalSolutionQuality quality = GlobalSolutionQuality::Insufficient;
    bool profile_matches = false;
    bool calibration_matches = false;
    bool frame_matches = false;
    bool temporal_gate_passed = false;
};

struct LocalizationLifecycleSnapshot {
    LocalizationPhase phase = LocalizationPhase::NotInitialized;
    std::optional<LocalizationReason> reason = LocalizationReason::ColdBoot;
    std::uint64_t transition_sequence = 0;
};

// Pure state machine. It intentionally stores no pose and therefore cannot
// resurrect or use a LAST KNOWN pose as a relocalization prior.
class LocalizationLifecycle {
public:
    LocalizationLifecycle() = default;

    void apply(LocalizationEvent event) noexcept;
    void apply_global_solution(const GlobalSolutionDecision& decision) noexcept;
    [[nodiscard]] LocalizationLifecycleSnapshot snapshot() const noexcept;

private:
    void transition(LocalizationPhase phase,
                    std::optional<LocalizationReason> reason) noexcept;

    LocalizationLifecycleSnapshot state_{};
};

} // namespace camera_cpp::robot_pose
