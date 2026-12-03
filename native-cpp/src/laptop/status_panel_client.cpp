#include "laptop/status_panel_client.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

#include "nlohmann/json.hpp"
#include "laptop/robot_pose_status_parser.hpp"

namespace camera_cpp::laptop {
namespace {

using json = nlohmann::json;

// Читает булево поле, подменяя отсутствие или неверный тип значением по умолчанию.
bool read_bool(const json& object, const char* key, bool fallback = false) {
    const auto it = object.find(key);
    return it != object.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

// Читает числовое поле, отбрасывая нечисловые, нефинальные и не представимые во float значения.
float read_float(const json& object, const char* key, float fallback = 0.0F) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return fallback;
    const double value = it->get<double>();
    constexpr double k_float_max = static_cast<double>(std::numeric_limits<float>::max());
    if (!std::isfinite(value) || value < -k_float_max || value > k_float_max) return fallback;
    return static_cast<float>(value);
}

// Читает строковое поле, подменяя отсутствие или неверный тип значением по умолчанию.
std::string read_string(const json& object, const char* key, const std::string& fallback) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : fallback;
}

std::optional<std::string> read_optional_string(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return std::nullopt;
    return it->get<std::string>();
}

// Читает опциональное конечное число в [min_value, max_value]; иначе nullopt.
std::optional<float> read_optional_float(const json& object, const char* key, float min_value,
                                         float max_value = std::numeric_limits<float>::max()) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return std::nullopt;
    const double value = it->get<double>();
    if (!std::isfinite(value) || value < static_cast<double>(min_value) ||
        value > static_cast<double>(max_value)) {
        return std::nullopt;
    }
    return static_cast<float>(value);
}

// Читает опциональное целое в [min_value, max_value]; дробные и выход за диапазон — nullopt.
std::optional<int> read_optional_int(const json& object, const char* key, int min_value, int max_value) {
    const auto it = object.find(key);
    if (it == object.end()) return std::nullopt;
    if (it->is_number_unsigned()) {
        const std::uint64_t value = it->get<std::uint64_t>();
        if (value > static_cast<std::uint64_t>(max_value)) return std::nullopt;
        if (min_value > 0 && value < static_cast<std::uint64_t>(min_value)) return std::nullopt;
        return static_cast<int>(value);
    }
    if (!it->is_number_integer()) return std::nullopt;
    const std::int64_t value = it->get<std::int64_t>();
    if (value < min_value || value > max_value) return std::nullopt;
    return static_cast<int>(value);
}

// Читает опциональное неотрицательное целое; отрицательные и дробные — nullopt.
std::optional<std::uint64_t> read_optional_uint64(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) return std::nullopt;
    if (it->is_number_unsigned()) return it->get<std::uint64_t>();
    const std::int64_t value = it->get<std::int64_t>();
    if (value < 0) return std::nullopt;
    return static_cast<std::uint64_t>(value);
}

// Читает размер кадра: конечное число в [0, INT_MAX] с усечением, иначе 0.
int read_frame_dimension(const json& value) {
    if (!value.is_number()) return 0;
    const double number = value.get<double>();
    if (!std::isfinite(number) || number < 0.0 ||
        number > static_cast<double>(std::numeric_limits<int>::max())) {
        return 0;
    }
    return static_cast<int>(number);
}

// Заполняет ворота из JSON; отключённые ворота никогда не сохраняют found/held.
void read_gate(const json& object, GateStatusView& gate) {
    if (const auto id = read_optional_int(object, "id", 0, std::numeric_limits<int>::max())) {
        gate.id = *id;
    }
    gate.enabled = read_bool(object, "enabled");
    gate.role = read_string(object, "role", "unset");
    gate.angle_deg = read_float(object, "angle");
    gate.area_px = read_float(object, "area");
    if (gate.area_px <= 0.0F) gate.area_px = read_float(object, "area_px");
    gate.dist_cm = read_float(object, "dist_cm");
    gate.dist_reliable = read_bool(object, "dist_reliable");
    gate.found = read_bool(object, "found") && gate.enabled;
    gate.held = read_bool(object, "held") && gate.enabled;
    if (!gate.enabled) {
        gate.angle_deg = 0.0F;
        gate.area_px = 0.0F;
        gate.dist_cm = 0.0F;
        gate.dist_reliable = false;
    }
}

