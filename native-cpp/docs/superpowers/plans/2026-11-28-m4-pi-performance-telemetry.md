# M4 Pi Performance Telemetry Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make Raspberry Pi performance telemetry honest and testable: current/EMA/average/minimum/1%-low FPS, processed vs published counters, capture/vision/publish stage times, explicit unavailable values, and a terminal line at most 1 Hz outside the hot path.

**Architecture:** A new pure module `src/pi_camera/performance_metrics.{hpp,cpp}` in `camera_pi_logic` owns metric state (`PerformanceMetrics`) and the line cadence/formatter (`PerformanceReporter`). `service_main.cpp` only feeds timestamps and booleans, then copies the snapshot into the additive `performance` JSON. No vision, capture, threshold, protocol or legacy `fps` semantics change.

**Tech Stack:** C++20, CMake, `nlohmann/json` (JSON only in `service_main.cpp`), existing `CAMERA_TEST_CHECK` harness, ZMQ loopback test with `--fake-camera`. No new dependencies.

**Spec:** `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md` — **APPROVED 2026-11-28**, SHA-256 `1896FFF7F1F0D817BB3633325E9BA99F11CA426A6613A8462A5DEC3D9B137218`. The spec is the source of truth; this plan implements V1 only.

## Global Constraints

- Only telemetry. Do not change gate thresholds, detection, tracking, capture, JPEG quality, publish protocol, `field_region`, `vision_timing_ms` stage boundaries, or legacy root `fps`.
- Legacy root `fps` stays the same frame-sampled EMA, `0` before the second frame (`metrics.legacy_fps()`).
- JSON is additive inside `performance`. Unavailable values are omitted, never `0`/`-1`. `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `cpu_percent`, `rss_mb` change from sentinel values to absent keys before their first measurement.
- Fixed values: EMA prior weight `0.82`, new weight `0.18`; missed-frame threshold `dt > 1.5 * expected`, `expected = 1 / negotiated_fps`, fallback `30`; 1%-low window `N = 3000` (`float[3000]`, 12 KB), gate `M >= 100`, `k = max(1, ceil(0.01 * M))`, `p1_low_fps_window = 1000 / mean(worst k dt_ms)`; reporter period `1000 ms`.
- The terminal line format is exact and ASCII: `PI fps now=%.1f ema=%.1f avg=%.1f min-if=%.1f p1low=%.1f frame_ms=%.1f vision_ms=%.1f read_ms=%.1f pub_ms=%.1f missed_est=%llu cpu=%s rss=%s`. Unavailable numeric fields print `n/a`; CPU prints `%.1f%%` or `n/a`; RSS prints `%.1fMB` or `n/a`.
- No per-frame formatting, I/O or allocation for the line. Format only when `PerformanceReporter` is due, after publish, before `sleep_until`.
- `dt <= 0` is ignored: no update of `fps_now`, `fps_ema`, `inter_frame_ms`, `min`, ring buffer or missed estimate. `dt` is measured between successful `read_reusing` returns.
- Tests are deterministic: injected `steady_clock::time_point`, no sleeps in unit tests, no real camera. Integration uses the existing localhost fake service only.
- No Pi/SSH/network/camera/V4L2/service/serial/motor/firmware/runtime-config actions. Pi build and Pi runtime are deferred and must be reported as unverified.
- The active tree has no `.git`. Do not run commit commands. Each task ends with a checkpoint: targeted build/test output. Append `TASKS_LOG.md` only at the end; never rewrite history.
- Keep verification categories separate: static, unit, integration/parity, host build, Windows UI runtime, Pi build, hardware camera, robot-level. 24+ FPS is not proven by this plan.
- Host commands (run from the active `native-cpp` directory; build dir from M1–M3). **PATH is part of the test recipe:** prepend `C:\msys64\ucrt64\bin` and remove every `C:\msys64\mingw64` entry. Mixing UCRT64 executables with mingw64 OpenCV DLLs aborts with `0xc0000139` entry-point dialogs (`__codecvt_utf8_utf16_base`, `xmlFree`); that is a DLL mismatch, not a test failure.

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + (($env:PATH -split ';' | Where-Object { $_ -and $_ -notmatch 'msys64\\mingw64' }) -join ';')
$build = "C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1"
cmake --build $build --parallel 8
ctest --test-dir $build -R '^performance_metrics$' --output-on-failure
```

