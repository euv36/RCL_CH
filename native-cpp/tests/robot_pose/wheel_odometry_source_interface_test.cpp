#include "robot_pose/wheel_odometry_source.hpp"

#include "../test_checks.hpp"

#include <optional>
#include <type_traits>

using namespace camera_cpp::robot_pose;

namespace {
class EmptyFutureWheelSource final : public WheelOdometrySource {
public:
    std::optional<WheelOdometryDelta> latest_delta() const override { return std::nullopt; }
};
}

int main() {
    static_assert(std::is_abstract_v<WheelOdometrySource>);
    EmptyFutureWheelSource source;
    CAMERA_TEST_CHECK(!source.latest_delta().has_value());
    return 0;
}
