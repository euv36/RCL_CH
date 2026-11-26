#include "laptop/pi_video_client.hpp"
#include "laptop/record_options.hpp"
#include "laptop/record_writer.hpp"

#include <opencv2/core.hpp>

#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

volatile std::sig_atomic_t stop_requested = 0;

extern "C" void on_stop_signal(int) {
    stop_requested = 1;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    const auto parsed = camera_cpp::laptop::parse_record_options(args);
    if (parsed.help) {
        std::cout << camera_cpp::laptop::record_usage();
        return 0;
    }
    if (!parsed.valid()) {
        std::cerr << "camera_record: " << parsed.error << "\n\n"
                  << camera_cpp::laptop::record_usage();
        return 2;
    }

    const auto& options = parsed.options;
    std::signal(SIGINT, on_stop_signal);
#ifdef SIGTERM
    std::signal(SIGTERM, on_stop_signal);
#endif

    camera_cpp::laptop::PiVideoClient client;
    if (!client.connect(options.source, options.port)) {
        std::cerr << "camera_record: cannot connect to " << options.source
                  << ":" << options.port << "\n";
        return 3;
    }

    cv::VideoWriter writer;
    cv::Size frame_size;
    std::size_t frame_count = 0;
    std::chrono::steady_clock::time_point recording_start{};
    bool recording_started = false;

    std::cout << "Recording " << options.source << ":" << options.port
              << " -> " << options.output << " at " << options.fps << " fps\n";
    std::cout << "Press Ctrl+C to stop.\n";

    while (stop_requested == 0) {
        if (recording_started && options.seconds > 0.0) {
            const std::chrono::duration<double> elapsed =
                std::chrono::steady_clock::now() - recording_start;
            if (elapsed.count() >= options.seconds) break;
        }

        camera_cpp::laptop::PiVideoFrame frame;
        if (!client.receive(frame)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        if (frame.rgb.empty()) continue;

        if (!writer.isOpened()) {
            frame_size = frame.rgb.size();
            if (!camera_cpp::laptop::open_record_writer(
                    writer, options.output, options.fps, frame_size)) {
                std::cerr << "camera_record: cannot open output video: "
                          << options.output << "\n";
                return 4;
            }
        }
        if (frame.rgb.size() != frame_size) {
            std::cerr << "camera_record: frame size changed from "
                      << frame_size.width << "x" << frame_size.height << " to "
                      << frame.rgb.cols << "x" << frame.rgb.rows << "\n";
            break;
        }

        camera_cpp::laptop::write_record_frame(writer, frame.rgb);
        ++frame_count;
        if (!recording_started) {
            recording_start = std::chrono::steady_clock::now();
            recording_started = true;
        }
    }

    writer.release();
    client.disconnect();

    if (frame_count == 0) {
        std::cerr << "camera_record: no video frames received\n";
        return 5;
    }
    std::cout << "Saved " << frame_count << " frames to " << options.output << "\n";
    return 0;
}
