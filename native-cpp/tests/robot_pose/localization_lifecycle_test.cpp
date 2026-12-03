#include "robot_pose/localization_lifecycle.hpp"

#include "../test_checks.hpp"

using namespace camera_cpp::robot_pose;

int main() {
    LocalizationLifecycle lifecycle;
    auto state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::NotInitialized);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::ColdBoot);

    lifecycle.apply(LocalizationEvent::ObservationsAvailable);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Localizing);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::AwaitingObservations);

    GlobalSolutionDecision unique{GlobalSolutionQuality::Unique, true, true, true, true};
    lifecycle.apply_global_solution(unique);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Tracking);
    CAMERA_TEST_CHECK(!state.reason.has_value());

    // Unknown re-entry invalidates tracking; the old pose is not held by this
    // lifecycle object and cannot seed the next localization attempt.
    lifecycle.apply(LocalizationEvent::BeginRelocalizationUnknownMove);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::RelocalizationRequired);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::FieldContextLost);

    lifecycle.apply(LocalizationEvent::ObservationsAvailable);
    GlobalSolutionDecision ambiguous{GlobalSolutionQuality::Ambiguous, true, true, true, false};
    lifecycle.apply_global_solution(ambiguous);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Ambiguous);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::AmbiguousFieldSolution);

    lifecycle.apply(LocalizationEvent::ObservationsAvailable);
    GlobalSolutionDecision wrong_profile{GlobalSolutionQuality::Unique, false, true, true, true};
    lifecycle.apply_global_solution(wrong_profile);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Unavailable);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::ProfileMismatch);

    lifecycle.apply(LocalizationEvent::CameraStale);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Unavailable);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::CameraStale);

    lifecycle.apply(LocalizationEvent::InnovationRejected);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::RelocalizationRequired);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::InnovationRejected);

    lifecycle.apply(LocalizationEvent::InvalidInput);
    state = lifecycle.snapshot();
    CAMERA_TEST_CHECK(state.phase == LocalizationPhase::Invalid);
    CAMERA_TEST_CHECK(state.reason == LocalizationReason::SourceUnavailable);
    CAMERA_TEST_CHECK(state.transition_sequence >= 8);
    return 0;
}
