#include "pi_camera/performance_metrics.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "../test_checks.hpp"

using namespace camera_cpp;
using std::chrono::milliseconds;

namespace {
PerfTimePoint at_ms(long long ms) { return PerfTimePoint{} + milliseconds(ms); }
}

int main() {
    // 1. First frame: interval-derived metrics are absent, not zero.
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 7.5, 30.0);
        m.on_frame_tracked(3.0);
        const auto s = m.snapshot(at_ms(10));
        CAMERA_TEST_CHECK(!s.fps_now.has_value());
        CAMERA_TEST_CHECK(!s.fps_ema.has_value());
        CAMERA_TEST_CHECK(!s.minimum_inter_frame_fps_run.has_value());
        CAMERA_TEST_CHECK(!s.inter_frame_ms.has_value());
        CAMERA_TEST_CHECK(!s.p1_low_fps_window.has_value());
        CAMERA_TEST_CHECK(s.camera_read_ms.has_value() && *s.camera_read_ms == 7.5);
        CAMERA_TEST_CHECK(s.vision_processing_ms == 3.0);
        CAMERA_TEST_CHECK(s.frames_processed_run == 1);
        CAMERA_TEST_CHECK(m.legacy_fps() == 0.0F);
        CAMERA_TEST_CHECK(std::abs(s.average_fps_run - 100.0) < 1e-6);
    }

    // 2. Steady 40 ms intervals = 25 FPS for now, EMA and minimum.
    {
        PerformanceMetrics m(PerfTimePoint{});
        for (int i = 0; i < 5; ++i) m.on_frame_read(at_ms(40 * i), 4.0, 30.0);
        const auto s = m.snapshot(at_ms(200));
        CAMERA_TEST_CHECK(std::abs(*s.fps_now - 25.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.fps_ema - 25.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.minimum_inter_frame_fps_run - 25.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.inter_frame_ms - 40.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(m.legacy_fps() - 25.0F) < 1e-4F);
        CAMERA_TEST_CHECK(s.estimated_missed_frame_periods == 0);
    }

    // 3. One 1010 ms stall: exact EMA step and exact missed estimate.
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        m.on_frame_read(at_ms(40), 4.0, 30.0);
        m.on_frame_read(at_ms(80), 4.0, 30.0);
        m.on_frame_read(at_ms(1090), 4.0, 30.0);
        const auto s = m.snapshot(at_ms(1090));
        const double instant = 1000.0 / 1010.0;
        CAMERA_TEST_CHECK(std::abs(*s.fps_now - instant) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.fps_ema - (25.0 * 0.82 + 0.18 * instant)) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.minimum_inter_frame_fps_run - instant) < 1e-9);
        // ceil(1.010 / (1/30)) = 31 periods, 30 missed; away from the exact boundary.
        CAMERA_TEST_CHECK(s.estimated_missed_frame_periods == 30);
    }

    // 4. 1% low vs min: 999 x 30 ms + one 1000 ms pause.
    {
        PerformanceMetrics m(PerfTimePoint{});
        long long t = 0;
        m.on_frame_read(at_ms(t), 4.0, 30.0);
        for (int i = 0; i < 999; ++i) { t += 30; m.on_frame_read(at_ms(t), 4.0, 30.0); }
        t += 1000;
        m.on_frame_read(at_ms(t), 4.0, 30.0);
        const auto s = m.snapshot(at_ms(t));
        const double expected_p1 = 1000.0 / ((1000.0 + 9.0 * 30.0) / 10.0);
        CAMERA_TEST_CHECK(std::abs(*s.minimum_inter_frame_fps_run - 1.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.p1_low_fps_window - expected_p1) < 1e-6);
        CAMERA_TEST_CHECK(*s.p1_low_window_samples == 1000);
        CAMERA_TEST_CHECK(*s.minimum_inter_frame_fps_run <= *s.p1_low_fps_window);
        CAMERA_TEST_CHECK(*s.p1_low_fps_window <= s.average_fps_run);
        CAMERA_TEST_CHECK(*s.p1_low_fps_window > 7.0);
    }

    // 5. Gate M >= 100; eviction after 3000 samples; min stays lifetime.
    {
        PerformanceMetrics m(PerfTimePoint{});
        long long t = 0;
        m.on_frame_read(at_ms(t), 4.0, 30.0);
        for (int i = 0; i < 99; ++i) { t += 30; m.on_frame_read(at_ms(t), 4.0, 30.0); }
        CAMERA_TEST_CHECK(!m.snapshot(at_ms(t)).p1_low_fps_window.has_value());
        t += 30;
        m.on_frame_read(at_ms(t), 4.0, 30.0); // M = 100
        auto s = m.snapshot(at_ms(t));
        CAMERA_TEST_CHECK(s.p1_low_fps_window.has_value());
        CAMERA_TEST_CHECK(std::abs(*s.p1_low_fps_window - *s.minimum_inter_frame_fps_run) < 1e-9);

        PerformanceMetrics evict(PerfTimePoint{});
        long long e = 0;
        evict.on_frame_read(at_ms(e), 4.0, 30.0);
        for (int i = 0; i < 100; ++i) { e += 1000; evict.on_frame_read(at_ms(e), 4.0, 30.0); }
        for (int i = 0; i < 3000; ++i) { e += 30; evict.on_frame_read(at_ms(e), 4.0, 30.0); }
        s = evict.snapshot(at_ms(e));
        CAMERA_TEST_CHECK(*s.p1_low_window_samples == 3000);
        CAMERA_TEST_CHECK(std::abs(*s.p1_low_fps_window - (1000.0 / 30.0)) < 1e-6);
        CAMERA_TEST_CHECK(std::abs(*s.minimum_inter_frame_fps_run - 1.0) < 1e-9);
    }

    // 6. dt == 0 is ignored; the next valid interval works.
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        auto s = m.snapshot(at_ms(0));
        CAMERA_TEST_CHECK(!s.fps_now.has_value());
        CAMERA_TEST_CHECK(s.frames_processed_run == 2);
        m.on_frame_read(at_ms(40), 4.0, 30.0);
        s = m.snapshot(at_ms(40));
        CAMERA_TEST_CHECK(std::abs(*s.fps_now - 25.0) < 1e-9);
    }

    // 7. Publish failures vs published counter; time is recorded either way.
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        m.on_frame_published(true, 5.0);
        m.on_frame_read(at_ms(40), 4.0, 30.0);
        auto s = m.snapshot(at_ms(40));
        CAMERA_TEST_CHECK(s.frames_published_run == 1);
        CAMERA_TEST_CHECK(s.publish_failures_run == 0);
        CAMERA_TEST_CHECK(std::abs(s.previous_publish_ms.value() - 5.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(s.average_publish_fps_run - 25.0) < 1e-9);
        m.on_frame_published(false, 7.0);
        m.on_frame_read(at_ms(80), 4.0, 30.0);
        s = m.snapshot(at_ms(80));
        CAMERA_TEST_CHECK(s.frames_published_run == 1);
        CAMERA_TEST_CHECK(s.publish_failures_run == 1);
        CAMERA_TEST_CHECK(std::abs(s.previous_publish_ms.value() - 7.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(s.average_publish_fps_run - (1.0 / 0.080)) < 1e-9);
    }

    // 8. Cycle timing is the last completed cycle (one-frame lag).
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        m.on_frame_cycle(12.0);
        m.on_frame_read(at_ms(40), 4.0, 30.0);
        auto s = m.snapshot(at_ms(40));
        CAMERA_TEST_CHECK(std::abs(*s.previous_frame_cycle_ms - 12.0) < 1e-9);
        m.on_frame_cycle(20.0);
        m.on_frame_read(at_ms(80), 4.0, 30.0);
        s = m.snapshot(at_ms(80));
        CAMERA_TEST_CHECK(std::abs(*s.previous_frame_cycle_ms - 20.0) < 1e-9);
    }

    // 9. Resource unavailability is absence, never -1/0; age tracks the sample.
    {
        PerformanceMetrics m(PerfTimePoint{});
        m.on_frame_read(at_ms(0), 4.0, 30.0);
        auto s = m.snapshot(at_ms(10));
        CAMERA_TEST_CHECK(!s.cpu_percent.has_value());
        CAMERA_TEST_CHECK(!s.rss_mb.has_value());
        CAMERA_TEST_CHECK(!s.resources_age_ms.has_value());
        m.on_resource_sample(at_ms(1000), std::nullopt, 123.5);
        s = m.snapshot(at_ms(1500));
        CAMERA_TEST_CHECK(!s.cpu_percent.has_value());
        CAMERA_TEST_CHECK(std::abs(*s.rss_mb - 123.5) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.resources_age_ms - 500.0) < 1e-9);
        m.on_resource_sample(at_ms(2000), 42.0, 124.0);
        s = m.snapshot(at_ms(2100));
        CAMERA_TEST_CHECK(std::abs(*s.cpu_percent - 42.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.rss_mb - 124.0) < 1e-9);
        CAMERA_TEST_CHECK(std::abs(*s.resources_age_ms - 100.0) < 1e-9);
    }

    // 10. Exact line: unavailable values are n/a; max counters do not break.
    {
        PerformanceSnapshot s;
        s.average_fps_run = 21.5;
        s.vision_processing_ms = 9.26;
        s.estimated_missed_frame_periods = std::numeric_limits<std::uint64_t>::max();
        const std::string line = format_performance_line(s);
        CAMERA_TEST_CHECK(line.find("PI fps now=n/a ema=n/a avg=21.5 min-if=n/a p1low=n/a") == 0);
        CAMERA_TEST_CHECK(line.find("frame_ms=n/a vision_ms=9.3 read_ms=n/a pub_ms=n/a") != std::string::npos);
        CAMERA_TEST_CHECK(line.find("missed_est=18446744073709551615") != std::string::npos);
        CAMERA_TEST_CHECK(line.find("cpu=n/a rss=n/a") != std::string::npos);
    }

    // 11. Populated line uses the spec order and one decimal.
    {
        PerformanceSnapshot s;
        s.fps_now = 29.97; s.fps_ema = 29.5; s.average_fps_run = 28.0;
        s.minimum_inter_frame_fps_run = 12.0; s.p1_low_fps_window = 20.5;
        s.previous_frame_cycle_ms = 34.5; s.vision_processing_ms = 9.0;
        s.camera_read_ms = 12.0; s.previous_publish_ms = 6.5;
        s.estimated_missed_frame_periods = 3; s.cpu_percent = 77.5; s.rss_mb = 42.26;
        const std::string line = format_performance_line(s);
        CAMERA_TEST_CHECK(line ==
            "PI fps now=30.0 ema=29.5 avg=28.0 min-if=12.0 p1low=20.5 "
            "frame_ms=34.5 vision_ms=9.0 read_ms=12.0 pub_ms=6.5 "
            "missed_est=3 cpu=77.5% rss=42.3MB");
    }

    // 12. Reporter: first line at 1000 ms, then at most one per second.
    {
        std::vector<std::string> lines;
        PerformanceReporter reporter(PerfTimePoint{}, [&](std::string_view line) {
            lines.emplace_back(line);
        });
        PerformanceSnapshot s;
        CAMERA_TEST_CHECK(!reporter.maybe_report(at_ms(999), s));
        CAMERA_TEST_CHECK(reporter.maybe_report(at_ms(1000), s));
        CAMERA_TEST_CHECK(!reporter.maybe_report(at_ms(1500), s));
        CAMERA_TEST_CHECK(!reporter.maybe_report(at_ms(1999), s));
        CAMERA_TEST_CHECK(reporter.maybe_report(at_ms(2000), s));
        CAMERA_TEST_CHECK(reporter.maybe_report(at_ms(5000), s)); // stall, then re-arm
        CAMERA_TEST_CHECK(!reporter.maybe_report(at_ms(5500), s));
        CAMERA_TEST_CHECK(lines.size() == 3);
        CAMERA_TEST_CHECK(lines[0].find("PI fps now=n/a") == 0);
    }

    // 13. 1% low recomputes at most once per second; stale for < 1 s.
    {
        PerformanceMetrics m(PerfTimePoint{});
        long long t = 0;
        m.on_frame_read(at_ms(t), 4.0, 30.0);
        for (int i = 0; i < 100; ++i) { t += 30; m.on_frame_read(at_ms(t), 4.0, 30.0); }
        auto s = m.snapshot(at_ms(t));
        const double baseline = *s.p1_low_fps_window;
        CAMERA_TEST_CHECK(std::abs(baseline - (1000.0 / 30.0)) < 1e-6);
        t += 100;
        m.on_frame_read(at_ms(t), 4.0, 30.0); // new interval = 100 ms
        s = m.snapshot(at_ms(t + 30));        // < 1 s later: cached
        CAMERA_TEST_CHECK(std::abs(*s.p1_low_fps_window - baseline) < 1e-6);
        s = m.snapshot(at_ms(t + 1200));      // >= 1 s later: recompute
        CAMERA_TEST_CHECK(*s.p1_low_fps_window < baseline);
    }

    return 0;
}
