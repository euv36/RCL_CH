#pragma once

#include "field_geometry_profile.hpp"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

struct FieldGeometryProfileParseResult {
    std::optional<FieldGeometryProfile> profile;
    std::vector<std::string> errors;

    [[nodiscard]] bool valid() const noexcept { return profile.has_value() && errors.empty(); }
};

// Parses only the versioned metric Field Geometry Profile schema. Legacy
// field_map.json (gate angles / dist_cm) is intentionally not accepted.
[[nodiscard]] FieldGeometryProfileParseResult parse_field_geometry_profile_json(
    const nlohmann::json& document);

// Emits the canonical schema shape. Call validate_field_geometry_profile()
// before committing this JSON to the Pi-owned configuration store.
[[nodiscard]] nlohmann::json field_geometry_profile_to_json(
    const FieldGeometryProfile& profile);

// SHA-256 of the canonical profile JSON with content_sha256 omitted. Revision,
// frame identity, geometry and landmarks are included in the digest.
[[nodiscard]] std::string compute_field_geometry_profile_content_sha256(
    const FieldGeometryProfile& profile);
void refresh_field_geometry_profile_content_sha256(FieldGeometryProfile& profile);

} // namespace camera_cpp::robot_pose
