#include "ui_status.hpp"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace camera_cpp::laptop {
namespace {

std::string number_or_na(const std::optional<float>& value, const char* suffix, int precision = 1) {
    if (!value.has_value()) return "N/A";
    char text[64] = {};
    std::snprintf(text, sizeof(text), "%.*f%s", precision, static_cast<double>(*value), suffix);
    return text;
}

std::string count_or_na(const std::optional<std::uint64_t>& value, const char* suffix = "") {
    if (!value.has_value()) return "N/A";
    return std::to_string(*value) + suffix;
}

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

std::string metric(const char* label, const std::string& value) {
    return std::string("PI ") + label + " " + value;
}

} // namespace

PiUiStatus make_pi_ui(const ParsedStatus& status, bool has_status, double age_seconds) {
    PiUiStatus ui;
    if (!has_status) {
        ui.header = "PI: UNAVAILABLE";
        return ui;
    }
    if (!status.valid) {
        ui.header = "PI: INVALID";
        return ui;
    }
    if (status.stale || age_seconds > 2.0) {
        char text[64] = {};
        std::snprintf(text, sizeof(text), "PI: STALE age=%.1fs", age_seconds);
        ui.header = text;
        return ui;
    }

    ui.header = status.src.empty() ? "PI OK" : "PI " + status.src + " OK";
    const auto& perf = status.performance;
    ui.metrics[0] = metric("NOW", number_or_na(perf.fps_now, " fps"));
    ui.metrics[1] = metric("EMA", number_or_na(perf.fps_ema, " fps"));
    ui.metrics[2] = metric("AVG", number_or_na(perf.average_fps_run, " fps"));
    ui.metrics[3] = metric("MIN IF", number_or_na(perf.minimum_inter_frame_fps_run, " fps"));
    if (perf.p1_low_fps_window.has_value()) {
        char samples[48] = {};
        std::snprintf(samples, sizeof(samples), " n=%s",
                      count_or_na(perf.p1_low_window_samples).c_str());
        ui.metrics[4] = metric("P1 LOW", number_or_na(perf.p1_low_fps_window, " fps") + samples);
    } else {
        ui.metrics[4] = metric("P1 LOW", "N/A");
    }
    ui.metrics[5] = metric("READ", number_or_na(perf.camera_read_ms, " ms"));
    ui.metrics[6] = metric("VISION", number_or_na(perf.vision_processing_ms, " ms"));
    ui.metrics[7] = metric("PUB", number_or_na(perf.previous_publish_ms, " ms"));
    ui.metrics[8] = metric("CYCLE", number_or_na(perf.previous_frame_cycle_ms, " ms"));
    ui.metrics[9] = metric("MISSED", count_or_na(perf.estimated_missed_frame_periods));
    ui.metrics[10] = metric("PUB AVG", number_or_na(perf.average_publish_fps_run, " fps"));
    ui.metrics[11] = metric("FAIL", count_or_na(perf.publish_failures_run));
    if (perf.frames_processed_run.has_value() && perf.frames_published_run.has_value()) {
        ui.metrics[12] = metric("FR", count_or_na(perf.frames_processed_run) + "/" +
                                        count_or_na(perf.frames_published_run));
    } else {
        ui.metrics[12] = metric("FR", "N/A");
    }
    ui.metrics[13] = metric("CPU", number_or_na(perf.cpu_percent, "%"));
    ui.metrics[14] = metric("RSS", number_or_na(perf.rss_mb, " MB"));
    ui.metrics[15] = metric("RES AGE", count_or_na(perf.resources_age_ms, " ms"));

    if (!status.field_region.present) {
        ui.field = "PI FIELD UNAVAILABLE";
    } else if (status.field_region.state.empty()) {
        ui.field = "PI FIELD N/A";
    } else {
        ui.field = "PI FIELD " + upper(status.field_region.state) +
                   " cov=" + number_or_na(status.field_region.coverage, "%") +
                   " m=" + count_or_na(status.field_region.boundary_margin_px);
    }

    bool any_fragments = false;
    for (std::size_t i = 0; i < status.fragments_present.size(); ++i) {
        any_fragments = any_fragments || status.fragments_present[i] ||
                        status.fragment_count[i].has_value();
    }
    if (!any_fragments) {
        ui.fragments = "PI FRAG UNAVAILABLE";
    } else {
        ui.fragments = "PI FRAG G1:" + count_or_na(status.fragment_count[0]) +
                       " G2:" + count_or_na(status.fragment_count[1]) +
                       " G3:" + count_or_na(status.fragment_count[2]);
    }

    if (!status.vision_timing.present) {
        ui.timing = "PI TIMING UNAVAILABLE";
    } else {
        ui.timing = "PI TIMING total=" + number_or_na(status.vision_timing.total_ms, " ms");
        ui.stages = "cvt=" + number_or_na(status.vision_timing.color_conversion_ms, "ms") +
                    " roi=" + number_or_na(status.vision_timing.field_region_ms, "ms") +
                    " mask=" + number_or_na(status.vision_timing.mask_ms, "ms") +
                    " ccl=" + number_or_na(status.vision_timing.connected_components_ms, "ms") +
                    " clust=" + number_or_na(status.vision_timing.cluster_ms, "ms");
    }
    return ui;
}

PcUiStatus make_pc_ui(bool paused, bool has_recent_frame, double now_fps, double avg_fps,
                      bool has_avg) {
    PcUiStatus ui;
    if (paused) {
        ui.now = "PC UI NOW PAUSED";
        ui.avg = "PC UI AVG PAUSED";
        return ui;
    }
    if (!has_recent_frame) {
        ui.now = "PC UI NOW N/A";
        ui.avg = "PC UI AVG N/A";
        return ui;
    }
    char now[64] = {};
    char avg[64] = {};
    std::snprintf(now, sizeof(now), "PC UI NOW %.1f fps", now_fps);
    ui.now = now;
    if (!has_avg) {
        ui.avg = "PC UI AVG N/A";
        return ui;
    }
    std::snprintf(avg, sizeof(avg), "PC UI AVG %.1f fps", avg_fps);
    ui.avg = avg;
    return ui;
}

} // namespace camera_cpp::laptop
