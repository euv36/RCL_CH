#include "laptop/opencv_app.hpp"

#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include "opencv_ui_layout.hpp"
#include "ui_status.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <utility>
#include <vector>

#include "cam_settings_config.hpp"
#include "clipboard_text.hpp"
#include "contracts.hpp"
#include "json_config.hpp"
#include "robot_pose/field_geometry_profile_json.hpp"
#include "help_ru.hpp"
#include "gate_sampling.hpp"
#include "hsv_color.hpp"
#include "hsv_panel.hpp"
#include "preview_support.hpp"
#include "source_controller.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace camera_cpp::laptop {

namespace {

constexpr int kWindowW = 1280;
constexpr int kWindowH = 720;
constexpr const char* kMainWindow = "Camera";
constexpr const char* kFieldMapWindow = "FIELD MAP";
constexpr const char* kHsvWindow = "HSV MASK";
constexpr const char* kCamWindow = "CAM SET";
constexpr const char* kHelpWindow = "INFO";

using clock = std::chrono::steady_clock;

// Переводит legacy L (0..100) в 8-битный OpenCV Lab.
int lab_l_to_u8(int value) {
    return std::clamp(static_cast<int>(std::lround(value * 255.0 / 100.0)), 0, 255);
}

// Переводит legacy a/b (-128..127) в 8-битный OpenCV Lab со сдвигом 128.
int lab_ab_to_u8(int value) {
    return std::clamp(static_cast<int>(std::lround(value + 128.0)), 0, 255);
}

// Строит порог трекинга из сохранённого LAB-диапазона ворот.
GateThreshold threshold_from_lab(const GateLab& lab) {
    GateThreshold threshold;
    threshold.l_min = lab_l_to_u8(lab[0]);
    threshold.l_max = lab_l_to_u8(lab[1]);
    threshold.a_min = lab_ab_to_u8(lab[2]);
    threshold.a_max = lab_ab_to_u8(lab[3]);
    threshold.b_min = lab_ab_to_u8(lab[4]);
    threshold.b_max = lab_ab_to_u8(lab[5]);
    if (threshold.l_min > threshold.l_max) std::swap(threshold.l_min, threshold.l_max);
    if (threshold.a_min > threshold.a_max) std::swap(threshold.a_min, threshold.a_max);
    if (threshold.b_min > threshold.b_max) std::swap(threshold.b_min, threshold.b_max);
    threshold.configured = true;
    return threshold;
}

// Выводит tolerантный порог из цвета ворот, если LAB-диапазон не сохранён.
GateThreshold threshold_from_color(const std::array<int, 3>& color) {
    const uint8_t r = static_cast<uint8_t>(std::clamp(color[0], 0, 255));
    const uint8_t g = static_cast<uint8_t>(std::clamp(color[1], 0, 255));
    const uint8_t b = static_cast<uint8_t>(std::clamp(color[2], 0, 255));
    const RgbLab lab = rgb_to_lab_u8(r, g, b);
    GateLab legacy{};
    legacy[0] = std::clamp(static_cast<int>(std::lround(lab.L)) - 10, 0, 100);
    legacy[1] = std::clamp(static_cast<int>(std::lround(lab.L)) + 10, 0, 100);
    legacy[2] = std::clamp(static_cast<int>(std::lround(lab.A)) - 15, -128, 127);
    legacy[3] = std::clamp(static_cast<int>(std::lround(lab.A)) + 15, -128, 127);
    legacy[4] = std::clamp(static_cast<int>(std::lround(lab.B)) - 15, -128, 127);
    legacy[5] = std::clamp(static_cast<int>(std::lround(lab.B)) + 15, -128, 127);
    return threshold_from_lab(legacy);
}

// Читает системный буфер обмена; непечатные символы отбрасываются ниже.
std::string clipboard_utf8() {
#if defined(_WIN32)
    if (!OpenClipboard(nullptr)) return {};
    HANDLE handle = GetClipboardData(CF_UNICODETEXT);
    if (handle == nullptr) {
        CloseClipboard();
        return {};
    }
    const wchar_t* data = static_cast<const wchar_t*>(GlobalLock(handle));
    if (data == nullptr) {
        CloseClipboard();
        return {};
    }
    const std::wstring wide(data);
    GlobalUnlock(handle);
    CloseClipboard();

    std::string utf8;
    for (wchar_t ch : wide) {
        if (ch <= 0x7F) {
            utf8.push_back(static_cast<char>(ch));
        } else if (ch <= 0x7FF) {
            utf8.push_back(static_cast<char>(0xC0 | (ch >> 6)));
            utf8.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        } else {
            utf8.push_back(static_cast<char>(0xE0 | (ch >> 12)));
            utf8.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
            utf8.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        }
    }
    return sanitize_clipboard_bytes(utf8);
#else
    return {};
#endif
}

// Qt HighGUI returns logical image rect, not the physical client size; use Win32.
std::pair<int, int> window_view_size() {
#if defined(_WIN32)
    if (HWND hwnd = FindWindowA(nullptr, kMainWindow)) {
        RECT rect{};
        if (GetClientRect(hwnd, &rect) && rect.right > rect.left && rect.bottom > rect.top) {
            return {rect.right - rect.left, rect.bottom - rect.top};
        }
    }
#endif
    const auto view = cv::getWindowImageRect(kMainWindow);
    return {view.width > 0 ? view.width : kWindowW,
            view.height > 0 ? view.height : kWindowH};
}

CvRect input_rect() { return compute_ui_layout().source; }
CvRect connect_rect() { return compute_ui_layout().connect; }

// Рисует текст, разбитый по ширине area; лишние строки не выводятся.
void draw_wrapped(cv::Mat& canvas, const std::string& text, const CvRect& area, double scale,
                  int line_step, int max_lines, const cv::Scalar& color) {
    const auto lines = wrap_text_lines(text, area.w, scale, max_lines);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        cv::putText(canvas, lines[i],
                    {area.x, area.y + line_step + static_cast<int>(i) * line_step},
                    cv::FONT_HERSHEY_SIMPLEX, scale, color, 1, cv::LINE_AA);
    }
}

// Однострочная подпись с явным масштабом; обрезка — только страховка от выхода за панель.
void draw_text_fit(cv::Mat& canvas, std::string text, int x, int y, int max_width, double scale,
                   const cv::Scalar& color) {
    int baseline = 0;
    while (!text.empty() &&
           cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, 1, &baseline).width > max_width) {
        text.pop_back();
    }
    cv::putText(canvas, text, {x, y}, cv::FONT_HERSHEY_SIMPLEX, scale, color, 1, cv::LINE_AA);
}

// Верхний ряд кнопок: режимы, пауза и дополнительные окна.
std::array<CvButton, 11> top_buttons() {
    const std::array<const char*, 11> labels = {
        "BITMAP", "L", "A", "B", "PAUSE", "CAM SET", "FIELD MAP", "BIND", "POS", "HSV", "INFO"};
    const std::array<int, 11> widths = {82, 36, 36, 36, 64, 85, 92, 62, 46, 56, 52};
    std::array<CvButton, 11> buttons{};
    int x = 20;
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        buttons[i].rect = {x, 10, widths[i], 34};
        buttons[i].label = labels[i];
        x += widths[i] + 6;
    }
    return buttons;
}

// Нижние слайдеры LAB: по два на каждый канал.
std::array<CvSlider, 6> bottom_sliders() {
    std::array<CvSlider, 6> sliders{};
    const std::array<const char*, 6> labels = {"L min", "L max", "A min", "A max", "B min", "B max"};
    const auto rects = bottom_slider_rects();
    for (int i = 0; i < 6; ++i) {
        sliders[i].label = labels[i];
        sliders[i].rect = rects[i];
        sliders[i].min = (i >= 2) ? -128 : 0;
        sliders[i].max = (i >= 2) ? 127 : 100;
    }
    return sliders;
}

// Кнопки сохранения ворот внизу окна.
std::array<CvButton, 6> bottom_buttons() {
    std::array<CvButton, 6> buttons{};
    buttons[0].rect = {30, 610, 130, 32};
    buttons[0].label = "TARGET G1";
    buttons[1].rect = {170, 610, 100, 32};
    buttons[1].label = "SAVE G1";
    buttons[2].rect = {280, 610, 100, 32};
    buttons[2].label = "SAVE G2";
    buttons[3].rect = {390, 610, 100, 32};
    buttons[3].label = "SAVE G3";
    buttons[4].rect = {500, 610, 120, 32};
    buttons[4].label = "RESET THR";
    buttons[5].rect = {630, 610, 120, 32};
    buttons[5].label = "UNDO";
    return buttons;
}

// Области двух квадратных превью: исходный кадр и результат трекинга.
std::array<CvRect, 2> preview_areas() {
    const auto layout = compute_ui_layout();
    return {layout.preview_left, layout.preview_right};
}

// Возвращает индекс кнопки под курсором или -1.
int button_at(const std::array<CvButton, 11>& buttons, int x, int y) {
    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        if (buttons[i].rect.contains(x, y)) return i;
    }
    return -1;
}

// Кнопки окна CAM SET.
std::array<CvButton, 5> cam_buttons() {
    const std::array<const char*, 5> labels = {
        "SAFE DEFAULTS", "SAVE NOW", "SEND TO PI", "ROLE OURS", "ROLE OPP"};
    const std::array<int, 5> widths = {130, 96, 100, 96, 96};
    std::array<CvButton, 5> buttons{};
    int x = 12;
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        buttons[i].rect = {x, 400, widths[i], 28};
        buttons[i].label = labels[i];
        x += widths[i] + 6;
    }
    return buttons;
}

// Вкладки справки INFO: идентификаторы разделов на латинице для HighGUI.
std::array<CvButton, 7> help_tabs() {
    const auto& sections = HelpRu::sections();
    std::array<CvButton, 7> buttons{};
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        buttons[i].rect = {10 + static_cast<int>(i) * 126, 10, 120, 28};
        buttons[i].label = i < sections.size() ? sections[i].id : "";
    }
    return buttons;
}

