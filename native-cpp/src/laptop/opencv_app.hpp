#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

#include "laptop/cv_widgets.hpp"
#include "laptop/gate_publisher.hpp"
#include "laptop/pi_video_client.hpp"
#include "laptop/state.hpp"
#include "laptop/status_panel_client.hpp"
#include "laptop/opencv_ui_layout.hpp"
#include "laptop/field_map_model.hpp"
#include "laptop/field_map_layout.hpp"
#include "laptop/field_map_view.hpp"
#include "robot_pose/field_geometry_profile.hpp"
#include "laptop/ui_status.hpp"

#include "cam_settings_config.hpp"
#include "field_map.hpp"
#include "gate_store.hpp"
#include "tracking.hpp"

namespace camera_cpp::laptop {

// Сбрасывает операционный радар в состояние «нет данных», сохраняя слоты и цвета.
void clear_operational_gates(AppState& state);

// Заполняет операционный радар только свежим валидным статусом Pi.
void apply_pi_status(const ParsedStatus& status, AppState& state);

// Строит метку диагностики PC-local поля; значения не меняет.
std::string pc_local_field_label(const FieldRegionDiagnostics& diagnostics);

// Главное окно системы на OpenCV HighGUI: видео Pi, трекинг и все панели.
using GateNowFn = std::function<std::chrono::steady_clock::time_point()>;
using GatePublishFn = std::function<bool(std::span<const GateColorOut>)>;

class OpenCVApp {
public:
    OpenCVApp();
    OpenCVApp(std::filesystem::path gates_path, GateStore store,
              GateNowFn now = {}, GatePublishFn publish = {});

    // Запускает цикл окна; возвращает 0 при нормальном выходе.
    int run();

    // Обрабатывает RGB-кадр: трекинг, статус и обновление состояния панелей.
    void process_frame(const cv::Mat& rgb);

    // Текущий текст поля источника (IP или индекс камеры).
    std::string source_input() const;

    // Добавляет текст в поле источника.
    void append_source_text(std::string_view text);

    // Убирает последний символ из поля источника.
    void backspace_source();

    // Обрабатывает нажатие клавиши HighGUI.
    void handle_key(int key);

    // Обрабатывает событие мыши HighGUI.
    void handle_mouse(int event, int x, int y, int flags);
    // Переводит координаты окна в координаты логического canvas.
    bool map_display_point(int& x, int& y) const;

    // обрабатывает мышь во вспомогательных окнах.
    void handle_aux_mouse(const std::string& window, int event, int x, int y);

    // Строит кадр Field Map без вывода на экран.
    cv::Mat build_field_map_frame() const;
    void handle_field_map_mouse(int event, int x, int y, int flags);
    cv::Mat build_hsv_frame() const;
    cv::Mat build_help_frame() const;

    AppState& state();
    const AppState& state() const;

    bool has_frame() const noexcept;
    cv::Size last_frame_size() const noexcept;
    int frames_processed() const noexcept;
    PcUiStatus pc_ui_status(std::chrono::steady_clock::time_point now) const;

    void load_gate_config();
    void tick();
    GatePiState publish_colors(bool force = false);
    void set_gate_role(int slot, const std::string& role);

private:
    void load_saved_gates();
    void refresh_tracking();
    void apply_status(const ParsedStatus& status);
    void connect_source();
    void save_gate(int slot);
    void save_gate_safe(int slot);
    void clear_selection(const std::string& reason);
    void refresh_target_status();
    void refresh_selection_sample();
    void send_cam_settings();
    void calibrate_lab(int delta);
    bool commit_gate_record(int slot, const GateRecord& record, const std::string& detail);
public:
    bool apply_lab_component(int index, int value);
    bool adjust_lab(int delta);
    void request_reset();
    void confirm_reset();
    void cancel_reset(const std::string& reason);
    void refuse_gate_operation(const std::string& reason);
    void toggle_pause();
    bool undo_gate();
    void refresh_undo_state();

private:
    void bind_field();
    void render_main();
    void render_field_map();
    void load_field_map_profile();
    void render_hsv();
    void render_cam_settings();
    void render_help();

