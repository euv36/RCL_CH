#include "camera_engine.hpp"
#include "cam_settings.hpp"
#include "color_listener.hpp"
#include "performance_metrics.hpp"
#include "serial_link.hpp"
#include "status_builder.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#endif
#if defined(__linux__)
#include <sys/resource.h>
#include <unistd.h>
#endif

#include <opencv2/imgcodecs.hpp>
#include <zmq.h>

#include "common/atomic_file.hpp"
#include "common/gate_store.hpp"
#include "common/paths.hpp"
#include "vision/hsv_color.hpp"
#include "vision/tracking.hpp"

namespace {

using namespace camera_cpp;

constexpr int kDefaultVideoPort = 5555;
constexpr int kDefaultColorsPort = 5557;
constexpr int kDefaultCamSettingsPort = 5559;

struct GuardedGateStore {
    GateStore store;
    std::mutex mutex;
};

class ProcessCommandRunner : public CommandRunner {
public:
    CommandResult run(const std::string& command) override {
        const std::string full_command = command + " 2>&1";
#ifdef _WIN32
        FILE* pipe = _popen(full_command.c_str(), "r");
#else
        FILE* pipe = popen(full_command.c_str(), "r");
#endif
        if (!pipe) {
            return CommandResult{1, "", "popen failed"};
        }

        char buffer[512];
        std::string output;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            output += buffer;
        }

#ifdef _WIN32
        int raw_status = _pclose(pipe);
#else
        int raw_status = pclose(pipe);
#endif
        int exit_code = raw_status;
#ifndef _WIN32
        if (WIFEXITED(raw_status)) {
            exit_code = WEXITSTATUS(raw_status);
        }
#endif
        return CommandResult{exit_code, output, ""};
    }
};

// Test-only backend: produces synthetic frames and never opens a camera device.
class FakeCaptureBackend final : public CaptureBackend {
public:
    bool open(const CaptureConfig& config, std::string* error) override {
        config_ = config;
        if (error) error->clear();
        return config.width > 0 && config.height > 0;
    }

    bool read(cv::Mat& frame, std::string* error) override {
        if (config_.width <= 0 || config_.height <= 0) {
            if (error) *error = "fake backend not opened";
            return false;
        }
        frame = cv::Mat(config_.height, config_.width, CV_8UC3, cv::Scalar(40, 80, 120));
        if (error) error->clear();
        return true;
    }

    bool properties(CaptureProperties& properties, std::string* error) const override {
        properties.width = config_.width;
        properties.height = config_.height;
        properties.fps = config_.fps;
        properties.fourcc = config_.fourcc;
        if (error) error->clear();
        return true;
    }

    void close() override {
        config_ = {};
    }

private:
    CaptureConfig config_{};
};

// Test-only v4l2-ctl replacement: records commands and returns truthful
// readbacks from the values it was asked to set. No shell, no device access.
class FakeV4l2Runner final : public CommandRunner {
public:
    explicit FakeV4l2Runner(std::filesystem::path log_path) : log_path_(std::move(log_path)) {}

    CommandResult run(const std::string& command) override {
        {
            std::ofstream out(log_path_, std::ios::app);
            if (!out) {
                return CommandResult{1, "", "fake v4l2 log unavailable"};
            }
            out << command << '\n';
        }

        const auto set_pos = command.find("--set-ctrl=");
        if (set_pos != std::string::npos) {
            const std::string pair = command.substr(set_pos + std::string("--set-ctrl=").size());
            const auto equals = pair.find('=');
            if (equals != std::string::npos) {
                const std::string name = pair.substr(0, equals);
                try {
                    size_t used = 0;
                    const int value = std::stoi(pair.substr(equals + 1), &used);
                    if (used != pair.size() - equals - 1) {
                        return CommandResult{1, "", "invalid fake value"};
                    }
                    values_[name] = value;
                    return CommandResult{0, "", ""};
                } catch (...) {
                    return CommandResult{1, "", "invalid fake value"};
                }
            }
        }

        const auto get_pos = command.find("--get-ctrl=");
        if (get_pos != std::string::npos) {
            const std::string name = command.substr(get_pos + std::string("--get-ctrl=").size());
            const auto found = values_.find(name);
            if (found == values_.end()) {
                return CommandResult{1, "", "control never set"};
            }
            return CommandResult{0, name + ": " + std::to_string(found->second), ""};
        }
        return CommandResult{0, "", ""};
    }

private:
    std::filesystem::path log_path_;
    std::map<std::string, int> values_;
};

