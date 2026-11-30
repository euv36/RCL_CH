#ifndef CAMERA_CPP_LAPTOP_UI_STATUS_HPP
#define CAMERA_CPP_LAPTOP_UI_STATUS_HPP

#include <array>
#include <string>

#include "status_panel_client.hpp"

namespace camera_cpp::laptop {

// Строки правой колонки: только форматирование, без доступа к GUI.
struct PiUiStatus {
    std::string header;
    std::array<std::string, 16> metrics{};
    std::string field;
    std::string fragments;
    std::string timing;
    std::string stages;
};

struct PcUiStatus {
    std::string now;
    std::string avg;
};

PiUiStatus make_pi_ui(const ParsedStatus& status, bool has_status, double age_seconds);
PcUiStatus make_pc_ui(bool paused, bool has_recent_frame, double now_fps, double avg_fps,
                      bool has_avg = true);

} // namespace camera_cpp::laptop

#endif