A missing CTest target is an error, not a test failure.

Baseline before Task 1: **41/41 host CTest passed**, verified 2026-11-28 with the PATH above (`ctest --test-dir` full run, 26.27 s, including `tracking`, `pi_zmq_loopback`, `opencv_app`). Expected after Task 1: 42 tests, 42 passed.

## Review Focus

These five failure modes are most likely to bite a field user; each is pinned by a test in its owning task:

1. **Absent measurement rendered as zero.** `fps_now`, `fps_ema`, `min-if`, p1-low, CPU/RSS must be absent (`present=false` / `n/a`), not `0`. Task 1 (FPS), Task 2 (resources), Task 3 (line).
2. **One hiccup mistaken for a typical 1% low.** `min` collapses on a single 1000 ms pause while `p1_low_fps_window` stays near the typical level; `M < 100` publishes no p1 keys. Task 1.
3. **Publish failure hidden by counters.** Failed publish increments `publish_failures_run`, does not increment `frames_published_run`, and still records `previous_publish_ms`. Task 2.
4. **Non-Linux resource values leaking as `-1`/`0`.** Without samples, `cpu_percent`/`rss_mb`/`resources_age_ms` are absent and the line prints `cpu=n/a rss=n/a`. Tasks 2 and 3.
5. **Terminal line flooding or hot-path cost.** At most one line per second, including after a stall; nothing is formatted on non-due frames. Tasks 3 and 4.

## File Structure

| Path | Action | Responsibility |
|---|---|---|
| `src/pi_camera/performance_metrics.hpp` | create | `PerformanceSnapshot`, `PerformanceMetrics`, `PerformanceReporter`, `format_performance_line` |
| `src/pi_camera/performance_metrics.cpp` | create | metric math, ring buffer, reporter cadence, line formatting |
| `src/pi_camera/service_main.cpp` | modify | feed metrics, build `performance` JSON, `--no-perf-line`, test-state counters |
| `src/CMakeLists.txt` | modify | add source to `camera_pi_logic`, register `performance_metrics` test |
| `tests/pi_camera/performance_metrics_test.cpp` | create | Tasks 1–3 unit/contract tests |
| `tests/integration/pi_zmq_loopback_test.cpp` | modify | Task 4 status fields, second-frame FPS, line rate, 1-frame run |
| `tests/laptop/status_panel_client_test.cpp` | modify | Task 4 parser regression fixture with new keys |
| `docs/ARCHITECTURE.md` | modify | M4 module and wire semantics |
| `docs/VERIFICATION.md` | modify | M4 verification record |
| `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` | append | dated M4 addendum only |
| `TASKS_LOG.md` | append only at end | implementation evidence |

---

### Task 1: Metrics core — dt, FPS, missed estimate, 1% low

**Files:**
- Create: `src/pi_camera/performance_metrics.hpp`, `src/pi_camera/performance_metrics.cpp`
- Create: `tests/pi_camera/performance_metrics_test.cpp`
- Modify: `src/CMakeLists.txt` (add source at lines 65–69; add test target after line 83)

**Interfaces:**
- Consumes: C++20 standard library only.
- Produces:

```cpp
namespace camera_cpp {

using PerfClock = std::chrono::steady_clock;
using PerfTimePoint = PerfClock::time_point;

struct PerformanceSnapshot {
    std::optional<double> fps_now;
    std::optional<double> fps_ema;
    std::optional<double> minimum_inter_frame_fps_run;
    std::optional<double> p1_low_fps_window;
    std::optional<std::uint64_t> p1_low_window_samples;
    std::optional<double> inter_frame_ms;
    std::optional<double> camera_read_ms;
    double average_fps_run = 0.0;
    double vision_processing_ms = 0.0;
    std::uint64_t estimated_missed_frame_periods = 0;
    std::uint64_t frames_processed_run = 0;
};

class PerformanceMetrics {
public:
    explicit PerformanceMetrics(PerfTimePoint started);
    void on_frame_read(PerfTimePoint now, double camera_read_ms, double negotiated_fps);
    void on_frame_tracked(double vision_processing_ms);
    PerformanceSnapshot snapshot(PerfTimePoint now) const;
    float legacy_fps() const;
    std::uint64_t frames_processed() const;
};

constexpr std::size_t kPerformanceWindowSamples = 3000;
constexpr std::uint64_t kPerformanceWindowMinSamples = 100;
}
```

