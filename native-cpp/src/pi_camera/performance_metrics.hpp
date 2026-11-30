#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace camera_cpp {

using PerfClock = std::chrono::steady_clock;
using PerfTimePoint = PerfClock::time_point;

constexpr std::size_t kPerformanceWindowSamples = 3000;
constexpr std::uint64_t kPerformanceWindowMinSamples = 100;

struct PerformanceSnapshot {
    std::optional<double> fps_now;
    std::optional<double> fps_ema;
    std::optional<double> minimum_inter_frame_fps_run;
    std::optional<double> p1_low_fps_window;
    std::optional<std::uint64_t> p1_low_window_samples;
    std::optional<double> inter_frame_ms;
    std::optional<double> camera_read_ms;
    double average_fps_run = 0.0;
    double average_publish_fps_run = 0.0;
    std::optional<double> previous_frame_cycle_ms;
    std::optional<double> previous_publish_ms;
    std::uint64_t publish_failures_run = 0;
    std::uint64_t frames_published_run = 0;
    std::optional<double> cpu_percent;
    std::optional<double> rss_mb;
    std::optional<double> resources_age_ms;
    double vision_processing_ms = 0.0;
    std::uint64_t estimated_missed_frame_periods = 0;
    std::uint64_t frames_processed_run = 0;
};

std::string format_performance_line(const PerformanceSnapshot& snapshot);

class PerformanceReporter {
public:
    using Sink = std::function<void(std::string_view)>;

    explicit PerformanceReporter(
        PerfTimePoint started,
        Sink sink = {},
        std::chrono::milliseconds period = std::chrono::milliseconds(1000));

    bool maybe_report(PerfTimePoint now, const PerformanceSnapshot& snapshot);

private:
    PerfTimePoint started_;
    PerfTimePoint next_due_;
    std::chrono::milliseconds period_;
    Sink sink_;
};

class PerformanceMetrics {
public:
    explicit PerformanceMetrics(PerfTimePoint started);

    void on_frame_read(PerfTimePoint now, double camera_read_ms, double negotiated_fps);
    void on_frame_tracked(double vision_processing_ms);
    void on_frame_published(bool ok, double publish_ms);
    void on_frame_cycle(double cycle_ms);
    void on_resource_sample(PerfTimePoint now, std::optional<double> cpu_percent,
                            std::optional<double> rss_mb);
    PerformanceSnapshot snapshot(PerfTimePoint now) const;
    float legacy_fps() const;
    std::uint64_t frames_processed() const;
    std::uint64_t frames_published() const;

private:
    PerfTimePoint started_;
    std::optional<PerfTimePoint> last_read_;
    std::array<float, kPerformanceWindowSamples> dt_ms_{};
    std::size_t window_next_ = 0;
    std::size_t window_count_ = 0;
    std::optional<double> fps_now_;
    std::optional<double> fps_ema_;
    std::optional<double> minimum_fps_;
    std::optional<double> inter_frame_ms_;
    std::optional<double> camera_read_ms_;
    double vision_processing_ms_ = 0.0;
    std::uint64_t estimated_missed_frame_periods_ = 0;
    std::uint64_t frames_processed_ = 0;
    std::uint64_t frames_published_ = 0;
    std::uint64_t publish_failures_ = 0;
    std::optional<double> previous_publish_ms_;
    std::optional<double> previous_cycle_ms_;
    std::optional<double> cpu_percent_;
    std::optional<double> rss_mb_;
    std::optional<PerfTimePoint> last_resource_sample_;
    mutable std::optional<PerfTimePoint> p1_computed_at_;
    mutable std::optional<double> p1_value_;
    mutable std::optional<std::uint64_t> p1_samples_;
};

}  // namespace camera_cpp
