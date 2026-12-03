#include "setup_control_protocol.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <limits>
#include <initializer_list>
#include <string_view>

namespace camera_cpp::setup_control {
namespace {
using json = nlohmann::json;

void add_error(std::vector<std::string>& errors, std::string message) {
    errors.push_back(std::move(message));
}

bool valid_text_id(std::string_view value, std::size_t maximum) {
    if (value.empty() || value.size() > maximum) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch > 0x20 && ch != 0x7f;
    });
}

bool has_only_keys(const json& payload, std::initializer_list<const char*> keys) {
    if (!payload.is_object() || payload.size() != keys.size()) return false;
    for (const char* key : keys) if (!payload.contains(key)) return false;
    return true;
}

bool valid_sha256(std::string_view value) {
    // Canonical project hashes are lowercase hexadecimal; exact profile identity
    // must not depend on case normalization at a protocol boundary.
    return value.size() == 64 && std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

std::optional<std::string> read_string(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return std::nullopt;
    return it->get<std::string>();
}

bool read_uint64(const json& object, const char* key, std::uint64_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) return false;
    if (it->is_number_unsigned()) {
        output = it->get<std::uint64_t>();
        return true;
    }
    const auto value = it->get<std::int64_t>();
    if (value < 0) return false;
    output = static_cast<std::uint64_t>(value);
    return true;
}

std::optional<double> finite_number(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return std::nullopt;
    const double value = it->get<double>();
    if (!std::isfinite(value)) return std::nullopt;
    return value;
}

std::optional<Command> parse_command(std::string_view value) {
    if (value == "read_configuration") return Command::ReadConfiguration;
    if (value == "validate_configuration") return Command::ValidateConfiguration;
    if (value == "commit_configuration") return Command::CommitConfiguration;
    if (value == "set_initial_point") return Command::SetInitialPoint;
    if (value == "set_initial_pose") return Command::SetInitialPose;
    if (value == "set_pose_rate") return Command::SetPoseRate;
    return std::nullopt;
}

std::optional<RuntimePhase> parse_runtime_phase(std::string_view value) {
    if (value == "boot") return RuntimePhase::Boot;
    if (value == "setup") return RuntimePhase::Setup;
    if (value == "match_armed") return RuntimePhase::MatchArmed;
    if (value == "match_active") return RuntimePhase::MatchActive;
    if (value == "fault") return RuntimePhase::Fault;
    return std::nullopt;
}

bool parse_profile(const json& object, std::optional<ProfileIdentity>& output,
                   std::vector<std::string>& errors) {
    const auto it = object.find("profile_identity");
    if (it == object.end() || it->is_null()) return true;
    if (!it->is_object()) {
        add_error(errors, "profile_identity must be object or null");
        return false;
    }
    ProfileIdentity identity;
    const auto id = read_string(*it, "profile_id");
    const auto revision = read_string(*it, "revision");
    const auto hash = read_string(*it, "content_sha256");
    if (!id || !revision || !hash) {
        add_error(errors, "profile_identity requires profile_id, revision and content_sha256 strings");
        return false;
    }
    identity.profile_id = *id;
    identity.revision = *revision;
    identity.content_sha256 = *hash;
    if (!valid_profile_identity(identity)) {
        add_error(errors, "profile_identity values/hash are invalid");
        return false;
    }
    output = std::move(identity);
    return true;
}

} // namespace

const char* command_token(Command command) noexcept {
    switch (command) {
    case Command::ReadConfiguration: return "read_configuration";
    case Command::ValidateConfiguration: return "validate_configuration";
    case Command::CommitConfiguration: return "commit_configuration";
    case Command::SetInitialPoint: return "set_initial_point";
    case Command::SetInitialPose: return "set_initial_pose";
    case Command::SetPoseRate: return "set_pose_rate";
    }
    return "unknown";
}

const char* runtime_phase_token(RuntimePhase phase) noexcept {
    switch (phase) {
    case RuntimePhase::Boot: return "boot";
    case RuntimePhase::Setup: return "setup";
    case RuntimePhase::MatchArmed: return "match_armed";
    case RuntimePhase::MatchActive: return "match_active";
    case RuntimePhase::Fault: return "fault";
    }
    return "fault";
}

bool valid_profile_identity(const ProfileIdentity& identity) noexcept {
    return valid_text_id(identity.profile_id, 128) &&
           valid_text_id(identity.revision, 128) &&
           valid_sha256(identity.content_sha256);
}

