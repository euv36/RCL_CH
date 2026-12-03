#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::setup_control {

inline constexpr int kProtocolVersion = 1;

enum class Command {
    ReadConfiguration,
    ValidateConfiguration,
    CommitConfiguration,
    SetInitialPoint,
    SetInitialPose,
    SetPoseRate
};

enum class ResponseKind { Ack, Reject };

enum class RuntimePhase { Boot, Setup, MatchArmed, MatchActive, Fault };

struct ProfileIdentity {
    std::string profile_id;
    std::string revision;
    std::string content_sha256;
};

struct Request {
    int protocol_version = kProtocolVersion;
    std::string request_id;
    Command command = Command::ReadConfiguration;
    std::uint64_t expected_configuration_revision = 0;
    std::optional<ProfileIdentity> profile;
    std::optional<std::string> calibration_id;
    nlohmann::json payload = nlohmann::json::object();
};

struct Response {
    int protocol_version = kProtocolVersion;
    std::string request_id;
    ResponseKind kind = ResponseKind::Reject;
    std::uint64_t configuration_revision = 0;
    std::optional<std::string> configuration_content_sha256;
    RuntimePhase runtime_phase = RuntimePhase::Boot;
    std::optional<std::string> reason_code;
    nlohmann::json payload = nlohmann::json::object();
};

struct ParseResult {
    bool valid = false;
    std::optional<Request> request;
    std::vector<std::string> errors;
};

struct ResponseParseResult {
    bool valid = false;
    std::optional<Response> response;
    std::vector<std::string> errors;
};

[[nodiscard]] const char* command_token(Command command) noexcept;
[[nodiscard]] const char* runtime_phase_token(RuntimePhase phase) noexcept;
[[nodiscard]] bool valid_profile_identity(const ProfileIdentity& identity) noexcept;
[[nodiscard]] std::vector<std::string> validate_request(const Request& request);
[[nodiscard]] nlohmann::json request_to_json(const Request& request);
[[nodiscard]] ParseResult parse_request(const nlohmann::json& document);
[[nodiscard]] nlohmann::json response_to_json(const Response& response);
[[nodiscard]] ResponseParseResult parse_response(const nlohmann::json& document);

} // namespace camera_cpp::setup_control
