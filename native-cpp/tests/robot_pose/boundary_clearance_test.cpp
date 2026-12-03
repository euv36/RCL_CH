#include "boundary_clearance.hpp"
#include "test_profile_factory.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace camera_cpp::robot_pose;

namespace {

bool close(double actual, double expected, double tolerance = 1e-6) {
    return std::abs(actual - expected) <= tolerance;
}

RobotFootprintProfile box(double half_width = 10.0, double half_forward = 5.0) {
    return {"test-robot", "r1", kRobotBodyMetricFrameId,
            {{-half_width, -half_forward}, {half_width, -half_forward},
             {half_width, half_forward}, {-half_width, half_forward}}};
}

BoundaryClearanceOptions full_uncertainty(double position_sigma = 0.0,
                                           double heading_sigma = 0.0,
                                           double position_multiplier = 1.0,
                                           double heading_multiplier = 1.0,
                                           double margin = 0.0) {
    return {position_sigma, heading_sigma, position_multiplier, heading_multiplier, margin};
}

int failures = 0;

void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void test_centered_robot_clearance() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(), {0.0, 0.0, 0.0}, full_uncertainty());
    check(result.status == BoundaryClearanceStatus::Valid, "centered clearance is valid");
    check(result.footprint_fully_inside, "centered footprint fully inside");
    check(result.center_to_boundary_cm && close(*result.center_to_boundary_cm, 79.0),
          "center distance uses nearest Y boundary");
    check(result.body_edge_clearance_cm && close(*result.body_edge_clearance_cm, 74.0),
          "body clearance subtracts forward half-length");
    check(result.conservative_clearance_cm && close(*result.conservative_clearance_cm, 74.0),
          "zero uncertainty leaves nominal clearance unchanged");
}

void test_heading_rotation_uses_custom_convention() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(5.0, 10.0),
                                                     {0.0, 0.0, 90.0}, full_uncertainty());
    check(result.status == BoundaryClearanceStatus::Valid, "rotated footprint is valid");
    check(result.body_edge_clearance_cm && close(*result.body_edge_clearance_cm, 74.0),
          "+90 rotates forward extent toward +X under approved convention");
}

void test_body_can_cross_before_reference_point() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(), {101.0, 0.0, 0.0}, full_uncertainty());
    check(result.reference_point_location == PlayablePointLocation::Inside,
          "robot reference point is still inside");
    check(result.center_to_boundary_cm && close(*result.center_to_boundary_cm, 8.5),
          "center has positive clearance");
    check(!result.footprint_fully_inside, "body extends beyond playable boundary");
    check(result.body_edge_clearance_cm && close(*result.body_edge_clearance_cm, 0.0),
          "crossing footprint reports zero nominal edge clearance");
    check(result.conservative_clearance_cm && *result.conservative_clearance_cm <= 0.0,
          "crossing footprint cannot yield positive conservative clearance");
}

void test_fully_outside_robot_is_negative() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(5.0, 5.0),
                                                     {120.0, 0.0, 0.0}, full_uncertainty());
    check(result.reference_point_location == PlayablePointLocation::Outside,
          "reference point outside");
    check(result.center_to_boundary_cm && close(*result.center_to_boundary_cm, -10.5),
          "outside center distance is negative");
    check(result.body_edge_clearance_cm && close(*result.body_edge_clearance_cm, -5.5),
          "fully outside body clearance is negative edge gap");
}

void test_uncertainty_margin_is_conservative() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(), {0.0, 0.0, 0.0},
                                                     full_uncertainty(2.0, 10.0, 2.0, 1.0, 2.0));
    check(result.uncertainty_margin_cm && *result.uncertainty_margin_cm > 7.9 &&
          *result.uncertainty_margin_cm < 8.1, "position, angular and fixed margins combined");
    check(result.conservative_clearance_cm &&
          close(*result.conservative_clearance_cm, 74.0 - *result.uncertainty_margin_cm),
          "conservative clearance subtracts uncertainty envelope");
}

void test_missing_uncertainty_never_claims_conservative_clearance() {
    const auto field = test::valid_profile();
    BoundaryClearanceOptions options;
    options.position_sigma_cm = 1.0;
    options.position_sigma_multiplier = 2.0;
    const auto result = calculate_boundary_clearance(field, box(), {0.0, 0.0, 0.0}, options);
    check(result.status == BoundaryClearanceStatus::Valid, "nominal geometry can still be displayed");
    check(result.body_edge_clearance_cm.has_value(), "nominal body clearance exists");
    check(!result.conservative_clearance_available && !result.conservative_clearance_cm,
          "missing heading uncertainty withholds conservative result");
}

void test_invalid_footprint_and_pose_fail_closed() {
    const auto field = test::valid_profile();
    auto invalid = box();
    invalid.robot_frame_id = "pixel-frame";
    const auto bad_footprint = calculate_boundary_clearance(field, invalid, {0.0, 0.0, 0.0}, full_uncertainty());
    check(bad_footprint.status == BoundaryClearanceStatus::InvalidFootprint,
          "wrong robot frame rejected");
    const auto bad_pose = calculate_boundary_clearance(field, box(),
        {0.0, 0.0, std::numeric_limits<double>::quiet_NaN()}, full_uncertainty());
    check(bad_pose.status == BoundaryClearanceStatus::InvalidPose, "non-finite heading rejected");
}

void test_invalid_uncertainty_never_produces_clearance() {
    const auto field = test::valid_profile();
    const auto result = calculate_boundary_clearance(field, box(), {0.0, 0.0, 0.0},
                                                     full_uncertainty(-1.0, 0.0));
    check(result.status == BoundaryClearanceStatus::InvalidOptions,
          "negative uncertainty rejected");
    check(!result.conservative_clearance_cm, "invalid uncertainty cannot produce conservative clearance");
}

} // namespace

int main() {
    test_centered_robot_clearance();
    test_heading_rotation_uses_custom_convention();
    test_body_can_cross_before_reference_point();
    test_fully_outside_robot_is_negative();
    test_uncertainty_margin_is_conservative();
    test_missing_uncertainty_never_claims_conservative_clearance();
    test_invalid_footprint_and_pose_fail_closed();
    test_invalid_uncertainty_never_produces_clearance();
    if (failures != 0) {
        std::cerr << failures << " boundary-clearance test(s) failed\n";
        return 1;
    }
    std::cout << "All boundary-clearance tests passed\n";
    return 0;
}
