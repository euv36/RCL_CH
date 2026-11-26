// Тест чистых helpers приложения: GUI в ctest не открывается.
#include <opencv2/core.hpp>

#include <optional>
#include <string>

#include "../test_checks.hpp"
#include "laptop/cam_settings_panel.hpp"
#include "laptop/gate_publisher.hpp"
#include "laptop/opencv_app.hpp"
#include "laptop/source_controller.hpp"

int main() {
    camera_cpp::laptop::OpenCVApp app;
    CAMERA_TEST_CHECK(!app.has_frame());

    const cv::Mat rgb(360, 640, CV_8UC3, cv::Scalar(30, 60, 90));
    app.process_frame(rgb);
    CAMERA_TEST_CHECK(app.has_frame());
    CAMERA_TEST_CHECK(app.last_frame_size() == cv::Size(640, 360));
    CAMERA_TEST_CHECK(app.frames_processed() == 1);

    app.state().camera_source_text.clear();
    app.append_source_text("10.0.0.1");
    CAMERA_TEST_CHECK(app.source_input() == "10.0.0.1");

    const auto request = camera_cpp::laptop::parse_connect("10.0.0.1");
    CAMERA_TEST_CHECK(request.valid());
    CAMERA_TEST_CHECK(request.kind == camera_cpp::laptop::AppState::SourceKind::Pi);
    CAMERA_TEST_CHECK(request.host == "10.0.0.1");
    CAMERA_TEST_CHECK(request.port == 5555);

    // Дополнительные окна строятся из синтетических данных без GUI.
    app.state().radar_gates[0].found = true;
    app.state().radar_gates[0].angle_deg = 30.0F;
    app.state().radar_gates[0].distance_cm = 120.0F;
    CAMERA_TEST_CHECK(!app.build_radar_frame().empty());
    CAMERA_TEST_CHECK(!app.build_hsv_frame().empty());
    CAMERA_TEST_CHECK(!app.build_help_frame().empty());

    CAMERA_TEST_CHECK(std::string(camera_cpp::laptop::cam_apply_status_text(
        camera_cpp::laptop::CamApplyStatus::Applied)).size() > 0);
    CAMERA_TEST_CHECK(std::string(camera_cpp::laptop::cam_apply_status_text(
        camera_cpp::laptop::CamApplyStatus::Idle)).size() > 0);

    // Роль unset не добавляет поле в payload 5557.
    const auto payload = camera_cpp::laptop::build_gate_payload(
        {{1, {10, 20, 30}, "unset", std::nullopt}});
    CAMERA_TEST_CHECK(payload.find("role") == std::string::npos);

    // Очистка операционного радара: found/измерения сброшены, слоты и цвета сохранены.
    camera_cpp::laptop::AppState clear_state;
    clear_state.gate_enabled = {true, false, false};
    clear_state.gate_colors[0] = {10, 20, 30};
    clear_state.radar_gates[0].found = true;
    clear_state.radar_gates[0].angle_deg = 33.0F;
    clear_state.radar_gates[0].distance_cm = 222.0F;
    camera_cpp::laptop::clear_operational_gates(clear_state);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].id == 1);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].enabled);
    CAMERA_TEST_CHECK(!clear_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].angle_deg == 0.0F);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].distance_cm == 0.0F);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].rgb[0] == 10);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].rgb[1] == 20);
    CAMERA_TEST_CHECK(clear_state.radar_gates[0].rgb[2] == 30);
    CAMERA_TEST_CHECK(!clear_state.radar_gates[1].enabled);

    // Свежий валидный Pi-статус заполняет операционный радар; fps_ui не трогает.
    camera_cpp::laptop::AppState source_state;
    source_state.gate_enabled = {true, false, false};
    camera_cpp::laptop::ParsedStatus fresh;
    fresh.valid = true;
    fresh.src = "pi";
    fresh.fps = 11.5F;
    fresh.gates[0] = {1, true, true, false, 42.0F, 1000.0F, 120.0F, true, "ours"};
    camera_cpp::laptop::apply_pi_status(fresh, source_state);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].angle_deg > 41.9F);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].distance_cm > 119.9F);
    CAMERA_TEST_CHECK(source_state.pi_status_summary.rfind("PI", 0) == 0);
    CAMERA_TEST_CHECK(source_state.pi_status_summary == "PI pi fps 11.5");
    CAMERA_TEST_CHECK(source_state.fps_ui == 0.0);

    // Выключенный локально слот не становится found даже при found=true от Pi.
    camera_cpp::laptop::AppState disabled_state;
    disabled_state.gate_enabled = {false, false, false};
    camera_cpp::laptop::apply_pi_status(fresh, disabled_state);
    CAMERA_TEST_CHECK(!disabled_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(disabled_state.radar_gates[0].angle_deg == 0.0F);
    CAMERA_TEST_CHECK(disabled_state.radar_gates[0].distance_cm == 0.0F);

    // Stale после свежего статуса очищает радар, без fallback на PC tracker.
    camera_cpp::laptop::ParsedStatus stale = fresh;
    stale.stale = true;
    camera_cpp::laptop::apply_pi_status(stale, source_state);
    CAMERA_TEST_CHECK(!source_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].angle_deg == 0.0F);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].distance_cm == 0.0F);
    CAMERA_TEST_CHECK(source_state.pi_status_summary == "PI: STALE status");

    // Невалидный статус очищает заранее заполненные live-значения.
    camera_cpp::laptop::AppState invalid_state;
    invalid_state.gate_enabled = {true, false, false};
    invalid_state.radar_gates[0].found = true;
    invalid_state.radar_gates[0].angle_deg = 33.0F;
    invalid_state.radar_gates[0].distance_cm = 222.0F;
    camera_cpp::laptop::ParsedStatus invalid;
    camera_cpp::laptop::apply_pi_status(invalid, invalid_state);
    CAMERA_TEST_CHECK(!invalid_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(invalid_state.radar_gates[0].angle_deg == 0.0F);
    CAMERA_TEST_CHECK(invalid_state.radar_gates[0].distance_cm == 0.0F);
    CAMERA_TEST_CHECK(invalid_state.pi_status_summary == "PI: INVALID status");

    // Диагностика PC-local всегда помечена PC LOCAL и сохраняет формат значений.
    camera_cpp::FieldRegionDiagnostics diag_valid;
    diag_valid.valid = true;
    diag_valid.coverage = 0.5F;
    diag_valid.boundary_margin_px = 24;
    const std::string valid_label = camera_cpp::laptop::pc_local_field_label(diag_valid);
    CAMERA_TEST_CHECK(valid_label.rfind("PC LOCAL", 0) == 0);
    CAMERA_TEST_CHECK(valid_label.find("50%") != std::string::npos);
    CAMERA_TEST_CHECK(valid_label.find("margin 24px") != std::string::npos);

    camera_cpp::FieldRegionDiagnostics diag;
    diag.valid = false;
    diag.reason = "field_surface_not_found";
    CAMERA_TEST_CHECK(camera_cpp::laptop::pc_local_field_label(diag) ==
                      "PC LOCAL FIELD ROI INVALID: field_surface_not_found");
    diag.reason = nullptr;
    CAMERA_TEST_CHECK(camera_cpp::laptop::pc_local_field_label(diag).rfind(
        "PC LOCAL FIELD ROI INVALID", 0) == 0);

    // В режиме Local операционный радар обновляется PC-трекером.
    app.state().source_kind = camera_cpp::laptop::AppState::SourceKind::Local;
    app.state().gate_enabled[0] = true;
    app.state().radar_gates[0].enabled = false;
    app.state().radar_gates[0].id = 99;
    app.state().gate_colors[0] = {7, 8, 9};
    app.process_frame(rgb);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].enabled);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].id == 1);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].rgb == app.state().gate_colors[0]);

    // В режиме Pi PC-трекер не пишет в операционный радар.
    app.state().source_kind = camera_cpp::laptop::AppState::SourceKind::Pi;
    app.state().gate_enabled[0] = true;
    camera_cpp::laptop::apply_pi_status(fresh, app.state());
    const bool pi_found = app.state().radar_gates[0].found;
    const float pi_angle = app.state().radar_gates[0].angle_deg;
    const float pi_distance = app.state().radar_gates[0].distance_cm;
    app.process_frame(rgb);
    CAMERA_TEST_CHECK(pi_found);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].found == pi_found);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].angle_deg == pi_angle);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].distance_cm == pi_distance);

    return 0;
}
