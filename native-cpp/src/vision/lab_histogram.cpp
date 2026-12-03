#include "vision/lab_histogram.hpp"

#include <opencv2/imgproc.hpp>

namespace camera_cpp {

HistogramModeResult histogram_mode_from_histogram(const cv::Mat& histogram, int low, int high) {
    if (low < 0 || high >= 256 || low > high) return {};
    if (histogram.empty() || histogram.total() != 256 ||
        histogram.type() != CV_32F || !histogram.isContinuous() ||
        (histogram.rows != 1 && histogram.cols != 1)) {
        return {};
    }

    const float* bins = histogram.ptr<float>(0);
    int best = -1;
    float best_count = 0.0F;
    for (int value = low; value <= high; ++value) {
        if (bins[value] > best_count) {
            best_count = bins[value];
            best = value;
        }
    }
    return {true, best};
}

HistogramModeResult histogram_mode(const cv::Mat& channel, const cv::Mat& mask, int low, int high) {
    if (channel.empty()) return {};
    if (mask.empty()) return {true, -1};

    const int hist_size = 256;
    const float range[] = {0.0F, 256.0F};
    const float* ranges[] = {range};
    const int channels[] = {0};
    cv::Mat histogram;
    cv::calcHist(&channel, 1, channels, mask, histogram, 1, &hist_size, ranges,
                 true, false);
    return histogram_mode_from_histogram(histogram, low, high);
}

} // namespace camera_cpp
