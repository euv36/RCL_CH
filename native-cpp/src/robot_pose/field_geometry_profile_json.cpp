#include "field_geometry_profile_json.hpp"

#include "sha256.hpp"

#include <cmath>
#include <string_view>

namespace camera_cpp::robot_pose {
namespace {

using Json = nlohmann::json;

void add_error(FieldGeometryProfileParseResult& result, std::string message) {
    result.errors.push_back(std::move(message));
}

bool required_object(const Json& parent, std::string_view key, const Json*& output,
                     FieldGeometryProfileParseResult& result) {
    const auto it = parent.find(std::string(key));
    if (it == parent.end() || !it->is_object()) {
        add_error(result, std::string(key) + " must be an object");
        return false;
    }
    output = &*it;
    return true;
}

bool required_array(const Json& parent, std::string_view key, const Json*& output,
                    FieldGeometryProfileParseResult& result) {
    const auto it = parent.find(std::string(key));
    if (it == parent.end() || !it->is_array()) {
        add_error(result, std::string(key) + " must be an array");
        return false;
    }
    output = &*it;
    return true;
}

bool required_string(const Json& parent, std::string_view key, std::string& output,
                     FieldGeometryProfileParseResult& result) {
    const auto it = parent.find(std::string(key));
    if (it == parent.end() || !it->is_string()) {
        add_error(result, std::string(key) + " must be a string");
        return false;
    }
    output = it->get<std::string>();
    return true;
}

bool required_number(const Json& parent, std::string_view key, double& output,
                     FieldGeometryProfileParseResult& result) {
    const auto it = parent.find(std::string(key));
    if (it == parent.end() || !it->is_number()) {
        add_error(result, std::string(key) + " must be a number");
        return false;
    }
    output = it->get<double>();
    if (!std::isfinite(output)) {
        add_error(result, std::string(key) + " must be finite");
        return false;
    }
    return true;
}

bool required_integer(const Json& parent, std::string_view key, int& output,
                      FieldGeometryProfileParseResult& result) {
    const auto it = parent.find(std::string(key));
    if (it == parent.end() || !it->is_number_integer()) {
        add_error(result, std::string(key) + " must be an integer");
        return false;
    }
    if (it->is_number_unsigned()) {
        const auto value = it->get<std::uint64_t>();
        if (value > 1'000'000ULL) {
            add_error(result, std::string(key) + " is outside the supported integer range");
            return false;
        }
        output = static_cast<int>(value);
        return true;
    }
    const auto value = it->get<std::int64_t>();
    if (value < 0 || value > 1'000'000) {
        add_error(result, std::string(key) + " is outside the supported integer range");
        return false;
    }
    output = static_cast<int>(value);
    return true;
}

bool parse_point(const Json& value, Point2Cm& point, std::string_view path,
                 FieldGeometryProfileParseResult& result) {
    if (!value.is_object()) {
        add_error(result, std::string(path) + " must be an object");
        return false;
    }
    bool ok = true;
    ok = required_number(value, "x_cm", point.x, result) && ok;
    ok = required_number(value, "y_cm", point.y, result) && ok;
    return ok;
}

bool parse_goal(const Json& value, GoalGeometry& goal, std::string_view path,
                FieldGeometryProfileParseResult& result) {
    if (!value.is_object()) {
        add_error(result, std::string(path) + " must be an object");
        return false;
    }
    bool ok = true;
    ok = required_string(value, "id", goal.id, result) && ok;
    const Json* center = nullptr;
    if (required_object(value, "center", center, result))
        ok = parse_point(*center, goal.center, std::string(path) + ".center", result) && ok;
    ok = required_number(value, "opening_width_cm", goal.opening_width_cm, result) && ok;
    ok = required_number(value, "depth_cm", goal.depth_cm, result) && ok;
    ok = required_number(value, "height_cm", goal.height_cm, result) && ok;
    return ok;
}

std::string_view boundary_token(BoundaryLineConvention convention) {
    switch (convention) {
    case BoundaryLineConvention::InnerEdge: return "inner_edge";
    case BoundaryLineConvention::Centerline: return "centerline";
    case BoundaryLineConvention::OuterEdge: return "outer_edge";
    case BoundaryLineConvention::Unspecified: return "unspecified";
    }
    return "unspecified";
}

std::optional<BoundaryLineConvention> parse_boundary_token(std::string_view token) {
    if (token == "inner_edge") return BoundaryLineConvention::InnerEdge;
    if (token == "centerline") return BoundaryLineConvention::Centerline;
    if (token == "outer_edge") return BoundaryLineConvention::OuterEdge;
    if (token == "unspecified") return BoundaryLineConvention::Unspecified;
    return std::nullopt;
}

} // namespace

FieldGeometryProfileParseResult parse_field_geometry_profile_json(const Json& document) {
    FieldGeometryProfileParseResult result;
    if (!document.is_object()) {
        add_error(result, "profile document root must be an object");
        return result;
    }

    FieldGeometryProfile profile;
    required_integer(document, "schema_version", profile.schema_version, result);
    required_string(document, "profile_id", profile.profile_id, result);
    required_string(document, "revision", profile.revision, result);
    required_string(document, "content_sha256", profile.content_sha256, result);
    required_string(document, "coordinate_frame_id", profile.coordinate_frame_id, result);
    required_string(document, "positive_y_physical_side", profile.positive_y_physical_side, result);
    required_string(document, "g1_physical_identity", profile.g1_physical_identity, result);
    required_string(document, "g2_physical_identity", profile.g2_physical_identity, result);
    required_number(document, "playing_length_x_cm", profile.playing_length_x_cm, result);
    required_number(document, "playing_width_y_cm", profile.playing_width_y_cm, result);
    required_number(document, "center_circle_radius_cm", profile.center_circle_radius_cm, result);
    required_number(document, "line_width_cm", profile.line_width_cm, result);

    std::string boundary;
    if (required_string(document, "boundary_line_convention", boundary, result)) {
        const auto parsed = parse_boundary_token(boundary);
        if (!parsed) add_error(result, "boundary_line_convention is unsupported");
        else profile.boundary_line_convention = *parsed;
    }

    const Json* polygon = nullptr;
    if (required_array(document, "playable_polygon", polygon, result)) {
        if (polygon->size() > 128) {
            add_error(result, "playable_polygon exceeds the 128 vertex limit");
        }
        profile.playable_polygon.reserve(std::min<std::size_t>(polygon->size(), 128));
        for (std::size_t i = 0; i < std::min<std::size_t>(polygon->size(), 128); ++i) {
            Point2Cm point;
            if (parse_point((*polygon)[i], point, "playable_polygon[" + std::to_string(i) + "]", result))
                profile.playable_polygon.push_back(point);
        }
    }

    const Json* g1 = nullptr;
    if (required_object(document, "G1", g1, result)) parse_goal(*g1, profile.g1, "G1", result);
    const Json* g2 = nullptr;
    if (required_object(document, "G2", g2, result)) parse_goal(*g2, profile.g2, "G2", result);

    const Json* landmarks = nullptr;
    if (required_array(document, "landmarks", landmarks, result)) {
        if (landmarks->size() > 512) {
            add_error(result, "landmarks exceeds the 512 entry limit");
        }
        profile.landmarks.reserve(std::min<std::size_t>(landmarks->size(), 512));
        for (std::size_t i = 0; i < std::min<std::size_t>(landmarks->size(), 512); ++i) {
            const auto& item = (*landmarks)[i];
            if (!item.is_object()) {
                add_error(result, "landmarks[" + std::to_string(i) + "] must be an object");
                continue;
            }
            FieldLandmark landmark;
            const bool id_ok = required_string(item, "id", landmark.id, result);
            const Json* position = nullptr;
            const bool position_ok = required_object(item, "position", position, result);
            const bool point_ok = position_ok && parse_point(*position, landmark.position,
                "landmarks[" + std::to_string(i) + "].position", result);
            if (id_ok && point_ok) profile.landmarks.push_back(std::move(landmark));
        }
    }

    if (!result.errors.empty()) return result;
    const auto validation = validate_field_geometry_profile(profile);
    result.errors = validation.errors;
    if (validation.valid) {
        const auto expected_hash = compute_field_geometry_profile_content_sha256(profile);
        if (profile.content_sha256 != expected_hash) {
            add_error(result, "content_sha256 does not match canonical profile content");
        } else {
            result.profile = std::move(profile);
        }
    }
    return result;
}

Json field_geometry_profile_to_json(const FieldGeometryProfile& profile) {
    const auto point = [](const Point2Cm& p) { return Json{{"x_cm", p.x}, {"y_cm", p.y}}; };
    const auto goal = [&point](const GoalGeometry& g) {
        return Json{{"id", g.id}, {"center", point(g.center)},
                    {"opening_width_cm", g.opening_width_cm}, {"depth_cm", g.depth_cm},
                    {"height_cm", g.height_cm}};
    };
    Json polygon = Json::array();
    for (const auto& p : profile.playable_polygon) polygon.push_back(point(p));
    Json landmarks = Json::array();
    for (const auto& landmark : profile.landmarks)
        landmarks.push_back({{"id", landmark.id}, {"position", point(landmark.position)}});

    return Json{
        {"schema_version", profile.schema_version},
        {"profile_id", profile.profile_id},
        {"revision", profile.revision},
        {"content_sha256", profile.content_sha256},
        {"coordinate_frame_id", profile.coordinate_frame_id},
        {"positive_y_physical_side", profile.positive_y_physical_side},
        {"g1_physical_identity", profile.g1_physical_identity},
        {"g2_physical_identity", profile.g2_physical_identity},
        {"playing_length_x_cm", profile.playing_length_x_cm},
        {"playing_width_y_cm", profile.playing_width_y_cm},
        {"boundary_line_convention", boundary_token(profile.boundary_line_convention)},
        {"playable_polygon", std::move(polygon)},
        {"G1", goal(profile.g1)},
        {"G2", goal(profile.g2)},
        {"center_circle_radius_cm", profile.center_circle_radius_cm},
        {"line_width_cm", profile.line_width_cm},
        {"landmarks", std::move(landmarks)}};
}

std::string compute_field_geometry_profile_content_sha256(const FieldGeometryProfile& profile) {
    auto canonical = field_geometry_profile_to_json(profile);
    canonical.erase("content_sha256");
    return sha256_hex(canonical.dump());
}

void refresh_field_geometry_profile_content_sha256(FieldGeometryProfile& profile) {
    profile.content_sha256 = compute_field_geometry_profile_content_sha256(profile);
}

} // namespace camera_cpp::robot_pose
