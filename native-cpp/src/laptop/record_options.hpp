#pragma once

#include <string>
#include <vector>

namespace camera_cpp::laptop {

struct RecordOptions {
    std::string source;
    std::string output;
    double seconds = 0.0;
    double fps = 30.0;
    int port = 5555;
};

struct RecordParseResult {
    RecordOptions options;
    bool help = false;
    std::string error;

    bool valid() const { return error.empty() && !help; }
};

RecordParseResult parse_record_options(const std::vector<std::string>& args);
std::string record_usage();

} // namespace camera_cpp::laptop
