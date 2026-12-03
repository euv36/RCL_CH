#include "gate_store.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <nlohmann/json.hpp>

#include "atomic_file.hpp"

#include "../test_checks.hpp"

using camera_cpp::GateColor;
using camera_cpp::GateCommitOptions;
using camera_cpp::GateCommitResult;
using camera_cpp::GateLab;
using camera_cpp::GateLoadStatus;
using camera_cpp::GateRecord;
using camera_cpp::GateRecordUpdate;
using camera_cpp::GateStore;

namespace {

std::filesystem::path temp_path(const char* name) {
    return std::filesystem::temp_directory_path() / name;
}

void remove_file(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    CAMERA_TEST_CHECK(file.good());
    file << text;
    file.close();
    CAMERA_TEST_CHECK(file.good());
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    CAMERA_TEST_CHECK(file.good());
    std::ostringstream out;
    out << file.rdbuf();
    return out.str();
}

nlohmann::json read_json(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    CAMERA_TEST_CHECK(file.good());
    return nlohmann::json::parse(file);
}

bool iso_local_timestamp(const std::string& value) {
    if (value.size() != 19) {
        return false;
    }
    if (value[4] != '-' || value[7] != '-' || value[10] != 'T' ||
        value[13] != ':' || value[16] != ':') {
        return false;
    }
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (index == 4 || index == 7 || index == 10 || index == 13 || index == 16) {
            continue;
        }
        if (value[index] < '0' || value[index] > '9') {
            return false;
        }
    }
    return true;
}

GateRecord record(std::array<int, 3> rgb, bool enabled = true,
                  std::optional<GateLab> lab = std::nullopt,
                  std::string role = "unset",
                  std::string ts = "2026-11-27T12:00:00") {
    GateRecord out;
    out.rgb = rgb;
    out.enabled = enabled;
    out.lab = lab;
    out.role = std::move(role);
    out.ts = std::move(ts);
    return out;
}

} // namespace

