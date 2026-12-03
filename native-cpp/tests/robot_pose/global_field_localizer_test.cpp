#include "robot_pose/global_field_localizer.hpp"
#include "test_profile_factory.hpp"

#include "../test_checks.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace camera_cpp::robot_pose;

namespace {
constexpr double kPi = 3.14159265358979323846;

Point2Cm field_to_body(const Point2Cm& field, const Pose2CmDeg& pose) {
    const double h = pose.heading_deg * kPi / 180.0;
    const double dx = field.x - pose.x_cm;
    const double dy = field.y - pose.y_cm;
    // Inverse of the user's clockwise-positive body->field transform.
    return {std::cos(h) * dx - std::sin(h) * dy,
            std::sin(h) * dx + std::cos(h) * dy};
}

GlobalFieldLocalizerOptions options(std::uint64_t now = 2'000'000'000ULL) {
    GlobalFieldLocalizerOptions o;
    o.expected_source_id = "camera-global";
    o.expected_calibration_id = "calibrated-camera-to-robot-v2";
    o.expected_source_frame_id = "fisheye-ray-lut-revision-4";
    o.now.nanoseconds_since_boot = now;
    o.maximum_observation_age_ns = 1'000'000'000ULL;
    o.maximum_future_skew_ns = 1'000'000ULL;
    o.minimum_landmark_count = 2;
    o.minimum_landmark_baseline_cm = 20.0;
    o.maximum_weighted_rms_cm = 0.5;
    o.maximum_position_sigma_cm = 0.5;
    o.maximum_heading_sigma_deg = 1.0;
    o.equivalent_pose_position_tolerance_cm = 0.05;
    o.equivalent_pose_heading_tolerance_deg = 0.05;
    return o;
}

CameraMetricObservation make_observation(const FieldGeometryProfile& profile,
                                         const Pose2CmDeg& pose,
                                         std::uint64_t sequence,
                                         const std::vector<std::string>& ids) {
    CameraMetricObservation observation;
    observation.metadata = {"camera-global", profile.profile_id,
                            "calibrated-camera-to-robot-v2",
                            "fisheye-ray-lut-revision-4", sequence,
                            {1'900'000'000ULL + sequence}, true};
    observation.profile_revision = profile.revision;
    observation.profile_content_sha256 = profile.content_sha256;
    observation.measurement_frame_id = kRobotBodyMetricFrameId;
    for (const auto& id : ids) {
        Point2Cm field;
        if (id == "G1") field = profile.g1.center;
        else if (id == "G2") field = profile.g2.center;
        else {
            bool found = false;
            for (const auto& lm : profile.landmarks) {
                if (lm.id == id) { field = lm.position; found = true; break; }
            }
            CAMERA_TEST_CHECK(found);
        }
        const Point2Cm body = field_to_body(field, pose);
        observation.landmarks.push_back({id, body, 0.1, 0.0, 0.1});
    }
    return observation;
}

bool close_to(double actual, double expected, double tolerance) {
    return std::abs(actual - expected) <= tolerance;
}
} // namespace

int main() {
    const auto profile = test::valid_profile();
    const std::vector<std::string> three_landmarks{"G1", "G2", "center"};

    // Known heading vectors and arbitrary cold-start locations. Each case is
    // independently solved from metric landmarks; no previous pose is passed.
    const std::vector<double> headings{-180.0, -90.0, 0.0, 90.0, 135.0, 179.0};
    std::uint64_t sequence = 1;
    for (const double heading : headings) {
        for (int i = 0; i < 7; ++i) {
            const double x = -95.0 + static_cast<double>((i * 29) % 180);
            const double y = -65.0 + static_cast<double>((i * 23) % 125);
            const Pose2CmDeg truth{x, y, heading};
            const auto observation = make_observation(profile, truth, sequence++, three_landmarks);
            const auto result = GlobalFieldLocalizer::localize(profile, {observation}, options());
            CAMERA_TEST_CHECK(result.status == GlobalLocalizationStatus::Unique);
            CAMERA_TEST_CHECK(result.unique_solution.has_value());
            CAMERA_TEST_CHECK(close_to(result.unique_solution->pose.x_cm, x, 1e-6));
            CAMERA_TEST_CHECK(close_to(result.unique_solution->pose.y_cm, y, 1e-6));
            const auto heading_error = normalize_heading_deg(
                result.unique_solution->pose.heading_deg - heading);
            CAMERA_TEST_CHECK(heading_error.has_value());
            CAMERA_TEST_CHECK(std::abs(*heading_error) < 1e-6);
        }
    }

    // A mirrored G1/G2 identity interpretation creates two valid, distinct
    // field poses; the localizer must preserve the ambiguity, not use old pose.
    const Pose2CmDeg ambiguous_truth{27.0, -18.0, 37.0};
    auto correct = make_observation(profile, ambiguous_truth, sequence++, {"G1", "G2"});
    auto swapped = correct;
    swapped.landmarks[0].landmark_id = "G2";
    swapped.landmarks[1].landmark_id = "G1";
    const auto ambiguous = GlobalFieldLocalizer::localize(profile, {correct, swapped}, options());
    CAMERA_TEST_CHECK(ambiguous.status == GlobalLocalizationStatus::Ambiguous);
    CAMERA_TEST_CHECK(!ambiguous.unique_solution.has_value());
    CAMERA_TEST_CHECK(ambiguous.accepted_hypotheses.size() == 2);

    // A single detected goal cannot constrain full planar pose.
    auto one_goal = make_observation(profile, {0.0, 0.0, 0.0}, sequence++, {"G1"});
    const auto insufficient = GlobalFieldLocalizer::localize(profile, {one_goal}, options());
    CAMERA_TEST_CHECK(insufficient.status == GlobalLocalizationStatus::Insufficient);
    CAMERA_TEST_CHECK(!insufficient.unique_solution.has_value());

    // Profile, calibration and source-frame identity are exact gates.
    auto wrong_profile = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_profile.metadata.profile_id = "other-profile";
    const auto profile_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_profile}, options());
    CAMERA_TEST_CHECK(profile_mismatch.status != GlobalLocalizationStatus::Unique);
    CAMERA_TEST_CHECK(!profile_mismatch.unique_solution.has_value());