// Индекс кнопки под курсором или -1.
template <std::size_t N>
int find_button(const std::array<CvButton, N>& buttons, int x, int y) {
    for (std::size_t i = 0; i < N; ++i) {
        if (buttons[i].rect.contains(x, y)) return static_cast<int>(i);
    }
    return -1;
}

// Проверяет, существует ли окно и видно ли оно (false при закрытии крестиком).
bool window_visible(const char* name) {
    try {
        return cv::getWindowProperty(name, cv::WND_PROP_VISIBLE) >= 1;
    } catch (...) {
        return false;
    }
}

// Статический мост HighGUI → экземпляр приложения.
void on_mouse(int event, int x, int y, int flags, void* userdata) {
    auto* app = static_cast<OpenCVApp*>(userdata);
    if (app != nullptr && app->map_display_point(x, y)) {
        app->handle_mouse(event, x, y, flags);
    }
}

// Мосты для вспомогательных окон; имя окна передаётся в приложение.
void on_cam_mouse(int event, int x, int y, int flags, void* userdata) {
    (void)flags;
    auto* app = static_cast<OpenCVApp*>(userdata);
    if (app != nullptr) app->handle_aux_mouse("CAM SET", event, x, y);
}

void on_help_mouse(int event, int x, int y, int flags, void* userdata) {
    (void)flags;
    auto* app = static_cast<OpenCVApp*>(userdata);
    if (app != nullptr) app->handle_aux_mouse("INFO", event, x, y);
}

void on_field_map_mouse(int event, int x, int y, int flags, void* userdata) {
    auto* app = static_cast<OpenCVApp*>(userdata);
    if (app != nullptr) app->handle_field_map_mouse(event, x, y, flags);
}

} // namespace

void clear_operational_gates(AppState& state) {
    for (int i = 0; i < 3; ++i) {
        RadarGate& radar = state.radar_gates[static_cast<std::size_t>(i)];
        radar.id = i + 1;
        radar.enabled = state.gate_enabled[static_cast<std::size_t>(i)];
        radar.found = false;
        radar.angle_deg = 0.0F;
        radar.distance_cm = 0.0F;
        radar.rgb = state.gate_colors[static_cast<std::size_t>(i)];
    }
}

void apply_pi_status(const ParsedStatus& status, AppState& state) {
    clear_operational_gates(state);
    if (!status.valid) {
        state.pi_status_summary = "PI: INVALID status";
        return;
    }
    if (status.stale) {
        state.pi_status_summary = "PI: STALE status";
        return;
    }
    std::ostringstream out;
    out << "PI " << status.src << " fps " << status.fps;
    state.pi_status_summary = out.str();
    for (int i = 0; i < 3; ++i) {
        const std::size_t index = static_cast<std::size_t>(i);
        RadarGate& radar = state.radar_gates[index];
        radar.found = status.gates[index].found && state.gate_enabled[index];
        if (radar.found) {
            radar.angle_deg = status.gates[index].angle_deg;
            radar.distance_cm = status.gates[index].dist_cm;
        }
    }
}

std::string pc_local_field_label(const FieldRegionDiagnostics& diagnostics) {
    if (!diagnostics.valid) {
        const char* reason = diagnostics.reason != nullptr ? diagnostics.reason : "unknown";
        return "PC LOCAL FIELD ROI INVALID: " + std::string(reason);
    }
    return "PC LOCAL FIELD ROI " +
           std::to_string(static_cast<int>(diagnostics.coverage * 100.0F)) +
           "% / margin " + std::to_string(diagnostics.boundary_margin_px) + "px";
}

OpenCVApp::OpenCVApp()
    : OpenCVApp(std::filesystem::path("saved_gates.json"), GateStore{}) {}

OpenCVApp::OpenCVApp(std::filesystem::path gates_path, GateStore store,
                     GateNowFn now, GatePublishFn publish)
    : gate_store_(std::move(store)),
      gates_path_(std::move(gates_path)),
      now_(std::move(now)),
      publish_fn_(std::move(publish)) {
    canvas_ = cv::Mat(kWindowH, kWindowW, CV_8UC3, cv::Scalar(18, 18, 22));
    load_field_map_profile();
    field_map_layout_ = fit_field_map(field_map_profile_, {0, 0, 960, 720});
    log_.push("Camera UI: CONNECT to Pi IP or camera index");
}

std::string OpenCVApp::source_input() const {
    return state_.camera_source_text;
}

void OpenCVApp::append_source_text(std::string_view text) {
    laptop::append_source_text(state_, text);
}

void OpenCVApp::backspace_source() {
    laptop::handle_source_backspace(state_);
}

AppState& OpenCVApp::state() { return state_; }
const AppState& OpenCVApp::state() const { return state_; }

bool OpenCVApp::has_frame() const noexcept { return !source_frame_.empty(); }
cv::Size OpenCVApp::last_frame_size() const noexcept { return source_frame_.size(); }
int OpenCVApp::frames_processed() const noexcept { return frames_processed_; }

PcUiStatus OpenCVApp::pc_ui_status(std::chrono::steady_clock::time_point now) const {
    if (state_.paused) return make_pc_ui(true, false, 0.0, 0.0, false);
    const bool recent = pc_ui_has_last_ && pc_ui_now_fps_ > 0.0 &&
                        std::chrono::duration<double>(now - pc_ui_last_frame_at_).count() <= 1.0;
    return make_pc_ui(false, recent, pc_ui_now_fps_, pc_ui_avg_fps_, pc_ui_has_avg_);
}

void OpenCVApp::load_saved_gates() {
    load_gate_config();
}

void OpenCVApp::load_gate_config() {
    state_.gate_enabled.fill(false);
    state_.gate_ui = GateUiStatus{};
    state_.gate_ui.target_gate = target_gate_;
    state_.gate_ui.local = GateLocalState::Idle;
    state_.gate_ui.pi = GatePiState::NotAttempted;
    colors_dirty_ = false;
    reset_pending_slot_ = 0;
    reset_pending_generation_ = 0;
    reset_pending_at_ = {};
    state_.gate_ui.reset_pending_slot = 0;
    clear_selection("config loaded");

    const GateLoadReport report = gate_store_.load_checked(gates_path_);
    if (report.status == GateLoadStatus::Missing) {
        state_.gate_ui.config = GateConfigState::Missing;
        log_.push("saved_gates.json not found; gates disabled");
    } else if (report.status == GateLoadStatus::Invalid) {
        state_.gate_ui.config = GateConfigState::Unreadable;
        state_.gate_ui.local_detail = report.error;
        log_.push("saved_gates.json unreadable; writes disabled: " + report.error);
    } else {
        state_.gate_ui.config = GateConfigState::Ok;
        for (int i = 0; i < 3; ++i) {
            const GateId id = static_cast<GateId>(i + 1);
            const auto record = gate_store_.gate(id);
            state_.gate_enabled[i] = record.has_value() && record->enabled;
            if (record.has_value()) state_.gate_colors[i] = record->rgb;
        }
        colors_dirty_ = true;
        state_.gate_ui.publish_pending = true;
        log_.push("saved gates restored");
    }
    refresh_target_status();
    refresh_undo_state();
}

void OpenCVApp::clear_selection(const std::string& reason) {
    selecting_ = false;
    selection_target_ = 0;
    ++selection_generation_;
    selection_start_ = cv::Point{-1, -1};
    selection_current_ = cv::Point{-1, -1};
    state_.gate_ui.selection = GateSelectionState::None;
    state_.gate_ui.selection_reason = reason;
    state_.gate_ui.has_sample = false;
    state_.gate_ui.roi_w = 0;
    state_.gate_ui.roi_h = 0;
    state_.gate_ui.total_pixels = 0;
    state_.gate_ui.valid_pixels = 0;
    state_.gate_ui.rejected_pixels = 0;
    state_.gate_ui.median_rgb = {};
    state_.gate_ui.mean_rgb = {};
    state_.gate_ui.lab_center = {};
    state_.gate_ui.lab_range = {};
}

void OpenCVApp::refresh_target_status() {
    state_.gate_ui.target_gate = target_gate_;
    const auto record = gate_store_.gate(static_cast<GateId>(target_gate_));
    state_.gate_ui.target_enabled = record.has_value() && record->enabled;
    state_.gate_ui.target_has_lab = record.has_value() && record->lab.has_value();
    state_.gate_ui.publish_pending = colors_dirty_;
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
}