int main() {
    // Round-trip: roles, unknown keys, all gates keys preserved, native enabled default.
    {
        const auto path = temp_path("camera_cpp_gate_store_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"future_root\": {\"keep\": true}, "
            "\"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"enabled\": true, \"role\": \"ours\", "
            "\"future_slot\": 77, \"lab\": [10, 90, -5, 5, -6, 6], "
            "\"ts\": \"2026-11-17T19:00:00\"}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"future_slot\": 78}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"role\": \"opponent\"}, "
            "\"4\": {\"rgb\": [9, 9, 9], \"keep\": true}}}");

        GateStore store;
        CAMERA_TEST_CHECK(store.load(path.string()));
        CAMERA_TEST_CHECK(store.roles()[0] == "ours");
        CAMERA_TEST_CHECK(store.roles()[1] == "unset");
        CAMERA_TEST_CHECK(store.roles()[2] == "opponent");
        CAMERA_TEST_CHECK(store.enabled(GateId::One));
        CAMERA_TEST_CHECK(!store.enabled(GateId::Two)); // missing enabled -> false
        CAMERA_TEST_CHECK(!store.gate(static_cast<GateId>(4)).has_value());

        const auto first = store.gate(GateId::One);
        CAMERA_TEST_CHECK(first.has_value());
        CAMERA_TEST_CHECK(first->rgb == (std::array<int, 3>{{1, 2, 3}}));
        CAMERA_TEST_CHECK(first->lab.has_value());
        CAMERA_TEST_CHECK(*first->lab == (GateLab{{10, 90, -5, 5, -6, 6}}));
        CAMERA_TEST_CHECK(first->ts == "2026-11-17T19:00:00");

        store.upsert(GateId::Two, GateColor{12, 34, 56}, "opponent");
        CAMERA_TEST_CHECK(store.save_atomic());

        const auto after = read_json(path);
        CAMERA_TEST_CHECK(after.at("version") == 1);
        CAMERA_TEST_CHECK(after.at("future_root").at("keep") == true);
        CAMERA_TEST_CHECK(after.at("gates").contains("4"));
        CAMERA_TEST_CHECK(after.at("gates").at("4").at("keep") == true);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("future_slot") == 77);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("lab").is_array());
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("future_slot") == 78);
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("enabled") == true);
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("role") == "opponent");
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("rgb").at(0) == 12);
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("lab").is_null());
        CAMERA_TEST_CHECK(iso_local_timestamp(after.at("gates").at("2").at("ts").get<std::string>()));
    }

    // Strict version check: only the integer 1 is accepted.
    {
        const auto path = temp_path("camera_cpp_gate_store_version_test.json");
        remove_file(path);
        write_file(path, "{\"version\": 2, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        GateStore newer;
        const auto newer_report = newer.load_checked(path);
        CAMERA_TEST_CHECK(newer_report.status == GateLoadStatus::Invalid);
        CAMERA_TEST_CHECK(!newer.writable());
        CAMERA_TEST_CHECK(!newer.load(path.string()));
        CAMERA_TEST_CHECK(!newer.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(newer.roles()[0] == "unset");
        CAMERA_TEST_CHECK(!newer.save_atomic());
        CAMERA_TEST_CHECK(read_file(path).find("\"version\": 2") != std::string::npos);

        write_file(path, "{\"version\": \"1\", \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        GateStore string_version;
        CAMERA_TEST_CHECK(string_version.load_checked(path).status == GateLoadStatus::Invalid);

        write_file(path, "{\"version\": 1.0, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        GateStore float_version;
        CAMERA_TEST_CHECK(float_version.load_checked(path).status == GateLoadStatus::Invalid);

        write_file(path, "{\"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        GateStore missing_version;
        CAMERA_TEST_CHECK(missing_version.load_checked(path).status == GateLoadStatus::Invalid);

        write_file(path, "{\"version\": 1, \"gates\": []}");
        GateStore bad_gates;
        CAMERA_TEST_CHECK(bad_gates.load_checked(path).status == GateLoadStatus::Invalid);
    }

    // Malformed slots are preserved raw; other slots remain usable.
    {
        const auto path = temp_path("camera_cpp_gate_store_malformed_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, \"bad\"], \"enabled\": true, \"future_slot\": 9}, "
            "\"2\": {\"rgb\": [1, 2, 3, 4]}, "
            "\"3\": {\"rgb\": [1.5, 2, 3]}}}");
        GateStore store;
        const auto report = store.load_checked(path);
        CAMERA_TEST_CHECK(report.status == GateLoadStatus::Ok);
        CAMERA_TEST_CHECK(report.invalid_slots[0]);
        CAMERA_TEST_CHECK(report.invalid_slots[1]);
        CAMERA_TEST_CHECK(report.invalid_slots[2]);
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!store.gate(GateId::Two).has_value());
        CAMERA_TEST_CHECK(!store.gate(GateId::Three).has_value());
        CAMERA_TEST_CHECK(store.raw_slot(GateId::One).has_value());
        CAMERA_TEST_CHECK(store.raw_slot(GateId::One)->at("future_slot") == 9);
        CAMERA_TEST_CHECK(store.save_atomic());
        const auto after = read_json(path);
        CAMERA_TEST_CHECK(after.at("gates").size() == 3);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("future_slot") == 9);
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("rgb").size() == 4);
        CAMERA_TEST_CHECK(after.at("gates").at("3").at("rgb").at(0) == 1.5);

        write_file(path, "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [0, 255, 256]}}}");
        GateStore out_of_range;
        CAMERA_TEST_CHECK(out_of_range.load_checked(path).status == GateLoadStatus::Ok);
        CAMERA_TEST_CHECK(out_of_range.raw_slot(GateId::One).has_value());
        CAMERA_TEST_CHECK(!out_of_range.gate(GateId::One).has_value());
    }

    // Missing file is distinct from corrupt; first save is allowed and has no backup.
    {
        const auto path = temp_path("camera_cpp_gate_store_missing_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        GateStore store;
        const auto report = store.load_checked(path);
        CAMERA_TEST_CHECK(report.status == GateLoadStatus::Missing);
        CAMERA_TEST_CHECK(store.writable());
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!store.enabled(GateId::One));
        CAMERA_TEST_CHECK(store.roles()[0] == "unset");
        CAMERA_TEST_CHECK(store.backup_path() == std::filesystem::path{path.string() + ".bak"});

        const auto result = store.commit_record(GateId::One, record({10, 20, 30}));
        CAMERA_TEST_CHECK(result.ok);
        CAMERA_TEST_CHECK(!result.backup_created);
        CAMERA_TEST_CHECK(std::filesystem::exists(path));
        CAMERA_TEST_CHECK(!std::filesystem::exists(store.backup_path()));
        CAMERA_TEST_CHECK(store.gate(GateId::One).has_value());
    }

    // Unset/unknown roles are stored as an absent key.
    {
        const auto path = temp_path("camera_cpp_gate_store_role_test.json");
        remove_file(path);
        write_file(path,
            "{\"version\": 1, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"role\": \"ours\"}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"role\": \"unset\"}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"role\": \"weird\"}}}");
        GateStore store;
        CAMERA_TEST_CHECK(store.load(path.string()));
        CAMERA_TEST_CHECK(store.roles()[0] == "ours");
        CAMERA_TEST_CHECK(store.roles()[1] == "unset");
        CAMERA_TEST_CHECK(store.roles()[2] == "unset");

        store.upsert(GateId::One, GateColor{10, 20, 30}, "unset");
        store.upsert(GateId::Three, GateColor{30, 20, 10}, "bogus");
        CAMERA_TEST_CHECK(store.roles()[0] == "unset");
        CAMERA_TEST_CHECK(store.roles()[2] == "unset");
        CAMERA_TEST_CHECK(store.save_atomic());

        const auto after = read_json(path);
        CAMERA_TEST_CHECK(!after.at("gates").at("1").contains("role"));
        CAMERA_TEST_CHECK(!after.at("gates").at("2").contains("role"));
        CAMERA_TEST_CHECK(!after.at("gates").at("3").contains("role"));
    }

    // LAB is nullable; timestamps are ISO local time; malformed LAB -> null.
    {
        const auto path = temp_path("camera_cpp_gate_store_lab_test.json");
        remove_file(path);
        write_file(path,
            "{\"version\": 1, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"lab\": [0, 100, -128, 127, -128, 127], \"ts\": \"old\"}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"lab\": [101, 90, -5, 5, -6, 6]}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"lab\": [10, 90, -5, 5, -6]}}}");
        GateStore store;
        CAMERA_TEST_CHECK(store.load(path.string()));

        const auto first = store.gate(GateId::One);
        CAMERA_TEST_CHECK(first.has_value());
        CAMERA_TEST_CHECK(first->lab.has_value());
        CAMERA_TEST_CHECK(*first->lab == (GateLab{{0, 100, -128, 127, -128, 127}}));
        CAMERA_TEST_CHECK(first->ts == "old");
        CAMERA_TEST_CHECK(!store.gate(GateId::Two)->lab.has_value());
        CAMERA_TEST_CHECK(!store.gate(GateId::Three)->lab.has_value());

        store.upsert(GateId::One, GateColor{1, 2, 3}, "ours", GateLab{{5, 95, -10, 10, -20, 20}});
        store.upsert(GateId::Three, GateColor{7, 8, 9}, "unset");
        CAMERA_TEST_CHECK(store.save_atomic());

        const auto after = read_json(path);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("lab").at(0) == 5);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("lab").at(5) == 20);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("role") == "ours");
        CAMERA_TEST_CHECK(iso_local_timestamp(after.at("gates").at("1").at("ts").get<std::string>()));
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("lab").is_null());
        CAMERA_TEST_CHECK(after.at("gates").at("3").at("lab").is_null());
        CAMERA_TEST_CHECK(!after.at("gates").at("3").contains("role"));
    }

    // Commit creates a backup of the exact previous bytes and preserves unknown keys.
    {
        const auto path = temp_path("camera_cpp_gate_store_commit_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"root_keep\": 7, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"enabled\": true, \"role\": \"ours\", "
            "\"lab\": [10, 90, -5, 5, -6, 6], \"future_slot\": 77}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"enabled\": true}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"enabled\": false, \"future_g3\": true}, "
            "\"4\": {\"rgb\": [9, 9, 9], \"keep\": 4}}}");
        const std::string old_bytes = read_file(path);

        GateStore store;
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Ok);
        const auto result = store.commit_record(
            GateId::One, record({12, 34, 56}, true, GateLab{{20, 80, -10, 10, -15, 15}},
                                "opponent", "2026-11-27T12:34:56"));
        CAMERA_TEST_CHECK(result.ok);
        CAMERA_TEST_CHECK(result.backup_created);
        CAMERA_TEST_CHECK(read_file(store.backup_path()) == old_bytes);

        const auto after = read_json(path);
        CAMERA_TEST_CHECK(after.at("root_keep") == 7);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("rgb").at(0) == 12);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("enabled") == true);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("role") == "opponent");
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("future_slot") == 77);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("ts") == "2026-11-27T12:34:56");
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("rgb").at(0) == 4);
        CAMERA_TEST_CHECK(after.at("gates").at("3").at("future_g3") == true);
        CAMERA_TEST_CHECK(after.at("gates").at("3").at("enabled") == false);
        CAMERA_TEST_CHECK(after.at("gates").at("4").at("keep") == 4);
    }

    // Live write failure leaves live and memory unchanged and restores backup absence.
    {
        const auto path = temp_path("camera_cpp_gate_store_live_fail_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"enabled\": true, \"role\": \"ours\"}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"enabled\": true}}}");
        const std::string old_bytes = read_file(path);

        bool fail_live = true;
        const auto backup = std::filesystem::path{path.string() + ".bak"};
        GateStore store([&](const std::filesystem::path& p, std::string_view text, std::string* error) {
            if (fail_live && p == path) {
                if (error) *error = "injected live failure";
                return false;
            }
            return atomic_write_text(p, text, error);
        });
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Ok);
        const auto result = store.commit_record(GateId::One, record({99, 98, 97}));
        CAMERA_TEST_CHECK(!result.ok);
        CAMERA_TEST_CHECK(!result.backup_created);
        CAMERA_TEST_CHECK(result.error.find("injected live failure") != std::string::npos);
        CAMERA_TEST_CHECK(read_file(path) == old_bytes);
        CAMERA_TEST_CHECK(!std::filesystem::exists(backup));
        CAMERA_TEST_CHECK(store.gate(GateId::One)->rgb == (std::array<int, 3>{{1, 2, 3}}));
    }

    // Backup write failure aborts before touching live or memory.
    {
        const auto path = temp_path("camera_cpp_gate_store_backup_fail_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path, "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        write_file(std::filesystem::path{path.string() + ".bak"}, "sentinel backup");
        const std::string old_live = read_file(path);
        const std::string old_backup = read_file(std::filesystem::path{path.string() + ".bak"});

        const auto backup = std::filesystem::path{path.string() + ".bak"};
        GateStore store([&](const std::filesystem::path& p, std::string_view text, std::string* error) {
            if (p == backup) {
                if (error) *error = "injected backup failure";
                return false;
            }
            return atomic_write_text(p, text, error);
        });
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Ok);
        const auto result = store.commit_record(GateId::One, record({99, 98, 97}));
        CAMERA_TEST_CHECK(!result.ok);
        CAMERA_TEST_CHECK(!result.backup_created);
        CAMERA_TEST_CHECK(result.error.find("injected backup failure") != std::string::npos);
        CAMERA_TEST_CHECK(read_file(path) == old_live);
        CAMERA_TEST_CHECK(read_file(backup) == old_backup);
        CAMERA_TEST_CHECK(store.gate(GateId::One)->rgb == (std::array<int, 3>{{1, 2, 3}}));
    }

    // UNDO restores only the target raw slot, including unknown fields, without rotating backup.
    {
        const auto live_path = temp_path("camera_cpp_gate_store_undo_live_test.json");
        const auto backup_path = std::filesystem::path{live_path.string() + ".bak"};
        remove_file(live_path);
        remove_file(backup_path);
        write_file(backup_path,
            "{\"version\": 1, \"root_keep\": 7, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3], \"enabled\": true, \"backup_keep\": 2}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"enabled\": true}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"enabled\": false}}}");
        write_file(live_path,
            "{\"version\": 1, \"root_keep\": 7, \"gates\": {"
            "\"1\": {\"rgb\": [11, 12, 13], \"enabled\": true, \"live_only\": 1}, "
            "\"2\": {\"rgb\": [4, 5, 6], \"enabled\": true}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"enabled\": false}}}");
        const std::string old_backup = read_file(backup_path);

        GateStore live;
        CAMERA_TEST_CHECK(live.load_checked(live_path.string()).status == GateLoadStatus::Ok);
        GateStore backup;
        CAMERA_TEST_CHECK(backup.load_checked(backup_path.string()).status == GateLoadStatus::Ok);
        CAMERA_TEST_CHECK(live.differing_slots(backup) == std::vector<int>{1});

        const auto raw = backup.raw_slot(GateId::One);
        CAMERA_TEST_CHECK(raw.has_value());
        const auto result = live.restore_slot_from_raw(GateId::One, raw);
        CAMERA_TEST_CHECK(result.ok);
        CAMERA_TEST_CHECK(!result.backup_created);
        CAMERA_TEST_CHECK(read_file(backup_path) == old_backup);
        const auto after = read_json(live_path);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("rgb").at(0) == 1);
        CAMERA_TEST_CHECK(after.at("gates").at("1").at("backup_keep") == 2);
        CAMERA_TEST_CHECK(!after.at("gates").at("1").contains("live_only"));
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("rgb").at(0) == 4);
        CAMERA_TEST_CHECK(after.at("gates").at("3").at("enabled") == false);
    }

    // The spec bool overload delegates and returns true on success.
    {
        const auto live_path = temp_path("camera_cpp_gate_store_undo_bool_test.json");
        const auto backup_path = std::filesystem::path{live_path.string() + ".bak"};
        remove_file(live_path);
        remove_file(backup_path);
        write_file(backup_path, "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}}}");
        write_file(live_path, "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [9, 9, 9]}}}");
        GateStore live;
        CAMERA_TEST_CHECK(live.load_checked(live_path.string()).status == GateLoadStatus::Ok);
        GateStore backup;
        CAMERA_TEST_CHECK(backup.load_checked(backup_path.string()).status == GateLoadStatus::Ok);
        const auto raw = backup.raw_slot(GateId::One);
        CAMERA_TEST_CHECK(raw.has_value());
        CAMERA_TEST_CHECK(live.restore_slot_from_raw(GateId::One, *raw));
        CAMERA_TEST_CHECK(live.gate(GateId::One)->rgb == (std::array<int, 3>{{1, 2, 3}}));
    }

    // UNDO can remove a slot absent from the backup.
    {
        const auto live_path = temp_path("camera_cpp_gate_store_undo_absent_test.json");
        const auto backup_path = std::filesystem::path{live_path.string() + ".bak"};
        remove_file(live_path);
        remove_file(backup_path);
        write_file(backup_path, "{\"version\": 1, \"gates\": {\"2\": {\"rgb\": [4, 5, 6]}}}");
        write_file(live_path,
            "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}, \"2\": {\"rgb\": [4, 5, 6]}}}");
        GateStore live;
        CAMERA_TEST_CHECK(live.load_checked(live_path.string()).status == GateLoadStatus::Ok);
        GateStore backup;
        CAMERA_TEST_CHECK(backup.load_checked(backup_path.string()).status == GateLoadStatus::Ok);
        CAMERA_TEST_CHECK(live.differing_slots(backup) == std::vector<int>{1});
        const auto result = live.restore_slot_from_raw(GateId::One, std::nullopt);
        CAMERA_TEST_CHECK(result.ok);
        const auto after = read_json(live_path);
        CAMERA_TEST_CHECK(!after.at("gates").contains("1"));
        CAMERA_TEST_CHECK(after.at("gates").at("2").at("rgb").at(0) == 4);
    }

    // Batch validation rejects the whole update; duplicate ids are rejected.
    {
        const auto path = temp_path("camera_cpp_gate_store_batch_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"gates\": {\"1\": {\"rgb\": [1, 2, 3]}, \"2\": {\"rgb\": [4, 5, 6]}}}");
        const std::string old_bytes = read_file(path);
        GateStore store;
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Ok);

        GateRecord bad = record({1, 2, 3});
        bad.rgb[0] = 300;
        const std::array<GateRecordUpdate, 2> invalid{{
            {GateId::One, record({10, 20, 30})},
            {GateId::Two, bad},
        }};
        const auto rejected = store.commit_records(invalid);
        CAMERA_TEST_CHECK(!rejected.ok);
        CAMERA_TEST_CHECK(read_file(path) == old_bytes);
        CAMERA_TEST_CHECK(store.gate(GateId::One)->rgb == (std::array<int, 3>{{1, 2, 3}}));

        const std::array<GateRecordUpdate, 2> duplicate{{
            {GateId::One, record({10, 20, 30})},
            {GateId::One, record({40, 50, 60})},
        }};
        CAMERA_TEST_CHECK(!store.commit_records(duplicate).ok);
        CAMERA_TEST_CHECK(read_file(path) == old_bytes);
    }

    // G3 raw fields are untouched by a G1 commit.
    {
        const auto path = temp_path("camera_cpp_gate_store_g3_test.json");
        remove_file(path);
        remove_file(path.string() + ".bak");
        write_file(path,
            "{\"version\": 1, \"gates\": {"
            "\"1\": {\"rgb\": [1, 2, 3]}, "
            "\"2\": {\"rgb\": [4, 5, 6]}, "
            "\"3\": {\"rgb\": [7, 8, 9], \"unknown_g3\": {\"keep\": true}}}}");
        GateStore store;
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Ok);
        const auto g3_before = *store.raw_slot(GateId::Three);
        CAMERA_TEST_CHECK(store.commit_record(GateId::One, record({10, 20, 30})).ok);
        CAMERA_TEST_CHECK(store.raw_slot(GateId::Three) == g3_before);
        CAMERA_TEST_CHECK(read_json(path).at("gates").at("3") == g3_before);
    }

    // A read-only store rejects mutations without touching the file.
    {
        const auto path = temp_path("camera_cpp_gate_store_readonly_test.json");
        remove_file(path);
        write_file(path, "{\"version\": 1, \"gates\": \"bad\"}");
        const std::string old_bytes = read_file(path);
        GateStore store;
        CAMERA_TEST_CHECK(store.load_checked(path.string()).status == GateLoadStatus::Invalid);
        CAMERA_TEST_CHECK(!store.writable());
        store.upsert(GateId::One, GateColor{10, 20, 30}, "ours");
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!store.save_atomic());
        CAMERA_TEST_CHECK(read_file(path) == old_bytes);
    }

    return 0;
}
