#include "robot_pose/global_localization_consensus.hpp"
#include "../test_checks.hpp"

#include <cmath>

using namespace camera_cpp::robot_pose;

namespace {
GlobalPoseHypothesis candidate(double x, double y, double heading) {
    GlobalPoseHypothesis result;
    result.pose = {x, y, heading};
    result.weighted_rms_cm = 0.1;
    result.maximum_residual_cm = 0.2;
    result.approximate_position_sigma_cm = 0.4;
    result.approximate_heading_sigma_deg = 0.5;
    result.matched_landmark_ids = {"G1", "G2", "center"};
    result.profile_id = "field-r1";
    result.profile_revision = "r1";
    result.profile_content_sha256 = std::string(64, 'a');
    result.camera_source_id = "camera-global";
    result.calibration_id = "camera-cal-r3";
    result.source_frame_id = "ray-lut-r7";
    result.measurement_frame_id = kRobotBodyMetricFrameId;
    return result;
}
GlobalLocalizationResult unique_result(double x, double y, double heading) {
    GlobalLocalizationResult result;
    result.status = GlobalLocalizationStatus::Unique;
    result.unique_solution = candidate(x, y, heading);
    result.accepted_hypotheses.push_back(*result.unique_solution);
    return result;
}
GlobalLocalizationConsensusOptions options() {
    return {3, 100'000'000ULL, 2.0, 3.0};
}
} // namespace

int main() {
    GlobalLocalizationConsensus consensus(options());
    CAMERA_TEST_CHECK(consensus.configuration_valid());

    auto r = consensus.observe(unique_result(40.0, -20.0, 179.0), 1, {1'000'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Collecting && r.consistent_frames == 1);
    r = consensus.observe(unique_result(40.3, -19.9, -179.5), 2, {1'020'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Collecting && r.consistent_frames == 2);
    r = consensus.observe(unique_result(39.9, -20.1, 179.5), 3, {1'040'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Accepted);
    CAMERA_TEST_CHECK(r.accepted_solution.has_value());
    CAMERA_TEST_CHECK(std::abs(r.accepted_solution->pose.x_cm - 40.0666666667) < 1e-6);
    CAMERA_TEST_CHECK(std::abs(std::abs(r.accepted_solution->pose.heading_deg) - 180.0) < 1.0);

    // Tracking uses a bounded rolling window instead of accumulating every
    // frame since boot and letting old positions dominate indefinitely.
    r = consensus.observe(unique_result(40.1, -20.0, -180.0), 4, {1'060'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Accepted);
    CAMERA_TEST_CHECK(r.consistent_frames == 3);
    CAMERA_TEST_CHECK(r.accepted_solution.has_value());

    // A changed physical placement cannot be averaged with the previous pose.
    consensus.reset();
    r = consensus.observe(unique_result(0.0, 0.0, 0.0), 4, {2'000'000'000ULL});
    CAMERA_TEST_CHECK(r.consistent_frames == 1);
    r = consensus.observe(unique_result(80.0, 60.0, 90.0), 5, {2'020'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Collecting);
    CAMERA_TEST_CHECK(r.consistent_frames == 1);
    r = consensus.observe(unique_result(80.1, 60.1, 90.5), 6, {2'040'000'000ULL});
    CAMERA_TEST_CHECK(r.consistent_frames == 2);
    r = consensus.observe(unique_result(79.9, 59.9, 89.8), 7, {2'060'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Accepted);
    CAMERA_TEST_CHECK(r.accepted_solution->pose.x_cm > 79.0);
    auto new_revision = unique_result(80.1, 60.1, 90.5);
    new_revision.unique_solution->profile_revision = "r2";
    new_revision.accepted_hypotheses.front().profile_revision = "r2";
    r = consensus.observe(new_revision, 8, {2'080'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Collecting);
    CAMERA_TEST_CHECK(r.consistent_frames == 1);

    // An ambiguous frame breaks the streak and can never be used to pick an old pose.
    consensus.reset();
    r = consensus.observe(unique_result(20.0, 20.0, -45.0), 9, {3'000'000'000ULL});
    CAMERA_TEST_CHECK(r.consistent_frames == 1);
    GlobalLocalizationResult ambiguous;
    ambiguous.status = GlobalLocalizationStatus::Ambiguous;
    r = consensus.observe(ambiguous, 10, {3'020'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Ambiguous);
    CAMERA_TEST_CHECK(r.consistent_frames == 0);

    // Insufficient observations also clear pending consensus.
    GlobalLocalizationResult insufficient;
    insufficient.status = GlobalLocalizationStatus::Insufficient;
    r = consensus.observe(insufficient, 11, {3'040'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Unavailable);

    // Large frame gap resets the window rather than combining distant captures.
    consensus.reset();
    r = consensus.observe(unique_result(20.0, 20.0, -45.0), 12, {4'000'000'000ULL});
    r = consensus.observe(unique_result(20.1, 20.1, -44.9), 13, {4'300'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::Collecting);
    CAMERA_TEST_CHECK(r.consistent_frames == 1);

    r = consensus.observe(unique_result(20.1, 20.1, -44.9), 13, {4'310'000'000ULL});
    CAMERA_TEST_CHECK(r.status == GlobalConsensusStatus::OutOfOrder);
    CAMERA_TEST_CHECK(r.consistent_frames == 0);

    GlobalLocalizationConsensus invalid({1, 0, 0.0, 0.0});
    CAMERA_TEST_CHECK(!invalid.configuration_valid());
    CAMERA_TEST_CHECK(invalid.observe(unique_result(0.0, 0.0, 0.0), 1, {1}).status ==
                      GlobalConsensusStatus::Invalid);
    return 0;
}