- Semantics:
  - `on_frame_read`: `++frames_processed_run`; store `camera_read_ms`; with a previous read and `dt > 0`, insert `dt` (ms, float) into the ring, set `fps_now = 1000/dt`, `inter_frame_ms = dt`, update `min`, update EMA (`first = instant`, else `0.82*prev + 0.18*instant`), and add `max(0, ceil(dt/expected)-1)` to `estimated_missed_frame_periods` when `dt > 1.5*expected`. `expected = 1000 / (negotiated_fps > 0 ? negotiated_fps : 30.0)`.
  - `snapshot`: `average_fps_run = frames_processed / max((now - started) in seconds, 1e-6)`; `p1` computed only when `M = min(frames_processed - 1, 3000) >= 100`, with `k = max(1, ceil(0.01*M))`, `k` largest `dt` selected via `std::nth_element`, mean of those `k`, `p1_low_fps_window = 1000 / mean`, `p1_low_window_samples = M`.
  - Ring is a circular `std::array<float, 3000>`; `M` counts valid entries (grows to 3000, then stays).
  - `legacy_fps()` returns `static_cast<float>(fps_ema_)`, or `0.0F` before the second sample.
  - Saturating `uint64` increments for `estimated_missed_frame_periods`; counters are never `int`.

- [ ] **Step 1: Write the failing core tests**

Create `tests/pi_camera/performance_metrics_test.cpp`:

```cpp
#include "pi_camera/performance_metrics.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

#include "../test_checks.hpp"

using namespace camera_cpp;
using std::chrono::milliseconds;

namespace {
PerfTimePoint at_ms(long long ms) { return PerfTimePoint{} + milliseconds(ms); }

PerformanceMetrics make_steady(long long step_ms, int frames) {
    PerformanceMetrics m(PerfTimePoint{});
    for (int i = 0; i < frames; ++i) {
        m.on_frame_read(at_ms(step_ms * i), 4.0, 30.0);
    }
    return m;
}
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

    return 0;
}
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir $build -R '^performance_metrics$' --output-on-failure`
Expected: FAIL — no test target / `performance_metrics.hpp` missing.

- [ ] **Step 3: Implement the header and core**

Declare exactly the interface above in `performance_metrics.hpp`. In `performance_metrics.cpp` implement `on_frame_read`, `on_frame_tracked`, `snapshot`, `legacy_fps`, `frames_processed`. For p1, copy the valid ring entries into a local `std::array<float, kPerformanceWindowSamples>` scratch, call `std::nth_element(scratch.begin(), scratch.begin() + (M - k), scratch.begin() + M)`, then sum the last `k` entries. No allocation, no sort. Add the source to `camera_pi_logic` and register:

```cmake
add_executable(kCameraCppPerformanceMetricsTest ../tests/pi_camera/performance_metrics_test.cpp)
target_link_libraries(kCameraCppPerformanceMetricsTest PRIVATE camera_pi_logic)
add_test(NAME performance_metrics COMMAND kCameraCppPerformanceMetricsTest)
```

- [ ] **Step 4: Run the test to verify it passes**

Run: `cmake --build $build --parallel 8`, then
`ctest --test-dir $build -R '^(performance_metrics|status_builder)$' --output-on-failure`
Expected: 2/2 passed.

- [ ] **Step 5: Checkpoint**

Record build output and test counts. Do not touch `TASKS_LOG.md` yet.

---

### Task 2: Run counters, publish/cycle timing, resource snapshot

**Files:**
- Modify: `src/pi_camera/performance_metrics.hpp`, `src/pi_camera/performance_metrics.cpp`
- Modify: `tests/pi_camera/performance_metrics_test.cpp`