void OpenCVApp::refresh_tracking() {
    if (portrait_frame_.empty()) return;
    TrackInput input;
    input.portrait_rgb = &portrait_frame_;
    input.color_order = PixelColorOrder::RGB;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    for (int i = 0; i < 3; ++i) {
        if (!state_.gate_enabled[i]) continue;
        const auto record = gate_store_.gate(static_cast<GateId>(i + 1));
        input.thresholds[i] = record && record->lab.has_value()
            ? threshold_from_lab(*record->lab)
            : threshold_from_color(state_.gate_colors[i]);
    }
    track_results_ = tracker_.track(input);
    for (int i = 0; i < 3; ++i) gate_masks_[i] = track_results_[i].mask;

    // Операционный радар в режиме Local питается только PC-трекером.
    if (state_.source_kind == AppState::SourceKind::Local) {
        for (int i = 0; i < 3; ++i) {
            RadarGate& radar = state_.radar_gates[i];
            radar.id = i + 1;
            radar.enabled = state_.gate_enabled[i];
            radar.found = track_results_[i].found && radar.enabled;
            if (track_results_[i].found) {
                radar.angle_deg = track_results_[i].angle_deg;
                radar.distance_cm = track_results_[i].dist_cm;
            }
            radar.rgb = state_.gate_colors[i];
        }
    }

    processed_frame_ = portrait_frame_.clone();
    const auto& field_diag = tracker_.last_field_region();
    const cv::Mat& field_roi = tracker_.field_candidate_mask();
    if (field_diag.valid && !field_roi.empty()) {
        const cv::Size small_size(std::max(1, field_roi.cols / 2),
                                  std::max(1, field_roi.rows / 2));
        cv::resize(field_roi, field_roi_small_, small_size, 0.0, 0.0, cv::INTER_NEAREST);
        cv::Canny(field_roi_small_, field_edges_small_, 40.0, 120.0);
        cv::resize(field_edges_small_, field_edges_, field_roi.size(), 0.0, 0.0, cv::INTER_NEAREST);
        // Cyan boundary marks the actual vision search region, including the
        // gate-perimeter band. Diagnostics run at half resolution to reduce UI cost.
        processed_frame_.setTo(cv::Scalar(0, 235, 255), field_edges_);
    } else {
        field_roi_small_.release();
        field_edges_small_.release();
        field_edges_.release();
    }
    const std::string field_label = pc_local_field_label(field_diag);
    cv::putText(processed_frame_, field_label, {10, 22}, cv::FONT_HERSHEY_SIMPLEX,
                0.45, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);

    for (std::size_t gate_index = 0; gate_index < track_results_.size(); ++gate_index) {
        const auto& result = track_results_[gate_index];
        for (std::size_t fragment_index = 0; fragment_index < result.fragments.size(); ++fragment_index) {
            const auto& fragment = result.fragments[fragment_index];
            cv::rectangle(processed_frame_, fragment.bbox, cv::Scalar(255, 170, 0), 1);
            const std::string fragment_label = "G" + std::to_string(gate_index + 1) +
                                               ":F" + std::to_string(fragment_index + 1);
            cv::putText(processed_frame_, fragment_label,
                        {fragment.bbox.x, std::max(12, fragment.bbox.y - 3)},
                        cv::FONT_HERSHEY_SIMPLEX, 0.32, cv::Scalar(255, 170, 0), 1, cv::LINE_AA);
        }
        if (!result.found || result.bbox.width <= 0) continue;
        cv::rectangle(processed_frame_, result.bbox, cv::Scalar(40, 220, 90), 2);
        const std::string label = "G" + std::to_string(gate_index + 1) +
                                  " " + std::to_string(static_cast<int>(result.angle_deg)) + "deg";
        cv::putText(processed_frame_, label, {result.bbox.x, result.bbox.y - 5},
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(40, 220, 90), 1);
    }
}

void OpenCVApp::apply_status(const ParsedStatus& status) {
    apply_pi_status(status, state_);
}

void OpenCVApp::process_frame(const cv::Mat& rgb) {
    if (rgb.empty()) return;
    if (last_input_size_ != rgb.size()) {
        if (selecting_ || selection_target_ != 0) {
            clear_selection("input size changed");
        }
        last_input_size_ = rgb.size();
    }
    source_frame_ = rgb.clone();

    cv::Mat rotated;
    cv::rotate(rgb, rotated, cv::ROTATE_90_COUNTERCLOCKWISE);
    const cv::Size target(contracts::kLaptopPortraitW, contracts::kLaptopPortraitH);
    const int interpolation = rotated.cols > target.width || rotated.rows > target.height
        ? cv::INTER_AREA : cv::INTER_LINEAR;
    cv::resize(rotated, portrait_frame_, target, 0, 0, interpolation);

    ++frames_processed_;
    if (!state_.paused) {
        const auto now = now_ ? now_() : clock::now();
        if (pc_ui_has_last_) {
            const double dt = std::chrono::duration<double>(now - pc_ui_last_frame_at_).count();
            pc_ui_now_fps_ = (dt > 0.0 && dt <= 1.0) ? 1.0 / dt : 0.0;
        }
        if (!pc_ui_window_started_) {
            pc_ui_window_started_ = true;
            pc_ui_window_start_ = now;
            pc_ui_window_frames_ = 1;
        } else {
            const double window = std::chrono::duration<double>(now - pc_ui_window_start_).count();
            if (window > 1.0) {
                pc_ui_window_start_ = now;
                pc_ui_window_frames_ = 1;
                pc_ui_has_avg_ = false;
            } else {
                ++pc_ui_window_frames_;
                if (window >= 0.5) {
                    pc_ui_avg_fps_ = pc_ui_window_frames_ / window;
                    pc_ui_has_avg_ = true;
                    pc_ui_window_start_ = now;
                    pc_ui_window_frames_ = 0;
                }
            }
        }
        pc_ui_last_frame_at_ = now;
        pc_ui_has_last_ = true;
    }
    refresh_tracking();
}

void OpenCVApp::connect_source() {
    need_connect_ = false;
    // Любая попытка подключения (включая неудачную) очищает live-состояние.
    clear_operational_gates(state_);
    const auto request = parse_connect(state_.camera_source_text);
    if (!request.valid()) {
        state_.connect_error = request.error;
        log_.push("CONNECT failed: " + request.error);
        return;
    }
    ++source_generation_;
    clear_selection("source changed");
    source_frame_.release();
    portrait_frame_.release();
    processed_frame_.release();
    last_input_size_ = {};
    state_.gate_ui.pi = GatePiState::NotAttempted;
    apply_connect(state_, request);
    video_client_.disconnect();
    capture_.release();
    has_status_ = false;
    status_json_.clear();
    pi_video_seen_ = false;
    pi_connect_started_ = clock::now();
    pi_last_frame_at_ = {};
    pi_sync_until_ = {};
    if (request.kind == AppState::SourceKind::Pi) {
        if (!video_client_.connect(request.host, request.port)) {
            state_.connect_error = "Cannot create video socket";
            state_.pi_status_summary = "Pi video socket error";
            log_.push("Cannot create video socket for Pi " + request.host);
        } else {
            state_.connect_error.clear();
            state_.pi_status_summary = "Connecting to Pi; waiting for first frame";
            log_.push("Video request sent to Pi " + request.host + "; waiting for frames");
        }
    } else if (request.kind == AppState::SourceKind::Local) {
        capture_.open(request.camera_index, cv::CAP_ANY);
        capture_.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
        capture_.set(cv::CAP_PROP_FRAME_WIDTH, 1920);
        capture_.set(cv::CAP_PROP_FRAME_HEIGHT, 1080);
        if (!capture_.isOpened()) {
            state_.connect_error = "Cannot open local camera";
            log_.push("Cannot open camera " + std::to_string(request.camera_index));
        } else {
            state_.connect_error.clear();
            log_.push("Local camera " + std::to_string(request.camera_index));
        }
    }
}

void OpenCVApp::save_gate(int slot) {
    if (slot < 1 || slot > 3) return;
    // G3 (ball) keeps its legacy behavior in M3; only G1/G2 use the safe path.
    if (slot <= 2) {
        save_gate_safe(slot);
        return;
    }
    if (portrait_frame_.empty()) return;
    const std::size_t index = static_cast<std::size_t>(slot - 1);

    cv::Vec3b mean_color{0, 0, 0};
    if (selecting_ && selection_start_.x >= 0) {
        const auto fitted = fit_rect(468, 520, portrait_frame_.cols, portrait_frame_.rows);
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        if (!preview_point_to_image(fitted, selection_start_.x, selection_start_.y,
                                    portrait_frame_.cols, portrait_frame_.rows, x1, y1) ||
            !preview_point_to_image(fitted, selection_current_.x, selection_current_.y,
                                    portrait_frame_.cols, portrait_frame_.rows, x2, y2)) {
            selecting_ = false;
            log_.push("SAVE G" + std::to_string(slot) + " selection outside");
            return;
        }
        const cv::Rect selection(std::min(x1, x2), std::min(y1, y2),
                                 std::abs(x2 - x1) + 1, std::abs(y2 - y1) + 1);
        const cv::Rect clipped = selection & cv::Rect(0, 0, portrait_frame_.cols, portrait_frame_.rows);
        if (clipped.width <= 0 || clipped.height <= 0) {
            selecting_ = false;
            log_.push("SAVE G" + std::to_string(slot) + " selection empty");
            return;
        }
        const cv::Scalar mean = cv::mean(portrait_frame_(clipped));
        mean_color = cv::Vec3b(static_cast<uint8_t>(mean[0]), static_cast<uint8_t>(mean[1]),
                               static_cast<uint8_t>(mean[2]));
        selecting_ = false;
    } else {
        const cv::Rect center(portrait_frame_.cols / 2 - 20, portrait_frame_.rows / 2 - 20, 40, 40);
        const cv::Scalar mean = cv::mean(portrait_frame_(center));
        mean_color = cv::Vec3b(static_cast<uint8_t>(mean[0]), static_cast<uint8_t>(mean[1]),
                               static_cast<uint8_t>(mean[2]));
    }

    state_.gate_colors[index] = {mean_color[0], mean_color[1], mean_color[2]};
    const RgbLab lab = rgb_to_lab_u8(mean_color[0], mean_color[1], mean_color[2]);
    GateLab legacy{};
    legacy[0] = std::clamp(static_cast<int>(std::lround(lab.L)) - 10, 0, 100);
    legacy[1] = std::clamp(static_cast<int>(std::lround(lab.L)) + 10, 0, 100);
    legacy[2] = std::clamp(static_cast<int>(std::lround(lab.A)) - 15, -128, 127);
    legacy[3] = std::clamp(static_cast<int>(std::lround(lab.A)) + 15, -128, 127);
    legacy[4] = std::clamp(static_cast<int>(std::lround(lab.B)) - 15, -128, 127);
    legacy[5] = std::clamp(static_cast<int>(std::lround(lab.B)) + 15, -128, 127);

    gate_store_.upsert(static_cast<GateId>(slot),
                       {state_.gate_colors[index][0], state_.gate_colors[index][1],
                        state_.gate_colors[index][2]},
                       "unset", legacy);
    state_.gate_enabled[index] = true;
    const bool saved = gate_store_.save_atomic();
    state_.gate_save_status = saved ? "G" + std::to_string(slot) + " saved"
                                    : "G" + std::to_string(slot) + " save failed";
    log_.push(state_.gate_save_status);
    colors_dirty_ = true;
}

