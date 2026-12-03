#include "../test_checks.hpp"
#include "color_listener.hpp"
#include "common/gate_store.hpp"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

using camera_cpp::ColorListener;
using camera_cpp::GateStore;

const std::filesystem::path kPath =
    std::filesystem::temp_directory_path() / "m3_color_listener_test.json";

void reset_file() {
    std::error_code error;
    std::filesystem::remove(kPath, error);
    std::filesystem::remove(std::filesystem::path{kPath.string() + ".bak"}, error);
}

GateStore make_store() {
    GateStore store;
    const auto report = store.load_checked(kPath);
    CAMERA_TEST_CHECK(report.status == camera_cpp::GateLoadStatus::Missing);
    return store;
}

} // namespace

int main() {
    reset_file();

    {
        auto store = make_store();
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[10,20,30],"lab":[40,80,-15,15,-20,20],"role":"ours"},{"id":2,"rgb":[40,50,60]}]})",
            store, &error);
        CAMERA_TEST_CHECK(ok);
        CAMERA_TEST_CHECK(error.empty());
        const auto gate1 = store.gate(GateId::One);
        const auto gate2 = store.gate(GateId::Two);
        CAMERA_TEST_CHECK(gate1.has_value());
        CAMERA_TEST_CHECK(gate1->enabled);
        CAMERA_TEST_CHECK((gate1->rgb == std::array<int, 3>{10, 20, 30}));
        CAMERA_TEST_CHECK(gate1->role == "ours");
        CAMERA_TEST_CHECK(gate1->lab.has_value());
        CAMERA_TEST_CHECK(gate2.has_value());
        CAMERA_TEST_CHECK(gate2->enabled);
        CAMERA_TEST_CHECK(std::filesystem::exists(kPath));
    }

    reset_file();
    {
        auto store = make_store();
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[10,20,30]},{"id":2,"rgb":"bad"}]})",
            store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!error.empty());
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!store.gate(GateId::Two).has_value());
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));
    }

    reset_file();
    {
        GateStore store([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected persistence failure";
            return false;
        });
        const auto report = store.load_checked(kPath);
        CAMERA_TEST_CHECK(report.status == camera_cpp::GateLoadStatus::Missing);
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[10,20,30]}]})", store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!error.empty());
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));
    }

    reset_file();
    {
        GateStore store([](const std::filesystem::path&, std::string_view, std::string* error) {
            if (error) *error = "injected persistence failure";
            return false;
        });
        const auto report = store.load_checked(kPath);
        CAMERA_TEST_CHECK(report.status == camera_cpp::GateLoadStatus::Missing);
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[10,20,30]},{"id":2,"rgb":[40,50,60]}]})",
            store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!store.gate(GateId::Two).has_value());
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));
    }

    reset_file();
    {
        auto store = make_store();
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(R"({"rgb":[1,2,3]})", store, &error);
        CAMERA_TEST_CHECK(ok);
        const auto gate1 = store.gate(GateId::One);
        CAMERA_TEST_CHECK(gate1.has_value());
        CAMERA_TEST_CHECK((gate1->rgb == std::array<int, 3>{1, 2, 3}));
        CAMERA_TEST_CHECK(!store.gate(GateId::Two).has_value());
    }

    reset_file();
    {
        auto store = make_store();
        ColorListener listener;
        std::string error;
        const bool ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[10,20,30]},{"id":1,"rgb":[40,50,60]}]})",
            store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));
    }

    reset_file();
    {
        auto store = make_store();
        ColorListener listener;
        std::string error;
        bool ok = listener.update_from_json(
            R"({"gates":[{"id":4294967297,"rgb":[10,20,30]}]})", store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!error.empty());
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));

        ok = listener.update_from_json(
            R"({"gates":[{"id":1,"rgb":[4294967297,20,30]}]})", store, &error);
        CAMERA_TEST_CHECK(!ok);
        CAMERA_TEST_CHECK(!error.empty());
        CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
        CAMERA_TEST_CHECK(!std::filesystem::exists(kPath));
    }

    reset_file();
    return 0;
}
