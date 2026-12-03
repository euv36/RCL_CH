#include "field_map_view.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace camera_cpp::laptop {
namespace {
using robot_pose::Point2Cm;

cv::Point screen_point(const FieldMapLayout& layout, const Point2Cm& point) {
    const auto p = field_map_world_to_screen(layout, point);
    return {static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y))};
}

void text(cv::Mat& image, const std::string& value, cv::Point point,
          double scale = 0.55, cv::Scalar color = {220, 230, 220}, int thickness = 1) {
    cv::putText(image, value, point, cv::FONT_HERSHEY_SIMPLEX, scale, color,
                thickness, cv::LINE_AA);
}

const char* reason_label(robot_pose::LocalizationReason reason) {
    using robot_pose::LocalizationReason;
    switch (reason) {
    case LocalizationReason::ColdBoot: return "cold_boot";
    case LocalizationReason::AwaitingObservations: return "awaiting_observations";
    case LocalizationReason::OutOfBounds: return "out_of_bounds";
    case LocalizationReason::FieldContextLost: return "field_context_lost";
    case LocalizationReason::AmbiguousFieldSolution: return "ambiguous_field_solution";
    case LocalizationReason::InsufficientLandmarks: return "insufficient_landmarks";
    case LocalizationReason::ProfileMismatch: return "profile_mismatch";
    case LocalizationReason::CalibrationMismatch: return "calibration_mismatch";
    case LocalizationReason::CameraStale: return "camera_stale";
    case LocalizationReason::PoseUncertaintyExceeded: return "pose_uncertainty_exceeded";
    case LocalizationReason::InnovationRejected: return "innovation_rejected";
    case LocalizationReason::SourceUnavailable: return "source_unavailable";
    }
    return "unknown";
}

std::string age_label(const std::optional<std::uint64_t>& age) {
    return age ? std::to_string(*age) + "ms" : "N/A";
}

std::string distance_label(const FieldMapObjectView& object) {
    if (!object.distance_cm) return "N/A";
    return std::to_string(*object.distance_cm) + "cm";
}

const char* source_label(robot_pose::SourceState state) {
    switch (state) {
    case robot_pose::SourceState::Missing: return "MISSING";
    case robot_pose::SourceState::Valid: return "VALID";
    case robot_pose::SourceState::Stale: return "STALE";
    case robot_pose::SourceState::Invalid: return "INVALID";
    case robot_pose::SourceState::Rejected: return "REJECTED";
    }
    return "UNKNOWN";
}

void draw_goal(cv::Mat& canvas, const FieldMapLayout& layout,
               const robot_pose::GoalGeometry& goal, bool negative_x) {
    const double half = goal.opening_width_cm / 2.0;
    const double inner_x = goal.center.x;
    const double outer_x = inner_x + (negative_x ? -goal.depth_cm : goal.depth_cm);
    const cv::Point a = screen_point(layout, {inner_x, -half});
    const cv::Point b = screen_point(layout, {inner_x, half});
    const cv::Point c = screen_point(layout, {outer_x, half});
    const cv::Point d = screen_point(layout, {outer_x, -half});
    cv::line(canvas, a, b, cv::Scalar(180, 190, 180), 2, cv::LINE_AA);
    cv::line(canvas, b, c, cv::Scalar(180, 190, 180), 2, cv::LINE_AA);
    cv::line(canvas, c, d, cv::Scalar(180, 190, 180), 2, cv::LINE_AA);
    text(canvas, goal.id, screen_point(layout, {goal.center.x, half + 4.0}), 0.48,
         goal.id == "G1" ? cv::Scalar(80, 190, 255) : cv::Scalar(255, 170, 80));
}

} // namespace

