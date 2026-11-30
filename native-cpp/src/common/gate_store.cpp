#include "gate_store.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <utility>

#include "atomic_file.hpp"
#include "json_config.hpp"

namespace camera_cpp {
namespace {

constexpr int kVersion = 1;

bool valid_gate_id(GateId id) {
    const int value = static_cast<int>(id);
    return value >= 1 && value <= 3;
}

std::string gate_key(GateId id) {
    return std::to_string(static_cast<int>(id));
}

bool valid_lab(const nlohmann::json& value, GateLab* out) {
    if (!value.is_array() || value.size() != 6) {
        return false;
    }
    for (std::size_t index = 0; index < out->size(); ++index) {
        const auto& component = value[index];
        if (!component.is_number()) {
            return false;
        }
        const double number = component.get<double>();
        if (!std::isfinite(number)) {
            return false;
        }
        const double low = index < 2 ? 0.0 : -128.0;
        const double high = index < 2 ? 100.0 : 127.0;
        if (number < low || number > high) {
            return false;
        }
        (*out)[index] = static_cast<int>(number);
    }
    return true;
}

bool valid_rgb(const nlohmann::json& value, std::array<int, 3>* out) {
    if (!value.is_array() || value.size() != 3) {
        return false;
    }
    for (std::size_t index = 0; index < out->size(); ++index) {
        const auto& component = value[index];
        // No coercion: floats, strings, bools and out-of-range values are
        // malformed and the whole record is rejected instead of going white.
        if (!component.is_number_integer() && !component.is_number_unsigned()) {
            return false;
        }
        const long long number = component.get<long long>();
        if (number < 0 || number > 255) {
            return false;
        }
        (*out)[index] = static_cast<int>(number);
    }
    return true;
}

std::string iso_local_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &time);
#else
    localtime_r(&time, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S");
    return out.str();
}

void normalize_valid_slot(nlohmann::json& record) {
    const auto role = record.find("role");
    if (role == record.end() || !role->is_string()) {
        record.erase("role");
    } else {
        const std::string value = role->get<std::string>();
        if (value != "ours" && value != "opponent") {
            record.erase("role"); // unset is an absent key
        }
    }

    const auto lab = record.find("lab");
    if (lab != record.end()) {
        GateLab parsed{};
        if (!valid_lab(*lab, &parsed)) {
            record["lab"] = nullptr;
        }
    }
}

std::string invalid_report_error(const std::string& warning) {
    return warning.empty() ? "saved_gates.json is not a readable version 1 config" : warning;
}

} // namespace

GateStore::GateStore(AtomicWriter writer) : writer_(std::move(writer)) {}

GateLoadReport GateStore::load_checked(const std::filesystem::path& path) {
    GateLoadReport report;
    path_ = path;
    writable_ = false;
    root_ = nlohmann::json::object({{"version", kVersion}, {"gates", nlohmann::json::object()}});

    std::error_code exists_error;
    const bool exists = std::filesystem::exists(path_, exists_error);
    if (exists_error) {
        report.status = GateLoadStatus::Invalid;
        report.error = "cannot stat saved_gates.json: " + exists_error.message();
        return report;
    }
    if (!exists) {
        report.status = GateLoadStatus::Missing;
        writable_ = true;
        return report;
    }

    std::string warning;
    const auto loaded = read_json_file(path_, &warning);
    if (!loaded || !loaded->is_object()) {
        report.status = GateLoadStatus::Invalid;
        report.error = invalid_report_error(warning);
        return report;
    }

    // Strict check: "1" as text, 1.0 and a missing version are all rejected.
    const auto version = loaded->find("version");
    if (version == loaded->end() ||
        (!version->is_number_integer() && !version->is_number_unsigned()) ||
        version->get<long long>() != kVersion) {
        report.status = GateLoadStatus::Invalid;
        report.error = "saved_gates.json must have integer version 1";
        return report;
    }

    const auto gates = loaded->find("gates");
    if (gates == loaded->end() || !gates->is_object()) {
        report.status = GateLoadStatus::Invalid;
        report.error = "saved_gates.json gates must be an object";
        return report;
    }

    root_ = *loaded; // keep unknown root-level and gates keys verbatim
    root_["version"] = kVersion;

    auto& loaded_gates = root_["gates"];
    for (std::size_t index = 0; index < report.invalid_slots.size(); ++index) {
        const std::string key = std::to_string(index + 1);
        const auto slot = loaded_gates.find(key);
        if (slot == loaded_gates.end()) {
            continue;
        }
        if (!parse_record(*slot)) {
            report.invalid_slots[index] = true; // keep the raw malformed slot
            continue;
        }
        normalize_valid_slot(*slot);
    }

    report.status = GateLoadStatus::Ok;
    writable_ = true;
    return report;
}