void OpenCVApp::save_gate_safe(int slot) {
    const std::size_t index = static_cast<std::size_t>(slot - 1);
    auto refuse = [&](const std::string& reason) {
        state_.gate_ui.selection = GateSelectionState::Invalid;
        state_.gate_ui.selection_reason = reason;
        state_.gate_ui.has_sample = false;
        state_.gate_ui.local = GateLocalState::Idle;
        state_.gate_ui.local_detail.clear();
        state_.gate_ui.last_operation.clear();
        state_.gate_ui.pi = GatePiState::NotAttempted;
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        log_.push("SAVE G" + std::to_string(slot) + " REFUSED: " + reason);
    };

    if (target_gate_ != slot) {
        refuse("target is G" + std::to_string(target_gate_));
        return;
    }
    if (!gate_store_.writable()) {
        refuse("config read-only");
        return;
    }
    if (portrait_frame_.empty()) {
        refuse("no frame");
        return;
    }
    if (selection_target_ != slot || selection_start_.x < 0) {
        refuse("no selection");
        return;
    }
    if (selection_source_generation_ != source_generation_) {
        refuse("source changed");
        return;
    }

    const auto fitted = fit_rect(468, 520, portrait_frame_.cols, portrait_frame_.rows);
    const SelectionResult mapped = map_preview_selection(
        fitted, selection_start_, selection_current_, portrait_frame_.cols, portrait_frame_.rows);
    if (!mapped.ok) {
        refuse(mapped.reason);
        return;
    }

    const GateSample sample = sample_gate_roi(portrait_frame_, mapped.rect);
    state_.gate_ui.has_sample = true;
    state_.gate_ui.roi_w = sample.roi.width;
    state_.gate_ui.roi_h = sample.roi.height;
    state_.gate_ui.total_pixels = sample.total_pixels;
    state_.gate_ui.valid_pixels = sample.valid_pixels;
    state_.gate_ui.rejected_pixels = sample.rejected_pixels;
    state_.gate_ui.median_rgb = sample.median_rgb;
    state_.gate_ui.mean_rgb = sample.mean_rgb;
    state_.gate_ui.lab_center = sample.lab_center;
    state_.gate_ui.lab_range = sample.lab_range;
    if (!sample.valid) {
        refuse(sample.reason);
        return;
    }
    state_.gate_ui.selection = GateSelectionState::Valid;
    state_.gate_ui.selection_reason.clear();

    GateRecord record;
    record.enabled = true;
    record.rgb = sample.mean_rgb;
    record.lab = sample.lab_range;
    const auto existing = gate_store_.gate(static_cast<GateId>(slot));
    record.role = existing ? existing->role : "unset";
    if (!existing) {
        const auto raw = gate_store_.raw_slot(static_cast<GateId>(slot));
        if (raw && raw->contains("role") && (*raw)["role"].is_string()) {
            const auto role = (*raw)["role"].get<std::string>();
            if (role == "ours" || role == "opponent") record.role = role;
        }
    }
    const GateCommitResult result = gate_store_.commit_record(static_cast<GateId>(slot), record);
    if (!result.ok) {
        state_.gate_ui.local = GateLocalState::Failed;
        state_.gate_ui.local_detail = result.error;
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        log_.push("SAVE G" + std::to_string(slot) + " FAILED: " + result.error);
        return;
    }

    state_.gate_colors[index] = {sample.mean_rgb[0], sample.mean_rgb[1], sample.mean_rgb[2]};
    state_.gate_enabled[index] = true;
    colors_dirty_ = true;
    ++config_generation_;
    reset_pending_slot_ = 0;
    reset_pending_generation_ = 0;
    reset_pending_at_ = {};
    state_.gate_ui.reset_pending_slot = 0;
    state_.gate_ui.local = GateLocalState::Saved;
    state_.gate_ui.local_detail = result.backup_created ? "BACKUP SAVED" : "";
    clear_selection("saved");
    refresh_target_status();
    refresh_undo_state();
    log_.push("G" + std::to_string(slot) + " LOCAL SAVED");
    (void)publish_colors();
}

GatePiState OpenCVApp::publish_colors(bool force) {
    const auto now = now_ ? now_() : clock::now();
    const bool has_publisher = static_cast<bool>(publish_fn_) || publisher_.bound();
    if (!has_publisher) {
        state_.gate_ui.pi = GatePiState::NotConnected;
        state_.gate_ui.publish_pending = colors_dirty_;
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        return state_.gate_ui.pi;
    }

    // A PUB message can be lost during ZeroMQ slow-joiner startup. Resend the
    // current gate configuration for 10 seconds after the first Pi frame, not
    // after app launch (the service may be started later than the UI).
    const bool sync_window = state_.source_kind == AppState::SourceKind::Pi &&
                             pi_video_seen_ && pi_sync_until_ != clock::time_point{} && now < pi_sync_until_;
    const bool periodic = sync_window && now - last_color_send_ >= std::chrono::seconds(2);
    if (!force && !colors_dirty_ && !periodic) return state_.gate_ui.pi;

    std::vector<GateColorOut> out;
    const auto roles = gate_store_.roles();
    for (int i = 0; i < 3; ++i) {
        if (!state_.gate_enabled[i]) continue;
        const auto record = gate_store_.gate(static_cast<GateId>(i + 1));
        out.push_back({i + 1, state_.gate_colors[i], roles[i], record ? record->lab : std::nullopt});
    }
    const bool sent = publish_fn_ ? publish_fn_(out) : publisher_.publish_gates(out);
    last_color_send_ = now;
    if (sent) {
        state_.gate_ui.pi = GatePiState::Sent;
        state_.gate_ui.pi_confirmation_available = false;
        state_.gate_ui.publish_pending = false;
        colors_dirty_ = false;
    } else {
        state_.gate_ui.pi = GatePiState::Failed;
        state_.gate_ui.publish_pending = true;
        colors_dirty_ = true;
    }
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
    return state_.gate_ui.pi;
}

void OpenCVApp::render_main() {
    canvas_.setTo(cv::Scalar(18, 18, 22));
    const auto buttons = top_buttons();
    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        bool active = false;
        if (i == 0) active = state_.view_mode == AppState::ViewMode::Bitmap;
        if (i == 1) active = state_.view_mode == AppState::ViewMode::LabL;
        if (i == 2) active = state_.view_mode == AppState::ViewMode::LabA;
        if (i == 3) active = state_.view_mode == AppState::ViewMode::LabB;
        if (i == 4) active = state_.paused;
        if (i == 5) active = state_.show_cam_settings;
        if (i == 6) active = state_.show_field_map;
        if (i == 8 && state_.position_preset == 1) active = true;
        if (i == 9) active = state_.show_hsv;
        if (i == 10) active = state_.show_help;
        buttons[i].draw(canvas_, active);
    }

    cv::Mat left_view = portrait_frame_;
    if (!portrait_frame_.empty() && state_.view_mode != AppState::ViewMode::Bitmap) {
        cv::Mat lab;
        cv::cvtColor(portrait_frame_, lab, cv::COLOR_RGB2Lab);
        std::vector<cv::Mat> channels;
        cv::split(lab, channels);
        int channel = 0;
        if (state_.view_mode == AppState::ViewMode::LabA) channel = 1;
        if (state_.view_mode == AppState::ViewMode::LabB) channel = 2;
        cv::Mat gray = channels[channel].clone();
        cv::cvtColor(gray, left_view, cv::COLOR_GRAY2RGB);
    }

    cv::Mat left_bgr;
    cv::Mat right_bgr;
    if (!left_view.empty()) cv::cvtColor(left_view, left_bgr, cv::COLOR_RGB2BGR);
    if (!processed_frame_.empty()) cv::cvtColor(processed_frame_, right_bgr, cv::COLOR_RGB2BGR);

    const auto areas = preview_areas();
    for (std::size_t i = 0; i < areas.size(); ++i) {
        const cv::Mat& image = i == 0 ? left_bgr : right_bgr;
        cv::rectangle(canvas_, {areas[i].x, areas[i].y},
                      {areas[i].x + areas[i].w, areas[i].y + areas[i].h},
                      cv::Scalar(80, 80, 80), 1);
        if (!image.empty()) {
            const auto fitted = fit_rect(areas[i].w, areas[i].h, image.cols, image.rows);
            cv::Mat resized;
            cv::resize(image, resized, {fitted.w, fitted.h}, 0, 0, cv::INTER_AREA);
            resized.copyTo(canvas_(cv::Rect(areas[i].x + fitted.x, areas[i].y + fitted.y,
                                            fitted.w, fitted.h)));
        }
    }
    if (selecting_ && selection_start_.x >= 0) {
        const auto preview = preview_areas();
        const cv::Point a(preview[0].x + selection_start_.x, preview[0].y + selection_start_.y);
        const cv::Point b(preview[0].x + selection_current_.x, preview[0].y + selection_current_.y);
        cv::rectangle(canvas_, a, b, cv::Scalar(0, 220, 0), 1);
    }

    CvTextInput input;
    input.rect = input_rect();
    input.text = state_.camera_source_text;
    input.active = state_.input_active;
    input.draw(canvas_);
    CvButton connect;
    connect.rect = connect_rect();
    connect.label = "CONNECT";
    connect.draw(canvas_, false);

    const auto layout = compute_ui_layout();
    const auto now = now_ ? now_() : clock::now();
    double age_seconds = 0.0;
    if (has_status_) {
        age_seconds = std::max(0.0, std::chrono::duration<double>(now - status_received_at_).count());
    }
    const auto pi_ui = make_pi_ui(status_, has_status_, age_seconds);
    const auto pc_ui = pc_ui_status(now);

    cv::rectangle(canvas_, {layout.pc_ui.x, layout.pc_ui.y},
                  {layout.pc_ui.x + layout.pc_ui.w, layout.pc_ui.y + layout.pc_ui.h},
                  cv::Scalar(80, 80, 80), 1);
    draw_text_fit(canvas_, "PC UI", layout.pc_ui.x + 5, layout.pc_ui.y + 16, layout.pc_ui.w - 10,
               0.45, cv::Scalar(120, 220, 255));
    draw_text_fit(canvas_, pc_ui.now, layout.pc_ui.x + 5, layout.pc_ui.y + 34,
               layout.pc_ui.w - 10, 0.4, cv::Scalar(120, 220, 255));
    draw_text_fit(canvas_, pc_ui.avg, layout.pc_ui.x + 5, layout.pc_ui.y + 50,
               layout.pc_ui.w - 10, 0.4, cv::Scalar(120, 220, 255));

    cv::rectangle(canvas_, {layout.pi.x, layout.pi.y},
                  {layout.pi.x + layout.pi.w, layout.pi.y + layout.pi.h},
                  cv::Scalar(80, 80, 80), 1);
    cv::Scalar pi_color(160, 220, 160);
    if (pi_ui.header.find("STALE") != std::string::npos ||
        pi_ui.header.find("INVALID") != std::string::npos) {
        pi_color = cv::Scalar(80, 180, 230);
    } else if (pi_ui.header.find("UNAVAILABLE") != std::string::npos) {
        pi_color = cv::Scalar(150, 150, 150);
    }
    draw_text_fit(canvas_, pi_ui.header, layout.pi.x + 5, layout.pi.y + 18, layout.pi.w - 10,
               0.45, pi_color);
    for (std::size_t i = 0; i < pi_ui.metrics.size(); ++i) {
        const int column = i < 8 ? 0 : 1;
        const int row = static_cast<int>(i % 8);
        const int x = layout.pi.x + 5 + column * 120;
        const int y = 150 + row * 14;
        draw_text_fit(canvas_, pi_ui.metrics[i], x, y, 130, 0.36, cv::Scalar(220, 220, 220));
    }
    draw_text_fit(canvas_, pi_ui.field, layout.pi.x + 5, 262, layout.pi.w - 10, 0.38,
               cv::Scalar(200, 220, 200));
    draw_text_fit(canvas_, pi_ui.fragments, layout.pi.x + 5, 276, layout.pi.w - 10, 0.38,
               cv::Scalar(200, 220, 200));
    draw_text_fit(canvas_, pi_ui.timing, layout.pi.x + 5, 290, layout.pi.w - 10, 0.38,
               cv::Scalar(200, 220, 200));
    draw_text_fit(canvas_, pi_ui.stages, layout.pi.x + 5, 304, layout.pi.w - 10, 0.34,
               cv::Scalar(190, 190, 190));

    cv::rectangle(canvas_, {layout.gate.x, layout.gate.y},
                  {layout.gate.x + layout.gate.w, layout.gate.y + layout.gate.h},
                  cv::Scalar(80, 80, 80), 1);
    draw_wrapped(canvas_, state_.gate_ui.text,
                 {layout.gate.x + 5, layout.gate.y, layout.gate.w - 10, layout.gate.h},
                 0.4, 14, 5, cv::Scalar(220, 220, 220));
    log_.draw(canvas_, layout.log);
    if (!state_.connect_error.empty()) {
        draw_wrapped(canvas_, state_.connect_error, layout.error, 0.4, 14, 3,
                     cv::Scalar(80, 80, 230));
    }

    auto bottom = bottom_buttons();
    if (!bottom.empty()) bottom[0].label = "TARGET G" + std::to_string(target_gate_);
    if (bottom.size() >= 5) bottom[4].label = reset_pending_slot_ > 0 ? "CONFIRM?" : "RESET THR";
    for (std::size_t i = 0; i < bottom.size(); ++i) {
        bottom[i].draw(canvas_, reset_pending_slot_ > 0 && i == 4);
    }

    auto sliders = bottom_sliders();
    const auto gate_record = gate_store_.gate(static_cast<GateId>(target_gate_));
    if (gate_record && gate_record->lab) {
        cv::putText(canvas_, "LAB (saved)", {770, 632}, cv::FONT_HERSHEY_SIMPLEX,
                    0.4, cv::Scalar(160, 220, 160), 1);
        for (std::size_t i = 0; i < sliders.size(); ++i) {
            sliders[i].value = (*gate_record->lab)[i];
        }
        for (const auto& slider : sliders) slider.draw(canvas_);
    } else {
        cv::putText(canvas_, "LAB (not calibrated)", {770, 632}, cv::FONT_HERSHEY_SIMPLEX,
                    0.4, cv::Scalar(140, 180, 240), 1);
    }

    const auto [view_w, view_h] = window_view_size();
    display_transform_ = compute_display_transform(view_w, view_h);
    display_.create(view_h, view_w, canvas_.type());
    display_.setTo(cv::Scalar(0, 0, 0));
    cv::Mat scaled;
    cv::resize(canvas_, scaled,
               {std::lround(kWindowW * display_transform_.scale),
                std::lround(kWindowH * display_transform_.scale)},
               0, 0, cv::INTER_LINEAR);
    scaled.copyTo(display_(cv::Rect(display_transform_.offset_x, display_transform_.offset_y,
                                    scaled.cols, scaled.rows)));
    cv::imshow(kMainWindow, display_);
}

