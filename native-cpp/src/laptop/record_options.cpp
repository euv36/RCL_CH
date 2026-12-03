#include "laptop/record_options.hpp"

#include <cmath>
#include <cstdlib>
#include <limits>

namespace camera_cpp::laptop {
namespace {

bool parse_double(const std::string& text, double& value) {
    std::size_t consumed = 0;
    try {
        value = std::stod(text, &consumed);
    } catch (const std::exception&) {
        return false;
    }
    return consumed == text.size() && std::isfinite(value);
}

bool parse_int(const std::string& text, int& value) {
    std::size_t consumed = 0;
    try {
        const long parsed = std::stol(text, &consumed);
        if (consumed != text.size() ||
            parsed < std::numeric_limits<int>::min() ||
            parsed > std::numeric_limits<int>::max()) {
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

} // namespace

RecordParseResult parse_record_options(const std::vector<std::string>& args) {
    RecordParseResult result;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--help" || arg == "-h") {
            result.help = true;
            return result;
        }
        if (arg == "--source" || arg == "--out" || arg == "--seconds" || arg == "--fps" || arg == "--port") {
            if (i + 1 >= args.size()) {
                result.error = "missing value for " + arg;
                return result;
            }
            const std::string& value = args[++i];
            if (arg == "--source") {
                result.options.source = value;
            } else if (arg == "--out") {
                result.options.output = value;
            } else if (arg == "--seconds") {
                if (!parse_double(value, result.options.seconds) || result.options.seconds < 0.0) {
                    result.error = "invalid --seconds value: " + value;
                    return result;
                }
            } else if (arg == "--fps") {
                if (!parse_double(value, result.options.fps) ||
                    result.options.fps <= 0.0 || result.options.fps > 240.0) {
                    result.error = "invalid --fps value: " + value;
                    return result;
                }
            } else {
                if (!parse_int(value, result.options.port) ||
                    result.options.port < 1 || result.options.port > 65535) {
                    result.error = "invalid --port value: " + value;
                    return result;
                }
            }
            continue;
        }
        result.error = "unexpected argument: " + arg;
        return result;
    }

    if (result.options.source.empty()) {
        result.error = "--source is required";
        return result;
    }
    if (result.options.output.empty()) {
        result.error = "--out is required";
        return result;
    }
    return result;
}

std::string record_usage() {
    return
        "Usage: camera_record --source <PI_IP> --out <file.mp4> [options]\n"
        "\n"
        "Records the Pi video stream (640x360) to a video file.\n"
        "\n"
        "Options:\n"
        "  --source <host>   Pi address (required)\n"
        "  --out <path>      output .mp4 or .avi file (required)\n"
        "  --seconds <n>     stop after n seconds; 0 or omitted = until Ctrl+C\n"
        "  --fps <n>         output frame rate, default 30\n"
        "  --port <n>        Pi video port, default 5555\n"
        "  -h, --help        show this help\n";
}

} // namespace camera_cpp::laptop