// Загружает ворота из JSON; неизвестные ключи сохраняются.
// Missing writable, Invalid read-only: corrupt files are never overwritten.
bool GateStore::load(const std::string& path) {
    return load_checked(path).status == GateLoadStatus::Ok;
}

std::optional<GateRecord> GateStore::parse_record(const nlohmann::json& gate) {
    if (!gate.is_object()) {
        return std::nullopt;
    }

    GateRecord record;
    const auto rgb = gate.find("rgb");
    if (rgb == gate.end() || !valid_rgb(*rgb, &record.rgb)) {
        return std::nullopt;
    }

    const auto enabled = gate.find("enabled");
    if (enabled != gate.end() && enabled->is_boolean()) {
        record.enabled = enabled->get<bool>();
    } // native plan: absent/invalid -> false

    const auto role = gate.find("role");
    if (role != gate.end() && role->is_string()) {
        const std::string value = role->get<std::string>();
        if (value == "ours" || value == "opponent") {
            record.role = value;
        }
    }

    const auto ts = gate.find("ts");
    if (ts != gate.end() && ts->is_string()) {
        record.ts = ts->get<std::string>();
    }

    GateLab lab{};
    const auto lab_it = gate.find("lab");
    if (lab_it != gate.end() && valid_lab(*lab_it, &lab)) {
        record.lab = lab;
    }

    return record;
}

nlohmann::json GateStore::payload_from_root(const nlohmann::json& root) {
    nlohmann::json payload = nlohmann::json::object();
    if (root.is_object()) {
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (it.key() != "version" && it.key() != "gates") {
                payload[it.key()] = it.value();
            }
        }
        const auto gates = root.find("gates");
        if (gates != root.end() && gates->is_object()) {
            payload["gates"] = *gates; // all gates keys, including unknown/raw slots
        } else {
            payload["gates"] = nlohmann::json::object();
        }
    } else {
        payload["gates"] = nlohmann::json::object();
    }
    payload["version"] = kVersion;
    return payload;
}

bool GateStore::write_text(const std::filesystem::path& path, std::string_view text,
                           std::string* error) const {
    if (writer_) {
        return writer_(path, text, error);
    }
    return atomic_write_text(path, text, error);
}

// Compatibility write: no backup, no transaction. New code uses commit_records.
bool GateStore::save_atomic() const {
    if (!writable_) {
        return false;
    }
    std::string error;
    return write_text(path_, payload_from_root(root_).dump(2), &error);
}

bool GateStore::valid_record(const GateRecord& record, std::string* error) {
    for (int component : record.rgb) {
        if (component < 0 || component > 255) {
            if (error) *error = "rgb component outside 0..255";
            return false;
        }
    }
    if (record.lab) {
        for (std::size_t index = 0; index < record.lab->size(); ++index) {
            const int value = (*record.lab)[index];
            const int low = index < 2 ? 0 : -128;
            const int high = index < 2 ? 100 : 127;
            if (value < low || value > high) {
                if (error) *error = "lab component outside allowed range";
                return false;
            }
        }
    }
    if (record.role != "unset" && record.role != "ours" && record.role != "opponent") {
        if (error) *error = "role must be unset, ours or opponent";
        return false;
    }
    return true;
}

void GateStore::apply_update(nlohmann::json& candidate, const GateRecordUpdate& update) {
    auto& gates = candidate["gates"];
    if (!gates.is_object()) {
        gates = nlohmann::json::object();
    }
    auto& gate = gates[gate_key(update.id)];
    if (!gate.is_object()) {
        gate = nlohmann::json::object();
    }

    gate["rgb"] = nlohmann::json::array({
        update.record.rgb[0],
        update.record.rgb[1],
        update.record.rgb[2],
    });
    gate["enabled"] = update.record.enabled;
    gate["ts"] = update.record.ts.empty() ? iso_local_timestamp() : update.record.ts;
    if (update.record.lab) {
        gate["lab"] = nlohmann::json::array({
            (*update.record.lab)[0],
            (*update.record.lab)[1],
            (*update.record.lab)[2],
            (*update.record.lab)[3],
            (*update.record.lab)[4],
            (*update.record.lab)[5],
        });
    } else {
        gate["lab"] = nullptr;
    }

    if (update.record.role == "ours" || update.record.role == "opponent") {
        gate["role"] = update.record.role;
    } else {
        gate.erase("role");
    }
}