cv::Mat OpenCVApp::build_field_map_frame() const {
    cv::Mat frame(720, 960, CV_8UC3, cv::Scalar(18, 26, 22));
    FieldMapModelInput input;
    input.profile = &field_map_profile_;
    input.profile_preview_only = field_map_profile_preview_only_;
    input.transport_available = has_status_ && status_.valid;
    input.transport_stale = status_.stale;
    if (has_status_ && status_received_at_ != clock::time_point{}) {
        const auto now = now_ ? now_() : clock::now();
        if (now - status_received_at_ > std::chrono::seconds(2)) input.transport_stale = true;
    }
    input.payload_state = status_.robot_pose_payload_state;
    input.pose_status = status_.robot_pose ? &*status_.robot_pose : nullptr;
    const auto model = build_field_map_model(input);
    camera_cpp::laptop::render_field_map(frame, field_map_profile_, model,
                                         field_map_layout_, field_map_profile_preview_only_);
    if (!field_map_profile_load_error_.empty()) {
        cv::putText(frame, "PROFILE LOAD ERROR: " + field_map_profile_load_error_,
                    {18, 124}, cv::FONT_HERSHEY_SIMPLEX, 0.42,
                    cv::Scalar(80, 160, 255), 1, cv::LINE_AA);
    }
    return frame;
}

void OpenCVApp::render_field_map() {
    if (!field_map_window_created_) {
        cv::namedWindow(kFieldMapWindow, cv::WINDOW_NORMAL | cv::WINDOW_KEEPRATIO);
        cv::resizeWindow(kFieldMapWindow, 960, 720);
        cv::setMouseCallback(kFieldMapWindow, on_field_map_mouse, this);
        field_map_window_created_ = true;
    }
    field_map_canvas_ = build_field_map_frame();
    cv::imshow(kFieldMapWindow, field_map_canvas_);
}

void OpenCVApp::load_field_map_profile() {
    field_map_profile_ = make_rcj_2026_field_preview_profile();
    field_map_profile_preview_only_ = true;
    field_map_profile_load_error_.clear();
    auto directory = gates_path_.parent_path();
    if (directory.empty()) directory = ".";
    const auto profile_path = directory / "field_geometry_profile.json";
    std::string warning;
    const auto document = read_json_file(profile_path, &warning);
    if (!document) {
        if (std::filesystem::exists(profile_path)) field_map_profile_load_error_ = warning;
        return;
    }
    const auto parsed = robot_pose::parse_field_geometry_profile_json(*document);
    if (!parsed.valid()) {
        field_map_profile_load_error_ = parsed.errors.empty()
            ? "invalid field profile" : parsed.errors.front();
        return;
    }
    field_map_profile_ = *parsed.profile;
    field_map_profile_preview_only_ = false;
}

void OpenCVApp::handle_field_map_mouse(int event, int x, int y, int flags) {
    if (event == cv::EVENT_MOUSEWHEEL) {
        const int delta = cv::getMouseWheelDelta(flags);
        if (delta != 0) {
            const double factor = std::pow(1.12, static_cast<double>(delta) / 120.0);
            field_map_layout_ = field_map_zoom_at(field_map_layout_, factor,
                                                  {static_cast<double>(x), static_cast<double>(y)});
        }
        return;
    }
    if (event == cv::EVENT_LBUTTONDOWN) {
        field_map_dragging_ = true;
        field_map_last_mouse_ = {x, y};
        return;
    }
    if (event == cv::EVENT_MOUSEMOVE && field_map_dragging_) {
        field_map_layout_ = field_map_pan(field_map_layout_,
            static_cast<double>(x - field_map_last_mouse_.x),
            static_cast<double>(y - field_map_last_mouse_.y));
        field_map_last_mouse_ = {x, y};
        return;
    }
    if (event == cv::EVENT_LBUTTONUP) field_map_dragging_ = false;
}

cv::Mat OpenCVApp::build_hsv_frame() const {
    HsvPalette palette;
    for (int i = 0; i < 3; ++i) {
        palette.gate_colors[i] = cv::Vec3b(
            static_cast<uchar>(state_.gate_colors[i][0]),
            static_cast<uchar>(state_.gate_colors[i][1]),
            static_cast<uchar>(state_.gate_colors[i][2]));
    }
    cv::Mat frame = build_hsv_mask_bgra(portrait_frame_, gate_masks_, palette);
    cv::putText(frame, "HSV MASK", {10, 30}, cv::FONT_HERSHEY_SIMPLEX,
                0.7, cv::Scalar(255, 255, 255, 255), 2);
    for (int i = 0; i < 3; ++i) {
        if (!state_.gate_enabled[i]) continue;
        const int y = 52 + i * 28;
        cv::rectangle(frame, {10, y - 14}, {34, y + 8},
                      cv::Scalar(state_.gate_colors[i][2], state_.gate_colors[i][1],
                                 state_.gate_colors[i][0], 255), cv::FILLED);
        cv::putText(frame, "G" + std::to_string(i + 1), {42, y + 5},
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255, 255), 1);
    }
    return frame;
}

void OpenCVApp::render_hsv() {
    hsv_frame_ = build_hsv_frame();
    cv::imshow(kHsvWindow, hsv_frame_);
    hsv_window_created_ = true;
}

