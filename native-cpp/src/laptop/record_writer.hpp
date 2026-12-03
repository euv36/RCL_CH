#pragma once

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

#include <string>

namespace camera_cpp::laptop {

// Opens an output video writer; .avi uses MJPG, other extensions use mp4v.
bool open_record_writer(cv::VideoWriter& writer, const std::string& path,
                        double fps, cv::Size frame_size);

// Converts the Pi RGB frame to BGR and appends it to the writer.
void write_record_frame(cv::VideoWriter& writer, const cv::Mat& rgb);

} // namespace camera_cpp::laptop
