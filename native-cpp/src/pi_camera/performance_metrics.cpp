#include "pi_camera/performance_metrics.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <utility>

namespace camera_cpp {
namespace {

constexpr double kEmaPriorWeight = 0.82;
constexpr double kEmaNewWeight = 0.18;
constexpr double kMissedFrameThresholdFactor = 1.5;
constexpr double kFallbackTargetFps = 30.0;

std::uint64_t saturating_add(std::uint64_t base, std::uint64_t delta) {
    constexpr std::uint64_t limit = std::numeric_limits<std::uint64_t>::max();
    return delta > limit - base ? limit : base + delta;
}

}  // namespace

PerformanceMetrics::PerformanceMetrics(PerfTimePoint started) : started_(started) {}

void PerformanceMetrics::on_frame_read(PerfTimePoint now, double camera_read_ms, double negotiated_fps) {
    ++frames_processed_;
    camera_read_ms_ = camera_read_ms;

    if (last_read_) {
        const double dt_ms = std::chrono::duration<double, std::milli>(now - *last_read_).count();
        if (dt_ms > 0.0) {
            const double instantaneous = 1000.0 / dt_ms;
            fps_now_ = instantaneous;
            inter_frame_ms_ = dt_ms;
            fps_ema_ = fps_ema_ ? *fps_ema_ * kEmaPriorWeight + instantaneous * kEmaNewWeight
                                : instantaneous;
            if (!minimum_fps_ || instantaneous < *minimum_fps_) {
                minimum_fps_ = instantaneous;
            }

            const double target_fps = negotiated_fps > 0.0 ? negotiated_fps : kFallbackTargetFps;
            const double expected_ms = 1000.0 / target_fps;
            if (dt_ms > expected_ms * kMissedFrameThresholdFactor) {
                const double periods_d = std::ceil(dt_ms / expected_ms);
                constexpr std::uint64_t limit = std::numeric_limits<std::uint64_t>::max();
                const std::uint64_t periods = periods_d >= static_cast<double>(limit)
                    ? limit
                    : static_cast<std::uint64_t>(periods_d);
                estimated_missed_frame_periods_ = saturating_add(
                    estimated_missed_frame_periods_, periods > 0 ? periods - 1 : 0);
            }

            dt_ms_[window_next_] = static_cast<float>(dt_ms);
            window_next_ = (window_next_ + 1) % kPerformanceWindowSamples;
            if (window_count_ < kPerformanceWindowSamples) {
                ++window_count_;
            }
        }
    }
    last_read_ = now;
}

void PerformanceMetrics::on_frame_tracked(double vision_processing_ms) {
    vision_processing_ms_ = vision_processing_ms;
}

void PerformanceMetrics::on_frame_published(bool ok, double publish_ms) {
    if (ok) {
        ++frames_published_;
    } else {
        ++publish_failures_;
    }
    previous_publish_ms_ = publish_ms;
}

void PerformanceMetrics::on_frame_cycle(double cycle_ms) {
    previous_cycle_ms_ = cycle_ms;
}

void PerformanceMetrics::on_resource_sample(PerfTimePoint now, std::optional<double> cpu_percent,
                                            std::optional<double> rss_mb) {
    last_resource_sample_ = now;
    if (cpu_percent) {
        cpu_percent_ = cpu_percent;
    }
    if (rss_mb) {
        rss_mb_ = rss_mb;
    }
}

PerformanceSnapshot PerformanceMetrics::snapshot(PerfTimePoint now) const {
    PerformanceSnapshot result;
    result.fps_now = fps_now_;
    result.fps_ema = fps_ema_;
    result.minimum_inter_frame_fps_run = minimum_fps_;
    result.inter_frame_ms = inter_frame_ms_;
    result.camera_read_ms = camera_read_ms_;
    result.vision_processing_ms = vision_processing_ms_;
    result.estimated_missed_frame_periods = estimated_missed_frame_periods_;
    result.frames_processed_run = frames_processed_;
    result.previous_publish_ms = previous_publish_ms_;
    result.previous_frame_cycle_ms = previous_cycle_ms_;
    result.publish_failures_run = publish_failures_;
    result.frames_published_run = frames_published_;
    result.cpu_percent = cpu_percent_;
    result.rss_mb = rss_mb_;
    if (last_resource_sample_) {
        result.resources_age_ms =
            std::chrono::duration<double, std::milli>(now - *last_resource_sample_).count();
    }

    const double elapsed_s = std::chrono::duration<double>(now - started_).count();
    result.average_fps_run = static_cast<double>(frames_processed_) / std::max(elapsed_s, 1e-6);
    result.average_publish_fps_run = static_cast<double>(frames_published_) / std::max(elapsed_s, 1e-6);

    const std::size_t m = std::min<std::size_t>(window_count_, kPerformanceWindowSamples);
    if (m >= kPerformanceWindowMinSamples) {
        // spec §4.1 allows recalculating the 1% low at most once per second;
        // this keeps the per-frame cost of snapshot() O(1).
        const bool due = !p1_computed_at_ || now - *p1_computed_at_ >= std::chrono::seconds(1);
        if (due) {
            std::array<float, kPerformanceWindowSamples> scratch;
            for (std::size_t index = 0; index < m; ++index) {
                scratch[index] = dt_ms_[index];
            }
            const std::size_t k = std::max<std::size_t>(
                1, static_cast<std::size_t>(std::ceil(0.01 * static_cast<double>(m))));
            std::nth_element(scratch.begin(), scratch.begin() + static_cast<std::ptrdiff_t>(m - k),
                             scratch.begin() + static_cast<std::ptrdiff_t>(m));
            double worst_ms = 0.0;
            for (std::size_t index = m - k; index < m; ++index) {
                worst_ms += scratch[index];
            }
            p1_value_ = 1000.0 / (worst_ms / static_cast<double>(k));
            p1_samples_ = m;
            p1_computed_at_ = now;
        }
        result.p1_low_fps_window = p1_value_;
        result.p1_low_window_samples = p1_samples_;
    }
    return result;
}

float PerformanceMetrics::legacy_fps() const {
    return fps_ema_ ? static_cast<float>(*fps_ema_) : 0.0F;
}

std::uint64_t PerformanceMetrics::frames_processed() const {
    return frames_processed_;
}

std::uint64_t PerformanceMetrics::frames_published() const {
    return frames_published_;
}

namespace {

void append_fixed(std::ostringstream& out, const std::optional<double>& value) {
    if (value) {
        out << *value;
    } else {
        out << "n/a";
    }
}

} // namespace

std::string format_performance_line(const PerformanceSnapshot& snapshot) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1);
    out << "PI fps now=";
    append_fixed(out, snapshot.fps_now);
    out << " ema=";
    append_fixed(out, snapshot.fps_ema);
    out << " avg=" << snapshot.average_fps_run;
    out << " min-if=";
    append_fixed(out, snapshot.minimum_inter_frame_fps_run);
    out << " p1low=";
    append_fixed(out, snapshot.p1_low_fps_window);
    out << " frame_ms=";
    append_fixed(out, snapshot.previous_frame_cycle_ms);
    out << " vision_ms=" << snapshot.vision_processing_ms;
    out << " read_ms=";
    append_fixed(out, snapshot.camera_read_ms);
    out << " pub_ms=";
    append_fixed(out, snapshot.previous_publish_ms);
    out << " missed_est=" << snapshot.estimated_missed_frame_periods;
    out << " cpu=";
    if (snapshot.cpu_percent) {
        out << *snapshot.cpu_percent << '%';
    } else {
        out << "n/a";
    }
    out << " rss=";
    if (snapshot.rss_mb) {
        out << *snapshot.rss_mb << "MB";
    } else {
        out << "n/a";
    }
    return out.str();
}

PerformanceReporter::PerformanceReporter(PerfTimePoint started, Sink sink,
                                         std::chrono::milliseconds period)
    : started_(started),
      next_due_(started + period),
      period_(period),
      sink_(std::move(sink)) {}

bool PerformanceReporter::maybe_report(PerfTimePoint now, const PerformanceSnapshot& snapshot) {
    if (now < next_due_) {
        return false;
    }
    const std::string line = format_performance_line(snapshot);
    if (sink_) {
        sink_(line);
    } else {
        std::cout << line << '\n';
    }
    next_due_ = now + period_;
    return true;
}

}  // namespace camera_cpp