void OpenCVApp::render_cam_settings() {
    const int base_w = 640;
    const int base_h = 480;
    if (!cam_window_initialized_) {
        cv::namedWindow(kCamWindow, cv::WINDOW_NORMAL);
        cv::resizeWindow(kCamWindow, base_w, base_h);
        cv::setMouseCallback(kCamWindow, on_cam_mouse, this);
        cam_window_initialized_ = true;
    }

    cam_canvas_ = cv::Mat(base_h, base_w, CV_8UC3, cv::Scalar(20, 20, 24));
    const auto ranges = CamSettingsConfig::ranges();
    int y = 30;
    for (std::size_t i = 0; i < ranges.size() && i < state_.cam_controls.size(); ++i, y += 44) {
        cv::putText(cam_canvas_, ranges[i].first, {20, y}, cv::FONT_HERSHEY_SIMPLEX,
                    0.5, cv::Scalar(210, 210, 210), 1);
        CvSlider slider;
        slider.rect = {230, y - 12, 300, 12};
        slider.min = ranges[i].second.first;
        slider.max = ranges[i].second.second;
        slider.value = static_cast<int>(state_.cam_controls[i]);
        slider.draw(cam_canvas_);
    }
    const auto buttons = cam_buttons();
    int bx = 12;
    for (const auto& button : buttons) {
        CvButton b = button;
        b.rect = {bx, base_h - 80, button.rect.w, button.rect.h};
        b.draw(cam_canvas_, false);
        bx += button.rect.w + 6;
    }
    cv::putText(cam_canvas_, cam_apply_status_text(state_.cam_apply_status), {12, base_h - 30},
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(160, 220, 160), 1);

    // Qt HighGUI reports a wrong image-rect height here; resizing to it squashed the panel.
    // Keep the design-size canvas and let HighGUI scale it for display.
    cam_view_w_ = base_w;
    cam_view_h_ = base_h;
    cv::imshow(kCamWindow, cam_canvas_);
}

cv::Mat OpenCVApp::build_help_frame() const {
    cv::Mat frame(720, 900, CV_8UC3, cv::Scalar(16, 16, 20));
    const auto& sections = HelpRu::sections();
    const auto tabs = help_tabs();
    const int active = std::clamp(help_tab_, 0, static_cast<int>(tabs.size()) - 1);
    for (int i = 0; i < static_cast<int>(tabs.size()); ++i) {
        tabs[i].draw(frame, i == active);
    }
    if (active < static_cast<int>(sections.size())) {
        int y = 62;
        for (const auto& line : sections[active].lines) {
            cv::putText(frame, line.substr(0, 110), {20, y}, cv::FONT_HERSHEY_SIMPLEX,
                        0.45, cv::Scalar(220, 220, 220), 1);
            y += 24;
        }
    }
    return frame;
}

void OpenCVApp::render_help() {
    help_canvas_ = build_help_frame();
    cv::imshow(kHelpWindow, help_canvas_);
    cv::setMouseCallback(kHelpWindow, on_help_mouse, this);
    help_window_created_ = true;
}

void OpenCVApp::handle_key(int key) {
    if (key == 27 || key == 'q' || key == 'Q') {
        quit_requested_ = true;
        return;
    }
    if (key == '\r' || key == '\n') {
        state_.input_active = false;
        need_connect_ = true;
        return;
    }
    if (state_.input_active) {
        if (key == 8) {
            backspace_source();
        } else if (key >= 32 && key < 127) {
            append_source_text(std::string_view(reinterpret_cast<const char*>(&key), 1));
        } else if (key == 22) {
            append_source_text(clipboard_utf8());
        }
        return;
    }
    switch (key) {
        case 'd': case 'D': state_.show_field_map = !state_.show_field_map; break;
        case 'f': case 'F': if (state_.show_field_map) field_map_layout_ = field_map_return_to_fit(field_map_profile_, {0, 0, 960, 720}); break;
        case 'h': case 'H': state_.show_hsv = !state_.show_hsv; break;
        case 'i': case 'I': state_.show_help = !state_.show_help; break;
        case 'c': case 'C': state_.show_cam_settings = !state_.show_cam_settings; break;
        case 'p': case 'P': toggle_pause(); break;
        case 'r': case 'R': adjust_lab(0); break;
        case '+': case '=': adjust_lab(2); break;
        case '-': case '_': adjust_lab(-2); break;
        case 'u': case 'U': undo_gate(); break;
        case '1': state_.view_mode = AppState::ViewMode::Bitmap; break;
        case '2': state_.view_mode = AppState::ViewMode::LabL; break;
        case '3': state_.view_mode = AppState::ViewMode::LabA; break;
        case '4': state_.view_mode = AppState::ViewMode::LabB; break;
        default: break;
    }
}

bool OpenCVApp::map_display_point(int& x, int& y) const {
    return display_to_canvas(display_transform_, x, y);
}

void OpenCVApp::handle_mouse(int event, int x, int y, int flags) {
    (void)flags;
    if (event != cv::EVENT_LBUTTONDOWN && event != cv::EVENT_LBUTTONUP) return;

    if (event == cv::EVENT_LBUTTONDOWN && input_rect().contains(x, y)) {
        state_.input_active = true;
        return;
    }
    if (event == cv::EVENT_LBUTTONDOWN && connect_rect().contains(x, y)) {
        state_.input_active = false;
        need_connect_ = true;
        return;
    }

    const auto buttons = top_buttons();
    const int top = button_at(buttons, x, y);
    if (top >= 0 && event == cv::EVENT_LBUTTONDOWN) {
        switch (top) {
            case 0: state_.view_mode = AppState::ViewMode::Bitmap; break;
            case 1: state_.view_mode = AppState::ViewMode::LabL; break;
            case 2: state_.view_mode = AppState::ViewMode::LabA; break;
            case 3: state_.view_mode = AppState::ViewMode::LabB; break;
            case 4: toggle_pause(); break;
            case 5: state_.show_cam_settings = !state_.show_cam_settings; break;
            case 6: state_.show_field_map = !state_.show_field_map; break;
            case 7: bind_field(); break;
            case 8: state_.position_preset = (state_.position_preset + 1) % 3; break;
            case 9: state_.show_hsv = !state_.show_hsv; break;
            case 10: state_.show_help = !state_.show_help; break;
            default: break;
        }
        return;
    }

    const auto sliders = bottom_sliders();
    for (int i = 0; i < static_cast<int>(sliders.size()); ++i) {
        if (!sliders[i].rect.contains(x, y) || event != cv::EVENT_LBUTTONDOWN) continue;
        const int value = sliders[i].value_from_x(x);
        (void)apply_lab_component(i, value);
        return;
    }

    const auto bottom = bottom_buttons();
    for (int i = 0; i < static_cast<int>(bottom.size()); ++i) {
        if (!bottom[i].rect.contains(x, y) || event != cv::EVENT_LBUTTONDOWN) continue;
        if (i == 0) {
            target_gate_ = target_gate_ % 3 + 1;
            cancel_reset("target changed");
            clear_selection("target changed");
            refresh_target_status();
            refresh_undo_state();
        } else if (i == 4) {
            if (reset_pending_slot_ == target_gate_) {
                confirm_reset();
            } else {
                request_reset();
            }
        } else if (i == 5) {
            (void)undo_gate();
        } else {
            save_gate(i);
        }
        return;
    }

    const auto areas = preview_areas();
    if (areas[0].contains(x, y)) {
        const cv::Point local(x - areas[0].x, y - areas[0].y);
        if (event == cv::EVENT_LBUTTONDOWN) {
            if (target_gate_ <= 2) {
                selecting_ = true;
                selection_target_ = target_gate_;
                selection_source_generation_ = source_generation_;
                ++selection_generation_;
                selection_start_ = local;
                selection_current_ = local;
            }
        } else if (selecting_ && selection_target_ > 0) {
            selection_current_ = local;
            refresh_selection_sample();
        }
        return;
    }
}

void OpenCVApp::send_cam_settings() {
    if (!publisher_.bound()) return;
    (void)publisher_.publish_cam_settings(state_.cam_controls);
    state_.cam_apply_status = CamApplyStatus::Sending;
    last_cam_send_ = clock::now();
    log_.push("CAM SET sent to Pi");
}

void OpenCVApp::calibrate_lab(int delta) {
    const int slot = target_gate_;
    const std::size_t index = static_cast<std::size_t>(slot - 1);
    const auto record = gate_store_.gate(static_cast<GateId>(slot));
    GateLab lab = record && record->lab ? *record->lab : GateLab{50, 90, -20, 20, -20, 20};

    if (delta == 0) {
        // R: пересчёт диапазона по сохранённому цвету целевых ворот.
        const RgbLab measured = rgb_to_lab_u8(
            static_cast<uint8_t>(std::clamp(state_.gate_colors[index][0], 0, 255)),
            static_cast<uint8_t>(std::clamp(state_.gate_colors[index][1], 0, 255)),
            static_cast<uint8_t>(std::clamp(state_.gate_colors[index][2], 0, 255)));
        lab = {std::clamp(static_cast<int>(measured.L) - 10, 0, 100),
               std::clamp(static_cast<int>(measured.L) + 10, 0, 100),
               std::clamp(static_cast<int>(measured.A) - 15, -128, 127),
               std::clamp(static_cast<int>(measured.A) + 15, -128, 127),
               std::clamp(static_cast<int>(measured.B) - 15, -128, 127),
               std::clamp(static_cast<int>(measured.B) + 15, -128, 127)};
    } else {
        for (int i = 0; i < 6; ++i) {
            lab[i] = std::clamp(lab[i] + delta, i >= 2 ? -128 : 0, i >= 2 ? 127 : 100);
        }
    }

    const auto roles = gate_store_.roles();
    gate_store_.upsert(static_cast<GateId>(slot),
                       {state_.gate_colors[index][0], state_.gate_colors[index][1],
                        state_.gate_colors[index][2]},
                       roles[index], lab);
    gate_store_.save_atomic();
    colors_dirty_ = true;
    state_.gate_save_status = "G" + std::to_string(slot) + " LAB tuned";
    log_.push(state_.gate_save_status);
}

void OpenCVApp::bind_field() {
    std::vector<FieldObservationInput> observations;
    for (int i = 0; i < 3; ++i) {
        const GateTrackResult& result = track_results_[i];
        const RadarGate& radar = state_.radar_gates[i];
        observations.push_back({i + 1, state_.gate_enabled[i],
                                result.found || radar.found,
                                result.found ? result.angle_deg : radar.angle_deg,
                                result.dist_cm > 0.0F ? result.dist_cm : radar.distance_cm,
                                result.held});
    }
    const float offset = state_.position_preset == 1 ? 90.0F : 0.0F;
    const FieldBindResult result = field_map_.bind_from_results(observations, offset, 0.0F);
    state_.bind_field_status = result.ok ? "field bound"
        : (result.warning.empty() ? "bind failed" : result.warning);
    if (result.ok) field_map_.save_atomic();
    log_.push("BIND FIELD: " + state_.bind_field_status);
}