struct ProcessResourceSample {
    double cpu_seconds = -1.0;
    double rss_mb = -1.0;
};

ProcessResourceSample read_process_resources() {
    ProcessResourceSample sample;
#if defined(__linux__)
    struct rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        const auto timeval_seconds = [](const timeval& value) {
            return static_cast<double>(value.tv_sec) + static_cast<double>(value.tv_usec) / 1'000'000.0;
        };
        sample.cpu_seconds = timeval_seconds(usage.ru_utime) + timeval_seconds(usage.ru_stime);
    }
    std::ifstream statm("/proc/self/statm");
    long total_pages = 0;
    long resident_pages = 0;
    if (statm >> total_pages >> resident_pages) {
        (void)total_pages;
        const long page_size = sysconf(_SC_PAGESIZE);
        if (page_size > 0) {
            sample.rss_mb = static_cast<double>(resident_pages) * static_cast<double>(page_size) /
                            (1024.0 * 1024.0);
        }
    }
#endif
    return sample;
}

void print_usage() {
    std::cout << "Usage: camera_service [--laptop-ip <ip>] [--device <path>] [--port-video <port>] "
              << "[--port-colors <port>] [--cam-settings-port <port>] [--bind-host <host>] "
              << "[--self-mask-cx <0-1>] [--self-mask-cy <0-1>] [--self-mask-r <0-1>] "
              << "[--self-mask-r2 <0-1>] [--self-mask-enabled] [--serial <path>] [--no-serial] [--once] "
              << "[--no-perf-line]\n";
    std::cout << "  --laptop-ip         Windows PC address hosting command PUB sockets (default 127.0.0.1).\n";
    std::cout << "  --serial <path>     Arduino UART path (default /dev/serial0); silently skipped if absent.\n";
    std::cout << "  --no-serial         Disable the robot serial link even if the port exists.\n";
    std::cout << "  --no-perf-line      Disable the periodic PI performance line (JSON telemetry stays).\n";
    std::cout << "  --port-video        Video/status publish port (default 5555).\n";
    std::cout << "  --port-colors       Gate color listener port (default 5557).\n";
    std::cout << "  --cam-settings-port CAM SET listener port (default 5559).\n";
    std::cout << "  --bind-host         Bind address for Pi video publisher (default *).\n";
    std::cout << "  --fake-camera       Test only: use a synthetic capture backend.\n";
    std::cout << "  --fake-v4l2-log <p> Test only: fake v4l2-ctl commands and append them to <p>.\n";
    std::cout << "  --gates-file <p>    Test only: saved-gate JSON path.\n";
    std::cout << "  --test-ready-file <p>, --test-state-file <p> Test only: startup/state probes.\n";
    std::cout << "  --max-frames <n>, --frame-delay-ms <ms> Test only: bounded run.\n";
}

