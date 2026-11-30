#include "vision/distance.hpp"

#include <cmath>

#include "../test_checks.hpp"

using camera_cpp::DistanceEstimator;
using camera_cpp::kBallDiameterCm;
using camera_cpp::kOfficialGateWidthCm;
using camera_cpp::object_width_cm;

int main() {
    DistanceEstimator estimator;
    estimator.reset();

    auto reliable = estimator.update(70.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    CAMERA_TEST_CHECK(reliable.reliable);
    CAMERA_TEST_CHECK(std::isfinite(reliable.cm));

    estimator.reset();
    auto far = estimator.update(60.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    estimator.reset();
    auto near = estimator.update(70.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    CAMERA_TEST_CHECK(far.cm > near.cm);

    estimator.reset();
    auto first = estimator.update(70.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    auto held = estimator.update(30.0F, 640.0F, kOfficialGateWidthCm, 0.5);
    CAMERA_TEST_CHECK(!held.reliable);
    CAMERA_TEST_CHECK(std::abs(held.cm - first.cm) < 0.001F);

    auto expired = estimator.update(30.0F, 640.0F, kOfficialGateWidthCm, 2.1);
    CAMERA_TEST_CHECK(!expired.reliable);
    CAMERA_TEST_CHECK(expired.cm == 0.0F);

    estimator.reset();
    auto recovered = estimator.update(80.0F, 640.0F, kOfficialGateWidthCm, 1.0);
    CAMERA_TEST_CHECK(recovered.reliable);

    auto invalid_gate = estimator.update(70.0F, 640.0F, 0.0F, 0.0);
    CAMERA_TEST_CHECK(!invalid_gate.reliable);
    CAMERA_TEST_CHECK(invalid_gate.cm == 0.0F);

    auto invalid_frame = estimator.update(70.0F, NAN, kOfficialGateWidthCm, 0.0);
    CAMERA_TEST_CHECK(!invalid_frame.reliable);
    CAMERA_TEST_CHECK(invalid_frame.cm == 0.0F);

    estimator.reset();
    auto clamped = estimator.update(1.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    CAMERA_TEST_CHECK(!clamped.reliable);
    CAMERA_TEST_CHECK(clamped.cm == 500.0F);

    // Sentinel -1 использует ширину из конструктора; по умолчанию это официальные 60 см.
    DistanceEstimator default_width;
    DistanceEstimator explicit_width;
    const auto via_default = default_width.update(70.0F, 640.0F, -1.0F, 0.0);
    const auto via_explicit = explicit_width.update(70.0F, 640.0F, kOfficialGateWidthCm, 0.0);
    CAMERA_TEST_CHECK(std::abs(via_default.cm - via_explicit.cm) < 0.001F);

    // Ширина по слотам: G1/G2 — ворота 60 см, G3 — мяч 42 мм.
    CAMERA_TEST_CHECK(object_width_cm(0) == kOfficialGateWidthCm);
    CAMERA_TEST_CHECK(object_width_cm(1) == kOfficialGateWidthCm);
    CAMERA_TEST_CHECK(object_width_cm(2) == kBallDiameterCm);

    return 0;
}