    auto wrong_revision = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_revision.profile_revision = "different-revision";
    const auto revision_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_revision}, options());
    CAMERA_TEST_CHECK(revision_mismatch.status != GlobalLocalizationStatus::Unique);

    auto wrong_profile_hash = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_profile_hash.profile_content_sha256 = std::string(64, 'b');
    const auto profile_hash_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_profile_hash}, options());
    CAMERA_TEST_CHECK(profile_hash_mismatch.status != GlobalLocalizationStatus::Unique);

    auto wrong_source = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_source.metadata.source_id = "another-camera";
    const auto source_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_source}, options());
    CAMERA_TEST_CHECK(source_mismatch.status != GlobalLocalizationStatus::Unique);

    auto wrong_calibration = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_calibration.metadata.calibration_id = "unapproved-calibration";
    const auto calibration_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_calibration}, options());
    CAMERA_TEST_CHECK(calibration_mismatch.status != GlobalLocalizationStatus::Unique);

    auto wrong_body_frame = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    wrong_body_frame.measurement_frame_id = "optical_camera_frame";
    const auto frame_mismatch = GlobalFieldLocalizer::localize(profile, {wrong_body_frame}, options());
    CAMERA_TEST_CHECK(frame_mismatch.status != GlobalLocalizationStatus::Unique);

    // Stale observations fail closed.
    auto stale = make_observation(profile, {10.0, 12.0, -90.0}, sequence++, three_landmarks);
    stale.metadata.captured_at.nanoseconds_since_boot = 1;
    const auto stale_result = GlobalFieldLocalizer::localize(profile, {stale}, options());
    CAMERA_TEST_CHECK(stale_result.status == GlobalLocalizationStatus::Insufficient);
    CAMERA_TEST_CHECK(!stale_result.unique_solution.has_value());

    // A corrupted third landmark creates a residual gate failure.
    auto inconsistent = make_observation(profile, {-25.0, 34.0, 72.0}, sequence++, three_landmarks);
    inconsistent.landmarks.back().point.x += 40.0;
    const auto residual_failure = GlobalFieldLocalizer::localize(profile, {inconsistent}, options());
    CAMERA_TEST_CHECK(residual_failure.status == GlobalLocalizationStatus::Insufficient);
    CAMERA_TEST_CHECK(!residual_failure.unique_solution.has_value());

    // Hypotheses must all describe the same frame/sequence/timestamp.
    auto different_capture = correct;
    ++different_capture.metadata.sequence;
    const auto mixed = GlobalFieldLocalizer::localize(profile, {correct, different_capture}, options());
    CAMERA_TEST_CHECK(mixed.status == GlobalLocalizationStatus::Invalid);

    // Geometry cannot be solved if landmark baseline is too small.
    auto short_baseline = make_observation(profile, {0.0, 0.0, 10.0}, sequence++, {"center"});
    short_baseline.landmarks.push_back({"G1", field_to_body(profile.g1.center, {0.0, 0.0, 10.0}), 0.1, 0.0, 0.1});
    auto strict_options = options();
    strict_options.minimum_landmark_baseline_cm = 500.0;
    const auto degenerate = GlobalFieldLocalizer::localize(profile, {short_baseline}, strict_options);
    CAMERA_TEST_CHECK(degenerate.status == GlobalLocalizationStatus::Insufficient);

    // Invalid thresholds are contract errors, not silently guessed defaults.
    auto invalid_options = options();
    invalid_options.maximum_weighted_rms_cm = 0.0;
    const auto invalid = GlobalFieldLocalizer::localize(profile, {correct}, invalid_options);
    CAMERA_TEST_CHECK(invalid.status == GlobalLocalizationStatus::Invalid);

    return 0;
}