GateCommitResult GateStore::commit_records(std::span<const GateRecordUpdate> updates,
                                           GateCommitOptions options) {
    GateCommitResult result;
    if (!writable_) {
        result.error = "saved_gates.json unreadable; writes disabled";
        return result;
    }

    std::array<bool, 4> seen{};
    for (const auto& update : updates) {
        const int id = static_cast<int>(update.id);
        if (!valid_gate_id(update.id)) {
            result.error = "invalid gate id";
            return result;
        }
        if (seen[static_cast<std::size_t>(id)]) {
            result.error = "duplicate gate id in batch";
            return result;
        }
        seen[static_cast<std::size_t>(id)] = true;

        std::string record_error;
        if (!valid_record(update.record, &record_error)) {
            result.error = "G" + std::to_string(id) + ": " + record_error;
            return result;
        }
    }

    if (updates.empty()) {
        result.ok = true;
        return result;
    }

    nlohmann::json candidate = root_;
    if (!candidate.is_object()) {
        candidate = nlohmann::json::object();
    }
    if (!candidate.contains("gates") || !candidate["gates"].is_object()) {
        candidate["gates"] = nlohmann::json::object();
    }
    for (const auto& update : updates) {
        apply_update(candidate, update);
    }
    return commit_candidate(std::move(candidate), options);
}

GateCommitResult GateStore::commit_record(GateId id, const GateRecord& record,
                                          GateCommitOptions options) {
    const std::array<GateRecordUpdate, 1> updates{{GateRecordUpdate{id, record}}};
    return commit_records(updates, options);
}

bool GateStore::read_exact_file(const std::filesystem::path& path, std::string* text,
                                std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file.good()) {
        if (error) *error = "cannot read " + path.string();
        return false;
    }
    std::ostringstream out;
    out << file.rdbuf();
    if (file.bad()) {
        if (error) *error = "cannot read " + path.string();
        return false;
    }
    *text = out.str();
    return true;
}

GateCommitResult GateStore::commit_candidate(nlohmann::json candidate,
                                             GateCommitOptions options) {
    GateCommitResult result;
    std::error_code exists_error;
    const bool live_exists = std::filesystem::exists(path_, exists_error);
    if (exists_error) {
        result.error = "cannot stat saved_gates.json: " + exists_error.message();
        return result;
    }

    const auto backup = backup_path();
    bool backup_existed = false;
    std::string old_backup;

    if (options.rotate_backup && live_exists) {
        std::string old_live;
        if (!read_exact_file(path_, &old_live, &result.error)) {
            return result;
        }

        std::error_code backup_error;
        const bool backup_present = std::filesystem::exists(backup, backup_error);
        if (backup_error) {
            result.error = "cannot stat backup: " + backup_error.message();
            return result;
        }
        if (backup_present) {
            if (!read_exact_file(backup, &old_backup, &result.error)) {
                return result;
            }
            backup_existed = true;
        }

        if (!write_text(backup, old_live, &result.error)) {
            return result;
        }
        result.backup_created = true;
    }

    if (!write_text(path_, candidate.dump(2), &result.error)) {
        if (result.backup_created) {
            std::string rollback_error;
            bool rollback_ok = false;
            if (backup_existed) {
                rollback_ok = write_text(backup, old_backup, &rollback_error);
            } else {
                std::error_code remove_error;
                std::filesystem::remove(backup, remove_error);
                rollback_ok = !remove_error;
                if (remove_error) {
                    rollback_error = "cannot remove backup: " + remove_error.message();
                }
            }
            if (!rollback_ok) {
                result.error += "; backup rollback failed: " + rollback_error;
            }
            result.backup_created = false;
        }
        return result;
    }

    root_ = std::move(candidate);
    result.ok = true;
    return result;
}