**Interfaces:**
- Consumes: Task 1 types and `PerformanceMetrics`.
- Produces (added to `PerformanceSnapshot`):

```cpp
std::optional<double> previous_frame_cycle_ms;
std::optional<double> previous_publish_ms;
double average_publish_fps_run = 0.0;
std::uint64_t publish_failures_run = 0;
std::uint64_t frames_published_run = 0;
std::optional<double> cpu_percent;
std::optional<double> rss_mb;
std::optional<double> resources_age_ms;
```

- Produces (added to `PerformanceMetrics`):

```cpp
void on_frame_published(bool ok, double publish_ms);
void on_frame_cycle(double cycle_ms);
void on_resource_sample(PerfTimePoint now, std::optional<double> cpu_percent,
                        std::optional<double> rss_mb);
std::uint64_t frames_published() const;
```

- Semantics:
  - `on_frame_published`: `ok` increments `frames_published_run`; `!ok` increments `publish_failures_run`; always stores `last_publish_ms_`.
  - `on_frame_cycle`: stores `last_cycle_ms_`.
  - `snapshot`: `previous_publish_ms`/`previous_frame_cycle_ms` expose the last completed values (one-frame lag when called before the current publish/cycle, by design); `average_publish_fps_run = frames_published / max(elapsed, 1e-6)` always has a value (`0` on the first build).
  - `on_resource_sample`: updates `last_resource_time_`; `rss` updates when provided; `cpu` updates when provided; `nullopt` leaves the previous value absent/unchanged. `resources_age_ms = now - last_resource_time_` only when a sample exists. Never store `-1`.

- [ ] **Step 1: Write the failing tests**

Append to `tests/pi_camera/performance_metrics_test.cpp` before `return 0;`:

```cpp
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
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir $build -R '^performance_metrics$' --output-on-failure`
Expected: FAIL — methods/fields missing.

- [ ] **Step 3: Implement publish/cycle/resource state**

Add the fields and methods exactly as declared. `snapshot` maps `last_publish_ms_`/`last_cycle_ms_` to the `previous_*` optionals. Store `last_resource_time_` as `std::optional<PerfTimePoint>`.

- [ ] **Step 4: Run the test to verify it passes**

Run: `cmake --build $build --parallel 8`, then
`ctest --test-dir $build -R '^(performance_metrics|status_builder)$' --output-on-failure`
Expected: 2/2 passed.

- [ ] **Step 5: Checkpoint**

Record output. No documentation updates yet.

---

### Task 3: Terminal line formatter and 1 Hz reporter

**Files:**
- Modify: `src/pi_camera/performance_metrics.hpp`, `src/pi_camera/performance_metrics.cpp`
- Modify: `tests/pi_camera/performance_metrics_test.cpp`

**Interfaces:**
- Consumes: `PerformanceSnapshot`.
- Produces:

```cpp
std::string format_performance_line(const PerformanceSnapshot& snapshot);

class PerformanceReporter {
public:
    using Sink = std::function<void(std::string_view)>;
    explicit PerformanceReporter(
        PerfTimePoint started,
        Sink sink = {},
        std::chrono::milliseconds period = std::chrono::milliseconds(1000));
    bool maybe_report(PerfTimePoint now, const PerformanceSnapshot& snapshot);
};
```

- Semantics:
  - Empty sink writes `line << '\n'` to `std::cout`; injected sink receives the line without newline. Formatting happens only when due.
  - First report at `started + period`; after reporting, `next_due_ = now + period` (no catch-up burst after a stall).
  - Exact format from Global Constraints. `avg` and `vision_ms` always print a number; every unavailable optional prints `n/a`. CPU/RSS `n/a` when absent.
  - Counters format as unsigned decimal (test max `uint64`).

- [ ] **Step 1: Write the failing tests**

Append before `return 0;`:

```cpp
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
```

