#ifndef CAMERA_CPP_LAPTOP_STATUS_PANEL_CLIENT_HPP
#define CAMERA_CPP_LAPTOP_STATUS_PANEL_CLIENT_HPP

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "robot_pose/pose_types.hpp"
#include "robot_pose_status_parser.hpp"

namespace camera_cpp::laptop {

// Состояние одного ворот в статусе Pi (только данные для отображения на ПК).
struct GateStatusView {
    int id = 0;
    bool enabled = false;
    bool found = false;
    bool held = false;
    float angle_deg = 0.0F;
    float area_px = 0.0F;
    float dist_cm = 0.0F;
    bool dist_reliable = false;
    std::string role = "unset";
};

// Один прямоугольный фрагмент ворот; area/cx/cy опциональны, но при наличии проверены.
struct GateFragmentStatus {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    std::optional<float> area_px;
    std::optional<float> cx;
    std::optional<float> cy;
};

// Диагностика поля Pi; present=true только если секция есть и является object.
struct PiFieldRegionStatus {
    bool present = false;
    bool enabled = false;
    bool valid = false;
    std::string state;
    std::optional<float> coverage;
    std::optional<int> lab_a_mode;
    std::optional<int> lab_b_mode;
    std::optional<int> boundary_margin_px;
    std::optional<int> candidate_pixels;
    std::optional<int> processing_width;
    std::optional<int> processing_height;
    std::optional<std::string> color_order;
};

// Поэтапные тайминги vision Pi в миллисекундах.
struct PiVisionTimingStatus {
    bool present = false;
    std::optional<float> color_conversion_ms;
    std::optional<float> field_region_ms;
    std::optional<float> mask_ms;
    std::optional<float> connected_components_ms;
    std::optional<float> cluster_ms;
    std::optional<float> total_ms;
};

// Производительность Pi: FPS, тайминги, RSS и CPU.
struct PiPerformanceStatus {
    bool present = false;
    std::optional<float> average_fps_run;
    std::optional<float> minimum_inter_frame_fps_run;
    std::optional<float> inter_frame_ms;
    std::optional<float> previous_frame_cycle_ms;
    std::optional<float> vision_processing_ms;
    std::optional<std::uint64_t> estimated_missed_frame_periods;
    std::optional<float> rss_mb;
    std::optional<float> cpu_percent;
    std::optional<float> fps_now;
    std::optional<float> fps_ema;
    std::optional<float> average_publish_fps_run;
    std::optional<float> p1_low_fps_window;
    std::optional<std::uint64_t> p1_low_window_samples;
    std::optional<float> camera_read_ms;
    std::optional<float> previous_publish_ms;
    std::optional<std::uint64_t> publish_failures_run;
    std::optional<std::uint64_t> frames_processed_run;
    std::optional<std::uint64_t> frames_published_run;
    std::optional<std::uint64_t> resources_age_ms;
};

// Разобранный статус Pi; stale=true означает, что данные устарели.
struct ParsedStatus {
    std::array<GateStatusView, 3> gates{};
    // Фрагменты по слотам ворот: presence отделён от пустого массива и от ошибки типа.
    std::array<bool, 3> fragments_present{};
    std::array<std::optional<int>, 3> fragment_count;
    std::array<std::vector<GateFragmentStatus>, 3> gate_fragments;
    float fps = 0.0F;
    std::string src;
    std::array<int, 2> frame_wh{0, 0};
    PiFieldRegionStatus field_region;
    PiVisionTimingStatus vision_timing;
    PiPerformanceStatus performance;
    RobotPosePayloadState robot_pose_payload_state = RobotPosePayloadState::Missing;
    std::optional<robot_pose::RobotPoseStatus> robot_pose;
    bool valid = false;
    bool stale = false;
};

// Разбирает JSON статуса; битый или пустой текст даёт valid=false без исключений.
// stale_seconds задаёт порог устаревания относительно received_at.
ParsedStatus parse_status_payload(std::string_view text,
                                  std::chrono::steady_clock::time_point received_at,
                                  std::chrono::steady_clock::time_point now,
                                  double stale_seconds = 2.0);

} // namespace camera_cpp::laptop

#endif
