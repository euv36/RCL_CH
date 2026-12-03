#include "setup_control_protocol.hpp"

#include "../test_checks.hpp"

#include <limits>

using namespace camera_cpp::setup_control;

namespace {
ProfileIdentity identity() { return {"field-A", "rev-4", std::string(64, 'a')}; }
Request base_request(Command command) {
    Request request;
    request.request_id = "req-001";
    request.command = command;
    request.expected_configuration_revision = 4;
    request.profile = identity();
    return request;
}
}

int main() {
    Request read;
    read.request_id = "read-001";
    read.command = Command::ReadConfiguration;
    read.expected_configuration_revision = 0;
    const auto read_validation = validate_request(read);
    CAMERA_TEST_CHECK(read_validation.empty());
    const auto read_roundtrip = parse_request(request_to_json(read));
    CAMERA_TEST_CHECK(read_roundtrip.valid);
    CAMERA_TEST_CHECK(read_roundtrip.request->command == Command::ReadConfiguration);

    auto validate = base_request(Command::ValidateConfiguration);
    validate.payload = {{"field_geometry", {{"length_x_cm", 219.0}, {"width_y_cm", 158.0}}}};
    CAMERA_TEST_CHECK(validate_request(validate).empty());
    const auto validate_roundtrip = parse_request(request_to_json(validate));
    CAMERA_TEST_CHECK(validate_roundtrip.valid);
    CAMERA_TEST_CHECK(validate_roundtrip.request->profile->content_sha256 == std::string(64, 'a'));

    auto commit = base_request(Command::CommitConfiguration);
    commit.payload = {{"camera", {{"exposure", 100.0}}}};
    commit.calibration_id = "camera-cal-3";
    CAMERA_TEST_CHECK(validate_request(commit).empty());

    auto point = base_request(Command::SetInitialPoint);
    point.payload = {{"x_cm", 0.0}, {"y_cm", -40.0}};
    CAMERA_TEST_CHECK(validate_request(point).empty()); // zero is valid, not missing
    point.payload["heading_deg"] = 0.0;
    CAMERA_TEST_CHECK(!validate_request(point).empty()); // point preserves heading
    point.payload = {{"x_cm", 0.0}, {"y_cm", 0.0}, {"drive", true}};
    CAMERA_TEST_CHECK(!validate_request(point).empty()); // reject unknown/motor-like payload keys

    auto pose = base_request(Command::SetInitialPose);
    pose.payload = {{"x_cm", -25.0}, {"y_cm", 10.0}, {"heading_deg", 90.0}};
    CAMERA_TEST_CHECK(validate_request(pose).empty());
    pose.payload["heading_deg"] = std::numeric_limits<double>::infinity();
    CAMERA_TEST_CHECK(!validate_request(pose).empty());
    pose.payload["heading_deg"] = 270.0;
    CAMERA_TEST_CHECK(!validate_request(pose).empty());

    auto rate = base_request(Command::SetPoseRate);
    rate.payload = {{"rate_hz", 30}};
    CAMERA_TEST_CHECK(validate_request(rate).empty());
    rate.payload["rate_hz"] = 25;
    CAMERA_TEST_CHECK(!validate_request(rate).empty());

    auto missing_identity = base_request(Command::CommitConfiguration);
    missing_identity.profile.reset();
    missing_identity.payload = {{"config", true}};
    CAMERA_TEST_CHECK(!validate_request(missing_identity).empty());

    auto unknown = request_to_json(read);
    unknown["command"] = "drive";
    CAMERA_TEST_CHECK(!parse_request(unknown).valid);

    auto blank_id = request_to_json(read);
    blank_id["request_id"] = "   ";
    CAMERA_TEST_CHECK(!parse_request(blank_id).valid);

    auto wrong_version = request_to_json(read);
    wrong_version["protocol_version"] = 99;
    CAMERA_TEST_CHECK(!parse_request(wrong_version).valid);

    Response ack;
    ack.request_id = "req-001";
    ack.kind = ResponseKind::Ack;
    ack.configuration_revision = 5;
    ack.configuration_content_sha256 = std::string(64, 'b');
    ack.runtime_phase = RuntimePhase::Setup;
    ack.payload = {{"committed", true}};
    const auto ack_parsed = parse_response(response_to_json(ack));
    CAMERA_TEST_CHECK(ack_parsed.valid);
    CAMERA_TEST_CHECK(ack_parsed.response->kind == ResponseKind::Ack);
    CAMERA_TEST_CHECK(ack_parsed.response->configuration_revision == 5);

    Response reject;
    reject.request_id = "req-001";
    reject.kind = ResponseKind::Reject;
    reject.configuration_revision = 4;
    reject.runtime_phase = RuntimePhase::MatchArmed;
    reject.reason_code = "match_locked";
    const auto reject_parsed = parse_response(response_to_json(reject));
    CAMERA_TEST_CHECK(reject_parsed.valid);
    CAMERA_TEST_CHECK(reject_parsed.response->reason_code == "match_locked");

    auto bad_ack = response_to_json(ack);
    bad_ack["configuration_content_sha256"] = nullptr;
    CAMERA_TEST_CHECK(!parse_response(bad_ack).valid);
    auto bad_reject = response_to_json(reject);
    bad_reject["reason_code"] = nullptr;
    CAMERA_TEST_CHECK(!parse_response(bad_reject).valid);
    return 0;
}