void render_field_map(cv::Mat& canvas,
                     const robot_pose::FieldGeometryProfile& profile,
                     const FieldMapModel& model,
                     const FieldMapLayout& layout,
                     bool preview_only) {
    if (canvas.empty() || canvas.type() != CV_8UC3) return;
    canvas.setTo(cv::Scalar(18, 26, 22));
    const cv::Scalar field_fill(35, 75, 48);
    const cv::Scalar line_color(190, 205, 190);

    std::vector<cv::Point> polygon;
    polygon.reserve(profile.playable_polygon.size());
    for (const auto& p : profile.playable_polygon) polygon.push_back(screen_point(layout, p));
    if (polygon.size() >= 3) {
        const std::vector<std::vector<cv::Point>> polygons{polygon};
        cv::fillPoly(canvas, polygons, field_fill, cv::LINE_AA);
        cv::polylines(canvas, polygons, true, line_color, 2, cv::LINE_AA);
    }

    // Field center line and circle use only the selected metric profile.
    if (profile.playable_polygon.size() >= 4) {
        const auto minmax_x = std::minmax_element(profile.playable_polygon.begin(),
            profile.playable_polygon.end(), [](const auto& a, const auto& b) { return a.x < b.x; });
        const auto minmax_y = std::minmax_element(profile.playable_polygon.begin(),
            profile.playable_polygon.end(), [](const auto& a, const auto& b) { return a.y < b.y; });
        cv::line(canvas, screen_point(layout, {0.0, minmax_y.first->y}),
                 screen_point(layout, {0.0, minmax_y.second->y}), line_color, 1, cv::LINE_AA);
        if (profile.center_circle_radius_cm > 0.0) {
            const auto center = screen_point(layout, {0.0, 0.0});
            const int radius = static_cast<int>(std::lround(profile.center_circle_radius_cm *
                                                            layout.pixels_per_cm * layout.zoom));
            cv::circle(canvas, center, std::max(1, radius), line_color, 1, cv::LINE_AA);
        }
        (void)minmax_x;
    }
    draw_goal(canvas, layout, profile.g1, true);
    draw_goal(canvas, layout, profile.g2, false);

    // Landmark labels are profile-defined and do not imply observed localization.
    for (const auto& landmark : profile.landmarks) {
        const auto point = screen_point(layout, landmark.position);
        cv::circle(canvas, point, 3, cv::Scalar(210, 210, 210), cv::FILLED, cv::LINE_AA);
        text(canvas, landmark.id, {point.x + 5, point.y - 5}, 0.35, cv::Scalar(210, 210, 210));
    }

    if (model.robot_pose) {
        const auto& pose = *model.robot_pose;
        const auto center = screen_point(layout, {pose.x_cm, pose.y_cm});
        cv::circle(canvas, center, 8, cv::Scalar(255, 230, 60), cv::FILLED, cv::LINE_AA);
        const double radians = pose.heading_deg * CV_PI / 180.0;
        const double scale = 30.0 * layout.pixels_per_cm * layout.zoom;
        const cv::Point tip(center.x + static_cast<int>(std::lround(std::sin(radians) * scale)),
                           center.y - static_cast<int>(std::lround(std::cos(radians) * scale)));
        cv::arrowedLine(canvas, center, tip, cv::Scalar(255, 230, 60), 2, cv::LINE_AA, 0, 0.25);
        text(canvas, "ROBOT", {center.x + 12, center.y + 16}, 0.38, cv::Scalar(255, 230, 60));
    }

    const auto& ball = model.objects[2];
    if (ball.position) {
        const auto point = screen_point(layout, *ball.position);
        cv::circle(canvas, point, 6, cv::Scalar(40, 170, 255), cv::FILLED, cv::LINE_AA);
        text(canvas, "G3", {point.x + 8, point.y - 7}, 0.4, cv::Scalar(40, 170, 255));
    }

    text(canvas, "FIELD MAP  X: G1 -> G2", {18, 28}, 0.62, cv::Scalar(235, 235, 235), 2);
    text(canvas, model.state_label, {18, 54}, 0.55,
         model.state == FieldMapDisplayState::Tracking ? cv::Scalar(90, 220, 100)
                                                      : cv::Scalar(90, 190, 255), 1);
    if (model.localization_reason) {
        text(canvas, std::string("REASON: ") + reason_label(*model.localization_reason),
             {18, 78}, 0.43, cv::Scalar(180, 190, 180));
    }
    const std::string profile_line = "PROFILE " + model.profile_id + " REV " +
        model.profile_revision + (model.profile_matches_pose ? " [PI MATCH]" : " [PI NOT CONFIRMED]");
    text(canvas, profile_line, {18, 102}, 0.38,
         model.profile_matches_pose ? cv::Scalar(90, 220, 100) : cv::Scalar(80, 190, 255));
    text(canvas, std::string("CAMERA ") + source_label(model.camera_source_state) +
         " age=" + age_label(model.camera_source_age_ms) + "   IMU " +
         source_label(model.imu_source_state) + " age=" + age_label(model.imu_source_age_ms),
         {canvas.cols - 420, canvas.rows - 70}, 0.36, cv::Scalar(190, 200, 190));
    text(canvas, "G1 DIST " + distance_label(model.objects[0]) + "   G2 DIST " +
         distance_label(model.objects[1]) + "   G3 DIST " + distance_label(model.objects[2]),
         {18, canvas.rows - 90}, 0.42, cv::Scalar(210, 210, 210));
    if (model.uncertainty.position_sigma_cm || model.uncertainty.heading_sigma_deg) {
        const std::string pos_sigma = model.uncertainty.position_sigma_cm
            ? std::to_string(*model.uncertainty.position_sigma_cm) + "cm" : "N/A";
        const std::string heading_sigma = model.uncertainty.heading_sigma_deg
            ? std::to_string(*model.uncertainty.heading_sigma_deg) + "deg" : "N/A";
        text(canvas, "UNCERTAINTY XY=" + pos_sigma + " HEADING=" + heading_sigma,
             {18, canvas.rows - 110}, 0.42, cv::Scalar(210, 210, 210));
    }
    if (preview_only) {
        text(canvas, "PREVIEW: +Y PHYSICAL SIDE / LINE CONVENTION NOT CONFIRMED",
             {18, canvas.rows - 20}, 0.44, cv::Scalar(80, 190, 255));
    } else {
        if (model.center_to_boundary_cm) {
            text(canvas, "CENTER TO EDGE " + std::to_string(*model.center_to_boundary_cm) + " cm",
                 {18, canvas.rows - 48}, 0.45, cv::Scalar(220, 220, 220));
        }
        if (model.safety_unknown) {
            text(canvas, "SAFETY UNKNOWN", {18, canvas.rows - 20}, 0.5,
                 cv::Scalar(80, 190, 255), 2);
        } else if (model.conservative_clearance_cm) {
            text(canvas, "CONSERVATIVE BODY CLEARANCE " +
                 std::to_string(*model.conservative_clearance_cm) + " cm",
                 {18, canvas.rows - 20}, 0.45, cv::Scalar(220, 220, 220));
        }
    }
    text(canvas, "FIT: F   ZOOM: +/-   PAN: ARROWS", {canvas.cols - 310, 28},
         0.42, cv::Scalar(180, 190, 180));
}

} // namespace camera_cpp::laptop