std::vector<int> GateStore::differing_slots(const GateStore& other) const {
    std::vector<int> slots;
    for (int index = 1; index <= 3; ++index) {
        const auto id = static_cast<GateId>(index);
        const auto left = gate(id);
        const auto right = other.gate(id);
        if (left.has_value() != right.has_value()) {
            slots.push_back(index);
            continue;
        }
        if (!left) {
            continue;
        }
        if (left->enabled == right->enabled &&
            left->rgb == right->rgb &&
            left->lab == right->lab &&
            left->role == right->role &&
            left->ts == right->ts) {
            continue;
        }
        slots.push_back(index);
    }
    return slots;
}

std::optional<nlohmann::json> GateStore::raw_slot(GateId id) const {
    if (!valid_gate_id(id)) {
        return std::nullopt;
    }
    const auto gates = root_.find("gates");
    if (gates == root_.end() || !gates->is_object()) {
        return std::nullopt;
    }
    const auto slot = gates->find(gate_key(id));
    if (slot == gates->end()) {
        return std::nullopt;
    }
    return *slot;
}

GateCommitResult GateStore::restore_slot_from_raw(
    GateId id, const std::optional<nlohmann::json>& raw_slot) {
    GateCommitResult result;
    if (!writable_) {
        result.error = "saved_gates.json unreadable; writes disabled";
        return result;
    }
    if (!valid_gate_id(id)) {
        result.error = "invalid gate id";
        return result;
    }
    if (raw_slot && !raw_slot->is_object()) {
        result.error = "raw gate slot must be an object";
        return result;
    }

    nlohmann::json candidate = root_;
    if (!candidate.contains("gates") || !candidate["gates"].is_object()) {
        candidate["gates"] = nlohmann::json::object();
    }
    if (raw_slot) {
        candidate["gates"][gate_key(id)] = *raw_slot;
    } else {
        candidate["gates"].erase(gate_key(id));
    }
    return commit_candidate(std::move(candidate), GateCommitOptions{false});
}

bool GateStore::restore_slot_from_raw(GateId id, const nlohmann::json& raw_slot) {
    return restore_slot_from_raw(id, std::optional<nlohmann::json>{raw_slot}).ok;
}

std::filesystem::path GateStore::backup_path() const {
    return std::filesystem::path{path_.string() + ".bak"};
}

void GateStore::upsert(GateId id, GateColor color, const std::string& role,
                       const std::optional<GateLab>& lab) {
    if (!writable_ || !valid_gate_id(id)) {
        return;
    }
    if (!root_.is_object()) {
        root_ = nlohmann::json::object();
    }
    auto& gates = root_["gates"];
    if (!gates.is_object()) {
        gates = nlohmann::json::object();
    }
    auto& gate = gates[gate_key(id)];
    if (!gate.is_object()) {
        gate = nlohmann::json::object();
    }

    gate["rgb"] = nlohmann::json::array({
        std::clamp(color.r, 0, 255),
        std::clamp(color.g, 0, 255),
        std::clamp(color.b, 0, 255),
    });
    gate["enabled"] = true;
    gate["ts"] = iso_local_timestamp();
    if (lab) {
        gate["lab"] = nlohmann::json::array({
            (*lab)[0], (*lab)[1], (*lab)[2], (*lab)[3], (*lab)[4], (*lab)[5],
        });
    } else {
        GateLab parsed{};
        if (!gate.contains("lab") || !valid_lab(gate.at("lab"), &parsed)) {
            gate["lab"] = nullptr;
        }
    }

    if (role == "ours" || role == "opponent") {
        gate["role"] = role;
    } else {
        gate.erase("role");
    }
}

std::array<std::string, 3> GateStore::roles() const {
    std::array<std::string, 3> out{};
    for (std::size_t index = 0; index < out.size(); ++index) {
        const auto value = gate(static_cast<GateId>(static_cast<int>(index) + 1));
        out[index] = value ? value->role : "unset";
    }
    return out;
}

bool GateStore::enabled(GateId id) const {
    const auto value = gate(id);
    return value && value->enabled;
}

std::optional<GateRecord> GateStore::gate(GateId id) const {
    if (!valid_gate_id(id)) {
        return std::nullopt;
    }
    const auto gates = root_.find("gates");
    if (gates == root_.end() || !gates->is_object()) {
        return std::nullopt;
    }
    const auto slot = gates->find(gate_key(id));
    if (slot == gates->end()) {
        return std::nullopt;
    }
    return parse_record(*slot);
}

} // namespace camera_cpp
