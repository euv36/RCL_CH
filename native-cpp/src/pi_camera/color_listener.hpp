#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <stop_token>
#include <thread>

namespace camera_cpp {

class GateStore;
class CommandRunner;

class ColorListener {
public:
    explicit ColorListener(int publisher_port = 5557);
    ~ColorListener();

    ColorListener(const ColorListener&) = delete;
    ColorListener& operator=(const ColorListener&) = delete;

    // store_mutex, when non-null, guards every read/write of store. The service
    // passes the same mutex it uses while building TrackInput thresholds.
    // Подключает Pi SUB к PUB-сокету GUI-компьютера.
    bool start(GateStore& store, const std::string& publisher_host = "127.0.0.1",
               std::mutex* store_mutex = nullptr);
    void shutdown();
    bool update_from_json(const std::string& json_text, GateStore& store, std::string* error = nullptr) const;

private:
    void loop(std::stop_token stop, GateStore& store, std::mutex* store_mutex);

    int publisher_port_;
    std::jthread thread_;
    void* context_ = nullptr;
    void* socket_ = nullptr;
    std::mutex* store_mutex_ = nullptr;
};

class CamSettingsListener {
public:
    explicit CamSettingsListener(int publisher_port = 5559);
    ~CamSettingsListener();

    CamSettingsListener(const CamSettingsListener&) = delete;
    CamSettingsListener& operator=(const CamSettingsListener&) = delete;

    bool start(std::shared_ptr<CommandRunner> runner, const std::string& device = "/dev/video0",
               const std::string& publisher_host = "127.0.0.1");
    void shutdown();
    bool set_last_message(const std::string& json_text, std::string* controls_json = nullptr) const;
    std::string last_message() const;

private:
    void loop(std::stop_token stop, std::shared_ptr<CommandRunner> runner, std::string device);

    int publisher_port_;
    std::jthread thread_;
    void* context_ = nullptr;
    void* socket_ = nullptr;
    mutable std::mutex last_message_mutex_;
    mutable std::string last_message_;
};

} // namespace camera_cpp
