#include "../test_checks.hpp"
#include "gate_status.hpp"

#include <iostream>
#include <string>

using camera_cpp::laptop::GateConfigState;
using camera_cpp::laptop::GateLocalState;
using camera_cpp::laptop::GatePiState;
using camera_cpp::laptop::GateSelectionState;
using camera_cpp::laptop::GateUiStatus;
using camera_cpp::laptop::GateUndoState;
using camera_cpp::laptop::format_gate_status;

namespace {

bool has(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

void check_saved_and_sent() {
    GateUiStatus status;
    status.target_gate = 1;
    status.target_enabled = true;
    status.target_has_lab = true;
    status.config = GateConfigState::Ok;
    status.local = GateLocalState::Saved;
    status.pi = GatePiState::Sent;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "TARGET G1"));
    CAMERA_TEST_CHECK(has(text, "ENABLED"));
    CAMERA_TEST_CHECK(has(text, "LAB (saved)"));
    CAMERA_TEST_CHECK(has(text, "LOCAL SAVED"));
    CAMERA_TEST_CHECK(has(text, "SENT TO PI"));
    CAMERA_TEST_CHECK(has(text, "CONFIRMATION UNAVAILABLE"));
    CAMERA_TEST_CHECK(!has(text, "APPLIED"));
    CAMERA_TEST_CHECK(!has(text, "Pi saved"));
}

void check_local_failure_precedence() {
    GateUiStatus status;
    status.target_gate = 2;
    status.config = GateConfigState::Ok;
    status.local = GateLocalState::Failed;
    status.local_detail = "injected write failure";
    status.pi = GatePiState::Sent;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "TARGET G2"));
    CAMERA_TEST_CHECK(has(text, "LOCAL SAVE FAILED"));
    CAMERA_TEST_CHECK(!has(text, "LOCAL SAVED"));
    CAMERA_TEST_CHECK(!has(text, "SENT TO PI"));
    CAMERA_TEST_CHECK(!has(text, "APPLIED"));
}

void check_pi_failure_retry() {
    GateUiStatus status;
    status.target_gate = 1;
    status.config = GateConfigState::Ok;
    status.local = GateLocalState::Saved;
    status.pi = GatePiState::Failed;
    status.publish_pending = true;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "LOCAL SAVED"));
    CAMERA_TEST_CHECK(has(text, "PI SEND FAILED"));
    CAMERA_TEST_CHECK(has(text, "RETRY PENDING"));
    CAMERA_TEST_CHECK(!has(text, "SENT TO PI"));
}

void check_not_connected() {
    GateUiStatus status;
    status.target_gate = 1;
    status.config = GateConfigState::Ok;
    status.local = GateLocalState::Saved;
    status.pi = GatePiState::NotConnected;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "PI NOT CONNECTED"));
    CAMERA_TEST_CHECK(!has(text, "SENT TO PI"));
}

void check_read_only() {
    GateUiStatus status;
    status.target_gate = 2;
    status.config = GateConfigState::Unreadable;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "TARGET G2"));
    CAMERA_TEST_CHECK(has(text, "READ-ONLY"));
    CAMERA_TEST_CHECK(!has(text, "LOCAL SAVED"));
}

void check_selection_metrics() {
    GateUiStatus status;
    status.target_gate = 1;
    status.config = GateConfigState::Ok;
    status.selection = GateSelectionState::Valid;
    status.has_sample = true;
    status.roi_w = 48;
    status.roi_h = 34;
    status.total_pixels = 1632;
    status.valid_pixels = 1500;
    status.rejected_pixels = 132;
    status.median_rgb = {10, 20, 30};
    status.mean_rgb = {11, 21, 31};
    status.lab_center = {50, 10, 20};
    status.lab_range = {40, 60, -5, 25, 5, 35};
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "48x34"));
    CAMERA_TEST_CHECK(has(text, "1500/1632"));
    CAMERA_TEST_CHECK(has(text, "rejected 132"));
    CAMERA_TEST_CHECK(has(text, "median RGB 10,20,30"));
    CAMERA_TEST_CHECK(has(text, "mean RGB 11,21,31"));
    CAMERA_TEST_CHECK(has(text, "range 40..60,-5..25,5..35"));
}

void check_invalid_selection() {
    GateUiStatus status;
    status.target_gate = 1;
    status.config = GateConfigState::Ok;
    status.selection = GateSelectionState::Invalid;
    status.selection_reason = "too_small";
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "REFUSED: too_small"));
}

void check_reset_prompt() {
    GateUiStatus status;
    status.target_gate = 2;
    status.config = GateConfigState::Ok;
    status.reset_pending_slot = 1;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "CONFIRM RESET G1?"));
}

void check_undo_states() {
    GateUiStatus available;
    available.target_gate = 1;
    available.config = GateConfigState::Ok;
    available.undo = GateUndoState::Available;
    available.undo_slot = 1;
    const std::string available_text = format_gate_status(available);
    CAMERA_TEST_CHECK(has(available_text, "UNDO G1"));

    GateUiStatus ambiguous;
    ambiguous.target_gate = 1;
    ambiguous.undo = GateUndoState::Ambiguous;
    CAMERA_TEST_CHECK(has(format_gate_status(ambiguous), "UNDO unavailable"));

    GateUiStatus invalid;
    invalid.target_gate = 1;
    invalid.undo = GateUndoState::BackupInvalid;
    CAMERA_TEST_CHECK(has(format_gate_status(invalid), "UNDO unavailable"));
}

void check_lab_not_calibrated() {
    GateUiStatus status;
    status.target_gate = 1;
    status.target_has_lab = false;
    status.config = GateConfigState::Missing;
    const std::string text = format_gate_status(status);
    CAMERA_TEST_CHECK(has(text, "LAB (not calibrated)"));
}

} // namespace

int main() {
    check_saved_and_sent();
    check_local_failure_precedence();
    check_pi_failure_retry();
    check_not_connected();
    check_read_only();
    check_selection_metrics();
    check_invalid_selection();
    check_reset_prompt();
    check_undo_states();
    check_lab_not_calibrated();
    return 0;
}