Add `#include <vector>` and `#include <string_view>` to the test.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir $build -R '^performance_metrics$' --output-on-failure`
Expected: FAIL — `format_performance_line`/`PerformanceReporter` missing.

- [ ] **Step 3: Implement formatter and reporter**

Use `std::ostringstream` with `std::fixed << std::setprecision(1)` only when due. CPU appends `%`, RSS appends `MB`; `n/a` otherwise. Reporter holds `started_`, `next_due_ = started_ + period`, `period_`, `sink_`.

- [ ] **Step 4: Run the test to verify it passes**

Run: `cmake --build $build --parallel 8`, then
`ctest --test-dir $build -R '^(performance_metrics|status_builder)$' --output-on-failure`
Expected: 2/2 passed.

- [ ] **Step 5: Checkpoint**

Record output.

---

### Task 4: Wire into `camera_service`, JSON contract and loopback checks

**Files:**
- Modify: `src/pi_camera/service_main.cpp`
- Modify: `tests/integration/pi_zmq_loopback_test.cpp`
- Modify: `tests/laptop/status_panel_client_test.cpp`

**Interfaces:**
- Consumes: all Task 1–3 APIs.
- Produces: additive `performance` JSON keys from spec §6; `--no-perf-line`; test-state counters; terminal line.

- [ ] **Step 1: Add failing integration assertions**

In `pi_zmq_loopback_test.cpp`:

1. After the first status parse (current lines 161–167), assert:
```cpp
CAMERA_TEST_CHECK(status.contains("performance"));
const json& perf = status.at("performance");
CAMERA_TEST_CHECK(perf.at("frames_processed_run").get<std::uint64_t>() >= 1);
CAMERA_TEST_CHECK(perf.at("average_fps_run").get<double>() >= 0.0);
CAMERA_TEST_CHECK(perf.at("vision_processing_ms").get<double>() >= 0.0);
CAMERA_TEST_CHECK(perf.at("camera_read_ms").get<double>() >= 0.0);
CAMERA_TEST_CHECK(perf.contains("average_publish_fps_run"));
CAMERA_TEST_CHECK(perf.contains("publish_failures_run"));
CAMERA_TEST_CHECK(perf.contains("frames_published_run"));
```
2. Before `zmq_close(video)` receive a second multipart status and assert:
```cpp
zmq_msg_t image2, status2;
zmq_msg_init(&image2); zmq_msg_init(&status2);
CAMERA_TEST_CHECK(zmq_recvmsg(video, &image2, 0) >= 0);
CAMERA_TEST_CHECK(zmq_recvmsg(video, &status2, 0) >= 0);
const std::string status2_text(static_cast<const char*>(zmq_msg_data(&status2)), zmq_msg_size(&status2));
const json second = json::parse(status2_text);
CAMERA_TEST_CHECK(second.at("performance").at("fps_now").get<double>() > 0.0);
CAMERA_TEST_CHECK(second.at("performance").at("fps_ema").get<double>() > 0.0);
CAMERA_TEST_CHECK(!second.at("performance").contains("p1_low_fps_window")); // M < 100
zmq_msg_close(&image2); zmq_msg_close(&status2);
```
3. After `service_thread.join()` count terminal lines in `service_log`:
```cpp
std::ifstream perf_in(service_log);
const std::string perf_text((std::istreambuf_iterator<char>(perf_in)), std::istreambuf_iterator<char>());
std::size_t perf_lines = 0;
for (std::size_t pos = 0; (pos = perf_text.find("PI fps now=", pos)) != std::string::npos; pos += 11) ++perf_lines;
CAMERA_TEST_CHECK(perf_lines >= 1);
CAMERA_TEST_CHECK(perf_lines <= 11); // ~10 s run at 50 ms/frame, <= 1 line/s
```
4. Before `fs::remove_all`, run a 1-frame service and assert exit code 0:
```cpp
const fs::path one_dir = dir / "one";
fs::create_directories(one_dir, ec);
const std::string one_command =
    std::string("\"") + CAMERA_SERVICE_PATH + "\""
    " --fake-camera --bind-host 127.0.0.1 --laptop-ip 127.0.0.1"
    " --port-video 15556 --port-colors 15558 --cam-settings-port 15560"
    " --no-serial --gates-file \"" + (one_dir / "saved_gates.json").string() + "\""
    " --max-frames 1 --frame-delay-ms 0 > \"" + (one_dir / "service.log").string() + "\" 2>&1";