std::vector<std::string> validate_request(const Request& request) {
    std::vector<std::string> errors;
    if (request.protocol_version != kProtocolVersion) add_error(errors, "unsupported protocol_version");
    if (!valid_text_id(request.request_id, 128))
        add_error(errors, "request_id must contain 1..128 non-whitespace characters");
    if (!request.payload.is_object()) add_error(errors, "payload must be an object");

    const bool read_only = request.command == Command::ReadConfiguration;
    if (!read_only) {
        if (!request.profile || !valid_profile_identity(*request.profile))
            add_error(errors, "mutating/validation command requires exact profile identity");
    }
    if (request.calibration_id && !valid_text_id(*request.calibration_id, 128))
        add_error(errors, "calibration_id must contain 1..128 non-whitespace characters when supplied");

    if (!request.payload.is_object()) return errors;
    switch (request.command) {
    case Command::ReadConfiguration:
        if (!request.payload.empty()) add_error(errors, "read_configuration payload must be empty");
        break;
    case Command::ValidateConfiguration:
    case Command::CommitConfiguration:
        if (request.payload.empty()) add_error(errors, "configuration payload must not be empty");
        break;
    case Command::SetInitialPoint: {
        const auto x = finite_number(request.payload, "x_cm");
        const auto y = finite_number(request.payload, "y_cm");
        if (!has_only_keys(request.payload, {"x_cm", "y_cm"}))
            add_error(errors, "set_initial_point payload must contain only x_cm/y_cm; heading is preserved");
        if (!x || !y) add_error(errors, "set_initial_point requires finite x_cm/y_cm");
        break;
    }
    case Command::SetInitialPose: {
        const auto x = finite_number(request.payload, "x_cm");
        const auto y = finite_number(request.payload, "y_cm");
        const auto heading = finite_number(request.payload, "heading_deg");
        if (!has_only_keys(request.payload, {"x_cm", "y_cm", "heading_deg"}))
            add_error(errors, "set_initial_pose payload must contain only x_cm/y_cm/heading_deg");
        if (!x || !y || !heading)
            add_error(errors, "set_initial_pose requires finite x_cm/y_cm/heading_deg");
        else if (*heading < -180.0 || *heading > 180.0)
            add_error(errors, "heading_deg must be within [-180,180]");
        break;
    }
    case Command::SetPoseRate: {
        if (!has_only_keys(request.payload, {"rate_hz"}))
            add_error(errors, "set_pose_rate payload must contain only rate_hz");
        const auto it = request.payload.find("rate_hz");
        bool accepted = false;
        if (it != request.payload.end() && it->is_number_integer()) {
            if (it->is_number_unsigned()) {
                const auto rate = it->get<std::uint64_t>();
                accepted = rate == 10 || rate == 20 || rate == 30 || rate == 50;
            } else {
                const auto rate = it->get<std::int64_t>();
                accepted = rate == 10 || rate == 20 || rate == 30 || rate == 50;
            }
        }
        if (!accepted) add_error(errors, "rate_hz must be one of 10,20,30,50");
        break;
    }
    default:
        add_error(errors, "unknown command enum value");
        break;
    }
    return errors;
}

json request_to_json(const Request& request) {
    json profile = nullptr;
    if (request.profile) {
        profile = {{"profile_id", request.profile->profile_id},
                   {"revision", request.profile->revision},
                   {"content_sha256", request.profile->content_sha256}};
    }
    return {{"protocol_version", request.protocol_version},
            {"request_id", request.request_id},
            {"command", command_token(request.command)},
            {"expected_configuration_revision", request.expected_configuration_revision},
            {"profile_identity", profile},
            {"calibration_id", request.calibration_id ? json(*request.calibration_id) : json(nullptr)},
            {"payload", request.payload}};
}