void OpenCVApp::handle_aux_mouse(const std::string& window, int event, int x, int y) {
    if (event != cv::EVENT_LBUTTONDOWN) return;

    if (window == "CAM SET") {
        if (cam_view_w_ > 10 && cam_view_h_ > 10) {
            x = x * 640 / cam_view_w_;
            y = y * 480 / cam_view_h_;
        }
        const auto ranges = CamSettingsConfig::ranges();
        for (std::size_t i = 0; i < ranges.size() && i < state_.cam_controls.size(); ++i) {
            CvSlider slider;
            slider.rect = {230, 18 + static_cast<int>(i) * 44, 300, 12};
            slider.min = ranges[i].second.first;
            slider.max = ranges[i].second.second;
            if (slider.rect.contains(x, y)) {
                state_.cam_controls[i] = static_cast<float>(slider.value_from_x(x));
                return;
            }
        }
        switch (find_button(cam_buttons(), x, y)) {
            case 0:
                state_.cam_controls = {{300.0F, 0.0F, 0.0F, 100.0F, 60.0F, 32.0F, 1.0F, 0.0F}};
                state_.cam_apply_status = CamApplyStatus::Idle;
                log_.push("CAM SET defaults restored");
                break;
            case 1: {
                for (std::size_t i = 0; i < ranges.size() && i < state_.cam_controls.size(); ++i) {
                    cam_config_.set(ranges[i].first, state_.cam_controls[i]);
                }
                state_.cam_send_status = cam_config_.save() ? "saved" : "save failed";
                state_.cam_apply_status = CamApplyStatus::Applied;
                log_.push("CAM SET " + state_.cam_send_status);
                break;
            }
            case 2: send_cam_settings(); break;
            case 3: set_gate_role(target_gate_, "ours"); break;
            case 4: set_gate_role(target_gate_, "opponent"); break;
            default: break;
        }
        return;
    }

    if (window == "INFO") {
        const int pressed = find_button(help_tabs(), x, y);
        if (pressed >= 0) help_tab_ = pressed;
    }
}

int OpenCVApp::run() {
    load_saved_gates();
    cv::namedWindow(kMainWindow, cv::WINDOW_NORMAL | cv::WINDOW_KEEPRATIO);
    cv::resizeWindow(kMainWindow, kWindowW, kWindowH);
    cv::setMouseCallback(kMainWindow, on_mouse, this);
    if (publisher_.bind()) {
        log_.push("PC command publishers ready: TCP 5557 / 5559");
    } else {
        log_.push("ERROR: could not bind PC command ports 5557/5559; check another app/firewall");
    }

    while (!quit_requested_) {
        if (need_connect_) connect_source();

        cv::Mat frame;
        if (state_.source_kind == AppState::SourceKind::Pi) {
            PiVideoFrame video;
            if (video_client_.receive(video)) {
                if (!video.rgb.empty()) {
                    frame = video.rgb.clone();
                    const auto frame_arrived_at = clock::now();
                    const bool stream_resumed = pi_video_seen_ &&
                        pi_last_frame_at_ != clock::time_point{} &&
                        frame_arrived_at - pi_last_frame_at_ > std::chrono::seconds(2);
                    pi_last_frame_at_ = frame_arrived_at;
                    if (!pi_video_seen_ || stream_resumed) {
                        pi_video_seen_ = true;
                        pi_sync_until_ = frame_arrived_at + std::chrono::seconds(10);
                        colors_dirty_ = true;
                        state_.connect_error.clear();
                        log_.push(stream_resumed ? "Pi video stream resumed; syncing gate settings"
                                                 : "First video frame received from Pi");
                    }
                }
                if (video.has_status) {
                    status_json_ = video.status_json;
                    status_received_at_ = clock::now();
                    has_status_ = true;
                    status_ = parse_status_payload(status_json_, status_received_at_, status_received_at_);
                    apply_status(status_);
                }
            }
        } else if (capture_.isOpened()) {
            cv::Mat bgr;
            capture_ >> bgr;
            if (!bgr.empty()) cv::cvtColor(bgr, frame, cv::COLOR_BGR2RGB);
        }

        if (state_.source_kind == AppState::SourceKind::Pi && !pi_video_seen_ &&
            pi_connect_started_ != clock::time_point{} &&
            clock::now() - pi_connect_started_ > std::chrono::seconds(3)) {
            state_.connect_error = "No video frames: start camera_service on Pi";
            state_.pi_status_summary = "Waiting for camera_service on Pi";
        } else if (state_.source_kind == AppState::SourceKind::Pi && pi_video_seen_ &&
                   clock::now() - pi_last_frame_at_ > std::chrono::seconds(2)) {
            state_.pi_status_summary = "Pi video stream stalled";
        }

        if (has_status_) {
            status_ = parse_status_payload(status_json_, status_received_at_, clock::now());
            apply_status(status_);
        }
        tick();
        if (!frame.empty() && !state_.paused) {
            process_frame(frame);
            ++fps_frame_count_;
            const auto now = clock::now();
            const double elapsed = std::chrono::duration<double>(now - fps_last_time_).count();
            if (elapsed >= 0.5) {
                state_.fps_ui = static_cast<double>(fps_frame_count_) / elapsed;
                fps_frame_count_ = 0;
                fps_last_time_ = now;
            }
        }
        publish_colors();
        if (state_.show_cam_settings &&
            clock::now() - last_cam_send_ >= std::chrono::seconds(5)) {
            send_cam_settings();
        }
        render_main();
        if (state_.show_field_map) {
            if (field_map_window_created_ && !window_visible(kFieldMapWindow)) {
                state_.show_field_map = false;
                field_map_window_created_ = false;
                field_map_dragging_ = false;
                try { cv::destroyWindow(kFieldMapWindow); } catch (...) {}
            } else {
                render_field_map();
            }
        } else if (field_map_window_created_) {
            try { cv::destroyWindow(kFieldMapWindow); } catch (...) {}
            field_map_window_created_ = false;
            field_map_dragging_ = false;
        }
        if (state_.show_hsv && !portrait_frame_.empty()) {
            if (hsv_window_created_ && !window_visible(kHsvWindow)) {
                state_.show_hsv = false;
                hsv_window_created_ = false;
                try { cv::destroyWindow(kHsvWindow); } catch (...) {}
            } else {
                render_hsv();
            }
        } else {
            if (hsv_window_created_) {
                try { cv::destroyWindow(kHsvWindow); } catch (...) {}
                hsv_window_created_ = false;
            }
        }
        if (state_.show_cam_settings) {
            if (cam_window_initialized_ && !window_visible(kCamWindow)) {
                state_.show_cam_settings = false;
                cam_window_initialized_ = false;
                try { cv::destroyWindow(kCamWindow); } catch (...) {}
            } else {
                render_cam_settings();
            }
        } else {
            if (cam_window_initialized_) {
                try { cv::destroyWindow(kCamWindow); } catch (...) {}
                cam_window_initialized_ = false;
            }
        }
        if (state_.show_help) {
            if (help_window_created_ && !window_visible(kHelpWindow)) {
                state_.show_help = false;
                help_window_created_ = false;
                try { cv::destroyWindow(kHelpWindow); } catch (...) {}
            } else {
                render_help();
            }
        } else {
            if (help_window_created_) {
                try { cv::destroyWindow(kHelpWindow); } catch (...) {}
                help_window_created_ = false;
            }
        }

        // Pump the HighGUI event loop before querying window visibility.
        // Some backends (including Qt on Windows during initial show) do not
        // report the window as visible until the first waitKey() processes events.
        const int key = cv::waitKey(1);
        if (key >= 0) handle_key(key);

        // WND_PROP_VISIBLE may return -1 when the active HighGUI backend cannot
        // report visibility. Only an explicit 0 means that the user closed the
        // main window. A query error must not silently terminate the application.
        try {
            const double visible = cv::getWindowProperty(kMainWindow, cv::WND_PROP_VISIBLE);
            if (visible == 0.0) {
                quit_requested_ = true;
                break;
            }
        } catch (const cv::Exception& error) {
            log_.push(std::string("Window visibility query failed: ") + error.what());
        }
    }

    video_client_.disconnect();
    capture_.release();
    publisher_.close();
    cv::destroyAllWindows();
    return 0;
}

bool OpenCVApp::commit_gate_record(int slot, const GateRecord& record, const std::string& detail) {
    const auto result = gate_store_.commit_record(static_cast<GateId>(slot), record);
    if (!result.ok) {
        state_.gate_ui.local = GateLocalState::Failed;
        state_.gate_ui.local_detail = result.error;
        state_.gate_ui.last_operation.clear();
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        log_.push("G" + std::to_string(slot) + " LOCAL SAVE FAILED: " + result.error);
        return false;
    }

    ++config_generation_;
    reset_pending_slot_ = 0;
    reset_pending_generation_ = 0;
    reset_pending_at_ = {};
    state_.gate_ui.reset_pending_slot = 0;
    state_.gate_ui.local = GateLocalState::Saved;
    state_.gate_ui.local_detail = detail;
    if (result.backup_created) state_.gate_ui.local_detail += " BACKUP SAVED";
    state_.gate_ui.last_operation.clear();
    colors_dirty_ = true;
    refresh_target_status();
    refresh_undo_state();
    log_.push("G" + std::to_string(slot) + " " + state_.gate_ui.local_detail);
    (void)publish_colors();
    return true;
}

bool OpenCVApp::apply_lab_component(int index, int value) {
    if (target_gate_ < 1 || target_gate_ > 2 || index < 0 || index > 5) return false;
    const auto record = gate_store_.gate(static_cast<GateId>(target_gate_));
    if (!record || !record->lab) {
        refuse_gate_operation("G" + std::to_string(target_gate_) +
                              " LAB refused: no calibrated thresholds");
        return false;
    }

    GateLab lab = *record->lab;
    const int low = index < 2 ? 0 : -128;
    const int high = index < 2 ? 100 : 127;
    lab[static_cast<std::size_t>(index)] = std::clamp(value, low, high);
    GateRecord updated = *record;
    updated.lab = lab;
    updated.ts.clear();
    return commit_gate_record(target_gate_, updated, "LAB SAVED");
}