CAMERA_TEST_CHECK(std::system(("\"" + one_command + "\"").c_str()) == 0);
```
5. In `status_panel_client_test.cpp`, add `"fps_now": 12.5, "p1_low_fps_window": 8.0, "camera_read_ms": 9.0` to the existing valid `performance` fixture near line 68 and assert `average_fps_run` is still `11.5` (unknown-to-M1 keys are ignored). This is a regression guard; it passes once the fixture is edited.

- [ ] **Step 2: Run the loopback test to verify it fails**

Run: `ctest --test-dir $build -R '^pi_zmq_loopback$' --output-on-failure`
Expected: FAIL — `performance` keys missing / no `PI fps now=` line.

- [ ] **Step 3: Wire the service**

In `service_main.cpp`:

1. Include `"performance_metrics.hpp"`. Add help text `--no-perf-line` and a parse branch setting `bool no_perf_line = false;`.
2. Remove only the metric locals at lines 529–535 and 538–539 (`fps`, `min_fps`, `last_inter_frame_ms`, `last_frame_cycle_ms`, `estimated_missed_frame_periods`, `frames_processed`, `frames_published`, `process_cpu_percent`, `process_rss_mb`) and `have_previous_frame` (lines 528, 566; no longer used). Keep `last_heartbeat`, `previous`, `next_frame`, `previous_resources`, `previous_resource_sample_time`. Add:
```cpp
PerformanceMetrics metrics(service_started);
PerformanceReporter reporter(service_started);
```
3. Loop condition and counters: `while (max_frames == 0 || metrics.frames_processed() < static_cast<std::uint64_t>(max_frames))`; remove `++frames_processed`.
4. After the successful read and `now`:
```cpp
metrics.on_frame_read(now, std::chrono::duration<double, std::milli>(now - read_start).count(),
                      frame.negotiated.fps);
