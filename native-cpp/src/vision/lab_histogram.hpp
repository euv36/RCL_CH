#pragma once
#include <opencv2/core.hpp>

namespace camera_cpp {

struct HistogramModeResult {
    bool contract_valid = false;
    int mode = -1;
};

HistogramModeResult histogram_mode_from_histogram(const cv::Mat& histogram, int low, int high);
HistogramModeResult histogram_mode(const cv::Mat& channel, const cv::Mat& mask, int low, int high);

} // namespace camera_cpp
