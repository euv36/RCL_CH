#include "localization_lifecycle.hpp"

namespace camera_cpp::robot_pose {

void LocalizationLifecycle::transition(
    LocalizationPhase phase,
    std::optional<LocalizationReason> reason) noexcept {
    if (state_.phase == phase && state_.reason == reason) return;
    state_.phase = phase;
    state_.reason = reason;
    ++state_.transition_sequence;
}

void LocalizationLifecycle::apply(LocalizationEvent event) noexcept {
    switch (event) {
    case LocalizationEvent::BeginColdStart:
        transition(LocalizationPhase::NotInitialized, LocalizationReason::ColdBoot);
        break;
    case LocalizationEvent::BeginRelocalizationOutOfBounds:
        transition(LocalizationPhase::RelocalizationRequired, LocalizationReason::OutOfBounds);
        break;
    case LocalizationEvent::BeginRelocalizationFieldContextLost:
        transition(LocalizationPhase::RelocalizationRequired, LocalizationReason::FieldContextLost);
        break;
    case LocalizationEvent::BeginRelocalizationUnknownMove:
        transition(LocalizationPhase::RelocalizationRequired, LocalizationReason::FieldContextLost);
        break;
    case LocalizationEvent::ObservationsAvailable:
        if (state_.phase == LocalizationPhase::NotInitialized ||
            state_.phase == LocalizationPhase::RelocalizationRequired ||
            state_.phase == LocalizationPhase::Unavailable ||
            state_.phase == LocalizationPhase::Ambiguous) {
            transition(LocalizationPhase::Localizing, LocalizationReason::AwaitingObservations);
        }
        break;
    case LocalizationEvent::CameraStale:
        transition(LocalizationPhase::Unavailable, LocalizationReason::CameraStale);
        break;
    case LocalizationEvent::PoseUncertaintyExceeded:
        transition(LocalizationPhase::Unavailable, LocalizationReason::PoseUncertaintyExceeded);
        break;
    case LocalizationEvent::InnovationRejected:
        transition(LocalizationPhase::RelocalizationRequired, LocalizationReason::InnovationRejected);
        break;
    case LocalizationEvent::InvalidInput:
        transition(LocalizationPhase::Invalid, LocalizationReason::SourceUnavailable);
        break;
    }
}

void LocalizationLifecycle::apply_global_solution(
    const GlobalSolutionDecision& decision) noexcept {
    if (decision.quality == GlobalSolutionQuality::Invalid) {
        transition(LocalizationPhase::Invalid, LocalizationReason::SourceUnavailable);
        return;
    }
    if (!decision.profile_matches) {
        transition(LocalizationPhase::Unavailable, LocalizationReason::ProfileMismatch);
        return;
    }
    if (!decision.calibration_matches) {
        transition(LocalizationPhase::Unavailable, LocalizationReason::CalibrationMismatch);
        return;
    }
    if (!decision.frame_matches) {
        transition(LocalizationPhase::Unavailable, LocalizationReason::ProfileMismatch);
        return;
    }
    if (decision.quality == GlobalSolutionQuality::Ambiguous) {
        transition(LocalizationPhase::Ambiguous, LocalizationReason::AmbiguousFieldSolution);
        return;
    }
    if (decision.quality == GlobalSolutionQuality::Insufficient) {
        transition(LocalizationPhase::Unavailable, LocalizationReason::InsufficientLandmarks);
        return;
    }
    if (!decision.temporal_gate_passed) {
        transition(LocalizationPhase::RelocalizationRequired, LocalizationReason::InnovationRejected);
        return;
    }
    transition(LocalizationPhase::Tracking, std::nullopt);
}

LocalizationLifecycleSnapshot LocalizationLifecycle::snapshot() const noexcept {
    return state_;
}

} // namespace camera_cpp::robot_pose
