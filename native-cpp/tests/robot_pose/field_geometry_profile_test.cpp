#include "robot_pose/field_geometry_profile.hpp"
#include "test_profile_factory.hpp"

#include "../test_checks.hpp"

#include <limits>

using namespace camera_cpp::robot_pose;

int main() {
    auto profile = test::valid_profile();
    const auto valid = validate_field_geometry_profile(profile);
    CAMERA_TEST_CHECK(valid.valid);
    CAMERA_TEST_CHECK(valid.errors.empty());
    CAMERA_TEST_CHECK(locate_point_in_playable_polygon(profile, {0.0, 0.0}) == PlayablePointLocation::Inside);
    CAMERA_TEST_CHECK(locate_point_in_playable_polygon(profile, {109.5, 0.0}) == PlayablePointLocation::Boundary);
    CAMERA_TEST_CHECK(locate_point_in_playable_polygon(profile, {109.6, 0.0}) == PlayablePointLocation::Outside);
    CAMERA_TEST_CHECK(locate_point_in_playable_polygon(profile, {0.0, 79.6}) == PlayablePointLocation::Outside);
    CAMERA_TEST_CHECK(locate_point_in_playable_polygon(
        profile, {std::numeric_limits<double>::quiet_NaN(), 0.0}) == PlayablePointLocation::Invalid);

    auto missing_y = profile;
    missing_y.positive_y_physical_side.clear();
    const auto missing_y_result = validate_field_geometry_profile(missing_y);
    CAMERA_TEST_CHECK(!missing_y_result.valid);

    auto wrong_hash = profile;
    wrong_hash.content_sha256 = "not-a-hash";
    CAMERA_TEST_CHECK(!validate_field_geometry_profile(wrong_hash).valid);

    auto self_intersecting = profile;
    self_intersecting.playable_polygon = {{-1.0, -1.0}, {1.0, 1.0},
                                           {-1.0, 1.0}, {1.0, -1.0}};
    CAMERA_TEST_CHECK(!validate_field_geometry_profile(self_intersecting).valid);

    auto duplicate_landmarks = profile;
    duplicate_landmarks.landmarks.push_back({"center", {1.0, 1.0}});
    CAMERA_TEST_CHECK(!validate_field_geometry_profile(duplicate_landmarks).valid);

    auto non_finite_goal = profile;
    non_finite_goal.g1.center.x = std::numeric_limits<double>::quiet_NaN();
    CAMERA_TEST_CHECK(!validate_field_geometry_profile(non_finite_goal).valid);
    return 0;
}
