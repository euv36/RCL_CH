#include "laptop/record_options.hpp"

#include "../test_checks.hpp"

#include <iostream>

using camera_cpp::laptop::parse_record_options;

int main() {
    {
        const auto result = parse_record_options({
            "--source", "192.168.1.50",
            "--out", "field.mp4",
            "--seconds", "60",
            "--fps", "25",
            "--port", "5556",
        });
        CAMERA_TEST_CHECK(result.valid());
        CAMERA_TEST_CHECK(result.options.source == "192.168.1.50");
        CAMERA_TEST_CHECK(result.options.output == "field.mp4");
        CAMERA_TEST_CHECK(result.options.seconds == 60.0);
        CAMERA_TEST_CHECK(result.options.fps == 25.0);
        CAMERA_TEST_CHECK(result.options.port == 5556);
    }
    {
        const auto result = parse_record_options({"--out", "field.mp4"});
        CAMERA_TEST_CHECK(!result.valid());
        CAMERA_TEST_CHECK(!result.error.empty());
    }
    {
        const auto result = parse_record_options({"--source", "192.168.1.50"});
        CAMERA_TEST_CHECK(!result.valid());
        CAMERA_TEST_CHECK(!result.error.empty());
    }
    {
        const auto result = parse_record_options({
            "--source", "192.168.1.50", "--out", "field.mp4", "--seconds", "-1",
        });
        CAMERA_TEST_CHECK(!result.valid());
    }
    {
        const auto result = parse_record_options({
            "--source", "192.168.1.50", "--out", "field.mp4", "--fps", "0",
        });
        CAMERA_TEST_CHECK(!result.valid());
    }
    {
        const auto result = parse_record_options({
            "--source", "192.168.1.50", "--out", "field.mp4", "--port", "0",
        });
        CAMERA_TEST_CHECK(!result.valid());
    }
    {
        const auto result = parse_record_options({"--help"});
        CAMERA_TEST_CHECK(result.help);
        CAMERA_TEST_CHECK(result.error.empty());
    }
    {
        const auto result = parse_record_options({
            "--source", "192.168.1.50", "--out", "field.mp4", "--unknown",
        });
        CAMERA_TEST_CHECK(!result.valid());
        CAMERA_TEST_CHECK(!result.error.empty());
    }
    std::cout << "camera_record_options tests passed\n";
    return 0;
}