// Читает метрику фрагмента: отсутствие допустимо, присутствие требует валидного значения.
bool read_fragment_metric(const json& object, const char* key, std::optional<float>& out) {
    out = read_optional_float(object, key, 0.0F);
    return out.has_value() || !object.contains(key);
}

// Разбирает один фрагмент; nullopt отбрасывает только этот элемент массива.
std::optional<GateFragmentStatus> read_gate_fragment(const json& value, int frame_w, int frame_h) {
    if (!value.is_object()) return std::nullopt;
    const auto x = read_optional_int(value, "x", 0, std::numeric_limits<int>::max());
    const auto y = read_optional_int(value, "y", 0, std::numeric_limits<int>::max());
    const auto w = read_optional_int(value, "w", 0, std::numeric_limits<int>::max());
    const auto h = read_optional_int(value, "h", 0, std::numeric_limits<int>::max());
    if (!x || !y || !w || !h || *w <= 0 || *h <= 0) return std::nullopt;
    // Границы кадра проверяем только при обоих положительных измерениях.
    if (frame_w > 0 && frame_h > 0 &&
        (static_cast<std::int64_t>(*x) + static_cast<std::int64_t>(*w) > frame_w ||
         static_cast<std::int64_t>(*y) + static_cast<std::int64_t>(*h) > frame_h)) {
        return std::nullopt;
    }
    GateFragmentStatus fragment;
    fragment.x = *x;
    fragment.y = *y;
    fragment.w = *w;
    fragment.h = *h;
    if (!read_fragment_metric(value, "area_px", fragment.area_px) ||
        !read_fragment_metric(value, "cx", fragment.cx) ||
        !read_fragment_metric(value, "cy", fragment.cy)) {
        return std::nullopt;
    }
    return fragment;
}

// Заполняет фрагменты ворот; битые fragments/fragment_count не инвалидируют gate.
void read_gate_fragments(const json& object, std::size_t index, ParsedStatus& result) {
    result.fragment_count[index] =
        read_optional_int(object, "fragment_count", 0, std::numeric_limits<int>::max());
    const auto fragments = object.find("fragments");
    if (fragments == object.end() || !fragments->is_array()) return;
    result.fragments_present[index] = true;
    for (const auto& element : *fragments) {
        if (auto fragment = read_gate_fragment(element, result.frame_wh[0], result.frame_wh[1])) {
            result.gate_fragments[index].push_back(*fragment);
        }
    }
}

} // namespace

