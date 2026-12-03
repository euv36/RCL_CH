#include "field_geometry_profile_store.hpp"

#include "atomic_file.hpp"
#include "field_geometry_profile_json.hpp"
#include "json_config.hpp"

#include <system_error>

namespace camera_cpp::robot_pose {

FieldGeometryProfileStoreResult FieldGeometryProfileStore::load(
    const std::filesystem::path& path) {
    FieldGeometryProfileStoreResult result;
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec) {
        result.status = FieldGeometryProfileStoreStatus::IoError;
        result.detail = "could not inspect profile path: " + ec.message();
        return result;
    }
    if (!exists) {
        result.status = FieldGeometryProfileStoreStatus::Missing;
        result.detail = "field geometry profile does not exist";
        return result;
    }

    std::string warning;
    const auto document = read_json_file(path, &warning);
    if (!document) {
        result.status = FieldGeometryProfileStoreStatus::InvalidProfile;
        result.detail = warning.empty() ? "could not read field geometry profile" : warning;
        return result;
    }

    auto parsed = parse_field_geometry_profile_json(*document);
    if (!parsed.valid()) {
        result.status = FieldGeometryProfileStoreStatus::InvalidProfile;
        result.detail = "field geometry profile validation failed";
        result.errors = std::move(parsed.errors);
        return result;
    }

    result.status = FieldGeometryProfileStoreStatus::Loaded;
    result.profile = std::move(parsed.profile);
    return result;
}

FieldGeometryProfileStoreResult FieldGeometryProfileStore::commit_atomic(
    const std::filesystem::path& path,
    const FieldGeometryProfile& profile,
    const std::optional<std::string>& expected_current_content_sha256) {
    FieldGeometryProfileStoreResult result;
    const auto validation = validate_field_geometry_profile(profile);
    if (!validation.valid) {
        result.status = FieldGeometryProfileStoreStatus::InvalidProfile;
        result.detail = "new field geometry profile failed validation";
        result.errors = validation.errors;
        return result;
    }
    if (profile.content_sha256 != compute_field_geometry_profile_content_sha256(profile)) {
        result.status = FieldGeometryProfileStoreStatus::InvalidProfile;
        result.detail = "new profile content_sha256 does not match canonical profile content";
        return result;
    }

    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec) {
        result.status = FieldGeometryProfileStoreStatus::IoError;
        result.detail = "could not inspect profile path: " + ec.message();
        return result;
    }

    if (!exists) {
        if (expected_current_content_sha256) {
            result.status = FieldGeometryProfileStoreStatus::RevisionConflict;
            result.detail = "expected an existing profile but the destination is missing";
            return result;
        }
    } else {
        if (!expected_current_content_sha256) {
            result.status = FieldGeometryProfileStoreStatus::RevisionConflict;
            result.detail = "create-only commit refused because a profile already exists";
            return result;
        }
        const auto current = load(path);
        if (!current.success() || !current.profile) {
            result.status = current.status;
            result.detail = "existing profile cannot be safely replaced: " + current.detail;
            result.errors = current.errors;
            return result;
        }
        if (current.profile->content_sha256 != *expected_current_content_sha256) {
            result.status = FieldGeometryProfileStoreStatus::RevisionConflict;
            result.detail = "stored profile changed since the caller read it";
            return result;
        }
    }

    const auto document = field_geometry_profile_to_json(profile);
    const std::string text = document.dump(2) + "\n";
    std::string write_error;
    if (!atomic_write_text(path, text, &write_error)) {
        result.status = FieldGeometryProfileStoreStatus::IoError;
        result.detail = write_error;
        return result;
    }

    result.status = FieldGeometryProfileStoreStatus::Committed;
    result.profile = profile;
    return result;
}

} // namespace camera_cpp::robot_pose
