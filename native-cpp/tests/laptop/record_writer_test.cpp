#include "laptop/record_writer.hpp"

#include "../test_checks.hpp"

#include <opencv2/core.hpp>

#include <filesystem>
#include <iostream>

using camera_cpp::laptop::open_record_writer;
using camera_cpp::laptop::write_record_frame;

int main() {
    const cv::Size size(64, 48);
    const cv::Mat rgb(size, CV_8UC3, cv::Scalar(20, 120, 220));
    const auto path = std::filesystem::temp_directory_path() / "camera_record_writer_test.avi";
    std::filesystem::remove(path);

    cv::VideoWriter writer;
    CAMERA_TEST_CHECK(open_record_writer(writer, path.string(), 30.0, size));
    for (int i = 0; i < 3; ++i) {
        write_record_frame(writer, rgb);
    }
    writer.release();

    CAMERA_TEST_CHECK(std::filesystem::exists(path));
    CAMERA_TEST_CHECK(std::filesystem::file_size(path) > 0);
    std::filesystem::remove(path);

    std::cout << "camera_record_writer tests passed\n";
    return 0;
}