// Разбирает статус Pi без исключений: неверный JSON просто помечается невалидным.
ParsedStatus parse_status_payload(std::string_view text,
                                  std::chrono::steady_clock::time_point received_at,
                                  std::chrono::steady_clock::time_point now,
                                  double stale_seconds) {
    ParsedStatus result;
    const json document = json::parse(text.begin(), text.end(), nullptr, false);
    if (document.is_discarded() || !document.is_object()) return result;

    const auto frame_wh = document.find("frame_wh");
    if (frame_wh != document.end() && frame_wh->is_array() && frame_wh->size() >= 2) {
        result.frame_wh[0] = read_frame_dimension((*frame_wh)[0]);
        result.frame_wh[1] = read_frame_dimension((*frame_wh)[1]);
    }

    const auto gates_it = document.find("gates");
    if (gates_it != document.end() && gates_it->is_object()) {
        for (std::size_t index = 0; index < result.gates.size(); ++index) {
            auto& gate = result.gates[index];
            gate.id = static_cast<int>(index) + 1;
            const auto it = gates_it->find(std::to_string(gate.id));
            if (it != gates_it->end() && it->is_object()) {
                read_gate(*it, gate);
                read_gate_fragments(*it, index, result);
            }
        }
    }
    result.fps = read_float(document, "fps");
    result.src = read_string(document, "src", "");

    const auto field_region = document.find("field_region");
    if (field_region != document.end() && field_region->is_object()) {
        auto& field = result.field_region;
        field.present = true;
        field.enabled = read_bool(*field_region, "enabled");
        field.valid = read_bool(*field_region, "valid");
        field.state = read_string(*field_region, "state", "");
        field.coverage = read_optional_float(*field_region, "coverage", 0.0F, 1.0F);
        field.lab_a_mode = read_optional_int(*field_region, "lab_a_mode", -1, 255);
        field.lab_b_mode = read_optional_int(*field_region, "lab_b_mode", -1, 255);
        field.boundary_margin_px =
            read_optional_int(*field_region, "boundary_margin_px", 0, std::numeric_limits<int>::max());
        field.candidate_pixels = read_optional_int(*field_region, "candidate_pixels", 0,
                                                   std::numeric_limits<int>::max());
        field.processing_width = read_optional_int(*field_region, "processing_width", 1,
                                                   std::numeric_limits<int>::max());
        field.processing_height = read_optional_int(*field_region, "processing_height", 1,
                                                    std::numeric_limits<int>::max());
        const auto order = read_optional_string(*field_region, "color_order");
        if (order && (*order == "BGR" || *order == "RGB")) field.color_order = order;
    }

    const auto vision_timing = document.find("vision_timing_ms");
    if (vision_timing != document.end() && vision_timing->is_object()) {
        auto& timing = result.vision_timing;
        timing.present = true;
        timing.color_conversion_ms = read_optional_float(*vision_timing, "color_conversion", 0.0F);
        timing.field_region_ms = read_optional_float(*vision_timing, "field_region", 0.0F);
        timing.mask_ms = read_optional_float(*vision_timing, "mask", 0.0F);
        timing.connected_components_ms = read_optional_float(*vision_timing, "connected_components", 0.0F);
        timing.cluster_ms = read_optional_float(*vision_timing, "cluster", 0.0F);
        timing.total_ms = read_optional_float(*vision_timing, "total", 0.0F);
    }

    const auto performance = document.find("performance");
    if (performance != document.end() && performance->is_object()) {
        auto& perf = result.performance;
        perf.present = true;
        perf.average_fps_run = read_optional_float(*performance, "average_fps_run", 0.0F);
        perf.minimum_inter_frame_fps_run =
            read_optional_float(*performance, "minimum_inter_frame_fps_run", 0.0F);
        perf.inter_frame_ms = read_optional_float(*performance, "inter_frame_ms", 0.0F);
        perf.previous_frame_cycle_ms = read_optional_float(*performance, "previous_frame_cycle_ms", 0.0F);
        perf.vision_processing_ms = read_optional_float(*performance, "vision_processing_ms", 0.0F);
        perf.estimated_missed_frame_periods =
            read_optional_uint64(*performance, "estimated_missed_frame_periods");
        perf.rss_mb = read_optional_float(*performance, "rss_mb", 0.0F);
        perf.cpu_percent = read_optional_float(*performance, "cpu_percent", 0.0F);
        perf.fps_now = read_optional_float(*performance, "fps_now", 0.0F);
        perf.fps_ema = read_optional_float(*performance, "fps_ema", 0.0F);
        perf.average_publish_fps_run =
            read_optional_float(*performance, "average_publish_fps_run", 0.0F);
        perf.p1_low_fps_window = read_optional_float(*performance, "p1_low_fps_window", 0.0F);
        perf.p1_low_window_samples =
            read_optional_uint64(*performance, "p1_low_window_samples");
        perf.camera_read_ms = read_optional_float(*performance, "camera_read_ms", 0.0F);
        perf.previous_publish_ms =
            read_optional_float(*performance, "previous_publish_ms", 0.0F);
        perf.publish_failures_run = read_optional_uint64(*performance, "publish_failures_run");
        perf.frames_processed_run = read_optional_uint64(*performance, "frames_processed_run");
        perf.frames_published_run = read_optional_uint64(*performance, "frames_published_run");
        perf.resources_age_ms = read_optional_uint64(*performance, "resources_age_ms");
    }

    const auto pose_payload = parse_robot_pose_payload(document);
    result.robot_pose_payload_state = pose_payload.payload_state;
    result.robot_pose = pose_payload.status;

    result.valid = true;
    result.stale = std::chrono::duration<double>(now - received_at).count() > stale_seconds;
    return result;
}

} // namespace camera_cpp::laptop
