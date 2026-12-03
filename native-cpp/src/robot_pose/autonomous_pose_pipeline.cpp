#include "autonomous_pose_pipeline.hpp"

#include <cmath>
#include <utility>

namespace camera_cpp::robot_pose {
namespace {

double distance_between(const Pose2CmDeg& pose, const Point2Cm& point) noexcept {
    return std::hypot(pose.x_cm - point.x, pose.y_cm - point.y);
}

} // namespace

AutonomousPosePipeline::AutonomousPosePipeline(AutonomousPosePipelineConfig config)
    : config_(std::move(config)), consensus_(config_.consensus), estimator_(config_.estimator) {
    (void)validate_configuration();
    begin_cold_start();
}

bool AutonomousPosePipeline::validate_configuration() {
    const auto profile = validate_field_geometry_profile(config_.field_profile);
    if (!profile.valid) {
        configuration_error_ = profile.errors.empty() ? "invalid field profile" : profile.errors.front();
        return false;
    }
    if (!consensus_.configuration_valid()) {
        configuration_error_ = "invalid global localization consensus configuration";
        return false;
    }
    if (!estimator_.configuration_valid()) {
        configuration_error_ = estimator_.configuration_error();
        return false;
    }
    if (config_.localizer.expected_source_id.empty() ||
        config_.localizer.expected_calibration_id.empty() ||
        config_.localizer.expected_source_frame_id.empty() ||
        config_.localizer.expected_source_id != config_.estimator.camera_source_id ||
        config_.localizer.expected_calibration_id != config_.estimator.camera_calibration_id ||
        config_.localizer.expected_source_frame_id != config_.estimator.camera_frame_id ||
        config_.field_profile.profile_id != config_.estimator.profile_id ||
        config_.field_profile.revision != config_.estimator.profile_revision ||
        config_.field_profile.content_sha256 != config_.estimator.profile_content_sha256) {
        configuration_error_ = "localizer, estimator and field profile identities must match exactly";
        return false;
    }
    configuration_error_.clear();
    return true;
}

bool AutonomousPosePipeline::configuration_valid() const noexcept {
    return configuration_error_.empty();
}

const std::string& AutonomousPosePipeline::configuration_error() const noexcept {
    return configuration_error_;
}

void AutonomousPosePipeline::invalidate_current_pose(LocalizationEvent event) noexcept {
    estimator_.reset();
    consensus_.reset();
    lifecycle_.apply(event);
    last_camera_source_ = {SourceState::Missing, std::nullopt};
    last_imu_source_ = {SourceState::Missing, std::nullopt};
}

void AutonomousPosePipeline::begin_cold_start() noexcept {
    invalidate_current_pose(LocalizationEvent::BeginColdStart);
}

void AutonomousPosePipeline::begin_out_of_bounds_relocalization() noexcept {
    invalidate_current_pose(LocalizationEvent::BeginRelocalizationOutOfBounds);
}

void AutonomousPosePipeline::begin_unknown_move_relocalization() noexcept {
    invalidate_current_pose(LocalizationEvent::BeginRelocalizationUnknownMove);
}

AutonomousPoseFrameResult AutonomousPosePipeline::process_camera_frame(
    const std::vector<CameraMetricObservation>& alternatives,
    std::uint64_t frame_sequence,
    MonotonicTime captured_at,
    MonotonicTime received_at) {
    AutonomousPoseFrameResult output;
    if (!configuration_valid()) {
        lifecycle_.apply(LocalizationEvent::InvalidInput);
        output.frame_status = GlobalLocalizationStatus::Invalid;
        output.consensus_status = GlobalConsensusStatus::Invalid;
        output.estimator_code = PoseEstimatorUpdateCode::InvalidConfiguration;
        output.lifecycle = lifecycle_.snapshot();
        return output;
    }
    if (received_at.nanoseconds_since_boot == 0 ||
        captured_at.nanoseconds_since_boot == 0) {
        lifecycle_.apply(LocalizationEvent::InvalidInput);
        output.frame_status = GlobalLocalizationStatus::Invalid;
        output.consensus_status = GlobalConsensusStatus::Invalid;
        output.estimator_code = PoseEstimatorUpdateCode::InvalidMeasurement;
        output.lifecycle = lifecycle_.snapshot();
        return output;
    }

    lifecycle_.apply(LocalizationEvent::ObservationsAvailable);
    auto frame_options = config_.localizer;
    frame_options.now = received_at;
    const auto localized = GlobalFieldLocalizer::localize(
        config_.field_profile, alternatives, frame_options);
    output.frame_status = localized.status;
    const auto consensus = consensus_.observe(localized, frame_sequence, captured_at);
    output.consensus_status = consensus.status;
    ++status_sequence_;

    switch (consensus.status) {
    case GlobalConsensusStatus::Ambiguous:
        estimator_.reset();
        last_imu_source_ = {SourceState::Missing, std::nullopt};
        lifecycle_.apply_global_solution({GlobalSolutionQuality::Ambiguous, true, true, true, false});
        last_camera_source_ = {SourceState::Rejected, std::nullopt};
        output.estimator_code = PoseEstimatorUpdateCode::NotInitialized;
        break;
    case GlobalConsensusStatus::Invalid:
    case GlobalConsensusStatus::OutOfOrder:
        estimator_.reset();
        last_imu_source_ = {SourceState::Missing, std::nullopt};
        lifecycle_.apply(LocalizationEvent::InvalidInput);
        last_camera_source_ = {SourceState::Invalid, std::nullopt};
        output.estimator_code = PoseEstimatorUpdateCode::InvalidMeasurement;
        break;
    case GlobalConsensusStatus::Unavailable:
        estimator_.reset();
        last_imu_source_ = {SourceState::Missing, std::nullopt};
        lifecycle_.apply_global_solution({GlobalSolutionQuality::Insufficient, true, true, true, false});
        last_camera_source_ = {SourceState::Missing, std::nullopt};
        output.estimator_code = PoseEstimatorUpdateCode::NotInitialized;
        break;
    case GlobalConsensusStatus::Collecting:
        last_camera_source_ = {SourceState::Valid, std::nullopt};
        output.estimator_code = PoseEstimatorUpdateCode::NotInitialized;
        break;
    case GlobalConsensusStatus::Accepted: {
        if (!consensus.accepted_solution || alternatives.empty()) {
            estimator_.reset();
            lifecycle_.apply(LocalizationEvent::InvalidInput);
            output.estimator_code = PoseEstimatorUpdateCode::InvalidMeasurement;
            break;
        }
        const auto point_location = locate_point_in_playable_polygon(
            config_.field_profile, {consensus.accepted_solution->pose.x_cm,
                                    consensus.accepted_solution->pose.y_cm});
        if (point_location == PlayablePointLocation::Outside) {
            estimator_.reset();
            consensus_.reset();
            last_imu_source_ = {SourceState::Missing, std::nullopt};
            lifecycle_.apply(LocalizationEvent::BeginRelocalizationOutOfBounds);
            last_camera_source_ = {SourceState::Rejected, std::nullopt};
            output.estimator_code = PoseEstimatorUpdateCode::OutsidePlayableArea;
            break;
        }
        if (point_location == PlayablePointLocation::Invalid) {
            estimator_.reset();
            consensus_.reset();
            last_imu_source_ = {SourceState::Missing, std::nullopt};
            lifecycle_.apply(LocalizationEvent::InvalidInput);
            last_camera_source_ = {SourceState::Invalid, std::nullopt};
            output.estimator_code = PoseEstimatorUpdateCode::InvalidMeasurement;
            break;
        }
        const auto measurement = make_camera_pose_measurement(
            alternatives.front().metadata, *consensus.accepted_solution);
        const auto current = estimator_.snapshot(received_at);
        const auto update = current.current_xy_valid
            ? estimator_.update_camera(measurement, received_at)
            : estimator_.initialize_from_camera(measurement, received_at);
        output.estimator_code = update.code;
        if (update.code == PoseEstimatorUpdateCode::Applied) {
            if (!current.current_xy_valid) last_imu_source_ = {SourceState::Missing, std::nullopt};
            lifecycle_.apply_global_solution({GlobalSolutionQuality::Unique, true, true, true, true});
            last_camera_source_ = {SourceState::Valid, std::nullopt};
        } else if (update.code == PoseEstimatorUpdateCode::InnovationRejected) {
            estimator_.reset();
            consensus_.reset();
            last_imu_source_ = {SourceState::Missing, std::nullopt};
            lifecycle_.apply(LocalizationEvent::InnovationRejected);
            last_camera_source_ = {SourceState::Rejected, std::nullopt};
        } else {
            estimator_.reset();
            last_imu_source_ = {SourceState::Missing, std::nullopt};
            lifecycle_.apply(LocalizationEvent::InvalidInput);
            last_camera_source_ = {SourceState::Invalid, std::nullopt};
        }
        break;
    }
    }
    output.lifecycle = lifecycle_.snapshot();
    return output;
}


PoseEstimatorUpdateResult AutonomousPosePipeline::process_field_heading(
    const FieldHeadingMeasurement& measurement, MonotonicTime received_at) {
    if (!configuration_valid()) return {PoseEstimatorUpdateCode::InvalidConfiguration, 0.0};
    const auto update = estimator_.update_imu_heading(measurement, received_at);
    switch (update.code) {
    case PoseEstimatorUpdateCode::Applied:
        last_imu_source_ = {SourceState::Valid, std::nullopt};
        break;
    case PoseEstimatorUpdateCode::Stale:
        last_imu_source_ = {SourceState::Stale, std::nullopt};
        break;
    case PoseEstimatorUpdateCode::SourceMismatch:
    case PoseEstimatorUpdateCode::InnovationRejected:
        last_imu_source_ = {SourceState::Rejected, std::nullopt};
        break;
    case PoseEstimatorUpdateCode::InvalidConfiguration:
    case PoseEstimatorUpdateCode::InvalidMeasurement:
    case PoseEstimatorUpdateCode::OutsidePlayableArea:
        last_imu_source_ = {SourceState::Invalid, std::nullopt};
        break;
    case PoseEstimatorUpdateCode::NotInitialized:
    case PoseEstimatorUpdateCode::OutOfOrder:
    case PoseEstimatorUpdateCode::SingularInnovationCovariance:
        last_imu_source_ = {SourceState::Rejected, std::nullopt};
        break;
    }
    return update;
}

RobotPoseStatus AutonomousPosePipeline::status(MonotonicTime now) {
    RobotPoseStatus output;
    output.profile_id = config_.field_profile.profile_id;
    output.sequence = status_sequence_;
    output.localization_phase = lifecycle_.snapshot().phase;
    output.reason = lifecycle_.snapshot().reason;

    const auto estimate = estimator_.snapshot(now);
    if (estimate.current_xy_valid && estimate.pose &&
        lifecycle_.snapshot().phase == LocalizationPhase::Tracking) {
        output.state = PoseState::Valid;
        const bool imu_fresh = last_imu_source_.state == SourceState::Valid && estimate.imu_age_ms &&
            static_cast<double>(*estimate.imu_age_ms) <= config_.estimator.maximum_imu_age_s * 1000.0;
        output.mode = imu_fresh ? PoseMode::Fused : PoseMode::CameraCorrected;
        output.pose = estimate.pose;
        output.uncertainty.position_sigma_cm = estimate.position_sigma_cm;
        output.uncertainty.heading_sigma_deg = estimate.heading_sigma_deg;
        output.age_ms = estimate.camera_age_ms;
        output.camera_source = {SourceState::Valid, estimate.camera_age_ms};
        if (estimate.imu_age_ms &&
            static_cast<double>(*estimate.imu_age_ms) <= config_.estimator.maximum_imu_age_s * 1000.0) {
            output.imu_source = {last_imu_source_.state, estimate.imu_age_ms};
        } else {
            output.imu_source = {estimate.imu_age_ms ? SourceState::Stale : last_imu_source_.state,
                                 estimate.imu_age_ms};
        }

        output.g1 = {ObjectState::Configured, config_.field_profile.g1.center.x,
                     config_.field_profile.g1.center.y,
                     distance_between(*estimate.pose, config_.field_profile.g1.center), std::nullopt};
        output.g2 = {ObjectState::Configured, config_.field_profile.g2.center.x,
                     config_.field_profile.g2.center.y,
                     distance_between(*estimate.pose, config_.field_profile.g2.center), std::nullopt};
        output.g3 = {ObjectState::Unavailable, std::nullopt, std::nullopt,
                     std::nullopt, std::nullopt};
    } else {
        if (lifecycle_.snapshot().phase == LocalizationPhase::Tracking) {
            const bool camera_fresh = estimate.camera_age_ms &&
                static_cast<double>(*estimate.camera_age_ms) <= config_.estimator.maximum_camera_age_s * 1000.0;
            if (camera_fresh) {
                lifecycle_.apply(LocalizationEvent::PoseUncertaintyExceeded);
                output.camera_source = {last_camera_source_.state, estimate.camera_age_ms};
                output.reason = LocalizationReason::PoseUncertaintyExceeded;
            } else {
                estimator_.reset();
                consensus_.reset();
                last_imu_source_ = {SourceState::Missing, std::nullopt};
                lifecycle_.apply(LocalizationEvent::CameraStale);
                output.camera_source = {SourceState::Stale, estimate.camera_age_ms};
                output.reason = LocalizationReason::CameraStale;
            }
            output.localization_phase = LocalizationPhase::Unavailable;
        }
        output.state = PoseState::Unavailable;
        output.mode = std::nullopt;
        output.pose = std::nullopt;
        output.uncertainty.position_sigma_cm = std::nullopt;
        output.uncertainty.heading_sigma_deg = estimate.heading_sigma_deg;
        output.age_ms = estimate.camera_age_ms;
        if (output.camera_source.state == SourceState::Missing) {
            output.camera_source = {last_camera_source_.state, estimate.camera_age_ms};
        }
        const bool imu_fresh = last_imu_source_.state == SourceState::Valid && estimate.imu_age_ms &&
            static_cast<double>(*estimate.imu_age_ms) <= config_.estimator.maximum_imu_age_s * 1000.0;
        const bool imu_stale = estimate.imu_age_ms &&
            static_cast<double>(*estimate.imu_age_ms) > config_.estimator.maximum_imu_age_s * 1000.0;
        output.imu_source = {imu_fresh ? SourceState::Valid :
                             (imu_stale ? SourceState::Stale : last_imu_source_.state),
                             estimate.imu_age_ms};
        output.g1 = {ObjectState::Configured, config_.field_profile.g1.center.x,
                     config_.field_profile.g1.center.y, std::nullopt, std::nullopt};
        output.g2 = {ObjectState::Configured, config_.field_profile.g2.center.x,
                     config_.field_profile.g2.center.y, std::nullopt, std::nullopt};
        output.g3 = {ObjectState::Unavailable, std::nullopt, std::nullopt,
                     std::nullopt, std::nullopt};
    }
    return output;
}

} // namespace camera_cpp::robot_pose
