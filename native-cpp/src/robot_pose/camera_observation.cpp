#include "camera_observation.hpp"

#include "field_geometry_profile.hpp"

#include <cmath>
#include <set>
#include <utility>

namespace camera_cpp::robot_pose {
namespace {
void add_error(ObservationValidationResult& result, std::string message) {
    result.errors.push_back(std::move(message));
}
}

ObservationValidationResult validate_camera_metric_observation(
    const CameraMetricObservation& observation,
    const FieldGeometryProfile& profile) {
    ObservationValidationResult result;
    const auto profile_check = validate_field_geometry_profile(profile);
    if (!profile_check.valid) add_error(result, "field profile is invalid");
    if (!observation.metadata.valid) add_error(result, "camera observation is not marked valid");
    if (observation.metadata.source_id.empty()) add_error(result, "source_id is required");
    if (observation.metadata.profile_id != profile.profile_id)
        add_error(result, "profile_id mismatch");
    if (observation.profile_revision != profile.revision)
        add_error(result, "profile revision mismatch");
    if (observation.profile_content_sha256 != profile.content_sha256)
        add_error(result, "profile content hash mismatch");
    if (observation.metadata.calibration_id.empty()) add_error(result, "calibration_id is required");
    if (observation.metadata.frame_id.empty()) add_error(result, "frame_id is required");
    if (observation.measurement_frame_id != kRobotBodyMetricFrameId)
        add_error(result, "measurement_frame_id must be robot_body_right_forward_cm_v1");
    if (observation.metadata.sequence == 0) add_error(result, "sequence must be non-zero");
    if (observation.metadata.captured_at.nanoseconds_since_boot == 0)
        add_error(result, "monotonic timestamp must be non-zero");
    if (observation.landmarks.empty()) add_error(result, "at least one metric landmark is required");

    std::set<std::string> known_ids{"G1", "G2"};
    for (const auto& landmark : profile.landmarks) known_ids.insert(landmark.id);
    std::set<std::string> ids;
    for (const auto& landmark : observation.landmarks) {
        if (landmark.landmark_id.empty()) add_error(result, "landmark_id is required");
        else {
            if (!ids.insert(landmark.landmark_id).second)
                add_error(result, "landmark ids must be unique within a frame");
            if (!known_ids.contains(landmark.landmark_id))
                add_error(result, "landmark_id is not present in the field profile");
        }
        if (!finite(landmark.point)) add_error(result, "landmark point must be finite");
        const double determinant = landmark.covariance_xx * landmark.covariance_yy -
                                   landmark.covariance_xy * landmark.covariance_xy;
        if (!std::isfinite(landmark.covariance_xx) ||
            !std::isfinite(landmark.covariance_xy) ||
            !std::isfinite(landmark.covariance_yy) ||
            !std::isfinite(determinant) || landmark.covariance_xx <= 0.0 ||
            landmark.covariance_yy <= 0.0 || determinant <= 0.0) {
            add_error(result, "landmark covariance must be finite positive definite");
        }
    }
    result.valid = result.errors.empty();
    return result;
}

} // namespace camera_cpp::robot_pose
