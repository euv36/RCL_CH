#pragma once

#include <string>
#include <string_view>

[[nodiscard]] std::string sha256_hex(std::string_view bytes);
