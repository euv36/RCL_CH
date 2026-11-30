#pragma once

#include <array>
#include <string>

namespace camera_cpp::laptop {

enum class GateConfigState { Missing, Ok, Unreadable };
enum class GateSelectionState { None, Valid, Invalid };
enum class GateLocalState { Idle, Saved, Failed };
enum class GatePiState { NotAttempted, NotConnected, Sent, Failed };
enum class GateUndoState { None, Available, Ambiguous, BackupInvalid };

// Persistent camera_ui gate status. Kept OpenCV-free so it can live in
// camera_laptop_core and be tested without a GUI.
struct GateUiStatus {
    int target_gate = 1;
    bool target_enabled = false;
    bool target_has_lab = false;

    GateConfigState config = GateConfigState::Missing;
    GateSelectionState selection = GateSelectionState::None;
    std::string selection_reason;

    bool has_sample = false;
    int roi_w = 0;
    int roi_h = 0;
    int total_pixels = 0;
    int valid_pixels = 0;
    int rejected_pixels = 0;
    std::array<int, 3> median_rgb{};
    std::array<int, 3> mean_rgb{};
    std::array<int, 3> lab_center{};
    std::array<int, 6> lab_range{};

    std::string last_operation;
    GateLocalState local = GateLocalState::Idle;
    std::string local_detail;

    GatePiState pi = GatePiState::NotAttempted;
    bool pi_confirmation_available = false;
    bool publish_pending = false;

    GateUndoState undo = GateUndoState::None;
    int undo_slot = 0;
    int reset_pending_slot = 0;

    std::string text;
};

std::string format_gate_status(const GateUiStatus& status);

} // namespace camera_cpp::laptop
