#include "robot_pose/field_geometry_profile_json.hpp"
#include "test_profile_factory.hpp"
#include "../test_checks.hpp"

#include <cmath>
#include <limits>

using namespace camera_cpp::robot_pose;

int main() {
    auto original = test::valid_profile();
    refresh_field_geometry_profile_content_sha256(original);
    const auto json = field_geometry_profile_to_json(original);
    const auto parsed = parse_field_geometry_profile_json(json);
    CAMERA_TEST_CHECK(parsed.valid());
    CAMERA_TEST_CHECK(parsed.profile.has_value());
    CAMERA_TEST_CHECK(parsed.profile->profile_id == original.profile_id);
    CAMERA_TEST_CHECK(parsed.profile->revision == original.revision);
    CAMERA_TEST_CHECK(parsed.profile->content_sha256 == original.content_sha256);
    CAMERA_TEST_CHECK(parsed.profile->coordinate_frame_id == original.coordinate_frame_id);
    CAMERA_TEST_CHECK(parsed.profile->positive_y_physical_side == original.positive_y_physical_side);
    CAMERA_TEST_CHECK(parsed.profile->g1_physical_identity == original.g1_physical_identity);
    CAMERA_TEST_CHECK(parsed.profile->g2_physical_identity == original.g2_physical_identity);
    CAMERA_TEST_CHECK(parsed.profile->playable_polygon.size() == original.playable_polygon.size());
    CAMERA_TEST_CHECK(parsed.profile->landmarks.size() == original.landmarks.size());
    CAMERA_TEST_CHECK(parsed.profile->boundary_line_convention == BoundaryLineConvention::InnerEdge);

    // Re-serialization is deterministic for this JSON data model.
    const auto json_again = field_geometry_profile_to_json(*parsed.profile);
    CAMERA_TEST_CHECK(json == json_again);

    // A legacy field_map.json document is not a metric geometry profile.
    const nlohmann::json legacy{{"version", 1}, {"bound_at", nullptr},
                                {"robot_pos", nullptr}, {"gates", nlohmann::json::object()}};
    const auto legacy_result = parse_field_geometry_profile_json(legacy);
    CAMERA_TEST_CHECK(!legacy_result.valid());
    CAMERA_TEST_CHECK(!legacy_result.errors.empty());

    auto missing_y = json;
    missing_y.erase("positive_y_physical_side");
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(missing_y).valid());

    auto unsupported = json;
    unsupported["schema_version"] = 2;
    const auto unsupported_result = parse_field_geometry_profile_json(unsupported);
    CAMERA_TEST_CHECK(!unsupported_result.valid());

    auto changed_geometry = json;
    changed_geometry["playing_width_y_cm"] = 157.0;
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(changed_geometry).valid());

    auto wrong_boundary = json;
    wrong_boundary["boundary_line_convention"] = "guess";
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(wrong_boundary).valid());

    auto invalid_goal = json;
    invalid_goal["G1"]["opening_width_cm"] = -1.0;
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(invalid_goal).valid());

    auto invalid_polygon = json;
    invalid_polygon["playable_polygon"][1]["x_cm"] =
        std::numeric_limits<double>::quiet_NaN();
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(invalid_polygon).valid());

    auto duplicate_landmark = json;
    duplicate_landmark["landmarks"].push_back(duplicate_landmark["landmarks"][0]);
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(duplicate_landmark).valid());

    auto giant_polygon = json;
    giant_polygon["playable_polygon"] = nlohmann::json::array();
    for (int i = 0; i < 129; ++i)
        giant_polygon["playable_polygon"].push_back({{"x_cm", static_cast<double>(i)}, {"y_cm", 0.0}});
    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(giant_polygon).valid());

    CAMERA_TEST_CHECK(!parse_field_geometry_profile_json(nlohmann::json::array()).valid());
    return 0;
}
