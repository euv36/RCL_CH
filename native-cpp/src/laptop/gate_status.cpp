#include "gate_status.hpp"

#include <sstream>

namespace camera_cpp::laptop {

std::string format_gate_status(const GateUiStatus& status) {
    std::ostringstream text;
    text << "TARGET G" << status.target_gate;

    if (status.config == GateConfigState::Unreadable) {
        text << " READ-ONLY";
    }
    text << (status.target_enabled ? " ENABLED" : " DISABLED");
    text << (status.target_has_lab ? " LAB (saved)" : " LAB (not calibrated)");

    if (status.selection == GateSelectionState::Invalid) {
        text << " REFUSED: "
             << (status.selection_reason.empty() ? "invalid selection" : status.selection_reason);
    } else if (status.selection == GateSelectionState::Valid && status.has_sample) {
        text << " ROI " << status.roi_w << "x" << status.roi_h
             << " valid " << status.valid_pixels << "/" << status.total_pixels
             << " rejected " << status.rejected_pixels
             << " median RGB " << status.median_rgb[0] << "," << status.median_rgb[1] << ","
             << status.median_rgb[2]
             << " mean RGB " << status.mean_rgb[0] << "," << status.mean_rgb[1] << ","
             << status.mean_rgb[2]
             << " LAB " << status.lab_center[0] << "," << status.lab_center[1] << ","
             << status.lab_center[2]
             << " range " << status.lab_range[0] << ".." << status.lab_range[1] << ","
             << status.lab_range[2] << ".." << status.lab_range[3] << ","
             << status.lab_range[4] << ".." << status.lab_range[5];
    }

    if (status.reset_pending_slot > 0) {
        text << " CONFIRM RESET G" << status.reset_pending_slot << "?";
    }
    if (!status.last_operation.empty()) {
        text << " " << status.last_operation;
    }

    if (status.local == GateLocalState::Failed) {
        text << " LOCAL SAVE FAILED";
        if (!status.local_detail.empty()) {
            text << ": " << status.local_detail;
        }
    } else if (status.local == GateLocalState::Saved &&
               status.config != GateConfigState::Unreadable) {
        text << " LOCAL SAVED";
        if (!status.local_detail.empty()) {
            text << ": " << status.local_detail;
        }
    }

    // A failed local write never allows a Pi delivery claim.
    if (status.local != GateLocalState::Failed) {
        if (status.pi == GatePiState::NotConnected) {
            text << " PI NOT CONNECTED";
        } else if (status.pi == GatePiState::Failed) {
            text << " PI SEND FAILED; RETRY PENDING";
        } else if (status.pi == GatePiState::Sent) {
            text << " SENT TO PI; "
                 << (status.pi_confirmation_available ? "CONFIRMED"
                                                      : "CONFIRMATION UNAVAILABLE");
        }
    }

    if (status.undo == GateUndoState::Available && status.undo_slot > 0) {
        text << " UNDO G" << status.undo_slot;
    } else if (status.undo == GateUndoState::Ambiguous) {
        text << " UNDO unavailable: ambiguous backup";
    } else if (status.undo == GateUndoState::BackupInvalid) {
        text << " UNDO unavailable: backup invalid";
    }

    return text.str();
}

} // namespace camera_cpp::laptop
