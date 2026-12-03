#include "robot_footprint.hpp"

#include <algorithm>
#include <cmath>

namespace camera_cpp::robot_pose {
namespace {

double cross(const Point2Cm& a, const Point2Cm& b, const Point2Cm& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool on_segment(const Point2Cm& a, const Point2Cm& b, const Point2Cm& p) {
    constexpr double eps = 1e-9;
    return std::abs(cross(a, b, p)) <= eps &&
           p.x >= std::min(a.x, b.x) - eps && p.x <= std::max(a.x, b.x) + eps &&
           p.y >= std::min(a.y, b.y) - eps && p.y <= std::max(a.y, b.y) + eps;
}

bool segments_intersect(const Point2Cm& a, const Point2Cm& b,
                        const Point2Cm& c, const Point2Cm& d) {
    const double ab_c = cross(a, b, c);
    const double ab_d = cross(a, b, d);
    const double cd_a = cross(c, d, a);
    const double cd_b = cross(c, d, b);
    if (((ab_c > 0.0 && ab_d < 0.0) || (ab_c < 0.0 && ab_d > 0.0)) &&
        ((cd_a > 0.0 && cd_b < 0.0) || (cd_a < 0.0 && cd_b > 0.0))) return true;
    return on_segment(a, b, c) || on_segment(a, b, d) ||
           on_segment(c, d, a) || on_segment(c, d, b);
}

double twice_area(const std::vector<Point2Cm>& polygon) {
    double sum = 0.0;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        sum += a.x * b.y - b.x * a.y;
    }
    return sum;
}

bool simple_polygon(const std::vector<Point2Cm>& polygon) {
    if (polygon.size() < 3 || polygon.size() > 128 ||
        !std::isfinite(twice_area(polygon)) || std::abs(twice_area(polygon)) <= 1e-9) return false;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const auto next_i = (i + 1) % polygon.size();
        if (!finite(polygon[i]) ||
            (polygon[i].x == polygon[next_i].x && polygon[i].y == polygon[next_i].y)) return false;
        for (std::size_t j = i + 1; j < polygon.size(); ++j) {
            const auto next_j = (j + 1) % polygon.size();
            if (i == j || next_i == j || next_j == i) continue;
            if (segments_intersect(polygon[i], polygon[next_i], polygon[j], polygon[next_j])) return false;
        }
    }
    return true;
}

} // namespace

RobotFootprintValidationResult validate_robot_footprint(const RobotFootprintProfile& footprint) {
    RobotFootprintValidationResult result;
    if (footprint.footprint_id.empty()) result.errors.emplace_back("footprint_id is required");
    if (footprint.revision.empty()) result.errors.emplace_back("footprint revision is required");
    if (footprint.robot_frame_id != kRobotBodyMetricFrameId)
        result.errors.emplace_back("robot_frame_id must be robot_body_right_forward_cm_v1");
    if (!simple_polygon(footprint.body_polygon))
        result.errors.emplace_back("body_polygon must be finite, simple, non-degenerate and contain 3..128 vertices");
    result.valid = result.errors.empty();
    return result;
}

} // namespace camera_cpp::robot_pose
