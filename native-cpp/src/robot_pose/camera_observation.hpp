#pragma once

#include "pose_types.hpp"
#include "field_geometry_profile.hpp"

#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

inline constexpr char kRobotBodyMetricFrameId[] = "robot_body_right_forward_cm_v1";

struct MetricPointObservation {
    std::string landmark_id;
    Point2Cm point;
    // Covariance in cm^2 in the declared measurement frame.
    double covariance_xx = 0.0;
    double covariance_xy = 0.0;
    double covariance_yy = 0.0;
};

struct CameraMetricObservation {
    SourceMetadata metadata;
    std::string profile_revision;
    std::string profile_content_sha256;
    std::string measurement_frame_id;
    std::vector<MetricPointObservation> landmarks;
};

struct ObservationValidationResult {
    bool valid = false;
    std::vector<std::string> errors;
};

[[nodiscard]] ObservationValidationResult validate_camera_metric_observation(
    const CameraMetricObservation& observation,
    const FieldGeometryProfile& profile);

} // namespace camera_cpp::robot_pose
