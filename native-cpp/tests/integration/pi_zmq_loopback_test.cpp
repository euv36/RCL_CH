// Loopback integration check for the PC/ Pi network direction. The fake Pi
// service publishes video on 15555 and connects its SUB command listeners to
// the PC-side PUB sockets on 15557/15559. No camera or external host is touched.
#include <zmq.h>

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

#include "../test_checks.hpp"

namespace fs = std::filesystem;
using json = nlohmann::json;
using test_clock = std::chrono::steady_clock;

#ifndef CAMERA_SERVICE_PATH
#define CAMERA_SERVICE_PATH "camera_service"
#endif

namespace {

bool wait_for_file(const fs::path& path, int timeout_ms) {
    const auto deadline = test_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (test_clock::now() < deadline) {
        std::error_code ec;
        if (fs::exists(path, ec) && fs::file_size(path, ec) > 0) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

bool wait_for_text(const fs::path& path, const std::string& needle, int timeout_ms) {
    const auto deadline = test_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (test_clock::now() < deadline) {
        std::ifstream in(path);
        if (in) {
            std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (text.find(needle) != std::string::npos) {
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

json read_json_file_retry(const fs::path& path, int timeout_ms) {
    const auto deadline = test_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (test_clock::now() < deadline) {
        std::ifstream in(path);
        if (in) {
            try {
                return json::parse(in);
            } catch (...) {
                // Atomic rename can be observed mid-write on some filesystems.
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return json();
}

void* connect_socket(void* context, int type, const std::string& endpoint, int timeout_ms) {
    void* socket = zmq_socket(context, type);
    CAMERA_TEST_CHECK(socket != nullptr);
    if (type == ZMQ_SUB) {
        CAMERA_TEST_CHECK(zmq_setsockopt(socket, ZMQ_SUBSCRIBE, "", 0) == 0);
    }
    CAMERA_TEST_CHECK(zmq_setsockopt(socket, ZMQ_RCVTIMEO, &timeout_ms, sizeof(timeout_ms)) == 0);
    CAMERA_TEST_CHECK(zmq_connect(socket, endpoint.c_str()) == 0);
    return socket;
}

void* bind_publisher(void* context, const std::string& endpoint) {
    void* socket = zmq_socket(context, ZMQ_PUB);
    CAMERA_TEST_CHECK(socket != nullptr);
    const int linger = 0;
    CAMERA_TEST_CHECK(zmq_setsockopt(socket, ZMQ_LINGER, &linger, sizeof(linger)) == 0);
    CAMERA_TEST_CHECK(zmq_bind(socket, endpoint.c_str()) == 0);
    return socket;
}

bool send_json(void* socket, const json& value) {
    const std::string text = value.dump();
    return zmq_send(socket, text.data(), text.size(), 0) == static_cast<int>(text.size());
}

} // namespace

int main() {
    const auto unique = std::chrono::system_clock::now().time_since_epoch().count();
    const fs::path dir = fs::temp_directory_path() / ("camera_cpp_zmq_loopback_" + std::to_string(unique));
    std::error_code ec;
    fs::create_directories(dir, ec);
    CAMERA_TEST_CHECK(!ec);

    const fs::path ready = dir / "ready";
    const fs::path state = dir / "state.json";
    const fs::path v4l2_log = dir / "v4l2.log";
    const fs::path service_log = dir / "service.log";
    const fs::path gates_file = dir / "saved_gates.json";

    // Mimic the Windows GUI: it owns PUB sockets on 5557/5559; Pi SUB sockets connect to it.
    void* context = zmq_ctx_new();
    CAMERA_TEST_CHECK(context != nullptr);
    void* colors = bind_publisher(context, "tcp://127.0.0.1:15557");
    void* settings = bind_publisher(context, "tcp://127.0.0.1:15559");

    const std::string command =
        std::string("\"") + CAMERA_SERVICE_PATH + "\""
        " --fake-camera --bind-host 127.0.0.1 --laptop-ip 127.0.0.1"
        " --port-video 15555 --port-colors 15557 --cam-settings-port 15559"
        " --fake-v4l2-log \"" + v4l2_log.string() + "\""
        " --gates-file \"" + gates_file.string() + "\""
        " --serial \"" + (dir / "missing_uart").string() + "\""
        " --test-ready-file \"" + ready.string() + "\""
        " --test-state-file \"" + state.string() + "\""
        " --frame-delay-ms 50 --max-frames 200"
        " > \"" + service_log.string() + "\" 2>&1";
    // cmd.exe /c strips the first and last quote of an unbraced command, which
    // mangles quoted Windows paths. An outer quote pair preserves them.
    const std::string shell_command = "\"" + command + "\"";
    std::thread service_thread([&]() { std::system(shell_command.c_str()); });

    if (!wait_for_file(ready, 15000)) {
        std::ifstream debug_log(service_log);
        std::cerr << "service log: "
                  << std::string((std::istreambuf_iterator<char>(debug_log)), std::istreambuf_iterator<char>())
                  << std::endl;
    }
    CAMERA_TEST_CHECK(wait_for_file(ready, 1000));
    CAMERA_TEST_CHECK(wait_for_text(service_log, "robot bridge disabled", 2000));
    CAMERA_TEST_CHECK(wait_for_text(service_log, "settings subscribers: connecting to 127.0.0.1", 2000));

    // 1. Multipart [JPEG-like, JSON] on 15555.
    void* video = connect_socket(context, ZMQ_SUB, "tcp://127.0.0.1:15555", 3000);
    zmq_msg_t image;
    zmq_msg_t status_msg;
    zmq_msg_init(&image);
    zmq_msg_init(&status_msg);
    CAMERA_TEST_CHECK(zmq_recvmsg(video, &image, 0) >= 0);
    int more = 0;
    std::size_t more_size = sizeof(more);
    CAMERA_TEST_CHECK(zmq_getsockopt(video, ZMQ_RCVMORE, &more, &more_size) == 0);
    CAMERA_TEST_CHECK(more == 1);
    CAMERA_TEST_CHECK(zmq_recvmsg(video, &status_msg, 0) >= 0);
    CAMERA_TEST_CHECK(zmq_msg_size(&image) > 4);
    const auto* jpeg = static_cast<const unsigned char*>(zmq_msg_data(&image));
    const std::size_t jpeg_size = zmq_msg_size(&image);
    CAMERA_TEST_CHECK(jpeg[0] == 0xFF && jpeg[1] == 0xD8);
    CAMERA_TEST_CHECK(jpeg[jpeg_size - 2] == 0xFF && jpeg[jpeg_size - 1] == 0xD9);

    const std::string status_text(static_cast<const char*>(zmq_msg_data(&status_msg)), zmq_msg_size(&status_msg));
    const json status = json::parse(status_text);
    CAMERA_TEST_CHECK(status.at("src").get<std::string>() == "pi");
    CAMERA_TEST_CHECK(status.at("gates").is_object());
    CAMERA_TEST_CHECK(status.at("gates").at("1").contains("area"));
    CAMERA_TEST_CHECK(status.contains("performance"));
    const json& perf = status.at("performance");
    CAMERA_TEST_CHECK(perf.at("frames_processed_run").get<std::uint64_t>() >= 1);
    CAMERA_TEST_CHECK(perf.at("average_fps_run").get<double>() >= 0.0);
    CAMERA_TEST_CHECK(perf.at("vision_processing_ms").get<double>() >= 0.0);
    CAMERA_TEST_CHECK(perf.at("camera_read_ms").get<double>() >= 0.0);
    CAMERA_TEST_CHECK(perf.contains("average_publish_fps_run"));
    CAMERA_TEST_CHECK(perf.contains("publish_failures_run"));
    CAMERA_TEST_CHECK(perf.contains("frames_published_run"));
    // Host (non-Linux) resource metrics must be absent, not -1 or 0.
    CAMERA_TEST_CHECK(!perf.contains("cpu_percent"));
    CAMERA_TEST_CHECK(!perf.contains("rss_mb"));

    // Second multipart frame: interval metrics are present; 1% low needs M >= 100.
    zmq_msg_t image2;
    zmq_msg_t status2;
    zmq_msg_init(&image2);
    zmq_msg_init(&status2);
    CAMERA_TEST_CHECK(zmq_recvmsg(video, &image2, 0) >= 0);
    CAMERA_TEST_CHECK(zmq_recvmsg(video, &status2, 0) >= 0);
    const std::string status2_text(static_cast<const char*>(zmq_msg_data(&status2)), zmq_msg_size(&status2));
    const json second = json::parse(status2_text);
    CAMERA_TEST_CHECK(second.at("performance").at("fps_now").get<double>() > 0.0);
    CAMERA_TEST_CHECK(second.at("performance").at("fps_ema").get<double>() > 0.0);
    CAMERA_TEST_CHECK(!second.at("performance").contains("p1_low_fps_window"));
    zmq_msg_close(&image2);
    zmq_msg_close(&status2);
    zmq_msg_close(&image);
    zmq_msg_close(&status_msg);
    zmq_close(video);

    // 2. PC-side PUB on 15557 sends to the Pi-side SUB that connects to it.
    // Allow the subscription handshake to propagate before publishing.
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const json color_message = {
        {"gates", json::array({{
            {"id", 1},
            {"rgb", json::array({200, 40, 40})},
            {"lab", json::array({50, 80, -10, 20, -20, 10})},
            {"role", "ours"},
        }})},
    };
    for (int attempt = 0; attempt < 5; ++attempt) {
        CAMERA_TEST_CHECK(send_json(colors, color_message));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    json snapshot;
    const auto gate_deadline = test_clock::now() + std::chrono::milliseconds(5000);
    while (test_clock::now() < gate_deadline) {
        snapshot = read_json_file_retry(state, 200);
        if (!snapshot.is_null() && snapshot.contains("gates") &&
            snapshot.at("gates").at(0).value("configured", false)) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CAMERA_TEST_CHECK(!snapshot.is_null());
    const json gate = snapshot.at("gates").at(0);
    CAMERA_TEST_CHECK(gate.at("enabled").get<bool>());
    CAMERA_TEST_CHECK(gate.at("configured").get<bool>());
    // GateStore LAB (L 0..100, a/b -128..127) -> OpenCV 8-bit LAB.
    CAMERA_TEST_CHECK(gate.at("l_min").get<int>() == 128);
    CAMERA_TEST_CHECK(gate.at("l_max").get<int>() == 204);
    CAMERA_TEST_CHECK(gate.at("a_min").get<int>() == 118);
    CAMERA_TEST_CHECK(gate.at("a_max").get<int>() == 148);
    CAMERA_TEST_CHECK(gate.at("b_min").get<int>() == 108);
    CAMERA_TEST_CHECK(gate.at("b_max").get<int>() == 138);

    // 3. CAM SET on 15559 must be applied through the fake v4l2-ctl backend.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const json cam_set = {
        {"cmd", "set"},
        {"controls", {{"brightness", 42}, {"gamma", 100}, {"unknown_control", 7}}},
    };
    for (int attempt = 0; attempt < 20; ++attempt) {
        CAMERA_TEST_CHECK(send_json(settings, cam_set));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    CAMERA_TEST_CHECK(wait_for_text(v4l2_log, "--set-ctrl=brightness=42", 5000));
    CAMERA_TEST_CHECK(wait_for_text(v4l2_log, "--set-ctrl=gamma=100", 5000));
    CAMERA_TEST_CHECK(wait_for_text(v4l2_log, "--set-ctrl=auto_exposure=1", 5000));

    std::ifstream log_in(v4l2_log);
    const std::string log_text((std::istreambuf_iterator<char>(log_in)), std::istreambuf_iterator<char>());
    CAMERA_TEST_CHECK(log_text.find("--set-ctrl=unknown_control") == std::string::npos);
    CAMERA_TEST_CHECK(log_text.find("--get-ctrl=brightness") != std::string::npos);

    // No ack is invented: the command channel carries PC -> Pi only.
    void* no_ack = connect_socket(context, ZMQ_SUB, "tcp://127.0.0.1:15559", 150);
    char sink[512];
    CAMERA_TEST_CHECK(zmq_recv(no_ack, sink, sizeof(sink), 0) == -1);
    zmq_close(no_ack);

    zmq_close(settings);
    zmq_close(colors);
    zmq_ctx_term(context);
    service_thread.join();

    std::ifstream perf_in(service_log);
    const std::string perf_text((std::istreambuf_iterator<char>(perf_in)), std::istreambuf_iterator<char>());
    std::size_t perf_lines = 0;
    for (std::size_t pos = 0; (pos = perf_text.find("PI fps now=", pos)) != std::string::npos; pos += 11) {
        ++perf_lines;
    }
    CAMERA_TEST_CHECK(perf_lines >= 1);
    CAMERA_TEST_CHECK(perf_lines <= 11); // ~10 s run at 50 ms/frame, at most one line per second.
    CAMERA_TEST_CHECK(perf_text.find("cpu=n/a rss=n/a") != std::string::npos);

    // Bounded single-frame run must still exit 0 with the telemetry wired in.
    const fs::path one_dir = dir / "one";
    fs::create_directories(one_dir, ec);
    CAMERA_TEST_CHECK(!ec);
    const std::string one_command =
        std::string("\"") + CAMERA_SERVICE_PATH + "\""
        " --fake-camera --bind-host 127.0.0.1 --laptop-ip 127.0.0.1"
        " --port-video 15556 --port-colors 15558 --cam-settings-port 15560"
        " --no-serial --gates-file \"" + (one_dir / "saved_gates.json").string() + "\""
        " --max-frames 1 --frame-delay-ms 0 > \"" + (one_dir / "service.log").string() + "\" 2>&1";
    CAMERA_TEST_CHECK(std::system(("\"" + one_command + "\"").c_str()) == 0);

    // --no-perf-line suppresses the terminal line only; JSON telemetry stays live.
    const fs::path quiet_dir = dir / "quiet";
    fs::create_directories(quiet_dir, ec);
    CAMERA_TEST_CHECK(!ec);
    const std::string quiet_command =
        std::string("\"") + CAMERA_SERVICE_PATH + "\""
        " --fake-camera --bind-host 127.0.0.1 --laptop-ip 127.0.0.1"
        " --port-video 15561 --port-colors 15562 --cam-settings-port 15563"
        " --no-serial --gates-file \"" + (quiet_dir / "saved_gates.json").string() + "\""
        " --test-state-file \"" + (quiet_dir / "state.json").string() + "\""
        " --max-frames 40 --frame-delay-ms 50 --no-perf-line"
        " > \"" + (quiet_dir / "service.log").string() + "\" 2>&1";
    CAMERA_TEST_CHECK(std::system(("\"" + quiet_command + "\"").c_str()) == 0);
    std::ifstream quiet_in(quiet_dir / "service.log");
    const std::string quiet_text((std::istreambuf_iterator<char>(quiet_in)),
                                 std::istreambuf_iterator<char>());
    CAMERA_TEST_CHECK(quiet_text.find("PI fps now=") == std::string::npos);
    const json quiet_state = read_json_file_retry(quiet_dir / "state.json", 1000);
    CAMERA_TEST_CHECK(!quiet_state.is_null());
    CAMERA_TEST_CHECK(quiet_state.at("performance").at("frames_processed_run").get<std::uint64_t>() >= 1);

    fs::remove_all(dir, ec);
    return 0;
}
