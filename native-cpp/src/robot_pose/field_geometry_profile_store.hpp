#pragma once

#include "field_geometry_profile.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace camera_cpp::robot_pose {

enum class FieldGeometryProfileStoreStatus {
    Loaded,
    Missing,
    Committed,
    RevisionConflict,
    InvalidProfile,
    IoError
};

struct FieldGeometryProfileStoreResult {
    FieldGeometryProfileStoreStatus status = FieldGeometryProfileStoreStatus::IoError;
    std::optional<FieldGeometryProfile> profile;
    std::string detail;
    std::vector<std::string> errors;

    [[nodiscard]] bool success() const noexcept {
        return status == FieldGeometryProfileStoreStatus::Loaded ||
               status == FieldGeometryProfileStoreStatus::Committed;
    }
};

// Pi-owned, single-writer profile store. It persists field configuration only;
// physical robot pose/EKF state is intentionally not part of this store.
// A single runtime process must own commits; expected_content_sha256 provides
// stale-editor protection but is not a cross-process file lock.
class FieldGeometryProfileStore {
public:
    [[nodiscard]] static FieldGeometryProfileStoreResult load(
        const std::filesystem::path& path);

    // expected_current_content_sha256 == nullopt means create-only (destination
    // must not exist). Otherwise commit is allowed only if the stored profile
    // still has exactly that content hash. New profile must be sealed with a
    // matching canonical SHA-256 before this method is called.
    [[nodiscard]] static FieldGeometryProfileStoreResult commit_atomic(
        const std::filesystem::path& path,
        const FieldGeometryProfile& profile,
        const std::optional<std::string>& expected_current_content_sha256);
};

} // namespace camera_cpp::robot_pose
