#include "boundary_clearance.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace camera_cpp::robot_pose {
namespace {

constexpr double kEpsilon = 1e-9;

struct Segment {
    Point2Cm a;
    Point2Cm b;
};

std::vector<Segment> edges(const std::vector<Point2Cm>& polygon) {
    std::vector<Segment> result;
    result.reserve(polygon.size());
    for (std::size_t i = 0; i < polygon.size(); ++i)
        result.push_back({polygon[i], polygon[(i + 1) % polygon.size()]});
    return result;
}

double cross(const Point2Cm& a, const Point2Cm& b, const Point2Cm& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool on_segment(const Point2Cm& a, const Point2Cm& b, const Point2Cm& p) {
    return std::abs(cross(a, b, p)) <= kEpsilon &&
           p.x >= std::min(a.x, b.x) - kEpsilon && p.x <= std::max(a.x, b.x) + kEpsilon &&
           p.y >= std::min(a.y, b.y) - kEpsilon && p.y <= std::max(a.y, b.y) + kEpsilon;
}

bool segments_intersect(const Segment& first, const Segment& second) {
    const double a = cross(first.a, first.b, second.a);
    const double b = cross(first.a, first.b, second.b);
    const double c = cross(second.a, second.b, first.a);
    const double d = cross(second.a, second.b, first.b);
    if (((a > kEpsilon && b < -kEpsilon) || (a < -kEpsilon && b > kEpsilon)) &&
        ((c > kEpsilon && d < -kEpsilon) || (c < -kEpsilon && d > kEpsilon))) return true;
    return on_segment(first.a, first.b, second.a) || on_segment(first.a, first.b, second.b) ||
           on_segment(second.a, second.b, first.a) || on_segment(second.a, second.b, first.b);
}

double point_segment_distance(const Point2Cm& point, const Segment& segment) {
    const double dx = segment.b.x - segment.a.x;
    const double dy = segment.b.y - segment.a.y;
    const double length_squared = dx * dx + dy * dy;
    if (length_squared <= kEpsilon) return std::hypot(point.x - segment.a.x, point.y - segment.a.y);
    const double t = std::clamp(((point.x - segment.a.x) * dx + (point.y - segment.a.y) * dy) /
                                    length_squared,
                                0.0, 1.0);
    return std::hypot(point.x - (segment.a.x + t * dx),
                      point.y - (segment.a.y + t * dy));
}

double segment_distance(const Segment& first, const Segment& second) {
    if (segments_intersect(first, second)) return 0.0;
    return std::min({point_segment_distance(first.a, second),
                     point_segment_distance(first.b, second),
                     point_segment_distance(second.a, first),
                     point_segment_distance(second.b, first)});
}

bool point_in_or_on_polygon(const std::vector<Point2Cm>& polygon, const Point2Cm& point) {
    bool inside = false;
    for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
        const auto& a = polygon[j];
        const auto& b = polygon[i];
        if (on_segment(a, b, point)) return true;
        if ((a.y > point.y) != (b.y > point.y)) {
            const double x = a.x + (point.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (point.x < x) inside = !inside;
        }
    }
    return inside;
}

double point_boundary_distance(const std::vector<Segment>& boundary, const Point2Cm& point) {
    double distance = std::numeric_limits<double>::infinity();
    for (const auto& edge : boundary) distance = std::min(distance, point_segment_distance(point, edge));
    return distance;
}

Point2Cm to_field(const Point2Cm& body_point, const Pose2CmDeg& pose) {
    const double heading_rad = pose.heading_deg * (std::acos(-1.0) / 180.0);
    const double c = std::cos(heading_rad);
    const double s = std::sin(heading_rad);
    // The localizer's body frame is +X=robot right, +Y=robot forward.
    // Field heading is clockwise from +Y: forward=(sin(h), cos(h)).
    return {pose.x_cm + body_point.x * c + body_point.y * s,
            pose.y_cm - body_point.x * s + body_point.y * c};
}

bool all_vertices_inside(const std::vector<Point2Cm>& polygon, const std::vector<Point2Cm>& field) {
    return std::all_of(polygon.begin(), polygon.end(), [&field](const auto& point) {
        return point_in_or_on_polygon(field, point);
    });
}

bool any_polygon_edges_intersect(const std::vector<Segment>& a, const std::vector<Segment>& b) {
    for (const auto& first : a)
        for (const auto& second : b)
            if (segments_intersect(first, second)) return true;
    return false;
}

double minimum_polygon_distance(const std::vector<Segment>& a, const std::vector<Segment>& b) {
    double minimum = std::numeric_limits<double>::infinity();
    for (const auto& first : a)
        for (const auto& second : b)
            minimum = std::min(minimum, segment_distance(first, second));
    return minimum;
}

} // namespace

BoundaryClearanceResult calculate_boundary_clearance(
    const FieldGeometryProfile& field,
    const RobotFootprintProfile& footprint,
    const Pose2CmDeg& pose,
    const BoundaryClearanceOptions& options) {
    BoundaryClearanceResult result;
    const auto field_validation = validate_field_geometry_profile(field);
    if (!field_validation.valid) {
        result.status = BoundaryClearanceStatus::InvalidFieldProfile;
        result.errors = field_validation.errors;
        return result;
    }
    const auto footprint_validation = validate_robot_footprint(footprint);
    if (!footprint_validation.valid) {
        result.status = BoundaryClearanceStatus::InvalidFootprint;
        result.errors = footprint_validation.errors;
        return result;
    }
    if (!finite(pose) || !normalize_heading_deg(pose.heading_deg)) {
        result.status = BoundaryClearanceStatus::InvalidPose;
        result.errors.emplace_back("pose must be finite and heading normalizable");
        return result;
    }
    if (!std::isfinite(options.position_sigma_multiplier) || options.position_sigma_multiplier < 0.0 ||
        !std::isfinite(options.heading_sigma_multiplier) || options.heading_sigma_multiplier < 0.0 ||
        !std::isfinite(options.additional_safety_margin_cm) || options.additional_safety_margin_cm < 0.0 ||
        (options.position_sigma_cm && (!std::isfinite(*options.position_sigma_cm) || *options.position_sigma_cm < 0.0)) ||
        (options.heading_sigma_deg && (!std::isfinite(*options.heading_sigma_deg) || *options.heading_sigma_deg < 0.0))) {
        result.status = BoundaryClearanceStatus::InvalidOptions;
        result.errors.emplace_back("uncertainty multipliers, sigmas and safety margin must be finite and non-negative");
        return result;
    }

    const auto field_edges = edges(field.playable_polygon);
    const auto center_location = locate_point_in_playable_polygon(field, {pose.x_cm, pose.y_cm});
    if (center_location == PlayablePointLocation::Invalid) {
        result.status = BoundaryClearanceStatus::InvalidFieldProfile;
        result.errors.emplace_back("could not classify robot reference point against playable polygon");
        return result;
    }
    result.reference_point_location = center_location;
    const double center_distance = point_boundary_distance(field_edges, {pose.x_cm, pose.y_cm});
    result.center_to_boundary_cm = center_location == PlayablePointLocation::Boundary ? 0.0 :
        (center_location == PlayablePointLocation::Inside ? center_distance : -center_distance);

    std::vector<Point2Cm> footprint_field;
    footprint_field.reserve(footprint.body_polygon.size());
    double maximum_radius_cm = 0.0;
    for (const auto& point : footprint.body_polygon) {
        footprint_field.push_back(to_field(point, pose));
        maximum_radius_cm = std::max(maximum_radius_cm, std::hypot(point.x, point.y));
    }
    const auto footprint_edges = edges(footprint_field);
    const auto field_polygon_edges_intersect = any_polygon_edges_intersect(footprint_edges, field_edges);
    const auto vertices_inside = all_vertices_inside(footprint_field, field.playable_polygon);
    bool field_vertex_inside_footprint = false;
    for (const auto& field_point : field.playable_polygon) {
        if (point_in_or_on_polygon(footprint_field, field_point)) {
            field_vertex_inside_footprint = true;
            break;
        }
    }
    const double polygon_distance = minimum_polygon_distance(footprint_edges, field_edges);
    const bool intersects_or_touches = field_polygon_edges_intersect || field_vertex_inside_footprint;
    result.footprint_fully_inside = vertices_inside && !field_polygon_edges_intersect;
    if (result.footprint_fully_inside) {
        result.body_edge_clearance_cm = polygon_distance;
    } else if (intersects_or_touches) {
        result.body_edge_clearance_cm = 0.0;
    } else {
        result.body_edge_clearance_cm = -polygon_distance;
    }

    if (options.position_sigma_cm && options.heading_sigma_deg) {
        const double heading_sigma_rad = std::min(
            *options.heading_sigma_deg * options.heading_sigma_multiplier,
            180.0) * (std::acos(-1.0) / 180.0);
        const double heading_displacement_cm = 2.0 * maximum_radius_cm * std::sin(heading_sigma_rad / 2.0);
        const double position_margin_cm = *options.position_sigma_cm * options.position_sigma_multiplier;
        const double uncertainty_margin = position_margin_cm + heading_displacement_cm +
                                          options.additional_safety_margin_cm;
        if (std::isfinite(uncertainty_margin)) {
            result.uncertainty_margin_cm = uncertainty_margin;
            result.conservative_clearance_cm = *result.body_edge_clearance_cm - uncertainty_margin;
            result.conservative_clearance_available = true;
        }
    }
    result.status = BoundaryClearanceStatus::Valid;
    return result;
}

} // namespace camera_cpp::robot_pose