bool OpenCVApp::adjust_lab(int delta) {
    if (target_gate_ < 1 || target_gate_ > 2) return false;
    const auto record = gate_store_.gate(static_cast<GateId>(target_gate_));
    if (!record || !record->lab) {
        refuse_gate_operation("G" + std::to_string(target_gate_) +
                              " LAB refused: no calibrated thresholds");
        return false;
    }

    GateLab lab = *record->lab;
    if (delta == 0) {
        const RgbLab center = rgb_to_lab_u8(
            static_cast<uint8_t>(std::clamp(record->rgb[0], 0, 255)),
            static_cast<uint8_t>(std::clamp(record->rgb[1], 0, 255)),
            static_cast<uint8_t>(std::clamp(record->rgb[2], 0, 255)));
        lab = {
            std::clamp(static_cast<int>(std::lround(center.L)) - 10, 0, 100),
            std::clamp(static_cast<int>(std::lround(center.L)) + 10, 0, 100),
            std::clamp(static_cast<int>(std::lround(center.A)) - 15, -128, 127),
            std::clamp(static_cast<int>(std::lround(center.A)) + 15, -128, 127),
            std::clamp(static_cast<int>(std::lround(center.B)) - 15, -128, 127),
            std::clamp(static_cast<int>(std::lround(center.B)) + 15, -128, 127),
        };
    } else {
        for (std::size_t i = 0; i < lab.size(); ++i) {
            const int low = i < 2 ? 0 : -128;
            const int high = i < 2 ? 100 : 127;
            lab[i] = std::clamp(lab[i] + delta, low, high);
        }
    }

    GateRecord updated = *record;
    updated.lab = lab;
    updated.ts.clear();
    return commit_gate_record(target_gate_, updated, "LAB SAVED");
}

void OpenCVApp::request_reset() {
    if (target_gate_ < 1 || target_gate_ > 2) return;
    const auto record = gate_store_.gate(static_cast<GateId>(target_gate_));
    if (!record || !record->lab) {
        refuse_gate_operation("RESET G" + std::to_string(target_gate_) +
                              " refused: no calibrated thresholds");
        return;
    }

    reset_pending_slot_ = target_gate_;
    reset_pending_generation_ = config_generation_;
    reset_pending_at_ = now_ ? now_() : clock::now();
    state_.gate_ui.reset_pending_slot = reset_pending_slot_;
    state_.gate_ui.last_operation.clear();
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
    log_.push("RESET G" + std::to_string(reset_pending_slot_) + " pending confirmation");
}

void OpenCVApp::confirm_reset() {
    if (reset_pending_slot_ == 0) return;
    if (reset_pending_slot_ != target_gate_ ||
        reset_pending_generation_ != static_cast<std::uint64_t>(config_generation_)) {
        cancel_reset("target or config changed");
        return;
    }
    const auto now = now_ ? now_() : clock::now();
    if (std::chrono::duration<double>(now - reset_pending_at_).count() >= 3.0) {
        cancel_reset("timeout");
        return;
    }

    const auto record = gate_store_.gate(static_cast<GateId>(target_gate_));
    if (!record || !record->lab) {
        cancel_reset("no calibrated thresholds");
        return;
    }

    GateRecord updated = *record;
    updated.lab = GateLab{50, 90, -20, 20, -20, 20};
    updated.ts.clear();
    reset_pending_slot_ = 0;
    state_.gate_ui.reset_pending_slot = 0;
    if (!commit_gate_record(target_gate_, updated, "THRESHOLDS RESET")) {
        state_.gate_ui.local_detail = "RESET FAILED; PREVIOUS CONFIG KEPT";
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
    }
}

void OpenCVApp::refuse_gate_operation(const std::string& reason) {
    state_.gate_ui.local = GateLocalState::Idle;
    state_.gate_ui.local_detail.clear();
    state_.gate_ui.last_operation = reason;
    state_.gate_ui.pi = GatePiState::NotAttempted;
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
    log_.push(reason);
}

void OpenCVApp::cancel_reset(const std::string& reason) {
    if (reset_pending_slot_ == 0) return;
    const int slot = reset_pending_slot_;
    reset_pending_slot_ = 0;
    state_.gate_ui.reset_pending_slot = 0;
    state_.gate_ui.last_operation =
        "RESET G" + std::to_string(slot) + " cancelled: " + reason;
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
    log_.push(state_.gate_ui.last_operation);
}

void OpenCVApp::tick() {
    if (reset_pending_slot_ == 0) return;
    const auto now = now_ ? now_() : clock::now();
    if (std::chrono::duration<double>(now - reset_pending_at_).count() >= 3.0) {
        cancel_reset("timeout");
    }
}

void OpenCVApp::refresh_undo_state() {
    undo_state_ = GateUndoState::None;
    undo_slot_ = 0;
    if (target_gate_ >= 1 && target_gate_ <= 2 && gate_store_.writable()) {
        GateStore backup;
        const auto report = backup.load_checked(gate_store_.backup_path());
        if (report.status == GateLoadStatus::Invalid) {
            undo_state_ = GateUndoState::BackupInvalid;
        } else if (report.status == GateLoadStatus::Ok) {
            const auto differing = gate_store_.differing_slots(backup);
            if (differing.size() == 1 && differing[0] == target_gate_) {
                undo_state_ = GateUndoState::Available;
                undo_slot_ = target_gate_;
            } else if (differing.size() > 1) {
                undo_state_ = GateUndoState::Ambiguous;
            }
        }
    }
    state_.gate_ui.undo = undo_state_;
    state_.gate_ui.undo_slot = undo_slot_;
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
}

bool OpenCVApp::undo_gate() {
    refresh_undo_state();
    if (undo_state_ != GateUndoState::Available || target_gate_ < 1 || target_gate_ > 2) {
        std::string reason = "UNDO unavailable: no backup for G" + std::to_string(target_gate_);
        if (undo_state_ == GateUndoState::BackupInvalid) {
            reason = "UNDO unavailable: backup invalid";
        } else if (undo_state_ == GateUndoState::Ambiguous) {
            reason = "UNDO unavailable: ambiguous backup";
        }
        refuse_gate_operation(reason);
        return false;
    }

    GateStore backup;
    const auto report = backup.load_checked(gate_store_.backup_path());
    if (report.status != GateLoadStatus::Ok) {
        undo_state_ = GateUndoState::BackupInvalid;
        state_.gate_ui.undo = undo_state_;
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        return false;
    }

    const auto raw = backup.raw_slot(static_cast<GateId>(target_gate_));
    const GateCommitResult restored =
        gate_store_.restore_slot_from_raw(static_cast<GateId>(target_gate_), raw);
    if (!restored.ok) {
        state_.gate_ui.local = GateLocalState::Failed;
        state_.gate_ui.local_detail = "UNDO FAILED; CONFIG UNCHANGED";
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        return false;
    }

    load_gate_config();
    state_.gate_ui.local = GateLocalState::Saved;
    state_.gate_ui.local_detail = "UNDO SAVED";
    colors_dirty_ = true;
    refresh_target_status();
    (void)publish_colors();
    refresh_undo_state();
    return true;
}

void OpenCVApp::set_gate_role(int slot, const std::string& role) {
    if (slot == 3) {
        refuse_gate_operation("role not applicable to G3");
        return;
    }
    if (slot < 1 || slot > 2) return;
    const auto record = gate_store_.gate(static_cast<GateId>(slot));
    if (!record) {
        refuse_gate_operation("G" + std::to_string(slot) + " role refused: not calibrated");
        return;
    }

    GateRecord updated = *record;
    updated.role = (role == "ours" || role == "opponent") ? role : "unset";
    updated.ts.clear();
    commit_gate_record(slot, updated, "ROLE SAVED");
}

void OpenCVApp::toggle_pause() {
    state_.paused = !state_.paused;
    pc_ui_has_last_ = false;
    pc_ui_now_fps_ = 0.0;
    pc_ui_window_started_ = false;
    pc_ui_window_frames_ = 0;
    pc_ui_has_avg_ = false;
    log_.push(state_.paused ? "PAUSED" : "RESUMED");
}

void OpenCVApp::refresh_selection_sample() {
    if (selection_target_ == 0 || selection_start_.x < 0 || portrait_frame_.empty()) {
        return;
    }
    const auto fitted = fit_rect(468, 520, portrait_frame_.cols, portrait_frame_.rows);
    const auto selection = map_preview_selection(fitted, selection_start_, selection_current_,
                                                 portrait_frame_.cols, portrait_frame_.rows);
    if (!selection.ok) {
        state_.gate_ui.selection = GateSelectionState::Invalid;
        state_.gate_ui.selection_reason = selection.reason;
        state_.gate_ui.has_sample = false;
        state_.gate_ui.text = format_gate_status(state_.gate_ui);
        return;
    }
    const auto sample = sample_gate_roi(portrait_frame_, selection.rect);
    state_.gate_ui.roi_w = sample.roi.width;
    state_.gate_ui.roi_h = sample.roi.height;
    state_.gate_ui.total_pixels = sample.total_pixels;
    state_.gate_ui.valid_pixels = sample.valid_pixels;
    state_.gate_ui.rejected_pixels = sample.rejected_pixels;
    state_.gate_ui.median_rgb = sample.median_rgb;
    state_.gate_ui.mean_rgb = sample.mean_rgb;
    state_.gate_ui.lab_center = sample.lab_center;
    state_.gate_ui.lab_range = sample.lab_range;
    state_.gate_ui.has_sample = !sample.roi.empty();
    state_.gate_ui.selection = sample.valid ? GateSelectionState::Valid : GateSelectionState::Invalid;
    state_.gate_ui.selection_reason = sample.reason;
    state_.gate_ui.text = format_gate_status(state_.gate_ui);
}

} // namespace camera_cpp::laptop
