#include "laptop/record_writer.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cctype>

namespace camera_cpp::laptop {
namespace {

bool has_avi_extension(const std::string& path) {
    if (path.size() < 4) return false;
    std::string extension = path.substr(path.size() - 4);
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return extension == ".avi";
}

} // namespace

bool open_record_writer(cv::VideoWriter& writer, const std::string& path,
                        double fps, cv::Size frame_size) {
    const int fourcc = has_avi_extension(path)
        ? cv::VideoWriter::fourcc('M', 'J', 'P', 'G')
        : cv::VideoWriter::fourcc('m', 'p', '4', 'v');
    return writer.open(path, fourcc, fps, frame_size, true);
}

void write_record_frame(cv::VideoWriter& writer, const cv::Mat& rgb) {
    if (!writer.isOpened() || rgb.empty()) return;
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    writer.write(bgr);
}

} // namespace camera_cpp::laptop
