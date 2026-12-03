#include "robot_pose/field_geometry_profile_store.hpp"
#include "robot_pose/field_geometry_profile_json.hpp"
#include "test_profile_factory.hpp"
#include "../test_checks.hpp"

#include <filesystem>
#include <fstream>
#include <string>

using namespace camera_cpp::robot_pose;

namespace {
std::filesystem::path test_path() {
    auto dir = std::filesystem::temp_directory_path() / "camera_cpp_m7_profile_store_tests";
    std::filesystem::create_directories(dir);
    return dir / "field-profile.json";
}

void remove_quiet(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
}

FieldGeometryProfile sealed_profile(std::string revision, double width = 158.0) {
    auto p = test::valid_profile();
    p.revision = std::move(revision);
    p.playing_width_y_cm = width;
    p.playable_polygon = {{-109.5, -width / 2.0}, {109.5, -width / 2.0},
                          {109.5, width / 2.0}, {-109.5, width / 2.0}};
    refresh_field_geometry_profile_content_sha256(p);
    return p;
}
} // namespace

int main() {
    const auto path = test_path();
    remove_quiet(path);

    const auto missing = FieldGeometryProfileStore::load(path);
    CAMERA_TEST_CHECK(missing.status == FieldGeometryProfileStoreStatus::Missing);

    const auto first = sealed_profile("r1");
    const auto created = FieldGeometryProfileStore::commit_atomic(path, first, std::nullopt);
    CAMERA_TEST_CHECK(created.status == FieldGeometryProfileStoreStatus::Committed);
    CAMERA_TEST_CHECK(created.profile && created.profile->revision == "r1");

    const auto loaded = FieldGeometryProfileStore::load(path);
    CAMERA_TEST_CHECK(loaded.status == FieldGeometryProfileStoreStatus::Loaded);
    CAMERA_TEST_CHECK(loaded.profile && loaded.profile->content_sha256 == first.content_sha256);
    CAMERA_TEST_CHECK(loaded.profile->playing_width_y_cm == 158.0);

    const auto create_only_conflict = FieldGeometryProfileStore::commit_atomic(path, first, std::nullopt);
    CAMERA_TEST_CHECK(create_only_conflict.status == FieldGeometryProfileStoreStatus::RevisionConflict);

    const auto stale_conflict = FieldGeometryProfileStore::commit_atomic(path, sealed_profile("r2", 160.0),
                                                                            std::string(64, 'b'));
    CAMERA_TEST_CHECK(stale_conflict.status == FieldGeometryProfileStoreStatus::RevisionConflict);
    const auto unchanged = FieldGeometryProfileStore::load(path);
    CAMERA_TEST_CHECK(unchanged.profile && unchanged.profile->revision == "r1");

    const auto second = sealed_profile("r2", 160.0);
    const auto updated = FieldGeometryProfileStore::commit_atomic(path, second, first.content_sha256);
    CAMERA_TEST_CHECK(updated.status == FieldGeometryProfileStoreStatus::Committed);
    const auto reloaded = FieldGeometryProfileStore::load(path);
    CAMERA_TEST_CHECK(reloaded.profile && reloaded.profile->revision == "r2");
    CAMERA_TEST_CHECK(reloaded.profile->playing_width_y_cm == 160.0);

    auto unsealed = second;
    unsealed.content_sha256 = std::string(64, 'a');
    const auto unsealed_result = FieldGeometryProfileStore::commit_atomic(path, unsealed, second.content_sha256);
    CAMERA_TEST_CHECK(unsealed_result.status == FieldGeometryProfileStoreStatus::InvalidProfile);

    // Atomic profile store refuses a corrupt existing file instead of replacing it.
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "{broken";
    }
    const auto corrupt = FieldGeometryProfileStore::load(path);
    CAMERA_TEST_CHECK(corrupt.status == FieldGeometryProfileStoreStatus::InvalidProfile);
    const auto refused = FieldGeometryProfileStore::commit_atomic(path, first, second.content_sha256);
    CAMERA_TEST_CHECK(refused.status == FieldGeometryProfileStoreStatus::InvalidProfile);

    remove_quiet(path);
    return 0;
}
