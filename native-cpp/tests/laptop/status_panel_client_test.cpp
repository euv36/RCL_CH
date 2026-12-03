// Тест разбора статуса Pi: валидный/битый JSON и контроль устаревания.
#include <chrono>
#include <cmath>
#include <string>

#include "nlohmann/json.hpp"

#include "../test_checks.hpp"
#include "laptop/status_panel_client.hpp"
#include "robot_pose/robot_pose_status_serializer.hpp"

namespace {

using clock = std::chrono::steady_clock;

} // namespace

int main() {
    const auto now = clock::now();

    // Валидный статус: три ворота, отключённые нормализуются в не-найденные.
    const std::string valid = R"({
        "fps": 12.5, "src": "pi", "frame_wh": [640, 360],
        "gates": {
            "1": {"id": 1, "enabled": true, "found": true, "held": false,
                  "angle": 123.5, "area": 456.7, "dist_cm": 148.0,
                  "dist_reliable": true, "role": "ours"},
            "2": {"id": 2, "enabled": false, "found": true, "angle": 99},
            "3": {"id": 3, "enabled": true, "found": false}
        }
    })";
    const auto parsed = camera_cpp::laptop::parse_status_payload(valid, now, now);
    CAMERA_TEST_CHECK(parsed.valid);
    CAMERA_TEST_CHECK(!parsed.stale);
    CAMERA_TEST_CHECK(parsed.fps > 12.4F && parsed.fps < 12.6F);
    CAMERA_TEST_CHECK(parsed.src == "pi");
    CAMERA_TEST_CHECK(parsed.frame_wh[0] == 640);
    CAMERA_TEST_CHECK(parsed.frame_wh[1] == 360);
    CAMERA_TEST_CHECK(parsed.gates[0].found);
    CAMERA_TEST_CHECK(parsed.gates[0].id == 1);
    CAMERA_TEST_CHECK(parsed.gates[0].role == "ours");
    CAMERA_TEST_CHECK(parsed.gates[1].enabled == false);
    CAMERA_TEST_CHECK(parsed.gates[1].found == false);
    CAMERA_TEST_CHECK(parsed.gates[2].id == 3);
    CAMERA_TEST_CHECK(!parsed.gates[2].found);
    // Legacy JSON без diagnostics: секции отсутствуют, а не выглядят как false/0.
    CAMERA_TEST_CHECK(!parsed.field_region.present);
    CAMERA_TEST_CHECK(!parsed.vision_timing.present);
    CAMERA_TEST_CHECK(!parsed.performance.present);

    // Битый и пустой JSON не бросают исключений.
    const auto broken = camera_cpp::laptop::parse_status_payload("{oops", now, now);
    CAMERA_TEST_CHECK(!broken.valid);
    const auto empty = camera_cpp::laptop::parse_status_payload("", now, now);
    CAMERA_TEST_CHECK(!empty.valid);

    // Устаревший статус.
    const auto stale_at = now - std::chrono::seconds(3);
    const auto stale = camera_cpp::laptop::parse_status_payload(valid, stale_at, now, 2.0);
    CAMERA_TEST_CHECK(stale.valid);
    CAMERA_TEST_CHECK(stale.stale);

    // Полный diagnostics payload: типизированные значения трёх секций.
    const std::string diagnostics = R"({
        "fps": 11.5, "src": "pi", "frame_wh": [640, 360],
        "field_region": {"enabled": true, "valid": true, "state": "ok",
            "coverage": 0.51, "lab_a_mode": 120, "lab_b_mode": 140,
            "boundary_margin_px": 24},
        "vision_timing_ms": {"color_conversion": 1.2, "field_region": 2.3,
            "mask": 3.4, "connected_components": 4.5, "cluster": 5.6, "total": 17.0},
        "performance": {"average_fps_run": 11.5, "minimum_inter_frame_fps_run": 9.0,
            "inter_frame_ms": 87.0, "previous_frame_cycle_ms": 90.0,
            "vision_processing_ms": 17.0, "estimated_missed_frame_periods": 2,
            "rss_mb": 81.5, "cpu_percent": 42.0,
            "fps_now": 12.5, "fps_ema": 12.0, "average_publish_fps_run": 10.5,
            "p1_low_fps_window": 8.0, "p1_low_window_samples": 1200,
            "camera_read_ms": 9.0, "previous_publish_ms": 12.0,
            "publish_failures_run": 0, "frames_processed_run": 1000,
            "frames_published_run": 990, "resources_age_ms": 250},
        "gates": {"1": {"id": 1, "enabled": true, "found": true}}
    })";
    const auto diag = camera_cpp::laptop::parse_status_payload(diagnostics, now, now);
    CAMERA_TEST_CHECK(diag.valid);
    CAMERA_TEST_CHECK(diag.field_region.present);
    CAMERA_TEST_CHECK(diag.field_region.enabled);
    CAMERA_TEST_CHECK(diag.field_region.valid);
    CAMERA_TEST_CHECK(diag.field_region.state == "ok");
    CAMERA_TEST_CHECK(diag.field_region.coverage.has_value());
    CAMERA_TEST_CHECK(std::abs(*diag.field_region.coverage - 0.51F) < 0.001F);
    CAMERA_TEST_CHECK(diag.field_region.lab_a_mode == 120);
    CAMERA_TEST_CHECK(diag.field_region.lab_b_mode == 140);
    CAMERA_TEST_CHECK(diag.field_region.boundary_margin_px == 24);
    CAMERA_TEST_CHECK(diag.vision_timing.present);
    CAMERA_TEST_CHECK(diag.vision_timing.total_ms.has_value());
    CAMERA_TEST_CHECK(std::abs(*diag.vision_timing.total_ms - 17.0F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.present);
    CAMERA_TEST_CHECK(diag.performance.estimated_missed_frame_periods == 2);
    CAMERA_TEST_CHECK(diag.performance.average_fps_run.has_value());
    CAMERA_TEST_CHECK(std::abs(*diag.performance.average_fps_run - 11.5F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.fps_now.has_value() &&
                      std::abs(*diag.performance.fps_now - 12.5F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.fps_ema.has_value() &&
                      std::abs(*diag.performance.fps_ema - 12.0F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.average_publish_fps_run.has_value() &&
                      std::abs(*diag.performance.average_publish_fps_run - 10.5F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.p1_low_fps_window.has_value() &&
                      std::abs(*diag.performance.p1_low_fps_window - 8.0F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.p1_low_window_samples == 1200);
    CAMERA_TEST_CHECK(diag.performance.camera_read_ms.has_value() &&
                      std::abs(*diag.performance.camera_read_ms - 9.0F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.previous_publish_ms.has_value() &&
                      std::abs(*diag.performance.previous_publish_ms - 12.0F) < 0.001F);
    CAMERA_TEST_CHECK(diag.performance.publish_failures_run == 0);
    CAMERA_TEST_CHECK(diag.performance.frames_processed_run == 1000);
    CAMERA_TEST_CHECK(diag.performance.frames_published_run == 990);
    CAMERA_TEST_CHECK(diag.performance.resources_age_ms == 250);
    CAMERA_TEST_CHECK(diag.gates[0].found);

    // M4: отсутствие новых ключей — nullopt, а не ноль.
    const auto m4_missing = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 11.5, "src": "pi",
        "performance": {"average_fps_run": 11.5}
    })", now, now);
    CAMERA_TEST_CHECK(m4_missing.valid);
    CAMERA_TEST_CHECK(m4_missing.performance.present);
    CAMERA_TEST_CHECK(m4_missing.performance.average_fps_run.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.fps_now.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.fps_ema.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.average_publish_fps_run.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.p1_low_fps_window.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.p1_low_window_samples.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.camera_read_ms.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.previous_publish_ms.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.publish_failures_run.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.frames_processed_run.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.frames_published_run.has_value());
    CAMERA_TEST_CHECK(!m4_missing.performance.resources_age_ms.has_value());

    // M4: нулевые измеренные значения сохраняются, отрицательные/битые — nullopt.
    const auto m4_values = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 11.5,
        "performance": {"fps_now": -1, "fps_ema": "bad",
            "average_publish_fps_run": -2, "p1_low_fps_window": -3,
            "p1_low_window_samples": -1, "camera_read_ms": -4,
            "previous_publish_ms": -5, "publish_failures_run": 0,
            "frames_processed_run": 0, "frames_published_run": 1.5,
            "resources_age_ms": -6}
    })", now, now);
    CAMERA_TEST_CHECK(m4_values.valid);
    CAMERA_TEST_CHECK(!m4_values.performance.fps_now.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.fps_ema.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.average_publish_fps_run.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.p1_low_fps_window.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.p1_low_window_samples.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.camera_read_ms.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.previous_publish_ms.has_value());
    CAMERA_TEST_CHECK(m4_values.performance.publish_failures_run == 0);
    CAMERA_TEST_CHECK(m4_values.performance.frames_processed_run == 0);
    CAMERA_TEST_CHECK(!m4_values.performance.frames_published_run.has_value());
    CAMERA_TEST_CHECK(!m4_values.performance.resources_age_ms.has_value());

    // M4: p1 low и число сэмплов независимы; legacy root fps не подменяет метрики.
    const auto p1_partial = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 9.75,
        "performance": {"p1_low_fps_window": 8.0}
    })", now, now);
    CAMERA_TEST_CHECK(p1_partial.performance.p1_low_fps_window.has_value());
    CAMERA_TEST_CHECK(!p1_partial.performance.p1_low_window_samples.has_value());
    CAMERA_TEST_CHECK(std::abs(p1_partial.fps - 9.75F) < 0.001F);
    const auto p1_samples_only = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 9.75,
        "performance": {"p1_low_window_samples": 1200, "fps_now": 10.25}
    })", now, now);
    CAMERA_TEST_CHECK(!p1_samples_only.performance.p1_low_fps_window.has_value());
    CAMERA_TEST_CHECK(p1_samples_only.performance.p1_low_window_samples == 1200);
    CAMERA_TEST_CHECK(std::abs(*p1_samples_only.performance.fps_now - 10.25F) < 0.001F);
    CAMERA_TEST_CHECK(std::abs(p1_samples_only.fps - 9.75F) < 0.001F);

    // M2: optional field-region metadata fields.
    const auto new_field_fields = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 1,
        "field_region": {"enabled": true, "valid": true, "coverage": 0.5,
            "candidate_pixels": 123, "processing_width": 160,
            "processing_height": 90, "color_order": "BGR"}
    })", now, now);
    CAMERA_TEST_CHECK(new_field_fields.valid);
    CAMERA_TEST_CHECK(new_field_fields.field_region.present);
    CAMERA_TEST_CHECK(new_field_fields.field_region.candidate_pixels == 123);
    CAMERA_TEST_CHECK(new_field_fields.field_region.processing_width == 160);
    CAMERA_TEST_CHECK(new_field_fields.field_region.processing_height == 90);
    CAMERA_TEST_CHECK(new_field_fields.field_region.color_order == "BGR");

    // Old payload without the M2 fields stays valid and leaves them empty.
    CAMERA_TEST_CHECK(diag.field_region.present);
    CAMERA_TEST_CHECK(!diag.field_region.candidate_pixels.has_value());
    CAMERA_TEST_CHECK(!diag.field_region.processing_width.has_value());
    CAMERA_TEST_CHECK(!diag.field_region.processing_height.has_value());
    CAMERA_TEST_CHECK(!diag.field_region.color_order.has_value());

    // Wrong types/out-of-range values yield nullopt without dropping the status.
    const auto wrong_new_fields = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 1,
        "field_region": {"enabled": true, "coverage": 0.42,
            "candidate_pixels": "123", "processing_width": -1,
            "processing_height": 0, "color_order": 42}
    })", now, now);
    CAMERA_TEST_CHECK(wrong_new_fields.valid);
    CAMERA_TEST_CHECK(!wrong_new_fields.field_region.candidate_pixels.has_value());
    CAMERA_TEST_CHECK(!wrong_new_fields.field_region.processing_width.has_value());
    CAMERA_TEST_CHECK(!wrong_new_fields.field_region.processing_height.has_value());
    CAMERA_TEST_CHECK(!wrong_new_fields.field_region.color_order.has_value());
    CAMERA_TEST_CHECK(wrong_new_fields.field_region.coverage.has_value());

    const auto rgb_order = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"color_order": "RGB"}})", now, now);
    CAMERA_TEST_CHECK(rgb_order.field_region.color_order == "RGB");
    const auto lower_order = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"color_order": "bgr"}})", now, now);
    CAMERA_TEST_CHECK(!lower_order.field_region.color_order.has_value());
    const auto trailing_order = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"color_order": "RGB "}})", now, now);
    CAMERA_TEST_CHECK(!trailing_order.field_region.color_order.has_value());

    // Out-of-range значения становятся nullopt, но legacy status остаётся валидным.
    const std::string out_of_range = R"({
        "fps": 1, "frame_wh": [640, 360],
        "field_region": {"enabled": true, "valid": false, "coverage": 1.5,
            "lab_a_mode": -2, "lab_b_mode": 256, "boundary_margin_px": -1},
        "vision_timing_ms": {"total": -0.1},
        "performance": {"average_fps_run": -1, "rss_mb": -2, "cpu_percent": -3,
            "estimated_missed_frame_periods": -1}
    })";
    const auto bad = camera_cpp::laptop::parse_status_payload(out_of_range, now, now);
    CAMERA_TEST_CHECK(bad.valid);
    CAMERA_TEST_CHECK(bad.field_region.present);
    CAMERA_TEST_CHECK(!bad.field_region.coverage.has_value());
    CAMERA_TEST_CHECK(!bad.field_region.lab_a_mode.has_value());
    CAMERA_TEST_CHECK(!bad.field_region.lab_b_mode.has_value());
    CAMERA_TEST_CHECK(!bad.field_region.boundary_margin_px.has_value());
    CAMERA_TEST_CHECK(!bad.vision_timing.total_ms.has_value());
    CAMERA_TEST_CHECK(!bad.performance.average_fps_run.has_value());
    CAMERA_TEST_CHECK(!bad.performance.rss_mb.has_value());
    CAMERA_TEST_CHECK(!bad.performance.cpu_percent.has_value());
    CAMERA_TEST_CHECK(!bad.performance.estimated_missed_frame_periods.has_value());

    // Допустимые границы включительно.
    const auto bounds_high = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"coverage": 1.0, "lab_a_mode": 255,
            "lab_b_mode": -1, "boundary_margin_px": 0}})", now, now);
    CAMERA_TEST_CHECK(bounds_high.field_region.coverage == 1.0F);
    CAMERA_TEST_CHECK(bounds_high.field_region.lab_a_mode == 255);
    CAMERA_TEST_CHECK(bounds_high.field_region.lab_b_mode == -1);
    CAMERA_TEST_CHECK(bounds_high.field_region.boundary_margin_px == 0);
    const auto bounds_low = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"coverage": 0.0, "lab_a_mode": -1,
            "lab_b_mode": 255, "boundary_margin_px": 0}})", now, now);
    CAMERA_TEST_CHECK(bounds_low.field_region.coverage == 0.0F);
    CAMERA_TEST_CHECK(bounds_low.field_region.lab_a_mode == -1);
    CAMERA_TEST_CHECK(bounds_low.field_region.lab_b_mode == 255);
    CAMERA_TEST_CHECK(bounds_low.field_region.boundary_margin_px == 0);

    // Огромное finite-число не должно сужаться до float вслепую.
    const auto huge_float = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"coverage": 1e100},
            "vision_timing_ms": {"total": 1e100}})", now, now);
    CAMERA_TEST_CHECK(!huge_float.field_region.coverage.has_value());
    CAMERA_TEST_CHECK(!huge_float.vision_timing.total_ms.has_value());

    // Целые больше INT64_MAX не должны оборачиваться в отрицательный int.
    const auto huge_unsigned = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {"lab_a_mode": 18446744073709551615,
            "lab_b_mode": 18446744073709551615}})", now, now);
    CAMERA_TEST_CHECK(!huge_unsigned.field_region.lab_a_mode.has_value());
    CAMERA_TEST_CHECK(!huge_unsigned.field_region.lab_b_mode.has_value());

    // estimated_missed_frame_periods: только non-negative integer.
    const auto missed_bad = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "performance": {"estimated_missed_frame_periods": 1.5}})", now, now);
    CAMERA_TEST_CHECK(!missed_bad.performance.estimated_missed_frame_periods.has_value());
    const auto missed_string = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "performance": {"estimated_missed_frame_periods": "2"}})", now, now);
    CAMERA_TEST_CHECK(!missed_string.performance.estimated_missed_frame_periods.has_value());
    const auto missed_zero = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "performance": {"estimated_missed_frame_periods": 0}})", now, now);
    CAMERA_TEST_CHECK(missed_zero.performance.estimated_missed_frame_periods == 0);

    // Пустой object — секция присутствует, но все optionals пусты.
    const auto empty_section = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": {}})", now, now);
    CAMERA_TEST_CHECK(empty_section.field_region.present);
    CAMERA_TEST_CHECK(!empty_section.field_region.enabled);
    CAMERA_TEST_CHECK(!empty_section.field_region.valid);
    CAMERA_TEST_CHECK(empty_section.field_region.state.empty());
    CAMERA_TEST_CHECK(!empty_section.field_region.coverage.has_value());
    CAMERA_TEST_CHECK(!empty_section.field_region.lab_a_mode.has_value());
    CAMERA_TEST_CHECK(!empty_section.field_region.lab_b_mode.has_value());
    CAMERA_TEST_CHECK(!empty_section.field_region.boundary_margin_px.has_value());

    // Битые nested-секции не инвалидируют legacy gates.
    const auto broken_nested = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 7.5,
        "gates": {"1": {"id": 1, "enabled": true, "found": true, "angle": 45.5}},
        "field_region": {"enabled": "yes", "coverage": "bad", "lab_a_mode": 1e30},
        "vision_timing_ms": {"total": -5},
        "performance": {"average_fps_run": "x",
            "estimated_missed_frame_periods": 1.5}
    })", now, now);
    CAMERA_TEST_CHECK(broken_nested.valid);
    CAMERA_TEST_CHECK(broken_nested.field_region.present);
    CAMERA_TEST_CHECK(broken_nested.vision_timing.present);
    CAMERA_TEST_CHECK(broken_nested.performance.present);
    CAMERA_TEST_CHECK(broken_nested.gates[0].found);
    CAMERA_TEST_CHECK(std::abs(broken_nested.gates[0].angle_deg - 45.5F) < 0.001F);
    CAMERA_TEST_CHECK(std::abs(broken_nested.fps - 7.5F) < 0.001F);

    // Неверные типы не бросают и не подменяются значениями.
    const std::string wrong_types = R"({
        "fps": 1,
        "field_region": {"enabled": "yes", "valid": 1, "coverage": "0.5",
            "state": 7}
    })";
    const auto wrong = camera_cpp::laptop::parse_status_payload(wrong_types, now, now);
    CAMERA_TEST_CHECK(wrong.valid);
    CAMERA_TEST_CHECK(wrong.field_region.present);
    CAMERA_TEST_CHECK(!wrong.field_region.enabled);
    CAMERA_TEST_CHECK(!wrong.field_region.valid);
    CAMERA_TEST_CHECK(wrong.field_region.state.empty());
    CAMERA_TEST_CHECK(!wrong.field_region.coverage.has_value());

    // Секция не-object не считается присутствующей.
    const auto non_object = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "field_region": [], "vision_timing_ms": 7, "performance": "x"})",
        now, now);
    CAMERA_TEST_CHECK(non_object.valid);
    CAMERA_TEST_CHECK(!non_object.field_region.present);
    CAMERA_TEST_CHECK(!non_object.vision_timing.present);
    CAMERA_TEST_CHECK(!non_object.performance.present);

    // frame_wh: небезопасные значения не должны давать UB при приведении к int.
    const auto unsafe_frame = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "frame_wh": [1e20, -1]})", now, now);
    CAMERA_TEST_CHECK(unsafe_frame.valid);
    CAMERA_TEST_CHECK(unsafe_frame.frame_wh[0] == 0);
    CAMERA_TEST_CHECK(unsafe_frame.frame_wh[1] == 0);
    // Отсутствующий и нулевой frame_wh остаются безопасными.
    CAMERA_TEST_CHECK(wrong.frame_wh[0] == 0);
    CAMERA_TEST_CHECK(wrong.frame_wh[1] == 0);
    const auto zero_frame = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "frame_wh": [0, 0]})", now, now);
    CAMERA_TEST_CHECK(zero_frame.valid);
    CAMERA_TEST_CHECK(zero_frame.frame_wh[0] == 0);
    CAMERA_TEST_CHECK(zero_frame.frame_wh[1] == 0);
    // Дробные размеры по-прежнему усекаются.
    const auto float_frame = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "frame_wh": [640.9, 360.9]})", now, now);
    CAMERA_TEST_CHECK(float_frame.frame_wh[0] == 640);
    CAMERA_TEST_CHECK(float_frame.frame_wh[1] == 360);

    // Huge finite JSON id must not reach an out-of-range int cast; slot id survives.
    const auto huge_gate_id = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"id": 1e30, "enabled": true, "found": true}}})", now, now);
    CAMERA_TEST_CHECK(huge_gate_id.valid);
    CAMERA_TEST_CHECK(huge_gate_id.gates[0].id == 1);
    CAMERA_TEST_CHECK(huge_gate_id.gates[0].found);

    // Huge unsigned id > INT_MAX also falls back to the slot id.
    const auto unsigned_gate_id = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"id": 3000000000, "enabled": true}}})", now, now);
    CAMERA_TEST_CHECK(unsigned_gate_id.gates[0].id == 1);

    // Huge finite scalars beyond float range fall back instead of narrowing with UB.
    const auto huge_legacy_float = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1e100, "gates": {"1": {"enabled": true, "found": true,
            "angle": 1e100, "area": 1e100, "dist_cm": 1e100}}})", now, now);
    CAMERA_TEST_CHECK(huge_legacy_float.valid);
    CAMERA_TEST_CHECK(huge_legacy_float.fps == 0.0F);
    CAMERA_TEST_CHECK(std::isfinite(huge_legacy_float.gates[0].angle_deg));
    CAMERA_TEST_CHECK(std::isfinite(huge_legacy_float.gates[0].area_px));
    CAMERA_TEST_CHECK(std::isfinite(huge_legacy_float.gates[0].dist_cm));
    CAMERA_TEST_CHECK(huge_legacy_float.gates[0].found);

    // Normal integer id still wins over the slot default.
    const auto normal_gate_id = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"id": 2, "enabled": true}}})", now, now);
    CAMERA_TEST_CHECK(normal_gate_id.gates[0].id == 2);

    // Фрагменты: по одному нарушению на sibling; пустой массив ≠ отсутствие.
    const std::string fragments = R"({
        "fps": 10, "frame_wh": [640, 360],
        "gates": {
            "1": {"id": 1, "enabled": true, "found": true, "fragment_count": 4,
                "fragments": [
                    {"x": 10, "y": 20, "w": 30, "h": 40, "area_px": 1200, "cx": 25, "cy": 40},
                    {"x": -1, "y": 20, "w": 30, "h": 40},
                    {"x": 630, "y": 20, "w": 30, "h": 40},
                    {"x": 10, "y": 20, "w": 0, "h": 40}
                ]},
            "2": {"id": 2, "enabled": true, "found": false,
                "fragment_count": 0, "fragments": []},
            "3": {"id": 3, "enabled": true, "found": false}
        }
    })";
    const auto parsed_fragments = camera_cpp::laptop::parse_status_payload(fragments, now, now);
    CAMERA_TEST_CHECK(parsed_fragments.valid);
    CAMERA_TEST_CHECK(parsed_fragments.fragments_present[0]);
    CAMERA_TEST_CHECK(parsed_fragments.fragment_count[0] == 4);
    CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0].size() == 1);
    CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].x == 10);
    CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].w == 30);
    CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].area_px == 1200);
    CAMERA_TEST_CHECK(parsed_fragments.fragments_present[1]);
    CAMERA_TEST_CHECK(parsed_fragments.fragment_count[1] == 0);
    CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[1].empty());
    CAMERA_TEST_CHECK(!parsed_fragments.fragments_present[2]);
    CAMERA_TEST_CHECK(!parsed_fragments.fragment_count[2].has_value());

    // Отсутствующий или нулевой frame_wh не отбрасывает прямоугольник по границам.
    const auto no_bounds = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"enabled": true,
            "fragments": [{"x": 100000, "y": 100000, "w": 100000, "h": 100000}]}}})", now, now);
    CAMERA_TEST_CHECK(no_bounds.gate_fragments[0].size() == 1);
    const auto zero_bounds = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "frame_wh": [0, 0], "gates": {"1": {"enabled": true,
            "fragments": [{"x": 700, "y": 20, "w": 30, "h": 40}]}}})", now, now);
    CAMERA_TEST_CHECK(zero_bounds.gate_fragments[0].size() == 1);
    // Границы проверяются только когда оба измерения кадра > 0.
    const auto half_bounds = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "frame_wh": [640, 0], "gates": {"1": {"enabled": true,
            "fragments": [{"x": 700, "y": 20, "w": 30, "h": 40}]}}})", now, now);
    CAMERA_TEST_CHECK(half_bounds.gate_fragments[0].size() == 1);

    // fragments неверного типа: present=false, gate и legacy-поля живы.
    const auto fragments_object = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"enabled": true, "found": true,
            "fragments": {"x": 1, "y": 2, "w": 3, "h": 4}}}})", now, now);
    CAMERA_TEST_CHECK(fragments_object.valid);
    CAMERA_TEST_CHECK(!fragments_object.fragments_present[0]);
    CAMERA_TEST_CHECK(fragments_object.gate_fragments[0].empty());
    CAMERA_TEST_CHECK(fragments_object.gates[0].found);
    // Невалидный fragment_count становится nullopt и не инвалидирует gate.
    const auto bad_count = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"enabled": true, "found": true,
            "fragment_count": -1, "fragments": [{"x": 1, "y": 2, "w": 3, "h": 4}]}}})", now, now);
    CAMERA_TEST_CHECK(!bad_count.fragment_count[0].has_value());
    CAMERA_TEST_CHECK(bad_count.fragments_present[0]);
    CAMERA_TEST_CHECK(bad_count.gate_fragments[0].size() == 1);
    CAMERA_TEST_CHECK(bad_count.gates[0].found);
    const auto fractional_count = camera_cpp::laptop::parse_status_payload(
        R"({"fps": 1, "gates": {"1": {"fragment_count": 1.5}}})", now, now);
    CAMERA_TEST_CHECK(!fractional_count.fragment_count[0].has_value());

    // Отсутствующие метрики сохраняют фрагмент; невалидные отбрасывают только его.
    const auto metrics = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 1, "frame_wh": [640, 360],
        "gates": {"1": {"enabled": true, "fragments": [
            {"x": 1, "y": 2, "w": 3, "h": 4},
            {"x": 1, "y": 2, "w": 3, "h": 4, "area_px": -5},
            {"x": 1, "y": 2, "w": 3, "h": 4, "cx": "bad"},
            {"x": 1, "y": 2, "w": 3, "h": 4, "cy": 1e100}
        ]}}
    })", now, now);
    CAMERA_TEST_CHECK(metrics.fragments_present[0]);
    CAMERA_TEST_CHECK(metrics.gate_fragments[0].size() == 1);
    CAMERA_TEST_CHECK(!metrics.gate_fragments[0][0].area_px.has_value());
    CAMERA_TEST_CHECK(!metrics.gate_fragments[0][0].cx.has_value());
    CAMERA_TEST_CHECK(!metrics.gate_fragments[0][0].cy.has_value());

    // Каждый битый элемент отбрасывается отдельно, валидный sibling остаётся.
    const auto elements = camera_cpp::laptop::parse_status_payload(R"({
        "fps": 1, "frame_wh": [640, 360],
        "gates": {"1": {"enabled": true, "fragments": [
            7,
            {"x": 1.5, "y": 2, "w": 3, "h": 4},
            {"x": 1, "y": 2, "w": 3.5, "h": 4},
            {"x": 1, "y": -2, "w": 3, "h": 4},
            {"x": 1, "y": 2, "w": 3, "h": 4}
        ]}}
    })", now, now);
    CAMERA_TEST_CHECK(elements.gate_fragments[0].size() == 1);
    CAMERA_TEST_CHECK(elements.gate_fragments[0][0].x == 1);
    CAMERA_TEST_CHECK(elements.gate_fragments[0][0].h == 4);


    // M7A nested robot_pose is additive: M1 status remains valid while the
    // typed pose payload is parsed separately from transport freshness.
    camera_cpp::robot_pose::RobotPoseStatus pose_status;
    pose_status.state = camera_cpp::robot_pose::PoseState::Valid;
    pose_status.mode = camera_cpp::robot_pose::PoseMode::Fused;
    pose_status.profile_id = "profile-A";
    pose_status.profile_revision = "rev-1";
    pose_status.profile_content_sha256 = std::string(64, 'a');
    pose_status.sequence = 7;
    pose_status.age_ms = 25;
    pose_status.localization_phase = camera_cpp::robot_pose::LocalizationPhase::Tracking;
    pose_status.pose = camera_cpp::robot_pose::Pose2CmDeg{0.0, 0.0, 90.0};
    pose_status.camera_source = {camera_cpp::robot_pose::SourceState::Valid, 25};
    pose_status.imu_source = {camera_cpp::robot_pose::SourceState::Valid, 20};
    pose_status.g1 = {camera_cpp::robot_pose::ObjectState::Configured, -109.5, 0.0, 109.5, std::nullopt};
    pose_status.g2 = {camera_cpp::robot_pose::ObjectState::Configured, 109.5, 0.0, 109.5, std::nullopt};
    const auto pose_json = camera_cpp::robot_pose::RobotPoseStatusSerializer::to_json(pose_status);
    nlohmann::json full_status = nlohmann::json::parse(valid);
    full_status["robot_pose"] = pose_json;
    const auto with_pose = camera_cpp::laptop::parse_status_payload(full_status.dump(), now, now);
    CAMERA_TEST_CHECK(with_pose.valid);
    CAMERA_TEST_CHECK(with_pose.robot_pose_payload_state ==
                      camera_cpp::laptop::RobotPosePayloadState::Valid);
    CAMERA_TEST_CHECK(with_pose.robot_pose.has_value());
    CAMERA_TEST_CHECK(with_pose.robot_pose->pose->x_cm == 0.0);
    CAMERA_TEST_CHECK(with_pose.robot_pose->profile_content_sha256 == std::string(64, 'a'));

    full_status["robot_pose"]["schema_version"] = 99;
    const auto unsupported_pose = camera_cpp::laptop::parse_status_payload(full_status.dump(), now, now);
    CAMERA_TEST_CHECK(unsupported_pose.valid);
    CAMERA_TEST_CHECK(unsupported_pose.robot_pose_payload_state ==
                      camera_cpp::laptop::RobotPosePayloadState::UnsupportedSchema);
    CAMERA_TEST_CHECK(!unsupported_pose.robot_pose.has_value());

    return 0;
}
