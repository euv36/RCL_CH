#include "field_geometry_profile.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string_view>

namespace camera_cpp::robot_pose {
namespace {

bool non_empty(std::string_view value) { return !value.empty(); }

bool finite_positive(double value) { return std::isfinite(value) && value > 0.0; }

bool valid_sha256(std::string_view value) {
    if (value.size() != 64) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
               (ch >= 'A' && ch <= 'F');
    });
}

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

double polygon_twice_area(const std::vector<Point2Cm>& polygon) {
    double area = 0.0;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        area += a.x * b.y - b.x * a.y;
    }
    return area;
}

bool simple_polygon(const std::vector<Point2Cm>& polygon) {
    const std::size_t n = polygon.size();
    if (n < 3 || std::abs(polygon_twice_area(polygon)) <= 1e-9) return false;
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t i_next = (i + 1) % n;
        if (!finite(polygon[i]) ||
            (polygon[i].x == polygon[i_next].x && polygon[i].y == polygon[i_next].y)) return false;
        for (std::size_t j = i + 1; j < n; ++j) {
            const std::size_t j_next = (j + 1) % n;
            if (i == j || i_next == j || j_next == i) continue;
            if (segments_intersect(polygon[i], polygon[i_next], polygon[j], polygon[j_next]))
                return false;
        }
    }
    return true;
}

void add_error(ProfileValidationResult& result, std::string message) {
    result.errors.push_back(std::move(message));
}

} // namespace


PlayablePointLocation locate_point_in_playable_polygon(
    const FieldGeometryProfile& profile, const Point2Cm& point) noexcept {
    const auto& polygon = profile.playable_polygon;
    if (!finite(point) || polygon.size() < 3) return PlayablePointLocation::Invalid;
    constexpr double eps = 1e-9;
    bool inside = false;
    for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
        const auto& a = polygon[j];
        const auto& b = polygon[i];
        if (!finite(a) || !finite(b)) return PlayablePointLocation::Invalid;
        if (on_segment(a, b, point)) return PlayablePointLocation::Boundary;
        const bool crosses = ((a.y > point.y) != (b.y > point.y));
        if (crosses) {
            const double x_intersection = a.x + (point.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (point.x < x_intersection - eps) inside = !inside;
        }
    }
    return inside ? PlayablePointLocation::Inside : PlayablePointLocation::Outside;
}

ProfileValidationResult validate_field_geometry_profile(const FieldGeometryProfile& p) {
    ProfileValidationResult result;
    if (p.schema_version != 1) add_error(result, "unsupported schema_version");
    if (!non_empty(p.profile_id)) add_error(result, "profile_id is required");
    if (!non_empty(p.revision)) add_error(result, "revision is required");
    if (!valid_sha256(p.content_sha256)) add_error(result, "content_sha256 must be 64 hexadecimal characters");
    if (!non_empty(p.coordinate_frame_id)) add_error(result, "coordinate_frame_id is required");
    if (!non_empty(p.positive_y_physical_side)) add_error(result, "positive_y_physical_side must be explicitly mapped");
    if (!non_empty(p.g1_physical_identity)) add_error(result, "G1 physical identity is required");
    if (!non_empty(p.g2_physical_identity)) add_error(result, "G2 physical identity is required");
    if (p.g1_physical_identity == p.g2_physical_identity)
        add_error(result, "G1 and G2 physical identities must differ");
    if (!finite_positive(p.playing_length_x_cm)) add_error(result, "playing_length_x_cm must be finite and positive");
    if (!finite_positive(p.playing_width_y_cm)) add_error(result, "playing_width_y_cm must be finite and positive");
    if (p.boundary_line_convention == BoundaryLineConvention::Unspecified)
        add_error(result, "boundary_line_convention must be explicit");
    if (!simple_polygon(p.playable_polygon)) add_error(result, "playable_polygon must be finite, non-degenerate and simple");

    const auto validate_goal = [&result](const GoalGeometry& goal, std::string_view expected) {
        if (goal.id != expected) add_error(result, std::string(expected) + " goal id mismatch");
        if (!finite(goal.center)) add_error(result, std::string(expected) + " center must be finite");
        if (!finite_positive(goal.opening_width_cm)) add_error(result, std::string(expected) + " opening_width_cm must be positive");
        if (!finite_positive(goal.depth_cm)) add_error(result, std::string(expected) + " depth_cm must be positive");
        if (!finite_positive(goal.height_cm)) add_error(result, std::string(expected) + " height_cm must be positive");
    };
    validate_goal(p.g1, "G1");
    validate_goal(p.g2, "G2");
    if (!std::isfinite(p.center_circle_radius_cm) || p.center_circle_radius_cm < 0.0)
        add_error(result, "center_circle_radius_cm must be finite and non-negative");
    if (!std::isfinite(p.line_width_cm) || p.line_width_cm < 0.0)
        add_error(result, "line_width_cm must be finite and non-negative");

    std::set<std::string> landmark_ids;
    for (const auto& landmark : p.landmarks) {
        if (!non_empty(landmark.id)) add_error(result, "landmark id is required");
        else if (!landmark_ids.insert(landmark.id).second)
            add_error(result, "landmark ids must be unique");
        if (!finite(landmark.position)) add_error(result, "landmark coordinates must be finite");
    }
    result.valid = result.errors.empty();
    return result;
}

} // namespace camera_cpp::robot_pose
