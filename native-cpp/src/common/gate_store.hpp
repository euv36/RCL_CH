#pragma once

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "contracts.hpp"

namespace camera_cpp {

struct GateColor {
    int r = 255;
    int g = 255;
    int b = 255;
};

// File order: [Lmin, Lmax, Amin, Amax, Bmin, Bmax].
using GateLab = std::array<int, 6>;

struct GateRecord {
    // Native plan: a missing or malformed "enabled" parses as false (the
    // legacy Python default was true). Gates are inactive until enabled.
    bool enabled = false;
    std::array<int, 3> rgb{{255, 255, 255}};
    // No LAB range is represented as null; malformed ranges are never
    // replaced with a fabricated default.
    std::optional<GateLab> lab;
    std::string role = "unset";
    std::string ts;
};

enum class GateLoadStatus {
    Ok,
    Missing,
    Invalid,
};

struct GateLoadReport {
    GateLoadStatus status = GateLoadStatus::Invalid;
    std::string error;
    std::array<bool, 3> invalid_slots{};
};

struct GateRecordUpdate {
    GateId id;
    GateRecord record;
};

struct GateCommitOptions {
    bool rotate_backup = true;
};

struct GateCommitResult {
    bool ok = false;
    bool backup_created = false;
    std::string error;
};

using AtomicWriter =
    std::function<bool(const std::filesystem::path&, std::string_view, std::string*)>;

class GateStore {
public:
    explicit GateStore(AtomicWriter writer = {});

    // Missing is writable and empty; Invalid leaves the store empty and
    // read-only so an existing corrupt file is never silently overwritten.
    GateLoadReport load_checked(const std::filesystem::path& path);
    bool load(const std::string& path);
    bool save_atomic() const;

    // Stages a full copy, writes the previous live bytes to <path>.bak, then
    // atomically replaces live; root_ changes only after both writes succeed.
    GateCommitResult commit_records(std::span<const GateRecordUpdate> updates,
                                    GateCommitOptions options = {});
    GateCommitResult commit_record(GateId id, const GateRecord& record,
                                   GateCommitOptions options = {});

    std::vector<int> differing_slots(const GateStore& other) const;
    std::optional<nlohmann::json> raw_slot(GateId id) const;
    bool restore_slot_from_raw(GateId id, const nlohmann::json& raw_slot);
    GateCommitResult restore_slot_from_raw(GateId id,
                                           const std::optional<nlohmann::json>& raw_slot);
    std::filesystem::path backup_path() const;
    bool writable() const { return writable_; }
    const std::filesystem::path& path() const { return path_; }

    // Compatibility API. New UI/Pi paths use commit_records/commit_record.
    // An empty lab preserves a valid saved range and writes null for a new or
    // malformed one; "unset" (and any unknown role) removes the role key.
    void upsert(GateId id, GateColor color, const std::string& role,
                const std::optional<GateLab>& lab = std::nullopt);
    std::array<std::string, 3> roles() const;
    bool enabled(GateId id) const;
    std::optional<GateRecord> gate(GateId id) const;

private:
    static std::optional<GateRecord> parse_record(const nlohmann::json& gate);
    static nlohmann::json payload_from_root(const nlohmann::json& root);
    static bool valid_record(const GateRecord& record, std::string* error);
    static void apply_update(nlohmann::json& candidate, const GateRecordUpdate& update);
    static bool read_exact_file(const std::filesystem::path& path, std::string* text,
                                std::string* error);
    bool write_text(const std::filesystem::path& path, std::string_view text,
                    std::string* error) const;
    GateCommitResult commit_candidate(nlohmann::json candidate,
                                      GateCommitOptions options);

    AtomicWriter writer_;
    bool writable_ = true;
    std::filesystem::path path_;
    nlohmann::json root_ = nlohmann::json::object({{"version", 1}, {"gates", nlohmann::json::object()}});
};

} // namespace camera_cpp