ParseResult parse_request(const json& document) {
    ParseResult result;
    if (!document.is_object()) {
        add_error(result.errors, "request root must be object");
        return result;
    }
    Request request;
    const auto version_it = document.find("protocol_version");
    if (version_it == document.end() || !version_it->is_number_integer()) {
        add_error(result.errors, "protocol_version missing/invalid");
    } else {
        if (version_it->is_number_unsigned()) {
            const auto v = version_it->get<std::uint64_t>();
            if (v > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
                add_error(result.errors, "protocol_version out of range");
            else request.protocol_version = static_cast<int>(v);
        } else {
            const auto v = version_it->get<std::int64_t>();
            if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max())
                add_error(result.errors, "protocol_version out of range");
            else request.protocol_version = static_cast<int>(v);
        }
    }
    const auto id = read_string(document, "request_id");
    if (!id) add_error(result.errors, "request_id missing/invalid");
    else request.request_id = *id;
    const auto command = read_string(document, "command");
    if (!command) add_error(result.errors, "command missing/invalid");
    else {
        const auto parsed = parse_command(*command);
        if (!parsed) add_error(result.errors, "unknown command");
        else request.command = *parsed;
    }
    if (!read_uint64(document, "expected_configuration_revision", request.expected_configuration_revision))
        add_error(result.errors, "expected_configuration_revision missing/invalid");
    parse_profile(document, request.profile, result.errors);
    const auto calibration = document.find("calibration_id");
    if (calibration != document.end() && !calibration->is_null()) {
        if (!calibration->is_string()) add_error(result.errors, "calibration_id must be string or null");
        else request.calibration_id = calibration->get<std::string>();
    }
    const auto payload = document.find("payload");
    if (payload == document.end()) add_error(result.errors, "payload missing");
    else request.payload = *payload;

    const auto validation = validate_request(request);
    result.errors.insert(result.errors.end(), validation.begin(), validation.end());
    if (result.errors.empty()) {
        result.valid = true;
        result.request = std::move(request);
    }
    return result;
}

json response_to_json(const Response& response) {
    return {{"protocol_version", response.protocol_version},
            {"request_id", response.request_id},
            {"status", response.kind == ResponseKind::Ack ? "ACK" : "REJECT"},
            {"configuration_revision", response.configuration_revision},
            {"configuration_content_sha256", response.configuration_content_sha256
                ? json(*response.configuration_content_sha256) : json(nullptr)},
            {"runtime_phase", runtime_phase_token(response.runtime_phase)},
            {"reason_code", response.reason_code ? json(*response.reason_code) : json(nullptr)},
            {"payload", response.payload}};
}

ResponseParseResult parse_response(const json& document) {
    ResponseParseResult result;
    if (!document.is_object()) {
        add_error(result.errors, "response root must be object");
        return result;
    }
    Response response;
    const auto version = document.find("protocol_version");
    bool version_ok = false;
    if (version != document.end() && version->is_number_integer()) {
        if (version->is_number_unsigned()) {
            const auto value = version->get<std::uint64_t>();
            version_ok = value == static_cast<std::uint64_t>(kProtocolVersion);
        } else {
            const auto value = version->get<std::int64_t>();
            version_ok = value == kProtocolVersion;
        }
    }
    if (!version_ok) add_error(result.errors, "unsupported/missing protocol_version");
    const auto id = read_string(document, "request_id");
    if (!id || !valid_text_id(*id, 128)) add_error(result.errors, "request_id invalid");
    else response.request_id = *id;
    const auto status = read_string(document, "status");
    if (!status || (*status != "ACK" && *status != "REJECT")) add_error(result.errors, "status must be ACK or REJECT");
    else response.kind = *status == "ACK" ? ResponseKind::Ack : ResponseKind::Reject;
    if (!read_uint64(document, "configuration_revision", response.configuration_revision))
        add_error(result.errors, "configuration_revision invalid");
    const auto hash_it = document.find("configuration_content_sha256");
    if (hash_it != document.end() && !hash_it->is_null()) {
        if (!hash_it->is_string() || !valid_sha256(hash_it->get<std::string>()))
            add_error(result.errors, "configuration_content_sha256 invalid");
        else response.configuration_content_sha256 = hash_it->get<std::string>();
    }
    const auto phase = read_string(document, "runtime_phase");
    if (!phase || !parse_runtime_phase(*phase)) add_error(result.errors, "runtime_phase invalid");
    else response.runtime_phase = *parse_runtime_phase(*phase);
    const auto reason_it = document.find("reason_code");
    if (reason_it != document.end() && !reason_it->is_null()) {
        if (!reason_it->is_string() || !valid_text_id(reason_it->get<std::string>(), 128))
            add_error(result.errors, "reason_code invalid");
        else response.reason_code = reason_it->get<std::string>();
    }
    const auto payload = document.find("payload");
    if (payload == document.end() || !payload->is_object()) add_error(result.errors, "payload must be object");
    else response.payload = *payload;

    if (response.kind == ResponseKind::Ack) {
        if (!response.configuration_content_sha256)
            add_error(result.errors, "ACK requires committed configuration hash");
        if (response.reason_code) add_error(result.errors, "ACK must not contain reason_code");
    } else if (!response.reason_code) {
        add_error(result.errors, "REJECT requires machine-readable reason_code");
    }
    if (result.errors.empty()) {
        result.valid = true;
        result.response = std::move(response);
    }
    return result;
}

} // namespace camera_cpp::setup_control
