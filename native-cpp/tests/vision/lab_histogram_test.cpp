#include "vision/lab_histogram.hpp"
#include "../test_checks.hpp"
#include <opencv2/core.hpp>

int main() {
    cv::Mat row = cv::Mat::zeros(1, 256, CV_32F);
    row.at<float>(0, 110) = 5.0F;
    row.at<float>(0, 111) = 7.0F;
    row.at<float>(0, 112) = 6.0F;

    const auto row_result = camera_cpp::histogram_mode_from_histogram(row, 96, 127);
    CAMERA_TEST_CHECK(row_result.contract_valid);
    CAMERA_TEST_CHECK(row_result.mode == 111);

    cv::Mat column = row.reshape(1, 256);
    const auto column_result = camera_cpp::histogram_mode_from_histogram(column, 96, 127);
    CAMERA_TEST_CHECK(column_result.contract_valid);
    CAMERA_TEST_CHECK(column_result.mode == 111);

    const auto zero_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 256, CV_32F), 96, 127);
    CAMERA_TEST_CHECK(zero_result.contract_valid);
    CAMERA_TEST_CHECK(zero_result.mode == -1);

    const auto bad_range_result = camera_cpp::histogram_mode_from_histogram(
        row, 200, 300);
    CAMERA_TEST_CHECK(!bad_range_result.contract_valid);

    const auto short_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 255, CV_32F), 96, 127);
    CAMERA_TEST_CHECK(!short_result.contract_valid);

    const auto u8_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 256, CV_8U), 96, 127);
    CAMERA_TEST_CHECK(!u8_result.contract_valid);

    cv::Mat spaced = cv::Mat::zeros(512, 2, CV_32F);
    const cv::Mat non_continuous = spaced.col(0).rowRange(0, 256);
    CAMERA_TEST_CHECK(!non_continuous.isContinuous());
    const auto slice_result = camera_cpp::histogram_mode_from_histogram(
        non_continuous, 96, 127);
    CAMERA_TEST_CHECK(!slice_result.contract_valid);

    cv::Mat channel(64, 64, CV_8U, cv::Scalar(110));
    cv::Mat full_mask(64, 64, CV_8U, cv::Scalar(255));
    const auto channel_result = camera_cpp::histogram_mode(channel, full_mask, 96, 127);
    CAMERA_TEST_CHECK(channel_result.contract_valid);
    CAMERA_TEST_CHECK(channel_result.mode == 110);

    const auto zero_mask_result = camera_cpp::histogram_mode(
        channel, cv::Mat::zeros(64, 64, CV_8U), 96, 127);
    CAMERA_TEST_CHECK(zero_mask_result.contract_valid);
    CAMERA_TEST_CHECK(zero_mask_result.mode == -1);

    const auto empty_mask_result = camera_cpp::histogram_mode(
        channel, cv::Mat(), 96, 127);
    CAMERA_TEST_CHECK(empty_mask_result.contract_valid);
    CAMERA_TEST_CHECK(empty_mask_result.mode == -1);
}
