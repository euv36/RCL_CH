// Тест чистых helpers приложения: GUI в ctest не открывается.
#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "../test_checks.hpp"
#include "common/atomic_file.hpp"
#include "common/gate_store.hpp"
#include "laptop/cam_settings_panel.hpp"
#include "laptop/gate_publisher.hpp"
#include "laptop/opencv_app.hpp"
#include "laptop/opencv_ui_layout.hpp"
#include "laptop/source_controller.hpp"
#include "laptop/status_panel_client.hpp"
#include "laptop/ui_status.hpp"

namespace {

using camera_cpp::GateLoadStatus;
using camera_cpp::GateStore;
using camera_cpp::laptop::GateColorOut;
using camera_cpp::laptop::OpenCVApp;

std::filesystem::path test_path(const std::string& name) {
    return std::filesystem::temp_directory_path() / ("m3_opencv_app_" + name + ".json");
}

void remove_file(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
    std::filesystem::remove(std::filesystem::path(path.string() + ".bak"), error);
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    CAMERA_TEST_CHECK(file.good());
    file << text;
    file.close();
    CAMERA_TEST_CHECK(file.good());
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    CAMERA_TEST_CHECK(file.good());
    std::ostringstream out;
    out << file.rdbuf();
    return out.str();
}

nlohmann::json read_json(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    CAMERA_TEST_CHECK(file.good());
    return nlohmann::json::parse(file);
}

bool has_text(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

cv::Mat uniform_rgb(int r, int g, int b) {
    return cv::Mat(360, 640, CV_8UC3, cv::Scalar(r, g, b));
}

void load(OpenCVApp& app) {
    app.load_gate_config();
}

void select(OpenCVApp& app, int x1, int y1, int x2, int y2) {
    app.handle_mouse(cv::EVENT_LBUTTONDOWN, x1, y1, 0);
    app.handle_mouse(cv::EVENT_LBUTTONUP, x2, y2, 0);
}

void click(OpenCVApp& app, int x, int y) {
    app.handle_mouse(cv::EVENT_LBUTTONDOWN, x, y, 0);
}

} // namespace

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
    const cv::Mat field_map_frame = app.build_field_map_frame();
    CAMERA_TEST_CHECK(!field_map_frame.empty());
    CAMERA_TEST_CHECK(field_map_frame.cols == 960 && field_map_frame.rows == 720);
    CAMERA_TEST_CHECK(app.state().show_field_map == false);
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
    camera_cpp::laptop::ParsedStatus pi_fresh;
    pi_fresh.valid = true;
    pi_fresh.src = "pi";
    pi_fresh.fps = 11.5F;
    pi_fresh.gates[0] = {1, true, true, false, 42.0F, 1000.0F, 120.0F, true, "ours"};
    camera_cpp::laptop::apply_pi_status(pi_fresh, source_state);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].angle_deg > 41.9F);
    CAMERA_TEST_CHECK(source_state.radar_gates[0].distance_cm > 119.9F);
    CAMERA_TEST_CHECK(source_state.pi_status_summary.rfind("PI", 0) == 0);
    CAMERA_TEST_CHECK(source_state.pi_status_summary == "PI pi fps 11.5");
    CAMERA_TEST_CHECK(source_state.fps_ui == 0.0);

    // Выключенный локально слот не становится found даже при found=true от Pi.
    camera_cpp::laptop::AppState disabled_state;
    disabled_state.gate_enabled = {false, false, false};
    camera_cpp::laptop::apply_pi_status(pi_fresh, disabled_state);
    CAMERA_TEST_CHECK(!disabled_state.radar_gates[0].found);
    CAMERA_TEST_CHECK(disabled_state.radar_gates[0].angle_deg == 0.0F);
    CAMERA_TEST_CHECK(disabled_state.radar_gates[0].distance_cm == 0.0F);

    // Stale после свежего статуса очищает радар, без fallback на PC tracker.
    camera_cpp::laptop::ParsedStatus pi_stale = pi_fresh;
    pi_stale.stale = true;
    camera_cpp::laptop::apply_pi_status(pi_stale, source_state);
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
    camera_cpp::laptop::ParsedStatus pi_invalid;
    camera_cpp::laptop::apply_pi_status(pi_invalid, invalid_state);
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
    camera_cpp::laptop::apply_pi_status(pi_fresh, app.state());
    const bool pi_found = app.state().radar_gates[0].found;
    const float pi_angle = app.state().radar_gates[0].angle_deg;
    const float pi_distance = app.state().radar_gates[0].distance_cm;
    app.process_frame(rgb);
    CAMERA_TEST_CHECK(pi_found);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].found == pi_found);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].angle_deg == pi_angle);
    CAMERA_TEST_CHECK(app.state().radar_gates[0].distance_cm == pi_distance);

    using camera_cpp::laptop::GateConfigState;
    using camera_cpp::laptop::GateLocalState;
    using camera_cpp::laptop::GatePiState;

    // Task 6: config load, selection and SAVE are tested without opening a GUI.
    {
        const auto path = test_path("no_selection");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local != GateLocalState::Saved);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("wrong_target");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        click(gate_app, 30, 610); // TARGET G1 -> G2
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610); // SAVE G1 while target is G2
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("outside_tiny");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        select(gate_app, 600, 300, 650, 350); // right preview, not the gate preview
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        select(gate_app, 220, 260, 220, 260); // 1x1 preview drag -> too small in source
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("valid_save");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(std::filesystem::exists(path));
        const auto saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["enabled"] == true);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["rgb"] == nlohmann::json::array({10, 20, 30}));
        CAMERA_TEST_CHECK(gate_app.state().gate_enabled[0]);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][0] == 10);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][1] == 20);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][2] == 30);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Saved);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.target_has_lab);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "LOCAL SAVED"));
        CAMERA_TEST_CHECK(publishes == 1);
        CAMERA_TEST_CHECK(!gate_app.state().gate_ui.publish_pending);
        remove_file(path);
    }

    {
        const auto path = test_path("second_save");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(std::filesystem::exists(path));

        gate_app.process_frame(uniform_rgb(40, 50, 60));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(std::filesystem::exists(std::filesystem::path(path.string() + ".bak")));
        const auto backup = read_json(std::filesystem::path(path.string() + ".bak"));
        CAMERA_TEST_CHECK(backup["gates"]["1"]["rgb"] == nlohmann::json::array({10, 20, 30}));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.local_detail, "BACKUP SAVED"));
        CAMERA_TEST_CHECK(publishes == 2);
        remove_file(path);
    }

    {
        const auto path = test_path("role_preserved");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[1,2,3],"lab":[0,100,-10,10,-10,10],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["role"] == "ours");
        remove_file(path);
    }

    {
        const auto path = test_path("live_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[1,2,3],"lab":[0,100,-10,10,-10,10],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        GateStore store([&](const std::filesystem::path& target, std::string_view text, std::string* error) {
            if (target == path) {
                if (error != nullptr) *error = "injected live write failure";
                return false;
            }
            return atomic_write_text(target, text, error);
        });
        OpenCVApp gate_app(path, std::move(store), {}, fake);
        load(gate_app);
        gate_app.publish_colors();
        CAMERA_TEST_CHECK(publishes == 1);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Failed);
        CAMERA_TEST_CHECK(!gate_app.state().gate_ui.publish_pending);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][0] == 1);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][1] == 2);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][2] == 3);
        CAMERA_TEST_CHECK(publishes == 1);
        const auto unchanged = read_json(path);
        CAMERA_TEST_CHECK(unchanged["gates"]["1"]["rgb"] == nlohmann::json::array({1, 2, 3}));
        remove_file(path);
    }

    {
        const auto path = test_path("backup_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[1,2,3],"lab":[0,100,-10,10,-10,10],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        const auto backup = std::filesystem::path(path.string() + ".bak");
        GateStore store([&](const std::filesystem::path& target, std::string_view text, std::string* error) {
            if (target == backup) {
                if (error != nullptr) *error = "injected backup write failure";
                return false;
            }
            return atomic_write_text(target, text, error);
        });
        OpenCVApp gate_app(path, std::move(store), {}, fake);
        load(gate_app);
        gate_app.publish_colors();
        CAMERA_TEST_CHECK(publishes == 1);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Failed);
        CAMERA_TEST_CHECK(gate_app.state().gate_colors[0][0] == 1);
        CAMERA_TEST_CHECK(publishes == 1);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["rgb"] == nlohmann::json::array({1, 2, 3}));
        remove_file(path);
    }

    {
        const auto path = test_path("target_change");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 30, 610); // target changes to G2
        click(gate_app, 280, 610); // SAVE G2
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("input_size_change");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        gate_app.process_frame(cv::Mat(720, 1280, CV_8UC3, cv::Scalar(10, 20, 30)));
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("missing_config");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.config == GateConfigState::Missing);
        CAMERA_TEST_CHECK(!gate_app.state().gate_enabled[0]);
        CAMERA_TEST_CHECK(!gate_app.state().gate_enabled[1]);
        CAMERA_TEST_CHECK(!gate_app.state().gate_enabled[2]);
        CAMERA_TEST_CHECK(!gate_app.state().gate_ui.target_has_lab);
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        remove_file(path);
    }

    {
        const auto path = test_path("corrupt_config");
        remove_file(path);
        write_file(path, "{not valid json");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.config == GateConfigState::Unreadable);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "READ-ONLY"));
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(read_file(path) == "{not valid json");
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("malformed_slot");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"rgb":"bad"},"2":{"enabled":true,"rgb":[40,50,60],"lab":[0,100,-10,10,-10,10],"role":"opponent","ts":"2026-01-01T00:00:00"},"4":{"keep":1}},"root_keep":7})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(!gate_app.state().gate_enabled[0]);
        CAMERA_TEST_CHECK(gate_app.state().gate_enabled[1]);
        click(gate_app, 30, 610); // target G2
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 280, 610); // SAVE G2
        const auto saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["rgb"] == "bad");
        CAMERA_TEST_CHECK(saved["gates"]["4"]["keep"] == 1);
        CAMERA_TEST_CHECK(saved["root_keep"] == 7);
        remove_file(path);
    }

    {
        const auto path = test_path("g3_raw");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"3":{"enabled":true,"rgb":[7,8,9],"lab":[0,100,-10,10,-10,10],"unknown":{"keep":true}}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) {
            ++publishes;
            return true;
        };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        const auto g3_before = read_json(path)["gates"]["3"];
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["3"] == g3_before);
        remove_file(path);
    }

    {
        const auto path = test_path("lab");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.target_has_lab);
        CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        auto saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["lab"][0] == 55);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["rgb"] == nlohmann::json::array({10, 20, 30}));
        CAMERA_TEST_CHECK(gate_app.adjust_lab(2));
        saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["lab"][1] == 62);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["role"] == "ours");
        CAMERA_TEST_CHECK(publishes > 0);
        remove_file(path);
    }

    {
        const auto path = test_path("lab_no_record");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{}})");
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        CAMERA_TEST_CHECK(!gate_app.state().gate_ui.target_has_lab);
        CAMERA_TEST_CHECK(!gate_app.apply_lab_component(0, 55));
        CAMERA_TEST_CHECK(!gate_app.adjust_lab(2));
        CAMERA_TEST_CHECK(!read_json(path).contains("gates") || read_json(path)["gates"].empty());
        remove_file(path);
    }

    {
        const auto path = test_path("reset_timeout");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours"}}})");
        auto fake_now = std::chrono::steady_clock::now();
        OpenCVApp gate_app(path, GateStore{}, [&] { return fake_now; });
        load(gate_app);
        gate_app.request_reset();
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 1);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "CONFIRM RESET G1?"));
        fake_now += std::chrono::seconds(4);
        gate_app.tick();
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 0);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "cancelled"));
        remove_file(path);
    }

    {
        const auto path = test_path("reset");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":false,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours"}}})");
        auto fake_now = std::chrono::steady_clock::now();
        OpenCVApp gate_app(path, GateStore{}, [&] { return fake_now; });
        load(gate_app);
        gate_app.request_reset();
        fake_now += std::chrono::seconds(1);
        gate_app.confirm_reset();
        const auto saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["lab"] == nlohmann::json::array({50, 90, -20, 20, -20, 20}));
        CAMERA_TEST_CHECK(saved["gates"]["1"]["rgb"] == nlohmann::json::array({10, 20, 30}));
        CAMERA_TEST_CHECK(saved["gates"]["1"]["enabled"] == false);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["role"] == "ours");
        const auto backup = read_json(path.string() + ".bak");
        CAMERA_TEST_CHECK(backup["gates"]["1"]["lab"] == nlohmann::json::array({40, 60, -10, 10, -20, 20}));
        remove_file(path);
    }

    {
        const auto path = test_path("reset_target");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours"}}})");
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        gate_app.request_reset();
        click(gate_app, 30, 610);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 0);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "cancelled"));
        remove_file(path);
    }

    {
        const auto path = test_path("role");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20]},"3":{"enabled":true,"rgb":[7,8,9],"unknown":{"keep":true}}}})");
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        gate_app.set_gate_role(1, "opponent");
        auto saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["1"]["role"] == "opponent");
        CAMERA_TEST_CHECK(saved["gates"]["1"]["rgb"] == nlohmann::json::array({10, 20, 30}));
        CAMERA_TEST_CHECK(saved["gates"]["1"]["lab"] == nlohmann::json::array({40, 60, -10, 10, -20, 20}));
        gate_app.set_gate_role(3, "ours");
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "role not applicable"));
        saved = read_json(path);
        CAMERA_TEST_CHECK(saved["gates"]["3"]["unknown"]["keep"] == true);
        remove_file(path);
    }

    {
        const auto path = test_path("undo");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20]},"2":{"enabled":true,"rgb":[40,50,60],"lab":[30,90,-10,10,-12,12]}}})");
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        const auto changed = read_json(path);
        click(gate_app, 30, 610);
        CAMERA_TEST_CHECK(!gate_app.undo_gate());
        click(gate_app, 30, 610);
        click(gate_app, 30, 610);
        CAMERA_TEST_CHECK(gate_app.undo_gate());
        const auto restored = read_json(path);
        CAMERA_TEST_CHECK(restored["gates"]["1"]["lab"] == nlohmann::json::array({40, 60, -10, 10, -20, 20}));
        CAMERA_TEST_CHECK(restored["gates"]["2"] == changed["gates"]["2"]);
        remove_file(path);
    }

    {
        const auto path = test_path("undo_restart");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20]}}})");
        {
            OpenCVApp gate_app(path, GateStore{});
            load(gate_app);
            CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        }
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.undo_gate());
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["lab"] == nlohmann::json::array({40, 60, -10, 10, -20, 20}));
        remove_file(path);
    }

    {
        const auto path = test_path("publish");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20]}}})");
        bool ok = false;
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return ok; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.publish_colors() == GatePiState::Failed);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.publish_pending);
        ok = true;
        CAMERA_TEST_CHECK(gate_app.publish_colors() == GatePiState::Sent);
        CAMERA_TEST_CHECK(!gate_app.state().gate_ui.publish_pending);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "CONFIRMATION UNAVAILABLE"));
        remove_file(path);
    }

    {
        const auto path = test_path("publish_offline");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20]}}})");
        OpenCVApp gate_app(path, GateStore{});
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.publish_colors() == GatePiState::NotConnected);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.publish_pending);
        remove_file(path);
    }

    {
        const auto path = test_path("review_reset_invalidated_by_save");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        auto now = std::chrono::steady_clock::now();
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, [&] { return now; }, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        gate_app.request_reset();
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 1);
        click(gate_app, 170, 610);
        const auto saved_lab = read_json(path)["gates"]["1"]["lab"];
        click(gate_app, 500, 610);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["lab"] == saved_lab);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 1);
        remove_file(path);
    }

    {
        const auto path = test_path("review_refused_after_success");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Saved);
        click(gate_app, 170, 610);
        const auto& text = gate_app.state().gate_ui.text;
        CAMERA_TEST_CHECK(has_text(text, "REFUSED"));
        CAMERA_TEST_CHECK(!has_text(text, "LOCAL SAVED"));
        CAMERA_TEST_CHECK(!has_text(text, "SENT TO PI"));
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Idle);
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.pi == GatePiState::NotAttempted);
        remove_file(path);
    }

    {
        const auto path = test_path("review_empty_frame_refused");
        remove_file(path);
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "REFUSED"));
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("review_raw_role_preserved");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":"bad","role":"ours","lab":[0,100,-10,10,-10,10]}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        gate_app.process_frame(uniform_rgb(10, 20, 30));
        select(gate_app, 220, 260, 320, 360);
        click(gate_app, 170, 610);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["role"] == "ours");
        remove_file(path);
    }

    {
        const auto path = test_path("review_reset_requires_lab");
        remove_file(path);
        OpenCVApp gate_app(path, GateStore{}, {}, {});
        load(gate_app);
        gate_app.request_reset();
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.reset_pending_slot == 0);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "refused"));
        CAMERA_TEST_CHECK(!std::filesystem::exists(path));
        remove_file(path);
    }

    {
        const auto path = test_path("review_undo_button_and_key");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        click(gate_app, 630, 610);
        CAMERA_TEST_CHECK((read_json(path)["gates"]["1"]["lab"] ==
                           nlohmann::json::array({40, 60, -10, 10, -20, 20})));
        CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        gate_app.handle_key('u');
        CAMERA_TEST_CHECK((read_json(path)["gates"]["1"]["lab"] ==
                           nlohmann::json::array({40, 60, -10, 10, -20, 20})));
        remove_file(path);
    }

    {
        const auto path = test_path("review_lab_write_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        GateStore failing([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected write failure";
            return false;
        });
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, std::move(failing), {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(!gate_app.apply_lab_component(0, 55));
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Failed);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "LOCAL SAVE FAILED"));
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("review_reset_write_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        GateStore failing([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected write failure";
            return false;
        });
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, std::move(failing), {}, fake);
        load(gate_app);
        gate_app.request_reset();
        gate_app.confirm_reset();
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Failed);
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "RESET FAILED"));
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["lab"][0] == 40);
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("review_role_write_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        GateStore failing([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected write failure";
            return false;
        });
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, std::move(failing), {}, fake);
        load(gate_app);
        gate_app.set_gate_role(1, "opponent");
        CAMERA_TEST_CHECK(gate_app.state().gate_ui.local == GateLocalState::Failed);
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["role"] == "ours");
        CAMERA_TEST_CHECK(publishes == 0);
        remove_file(path);
    }

    {
        const auto path = test_path("review_undo_corrupt");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, GateStore{}, {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        write_file(std::filesystem::path{path.string() + ".bak"}, "{broken");
        CAMERA_TEST_CHECK(!gate_app.undo_gate());
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "UNDO unavailable"));
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["lab"][0] == 55);
        remove_file(path);
    }

    {
        const auto path = test_path("review_undo_write_failure");
        remove_file(path);
        write_file(path, R"({"version":1,"gates":{"1":{"enabled":true,"rgb":[10,20,30],"lab":[40,60,-10,10,-20,20],"role":"ours","ts":"2026-01-01T00:00:00"}}})");
        {
            OpenCVApp gate_app(path, GateStore{}, {}, {});
            load(gate_app);
            CAMERA_TEST_CHECK(gate_app.apply_lab_component(0, 55));
        }
        GateStore failing([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected write failure";
            return false;
        });
        int publishes = 0;
        auto fake = [&](std::span<const GateColorOut>) { ++publishes; return true; };
        OpenCVApp gate_app(path, std::move(failing), {}, fake);
        load(gate_app);
        CAMERA_TEST_CHECK(!gate_app.undo_gate());
        CAMERA_TEST_CHECK(has_text(gate_app.state().gate_ui.text, "UNDO FAILED"));
        CAMERA_TEST_CHECK(read_json(path)["gates"]["1"]["lab"][0] == 55);
        remove_file(path);
    }

    {
        using camera_cpp::laptop::ParsedStatus;
        const ParsedStatus empty;
        const auto unavailable = camera_cpp::laptop::make_pi_ui(empty, false, 0.0);
        CAMERA_TEST_CHECK(unavailable.header == "PI: UNAVAILABLE");
        for (const auto& row : unavailable.metrics) CAMERA_TEST_CHECK(row.empty());

        ParsedStatus pi_invalid;
        pi_invalid.valid = false;
        const auto invalid_ui = camera_cpp::laptop::make_pi_ui(pi_invalid, true, 0.0);
        CAMERA_TEST_CHECK(invalid_ui.header == "PI: INVALID");

        ParsedStatus pi_stale;
        pi_stale.valid = true;
        pi_stale.stale = true;
        pi_stale.src = "pi";
        const auto stale_ui = camera_cpp::laptop::make_pi_ui(pi_stale, true, 2.5);
        CAMERA_TEST_CHECK(has_text(stale_ui.header, "PI: STALE age="));
        CAMERA_TEST_CHECK(has_text(stale_ui.header, "2.5s"));
        for (const auto& row : stale_ui.metrics) CAMERA_TEST_CHECK(row.empty());

        ParsedStatus pi_fresh;
        pi_fresh.valid = true;
        pi_fresh.src = "pi";
        pi_fresh.performance.present = true;
        pi_fresh.performance.fps_now = 12.5F;
        pi_fresh.performance.fps_ema = 11.5F;
        pi_fresh.performance.average_fps_run = 10.5F;
        pi_fresh.performance.minimum_inter_frame_fps_run = 9.5F;
        pi_fresh.performance.p1_low_fps_window = 8.5F;
        pi_fresh.performance.p1_low_window_samples = 120;
        pi_fresh.performance.camera_read_ms = 7.5F;
        pi_fresh.performance.vision_processing_ms = 17.5F;
        pi_fresh.performance.previous_publish_ms = 12.5F;
        pi_fresh.performance.previous_frame_cycle_ms = 90.5F;
        pi_fresh.performance.estimated_missed_frame_periods = 2;
        pi_fresh.performance.average_publish_fps_run = 10.0F;
        pi_fresh.performance.publish_failures_run = 1;
        pi_fresh.performance.frames_processed_run = 120;
        pi_fresh.performance.frames_published_run = 118;
        pi_fresh.performance.cpu_percent = 42.5F;
        pi_fresh.performance.rss_mb = 81.5F;
        pi_fresh.performance.resources_age_ms = 500;
        pi_fresh.field_region.present = true;
        pi_fresh.field_region.state = "valid";
        pi_fresh.field_region.coverage = 50.0F;
        pi_fresh.field_region.boundary_margin_px = 24;
        pi_fresh.fragment_count = {2, 0, std::nullopt};
        pi_fresh.vision_timing.present = true;
        pi_fresh.vision_timing.total_ms = 17.5F;
        pi_fresh.vision_timing.color_conversion_ms = 1.5F;
        pi_fresh.vision_timing.field_region_ms = 2.5F;
        pi_fresh.vision_timing.mask_ms = 3.5F;
        pi_fresh.vision_timing.connected_components_ms = 4.5F;
        pi_fresh.vision_timing.cluster_ms = 5.5F;
        const auto ok = camera_cpp::laptop::make_pi_ui(pi_fresh, true, 0.1);
        CAMERA_TEST_CHECK(ok.header == "PI pi OK");
        CAMERA_TEST_CHECK(ok.metrics.size() == 16);
        CAMERA_TEST_CHECK(has_text(ok.metrics[0], "PI NOW 12.5 fps"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[1], "PI EMA 11.5 fps"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[2], "PI AVG 10.5 fps"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[3], "PI MIN IF 9.5 fps"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[4], "PI P1 LOW 8.5 fps n=120"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[5], "PI READ 7.5 ms"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[6], "PI VISION 17.5 ms"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[7], "PI PUB 12.5 ms"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[8], "PI CYCLE 90.5 ms"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[9], "PI MISSED 2"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[10], "PI PUB AVG 10.0 fps"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[11], "PI FAIL 1"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[12], "PI FR 120/118"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[13], "PI CPU 42.5%"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[14], "PI RSS 81.5 MB"));
        CAMERA_TEST_CHECK(has_text(ok.metrics[15], "PI RES AGE 500 ms"));
        CAMERA_TEST_CHECK(ok.field == "PI FIELD VALID cov=50.0% m=24");
        CAMERA_TEST_CHECK(ok.fragments == "PI FRAG G1:2 G2:0 G3:N/A");
        CAMERA_TEST_CHECK(has_text(ok.timing, "PI TIMING total=17.5 ms"));
        CAMERA_TEST_CHECK(has_text(ok.stages, "cvt=1.5ms"));
        CAMERA_TEST_CHECK(has_text(ok.stages, "roi=2.5ms"));
        CAMERA_TEST_CHECK(!has_text(ok.header, "legacy"));
        for (const auto& row : ok.metrics) CAMERA_TEST_CHECK(!has_text(row, "9.75"));

        ParsedStatus missing;
        missing.valid = true;
        missing.src = "pi";
        missing.fps = 9.75F;
        const auto missing_ui = camera_cpp::laptop::make_pi_ui(missing, true, 0.0);
        CAMERA_TEST_CHECK(has_text(missing_ui.metrics[0], "PI NOW N/A"));
        CAMERA_TEST_CHECK(has_text(missing_ui.metrics[11], "PI FAIL N/A"));
        CAMERA_TEST_CHECK(missing_ui.field == "PI FIELD UNAVAILABLE");
        CAMERA_TEST_CHECK(missing_ui.fragments == "PI FRAG UNAVAILABLE");
        CAMERA_TEST_CHECK(missing_ui.timing == "PI TIMING UNAVAILABLE");
        for (const auto& row : missing_ui.metrics) CAMERA_TEST_CHECK(!has_text(row, "9.75"));

        ParsedStatus zero;
        zero.valid = true;
        zero.src = "pi";
        zero.performance.present = true;
        zero.performance.fps_now = 0.0F;
        zero.performance.publish_failures_run = 0;
        zero.fragment_count = {0, 0, 0};
        const auto zero_ui = camera_cpp::laptop::make_pi_ui(zero, true, 0.0);
        CAMERA_TEST_CHECK(has_text(zero_ui.metrics[0], "PI NOW 0.0 fps"));
        CAMERA_TEST_CHECK(has_text(zero_ui.metrics[11], "PI FAIL 0"));
        CAMERA_TEST_CHECK(zero_ui.fragments == "PI FRAG G1:0 G2:0 G3:0");

        const auto paused = camera_cpp::laptop::make_pc_ui(true, true, 12.0, 10.0);
        CAMERA_TEST_CHECK(paused.now == "PC UI NOW PAUSED");
        CAMERA_TEST_CHECK(paused.avg == "PC UI AVG PAUSED");
        const auto no_frames = camera_cpp::laptop::make_pc_ui(false, false, 12.0, 10.0);
        CAMERA_TEST_CHECK(no_frames.now == "PC UI NOW N/A");
        CAMERA_TEST_CHECK(no_frames.avg == "PC UI AVG N/A");
        const auto running = camera_cpp::laptop::make_pc_ui(false, true, 12.0, 10.0);
        CAMERA_TEST_CHECK(running.now == "PC UI NOW 12.0 fps");
        CAMERA_TEST_CHECK(running.avg == "PC UI AVG 10.0 fps");
    }

    {
        using camera_cpp::laptop::OpenCVApp;
        auto fake_now = std::chrono::steady_clock::time_point{};
        OpenCVApp timing_app(std::filesystem::path("saved_gates.json"), camera_cpp::GateStore{},
                             [&] { return fake_now; });
        cv::Mat frame(360, 640, CV_8UC3, cv::Scalar(10, 20, 30));

        fake_now += std::chrono::milliseconds(100);
        timing_app.process_frame(frame);
        const auto first = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(first.now == "PC UI NOW N/A");
        CAMERA_TEST_CHECK(first.avg == "PC UI AVG N/A");

        for (int i = 0; i < 5; ++i) {
            fake_now += std::chrono::milliseconds(100);
            timing_app.process_frame(frame);
        }
        const auto second = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(has_text(second.now, "PC UI NOW 10.0 fps"));
        CAMERA_TEST_CHECK(second.avg == "PC UI AVG 12.0 fps");

        camera_cpp::laptop::ParsedStatus pi;
        pi.valid = true;
        pi.src = "pi";
        pi.performance.present = true;
        pi.performance.fps_now = 30.0F;
        camera_cpp::laptop::apply_pi_status(pi, timing_app.state());
        const auto after_pi = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(after_pi.now == second.now);
        CAMERA_TEST_CHECK(after_pi.avg == second.avg);

        fake_now += std::chrono::milliseconds(1100);
        const auto expired = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(expired.now == "PC UI NOW N/A");
        CAMERA_TEST_CHECK(expired.avg == "PC UI AVG N/A");

        timing_app.toggle_pause();
        const auto paused = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(paused.now == "PC UI NOW PAUSED");
        CAMERA_TEST_CHECK(paused.avg == "PC UI AVG PAUSED");
        timing_app.toggle_pause();
        const auto resumed = timing_app.pc_ui_status(fake_now);
        CAMERA_TEST_CHECK(resumed.now == "PC UI NOW N/A");
        CAMERA_TEST_CHECK(resumed.avg == "PC UI AVG N/A");

        fake_now += std::chrono::milliseconds(100);
        timing_app.process_frame(frame);
        fake_now += std::chrono::milliseconds(100);
        timing_app.process_frame(frame);
        CAMERA_TEST_CHECK(has_text(timing_app.pc_ui_status(fake_now).now, "PC UI NOW 10.0 fps"));
    }

    {
        using camera_cpp::laptop::CvRect;
        const auto layout = camera_cpp::laptop::compute_ui_layout();
        const auto same = [](const CvRect& a, const CvRect& b) {
            return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
        };
        CAMERA_TEST_CHECK(same(layout.preview_left, {20, 60, 468, 520}));
        CAMERA_TEST_CHECK(same(layout.preview_right, {500, 60, 468, 520}));
        CAMERA_TEST_CHECK(same(layout.pc_ui, {1000, 10, 265, 60}));
        CAMERA_TEST_CHECK(same(layout.source, {1000, 76, 169, 34}));
        CAMERA_TEST_CHECK(same(layout.connect, {1175, 76, 90, 34}));
        CAMERA_TEST_CHECK(same(layout.pi, {1000, 118, 265, 220}));
        CAMERA_TEST_CHECK(same(layout.gate, {1000, 344, 265, 80}));
        CAMERA_TEST_CHECK(same(layout.log, {1000, 430, 265, 154}));
        CAMERA_TEST_CHECK(same(layout.error, {1000, 590, 265, 52}));
        CAMERA_TEST_CHECK(layout.source.x + layout.source.w <= layout.connect.x);
        CAMERA_TEST_CHECK(layout.connect.x + layout.connect.w <= 1265);

        const auto overlaps = [](const CvRect& a, const CvRect& b) {
            return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
        };
        const CvRect panels[] = {layout.pc_ui, layout.source, layout.connect, layout.pi,
                                 layout.gate, layout.log, layout.error};
        for (std::size_t i = 0; i < std::size(panels); ++i) {
            CAMERA_TEST_CHECK(panels[i].x + panels[i].w <= 1265);
            for (std::size_t j = i + 1; j < std::size(panels); ++j) {
                CAMERA_TEST_CHECK(!overlaps(panels[i], panels[j]));
            }
        }
        CAMERA_TEST_CHECK(layout.pc_ui.y + layout.pc_ui.h <= layout.source.y);
        CAMERA_TEST_CHECK(layout.source.y + layout.source.h <= layout.pi.y);
        CAMERA_TEST_CHECK(layout.pi.y + layout.pi.h <= layout.gate.y);
        CAMERA_TEST_CHECK(layout.gate.y + layout.gate.h <= layout.log.y);
        CAMERA_TEST_CHECK(layout.log.y + layout.log.h <= layout.error.y);

        const auto buttons = camera_cpp::laptop::top_button_rects();
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            int baseline = 0;
            const auto text = camera_cpp::laptop::kTopButtonLabels[i];
            const int text_w = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseline)
                                   .width;
            CAMERA_TEST_CHECK(text_w + 12 <= buttons[i].w);
        }
        CAMERA_TEST_CHECK(layout.pi_last_baseline <= layout.pi.y + layout.pi.h - 8);

        const auto sliders = camera_cpp::laptop::bottom_slider_rects();
        for (std::size_t i = 0; i < sliders.size(); ++i) {
            CAMERA_TEST_CHECK(sliders[i].x >= 0 && sliders[i].x + sliders[i].w <= 1280);
            CAMERA_TEST_CHECK(sliders[i].y >= 0 && sliders[i].y + sliders[i].h <= 720);
            for (std::size_t j = i + 1; j < sliders.size(); ++j) {
                CAMERA_TEST_CHECK(!overlaps(sliders[i], sliders[j]));
            }
        }
        CAMERA_TEST_CHECK(sliders[0].y != sliders[1].y);
    }

    {
        using camera_cpp::laptop::compute_display_transform;
        using camera_cpp::laptop::display_to_canvas;
        const auto reference = compute_display_transform(1280, 720);
        CAMERA_TEST_CHECK(reference.scale == 1.0);
        CAMERA_TEST_CHECK(reference.offset_x == 0);
        CAMERA_TEST_CHECK(reference.offset_y == 0);
        int x = 1279;
        int y = 719;
        CAMERA_TEST_CHECK(display_to_canvas(reference, x, y));
        CAMERA_TEST_CHECK(x == 1279 && y == 719);

        const auto small = compute_display_transform(1024, 576);
        CAMERA_TEST_CHECK(std::abs(small.scale - 0.8) < 0.001);
        CAMERA_TEST_CHECK(small.offset_x == 0 && small.offset_y == 0);
        x = 512;
        y = 288;
        CAMERA_TEST_CHECK(display_to_canvas(small, x, y));
        CAMERA_TEST_CHECK(x == 640 && y == 360);

        const auto letterboxed = compute_display_transform(1024, 768);
        CAMERA_TEST_CHECK(std::abs(letterboxed.scale - 0.8) < 0.001);
        CAMERA_TEST_CHECK(letterboxed.offset_x == 0);
        CAMERA_TEST_CHECK(letterboxed.offset_y == 96);
        x = 512;
        y = 384;
        CAMERA_TEST_CHECK(display_to_canvas(letterboxed, x, y));
        CAMERA_TEST_CHECK(x == 640 && y == 360);
        x = 512;
        y = 10;
        CAMERA_TEST_CHECK(!display_to_canvas(letterboxed, x, y));
        x = 10;
        y = 700;
        CAMERA_TEST_CHECK(!display_to_canvas(letterboxed, x, y));

        const auto large = compute_display_transform(1600, 900);
        CAMERA_TEST_CHECK(std::abs(large.scale - 1.25) < 0.001);
        x = 1599;
        y = 899;
        CAMERA_TEST_CHECK(display_to_canvas(large, x, y));
        CAMERA_TEST_CHECK(x == 1279 && y == 719);
    }

    return 0;
}