bool read_float(const std::string& text, float& value) {
    try {
        size_t used = 0;
        const float parsed = std::stof(text, &used);
        if (used != text.size() || !std::isfinite(parsed)) {
            return false;
        }
        value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool read_int_in_range(const std::string& text, int low, int high, int& value) {
    try {
        size_t used = 0;
        const int parsed = std::stoi(text, &used);
        if (used != text.size() || parsed < low || parsed > high) {
            return false;
        }
        value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

// Кодирует кадр в JPEG и отправляет двухчастный ZMQ-пакет: JPEG + JSON статуса.
// Первая часть помечается SNDMORE, вторая содержит status.dump().
bool publish_status_video(void* socket, const cv::Mat& frame, const nlohmann::json& status) {
    std::vector<unsigned char> jpeg;
    if (!cv::imencode(".jpg", frame, jpeg, {cv::IMWRITE_JPEG_QUALITY, 90})) {
        return false;
    }

    const std::string status_text = status.dump();
    zmq_msg_t first;
    if (zmq_msg_init_size(&first, jpeg.size()) != 0) {
        return false;
    }
    std::copy(jpeg.begin(), jpeg.end(), static_cast<unsigned char*>(zmq_msg_data(&first)));
    if (zmq_msg_send(&first, socket, ZMQ_SNDMORE) == -1) {
        zmq_msg_close(&first);
        return false;
    }
    zmq_msg_close(&first);

    return zmq_send(socket, status_text.data(), status_text.size(), 0) != -1;
}

// GateStore stores legacy CIELAB (L 0..100, a/b -128..127); TrackingEngine
// thresholds are raw OpenCV 8-bit Lab (L 0..255, a/b 0..255 with 128 neutral).
// Переводит legacy L в диапазон 0..255 8-битного OpenCV Lab.
int lab_l_to_u8(int value) {
    return std::clamp(static_cast<int>(std::lround(value * 255.0 / 100.0)), 0, 255);
}

// Переводит legacy a/b в диапазон 0..255 со сдвигом на 128 (нейтральный канал).
int lab_ab_to_u8(int value) {
    return std::clamp(static_cast<int>(std::lround(value + 128.0)), 0, 255);
}

GateThreshold threshold_from_legacy_lab(const GateLab& lab) {
    GateThreshold threshold;
    threshold.l_min = lab_l_to_u8(lab[0]);
    threshold.l_max = lab_l_to_u8(lab[1]);
    threshold.a_min = lab_ab_to_u8(lab[2]);
    threshold.a_max = lab_ab_to_u8(lab[3]);
    threshold.b_min = lab_ab_to_u8(lab[4]);
    threshold.b_max = lab_ab_to_u8(lab[5]);
    if (threshold.l_min > threshold.l_max) std::swap(threshold.l_min, threshold.l_max);
    if (threshold.a_min > threshold.a_max) std::swap(threshold.a_min, threshold.a_max);
    if (threshold.b_min > threshold.b_max) std::swap(threshold.b_min, threshold.b_max);
    threshold.configured = true;
    return threshold;
}

// An enabled gate without a saved Lab range must still be detectable. Derive a
// tolerant window from its stored RGB instead of leaving it unconfigured.
GateThreshold threshold_from_rgb(const std::array<int, 3>& color) {
    const RgbLab lab = rgb_to_lab_u8(static_cast<uint8_t>(std::clamp(color[0], 0, 255)),
                                     static_cast<uint8_t>(std::clamp(color[1], 0, 255)),
                                     static_cast<uint8_t>(std::clamp(color[2], 0, 255)));
    GateLab legacy{};
    legacy[0] = std::clamp(static_cast<int>(std::lround(lab.L)) - 10, 0, 100);
    legacy[1] = std::clamp(static_cast<int>(std::lround(lab.L)) + 10, 0, 100);
    legacy[2] = std::clamp(static_cast<int>(std::lround(lab.A)) - 15, -128, 127);
    legacy[3] = std::clamp(static_cast<int>(std::lround(lab.A)) + 15, -128, 127);
    legacy[4] = std::clamp(static_cast<int>(std::lround(lab.B)) - 15, -128, 127);
    legacy[5] = std::clamp(static_cast<int>(std::lround(lab.B)) + 15, -128, 127);
    return threshold_from_legacy_lab(legacy);
}

} // namespace

int main(int argc, char** argv) {
    using namespace camera_cpp;

    std::string device = "/dev/video0";
    std::string serial_port = "/dev/serial0";
    std::string laptop_ip = "127.0.0.1";
    std::string bind_host = "*";
    std::string gates_file;
    std::string fake_v4l2_log;
    std::string test_ready_file;
    std::string test_state_file;
    int port_video = kDefaultVideoPort;
    int port_colors = kDefaultColorsPort;
    int port_cam_settings = kDefaultCamSettingsPort;
    int max_frames = 0;
    int frame_delay_ms = 33;
    bool fake_camera = false;
    bool no_serial = false;
    bool once = false;
    bool no_perf_line = false;
    SelfMask self_mask{false, 0.5F, 0.5F, 0.22F, 0.0F};

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need_value = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << name << std::endl;
                std::exit(2);
            }
            return argv[++i];
        };

        if (arg == "--help" || arg == "-h") {
            print_usage();
            return 0;
        } else if (arg == "--device") {
            device = need_value("--device");
        } else if (arg == "--serial") {
            serial_port = need_value("--serial");
        } else if (arg == "--laptop-ip") {
            laptop_ip = need_value("--laptop-ip");
        } else if (arg == "--bind-host") {
            bind_host = need_value("--bind-host");
        } else if (arg == "--gates-file") {
            gates_file = need_value("--gates-file");
        } else if (arg == "--fake-v4l2-log") {
            fake_v4l2_log = need_value("--fake-v4l2-log");
        } else if (arg == "--test-ready-file") {
            test_ready_file = need_value("--test-ready-file");
        } else if (arg == "--test-state-file") {
            test_state_file = need_value("--test-state-file");
        } else if (arg == "--port-video") {
            if (!read_int_in_range(need_value("--port-video"), 1, 65535, port_video)) return 2;
        } else if (arg == "--port-colors") {
            if (!read_int_in_range(need_value("--port-colors"), 1, 65535, port_colors)) return 2;
        } else if (arg == "--cam-settings-port") {
            if (!read_int_in_range(need_value("--cam-settings-port"), 1, 65535, port_cam_settings)) return 2;
        } else if (arg == "--max-frames") {
            if (!read_int_in_range(need_value("--max-frames"), 0, 1000000, max_frames)) return 2;
        } else if (arg == "--frame-delay-ms") {
            if (!read_int_in_range(need_value("--frame-delay-ms"), 0, 60000, frame_delay_ms)) return 2;
        } else if (arg == "--fake-camera") {
            fake_camera = true;
        } else if (arg == "--no-serial") {
            no_serial = true;
        } else if (arg == "--no-perf-line") {
            no_perf_line = true;
        } else if (arg == "--once") {
            once = true;
        } else if (arg == "--self-mask-cx") {
            if (!read_float(need_value("--self-mask-cx"), self_mask.cx)) return 2;
            self_mask.enabled = true;
        } else if (arg == "--self-mask-cy") {
            if (!read_float(need_value("--self-mask-cy"), self_mask.cy)) return 2;
            self_mask.enabled = true;
        } else if (arg == "--self-mask-r") {
            if (!read_float(need_value("--self-mask-r"), self_mask.r)) return 2;
            self_mask.enabled = true;
        } else if (arg == "--self-mask-r2") {
            if (!read_float(need_value("--self-mask-r2"), self_mask.r2)) return 2;
            self_mask.enabled = true;
        } else if (arg == "--self-mask-enabled") {
            self_mask.enabled = true;
        } else {
            std::cerr << "unknown option: " << arg << std::endl;
            print_usage();
            return 2;
        }
    }

    if (self_mask.cx < 0.0F || self_mask.cx > 1.0F || self_mask.cy < 0.0F || self_mask.cy > 1.0F
        || self_mask.r <= 0.0F || self_mask.r > 1.0F || self_mask.r2 < 0.0F) {
        std::cerr << "self-mask fractions are out of range" << std::endl;
        return 2;
    }
    if (laptop_ip.empty() || bind_host.empty()) {
        std::cerr << "--laptop-ip and --bind-host must be non-empty" << std::endl;
        return 2;
    }
    if (port_video == port_colors || port_video == port_cam_settings || port_colors == port_cam_settings) {
        std::cerr << "video, color and CAM SET ports must be distinct" << std::endl;
        return 2;
    }
    if (once) {
        max_frames = 1;
    }
    std::cout << "settings publisher target: tcp://" << laptop_ip << ":"
              << port_colors << " and tcp://" << laptop_ip << ":" << port_cam_settings
              << std::endl;

    // Arduino может быть физически отключён: отсутствие порта не считается ошибкой.
    const bool serial_present = serial_port_available(serial_port);
    const bool serial_enabled = !no_serial && serial_present;
    if (no_serial) {
        std::cout << "serial link: disabled by --no-serial" << std::endl;
    } else if (!serial_present) {
        std::cerr << "warning: serial port " << serial_port
                  << " not found; robot bridge disabled" << std::endl;
    } else {
        std::cout << "serial link: " << serial_port << std::endl;
    }
    SerialLink robot_link(serial_port, serial_enabled);

    GuardedGateStore gates;
    const auto saved_path = gates_file.empty() ? contract_path("saved_gates.json") : std::filesystem::path(gates_file);
    if (!gates.store.load(saved_path.string())) {
        std::cerr << "warning: saved gates unavailable; starting with all gates disabled" << std::endl;
    }
    std::cout << "loaded " << saved_path.string() << std::endl;

    auto runner = fake_v4l2_log.empty()
        ? std::static_pointer_cast<CommandRunner>(std::make_shared<ProcessCommandRunner>())
        : std::static_pointer_cast<CommandRunner>(std::make_shared<FakeV4l2Runner>(fake_v4l2_log));
    ColorListener color_listener(port_colors);
    CamSettingsListener settings_listener(port_cam_settings);
    std::cout << "settings subscribers: connecting to " << laptop_ip << ":"
              << port_colors << " and " << laptop_ip << ":" << port_cam_settings << std::endl;
    if (!color_listener.start(gates.store, laptop_ip, &gates.mutex)) {
        std::cerr << "color listener failed to connect to tcp://" << laptop_ip << ":"
                  << port_colors << std::endl;
    }
    if (!settings_listener.start(runner, device, laptop_ip)) {
        std::cerr << "cam settings listener failed to connect to tcp://" << laptop_ip << ":"
                  << port_cam_settings << std::endl;
    }

    std::unique_ptr<CaptureBackend> backend;
    if (fake_camera) {
        backend = std::make_unique<FakeCaptureBackend>();
    }
    CameraEngine engine(backend ? std::move(backend) : make_open_cv_v4l2_backend());
    CaptureOpenReport open_report;
    if (!engine.open(CaptureConfig{1920, 1080, 30, "MJPG", device}, &open_report)) {
        engine.close();
        color_listener.shutdown();
        settings_listener.shutdown();
        std::cerr << "camera open failed: " << device;
        if (!open_report.error.empty()) std::cerr << " (" << open_report.error << ")";
        std::cerr << std::endl;
        return 3;
    }
    // Requested mode is not the negotiated mode; print readback warnings instead
    // of claiming that 1920x1080 MJPG @30 was actually obtained.
    if (!open_report.warning.empty()) {
        std::cerr << "capture warning: " << open_report.warning << std::endl;
    }
    std::cout << "camera requested: " << device << " 1920x1080 MJPG @30; publish tcp://"
              << bind_host << ":" << port_video << std::endl;

    void* context = zmq_ctx_new();
    void* publisher = context ? zmq_socket(context, ZMQ_PUB) : nullptr;
    int linger = 0;
    const std::string endpoint = "tcp://" + bind_host + ":" + std::to_string(port_video);
    int publish_ok = publisher && zmq_setsockopt(publisher, ZMQ_LINGER, &linger, sizeof(linger)) == 0
        && zmq_bind(publisher, endpoint.c_str()) == 0;
    if (context == nullptr || !publisher || !publish_ok) {
        std::cerr << "failed to bind video/status port " << port_video << std::endl;
        if (publisher) zmq_close(publisher);
        if (context) zmq_ctx_term(context);
        engine.close();
        color_listener.shutdown();
        settings_listener.shutdown();
        return 4;
    }

    if (!test_ready_file.empty()) {
        std::string error;
        if (!atomic_write_text(test_ready_file, "ready", &error)) {
            std::cerr << "failed to write test ready file: " << error << std::endl;
            zmq_close(publisher);
            zmq_ctx_term(context);
            engine.close();
            color_listener.shutdown();
            settings_listener.shutdown();
            return 5;
        }
    }

    TrackingEngine tracking;
    TrackInput track_input;
    track_input.color_order = PixelColorOrder::BGR;
    track_input.field_region.enabled = true;
    track_input.field_region.boundary_margin_px = 24;
    track_input.self_mask = self_mask;
    std::cout << "adaptive field boundary mask: enabled (goal edge margin 24 px @640x360)" << std::endl;

    std::array<GateSerialState, 3> serial_states{};
    const auto service_started = std::chrono::steady_clock::now();
    auto last_heartbeat = service_started;
    auto next_frame = service_started;
    PerformanceMetrics metrics(service_started);
    PerformanceReporter reporter(service_started);
    ProcessResourceSample previous_resources = read_process_resources();
    auto previous_resource_sample_time = service_started;

    while (max_frames == 0
           || metrics.frames_processed() < static_cast<std::uint64_t>(max_frames)) {
        const auto read_start = std::chrono::steady_clock::now();
        camera_cpp::EngineFrame frame;
        if (!engine.read_reusing(frame)) {
            std::cerr << "camera read failed" << std::endl;
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        metrics.on_frame_read(
            now, std::chrono::duration<double, std::milli>(now - read_start).count(),
            frame.negotiated.fps);
        track_input.portrait_rgb = &frame.processing_frame;

        // Snapshot shared state once per frame. No lock is held during tracking.
        std::array<std::string, 3> roles{};
        {
            std::lock_guard<std::mutex> lock(gates.mutex);
            for (std::size_t index = 0; index < track_input.thresholds.size(); ++index) {
                const GateId id = static_cast<GateId>(index + 1);
                const auto record = gates.store.gate(id);
                if (!record || !record->enabled) {
                    track_input.thresholds[index] = GateThreshold{};
                    roles[index] = "unset";
                    continue;
                }
                track_input.thresholds[index] = record->lab
                    ? threshold_from_legacy_lab(*record->lab)
                    : threshold_from_rgb(record->rgb);
                roles[index] = record->role.empty() ? "unset" : record->role;
            }
        }

        const auto tracked = tracking.track(track_input);
        const auto stage_times = tracking.last_stage_ms();
        metrics.on_frame_tracked(stage_times.total_ms);
        std::array<GateStatus, 3> statuses{};
        for (std::size_t index = 0; index < statuses.size(); ++index) {
            const auto& result = tracked[index];
            statuses[index] = GateStatus{
                static_cast<int>(index + 1),
                result.enabled,
                result.found,
                result.angle_deg,
                result.radius_px,
                result.dist_cm,
                result.dist_reliable,
                result.held,
                result.bbox.empty() ? 0.0F
                    : static_cast<float>(result.bbox.width) * static_cast<float>(result.bbox.height),
                roles[index],
            };
        }

        // Робот получает команды только при реально подключённом Arduino.
        if (robot_link.connected()) {
            const double serial_seconds = std::chrono::duration<double>(now - service_started).count();
            for (std::size_t index = 0; index < statuses.size(); ++index) {
                const auto& gate = statuses[index];
                const auto command = update_gate_serial(serial_states[index], gate.id,
                                                        gate.found, gate.angle_deg,
                                                        gate.area_px, serial_seconds);
                if (command.send) robot_link.write(command.line);
            }
            if (std::chrono::duration<double>(now - last_heartbeat).count() >= 0.5) {
                robot_link.write("HB\n");
                last_heartbeat = now;
            }
        }

        auto status = StatusBuilder{}.build(statuses, metrics.legacy_fps(), {640, 360}, "pi");
        const auto& field_region = tracking.last_field_region();
        status["field_region"] = {
            {"enabled", field_region.enabled},
            {"valid", field_region.valid},
            {"state", field_region.reason},
            {"coverage", field_region.coverage},
            {"lab_a_mode", field_region.lab_a_mode},
            {"lab_b_mode", field_region.lab_b_mode},
            {"boundary_margin_px", field_region.boundary_margin_px},
            {"candidate_pixels", field_region.candidate_pixels},
            {"processing_width", field_region.processing_width},
            {"processing_height", field_region.processing_height},
            {"color_order", field_region.color_order},
        };
        status["vision_timing_ms"] = {
            {"color_conversion", stage_times.cvt_ms},
            {"field_region", stage_times.field_region_ms},
            {"mask", stage_times.mask_ms},
            {"connected_components", stage_times.cc_ms},
            {"cluster", stage_times.cluster_ms},
            {"total", stage_times.total_ms},
        };
        const PerformanceSnapshot perf = metrics.snapshot(now);
        nlohmann::json performance = {
            {"average_fps_run", perf.average_fps_run},
            {"average_publish_fps_run", perf.average_publish_fps_run},
            {"vision_processing_ms", perf.vision_processing_ms},
            {"estimated_missed_frame_periods", perf.estimated_missed_frame_periods},
            {"publish_failures_run", perf.publish_failures_run},
            {"frames_processed_run", perf.frames_processed_run},
            {"frames_published_run", perf.frames_published_run},
        };
        const auto put = [&](const char* key, const auto& value) {
            if (value.has_value()) {
                performance[key] = *value;
            }
        };
        put("fps_now", perf.fps_now);
        put("fps_ema", perf.fps_ema);
        put("minimum_inter_frame_fps_run", perf.minimum_inter_frame_fps_run);
        put("p1_low_fps_window", perf.p1_low_fps_window);
        put("p1_low_window_samples", perf.p1_low_window_samples);
        put("inter_frame_ms", perf.inter_frame_ms);
        put("previous_frame_cycle_ms", perf.previous_frame_cycle_ms);
        put("camera_read_ms", perf.camera_read_ms);
        put("previous_publish_ms", perf.previous_publish_ms);
        put("cpu_percent", perf.cpu_percent);
        put("rss_mb", perf.rss_mb);
        put("resources_age_ms", perf.resources_age_ms);
        status["performance"] = std::move(performance);
        // Publish every detected colour fragment separately. The current
        // aggregate gate result remains backward-compatible under found/angle,
        // while the next geometric-hypothesis stage can consume this evidence.
        for (std::size_t index = 0; index < tracked.size(); ++index) {
            nlohmann::json fragments = nlohmann::json::array();
            for (const auto& fragment : tracked[index].fragments) {
                fragments.push_back({
                    {"x", fragment.bbox.x}, {"y", fragment.bbox.y},
                    {"w", fragment.bbox.width}, {"h", fragment.bbox.height},
                    {"area_px", fragment.area_px},
                    {"cx", fragment.centroid.x}, {"cy", fragment.centroid.y},
                });
            }
            status["gates"][std::to_string(index + 1)]["fragments"] = std::move(fragments);
            status["gates"][std::to_string(index + 1)]["fragment_count"] = tracked[index].fragments.size();
        }
        const auto publish_start = std::chrono::steady_clock::now();
        const bool status_published = publish_status_video(publisher, frame.processing_frame, status);
        const auto publish_end = std::chrono::steady_clock::now();
        metrics.on_frame_published(
            status_published,
            std::chrono::duration<double, std::milli>(publish_end - publish_start).count());
        metrics.on_frame_cycle(
            std::chrono::duration<double, std::milli>(publish_end - read_start).count());
        const auto resource_sample_time = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(resource_sample_time - previous_resource_sample_time).count() >= 1.0) {
            const ProcessResourceSample current_resources = read_process_resources();
            const double wall_seconds = std::chrono::duration<double>(
                resource_sample_time - previous_resource_sample_time).count();
            std::optional<double> cpu_sample;
            std::optional<double> rss_sample;
            if (current_resources.cpu_seconds >= 0.0 && previous_resources.cpu_seconds >= 0.0
                && wall_seconds > 0.0) {
                cpu_sample = std::max(0.0,
                    (current_resources.cpu_seconds - previous_resources.cpu_seconds)
                        / wall_seconds * 100.0);
            }
            if (current_resources.rss_mb >= 0.0) {
                rss_sample = current_resources.rss_mb;
            }
            metrics.on_resource_sample(resource_sample_time, cpu_sample, rss_sample);
            previous_resources = current_resources;
            previous_resource_sample_time = resource_sample_time;
        }

        if (!test_state_file.empty()) {
            nlohmann::json snapshot;
            snapshot["frames"] = metrics.frames_processed();
            snapshot["published"] = metrics.frames_published();
            snapshot["fps"] = metrics.legacy_fps();
            snapshot["performance"] = status["performance"];
            snapshot["field_region"] = status["field_region"];
            snapshot["vision_timing_ms"] = status["vision_timing_ms"];
            snapshot["gates"] = nlohmann::json::array();
            for (std::size_t index = 0; index < statuses.size(); ++index) {
                const auto& threshold = track_input.thresholds[index];
                snapshot["gates"].push_back({
                    {"id", statuses[index].id},
                    {"enabled", statuses[index].enabled},
                    {"configured", threshold.configured},
                    {"l_min", threshold.l_min}, {"l_max", threshold.l_max},
                    {"a_min", threshold.a_min}, {"a_max", threshold.a_max},
                    {"b_min", threshold.b_min}, {"b_max", threshold.b_max},
                    {"found", statuses[index].found},
                    {"held", statuses[index].held},
                    {"area", statuses[index].area_px},
                    {"role", statuses[index].role},
                });
            }
            const std::string last = settings_listener.last_message();
            try {
                snapshot["last_cam_set"] = last.empty() ? nlohmann::json(nullptr) : nlohmann::json::parse(last);
            } catch (...) {
                snapshot["last_cam_set"] = nlohmann::json(nullptr);
            }
            std::string state_error;
            atomic_write_text(test_state_file, snapshot.dump(), &state_error);
        }

        if (!no_perf_line) {
            reporter.maybe_report(std::chrono::steady_clock::now(), perf);
        }
        next_frame += std::chrono::milliseconds(frame_delay_ms);
        if (next_frame < std::chrono::steady_clock::now()) {
            next_frame = std::chrono::steady_clock::now();
        }
        std::this_thread::sleep_until(next_frame);
    }

    robot_link.close();
    zmq_close(publisher);
    zmq_ctx_term(context);
    engine.close();
    color_listener.shutdown();
    settings_listener.shutdown();

    if (once || max_frames > 0) {
        return metrics.frames_processed() > 0 && metrics.frames_published() > 0 ? 0 : 1;
    }
    std::cout << "service stopped" << std::endl;
    return 0;
}