    AppState state_;
    GateStore gate_store_;
    TrackingEngine tracker_;
    GatePublisher publisher_;
    PiVideoClient video_client_;

    cv::Mat source_frame_;
    cv::Mat portrait_frame_;
    cv::Mat processed_frame_;
    cv::Mat field_roi_small_;
    cv::Mat field_edges_small_;
    cv::Mat field_edges_;
    cv::Mat hsv_frame_;
    cv::Mat canvas_;
    cv::Mat display_;
    DisplayTransform display_transform_{};
    cv::Mat field_map_canvas_;
    cv::Mat cam_canvas_;
    cv::Mat help_canvas_;
    bool cam_window_initialized_ = false;
    bool field_map_window_created_ = false;
    bool field_map_dragging_ = false;
    cv::Point field_map_last_mouse_{};
    robot_pose::FieldGeometryProfile field_map_profile_{};
    FieldMapLayout field_map_layout_{};
    bool field_map_profile_preview_only_ = true;
    std::string field_map_profile_load_error_;
    bool hsv_window_created_ = false;
    bool help_window_created_ = false;
    int cam_view_w_ = 640;
    int cam_view_h_ = 480;

    std::array<GateTrackResult, 3> track_results_{};
    std::array<cv::Mat, 3> gate_masks_{};
    ParsedStatus status_{};
    std::string status_json_;
    std::chrono::steady_clock::time_point status_received_at_{};
    bool has_status_ = false;
    CvLog log_;
    FieldMap field_map_;
    CamSettingsConfig cam_config_;
    cv::VideoCapture capture_;
    cv::Point selection_start_{};
    cv::Point selection_current_{};
    bool selecting_ = false;
    int frames_processed_ = 0;
    int fps_frame_count_ = 0;
    std::chrono::steady_clock::time_point fps_last_time_ = std::chrono::steady_clock::now();
    bool pc_ui_has_last_ = false;
    std::chrono::steady_clock::time_point pc_ui_last_frame_at_{};
    double pc_ui_now_fps_ = 0.0;
    bool pc_ui_window_started_ = false;
    std::chrono::steady_clock::time_point pc_ui_window_start_{};
    int pc_ui_window_frames_ = 0;
    bool pc_ui_has_avg_ = false;
    double pc_ui_avg_fps_ = 0.0;
    int selected_threshold_slot_ = 0;
    int target_gate_ = 1;
    std::filesystem::path gates_path_ = "saved_gates.json";
    GateNowFn now_;
    GatePublishFn publish_fn_;
    cv::Size last_input_size_{};
    int selection_target_ = 0;
    std::uint64_t selection_generation_ = 0;
    std::uint64_t source_generation_ = 0;
    std::uint64_t selection_source_generation_ = 0;
    int config_generation_ = 0;
    int reset_pending_slot_ = 0;
    std::uint64_t reset_pending_generation_ = 0;
    std::chrono::steady_clock::time_point reset_pending_at_{};
    GateUndoState undo_state_ = GateUndoState::None;
    int undo_slot_ = 0;
    int help_tab_ = 0;
    bool quit_requested_ = false;
    bool need_connect_ = false;
    bool pi_video_seen_ = false;
    std::chrono::steady_clock::time_point pi_connect_started_{};
    std::chrono::steady_clock::time_point pi_last_frame_at_{};
    std::chrono::steady_clock::time_point pi_sync_until_{};
    bool colors_dirty_ = true;
    bool reset_pending_ = false;
    std::chrono::steady_clock::time_point reset_pending_time_{};
    std::chrono::steady_clock::time_point last_color_send_{};
    std::chrono::steady_clock::time_point last_cam_send_{};
};

} // namespace camera_cpp::laptop