```
5. After `tracking.track` and `stage_times` are available: `metrics.on_frame_tracked(stage_times.total_ms);`
6. Build status with `metrics.legacy_fps()` instead of the local `fps`.
7. Replace the `performance` JSON block with:
```cpp
const PerformanceSnapshot perf = metrics.snapshot(now);
nlohmann::json performance = {
    {"average_fps_run", perf.average_fps_run},
    {"average_publish_fps_run", perf.average_publish_fps_run},
    {"vision_processing_ms", perf.vision_processing_ms},
    {"estimated_missed_frame_periods", perf.estimated_missed_frame_periods},
    {"publish_failures_run", perf.publish_failures_run},
    {"frames_processed_run", perf.frames_processed_run},
    {"frames_published_run", perf.frames_published_run},
};
const auto put = [&](const char* key, const auto& value) {
    if (value.has_value()) performance[key] = *value;
};
put("fps_now", perf.fps_now);
put("fps_ema", perf.fps_ema);
put("minimum_inter_frame_fps_run", perf.minimum_inter_frame_fps_run);
put("p1_low_fps_window", perf.p1_low_fps_window);
put("p1_low_window_samples", perf.p1_low_window_samples);
put("inter_frame_ms", perf.inter_frame_ms);
put("previous_frame_cycle_ms", perf.previous_frame_cycle_ms);
put("camera_read_ms", perf.camera_read_ms);
put("previous_publish_ms", perf.previous_publish_ms);
put("cpu_percent", perf.cpu_percent);
put("rss_mb", perf.rss_mb);
put("resources_age_ms", perf.resources_age_ms);
status["performance"] = std::move(performance);
```
The `put` lambda works for `std::optional` of `double` and `std::uint64_t`.
8. Publish with timing:
```cpp
const auto publish_start = std::chrono::steady_clock::now();
const bool publish_ok = publish_status_video(publisher, frame.processing_frame, status);
metrics.on_frame_published(publish_ok, std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - publish_start).count());
```
9. Replace `last_frame_cycle_ms` assignment with `metrics.on_frame_cycle(...)` using `read_start` to now.
10. Resource sampling: pass `std::optional<double>` values (`cpu` only when the delta pair exists, `rss` only when `>= 0`) to `metrics.on_resource_sample(resource_sample_time, cpu, rss)`; remove `process_cpu_percent`/`process_rss_mb`.
11. Test-state: `snapshot["frames"] = metrics.frames_processed(); snapshot["published"] = metrics.frames_published(); snapshot["fps"] = metrics.legacy_fps();`; keep `snapshot["performance"] = status["performance"]`.
12. Before `next_frame` and `sleep_until`:
```cpp
if (!no_perf_line) reporter.maybe_report(std::chrono::steady_clock::now(), perf);
```
13. Final return keeps the existing gate and only swaps the counters:
```cpp
if (once || max_frames > 0) {
    return metrics.frames_processed() > 0 && metrics.frames_published() > 0 ? 0 : 1;
}
```
Do not drop the `once || max_frames > 0` condition.

- [ ] **Step 4: Run targeted tests to verify pass**

Run:
`ctest --test-dir $build -R '^(performance_metrics|pi_zmq_loopback|status_panel_client|status_builder|capture_config|downscale_reuse)$' --output-on-failure`
Expected: all passed.

- [ ] **Step 5: Full host regression**

Run: `ctest --test-dir $build --output-on-failure`
Expected: 42/42 passed (record exact count/OS/compiler/CMake). If any pre-existing failure appears, stop and report it; do not mask it.

- [ ] **Step 6: Checkpoint**

Record targeted and full results. No docs yet.

---

### Task 5: Documentation, M4 addendum, evidence log

**Files:**
- Modify: `docs/ARCHITECTURE.md` (append after the M3 section at line 94)
- Modify: `docs/VERIFICATION.md` (append M4 section after line 285)
- Modify: `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` (append at end)
- Modify: `TASKS_LOG.md` (append only)

**Interfaces:**
- Consumes: Task 4 evidence (commands, counts, host results).
- Produces: durable documentation and verification record.

- [ ] **Step 1: Document the module**

Append to `docs/ARCHITECTURE.md` a section `## M4 Pi performance telemetry - 2026-11-28` stating: `PerformanceMetrics` owns all metric state in `camera_pi_logic`; `service_main` feeds timestamps and publishes an additive `performance` JSON; unavailable metrics are absent (not `0`/`-1`); terminal line format and ≤1 Hz cadence; legacy root `fps` unchanged; Pi runtime still unverified.

- [ ] **Step 2: Record verification**

Append to `docs/VERIFICATION.md` a section `## M4 pi-performance-telemetry - 2026-11-28` with: spec/plan paths and spec SHA, host build/test commands, targeted and full CTest results, explicit statement that Pi build/runtime, hardware camera, thermal and 24+ FPS are **unverified**, and that a 10 s fake-camera loopback is not a sustained Pi measurement.

- [ ] **Step 3: Add the dated plan addendum**

Append to `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md`:

```markdown
## M4 addendum - 2026-11-28

M4 `pi-performance-telemetry` implements the measurement basis for Task 3
(profiling) without closing its checkboxes. Spec:
`docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md` (APPROVED).
Plan: `docs/superpowers/plans/2026-11-28-m4-pi-performance-telemetry.md`.
Task 3 steps 2 and 4 still require real Pi profiling and sustained measurement.
```

- [ ] **Step 4: Run final verification**

Run: `cmake --build $build --parallel 8`, then `ctest --test-dir $build --output-on-failure`. Record exact results. Confirm no changes to `saved_gates.json`, `saved_gates.json.bak`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`, `FIX_LOG.md`, or any other plan.

- [ ] **Step 5: Append `TASKS_LOG.md`**

Append one dated M4 entry: spec/plan paths and SHA, files changed, host commands and results, targeted/full test counts, and the unverified list (Pi build, Pi runtime, hardware camera, thermal, 24+ FPS). Do not rewrite existing entries.

- [ ] **Step 6: Final checkpoint**

Report: coverage categories separately; host build/CTest evidence; remaining unverified items; no Pi/network/runtime actions performed.
