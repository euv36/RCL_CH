#include "cam_settings_panel.hpp"

#include <array>

namespace camera_cpp::laptop {
namespace {

// Must stay a subset of common/cam_settings_config.cpp kControls. Notably
// auto_exposure is intentionally absent: the Pi apply path forces manual mode.
constexpr std::array<const char*, 8> kUserEditableControls{
    "exposure", "gain", "brightness", "gamma",
    "saturation", "contrast", "power_line_frequency", "exposure_dynamic_framerate",
};

} // namespace

const char* cam_apply_status_text(CamApplyStatus status) {
    switch (status) {
        case CamApplyStatus::Idle:
            return "Ozhidanie";
        case CamApplyStatus::Sending:
            return "Otpravka zaprosa na Pi...";
        case CamApplyStatus::Applied:
            return "Primeneno lokalno: nastroyki sohraneny";
        case CamApplyStatus::Rejected:
            return "Otkloneno: Pi soobshchil ob oshibke";
        case CamApplyStatus::Offline:
            return "Pi nedostupen: nastroyki ne primeneny";
    }
    return "Neizvestnoe sostoyanie";
}

bool cam_control_is_user_editable(const std::string& name) {
    for (const char* control : kUserEditableControls) {
        if (name == control) {
            return true;
        }
    }
    return false;
}

} // namespace camera_cpp::laptop
