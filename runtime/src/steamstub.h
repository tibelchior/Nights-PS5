// Unwrapping the Steam copy of Nights.exe in memory (steamstub.cpp).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rt {
bool is_wrapped_exe(const std::string& sha256);
bool unwrap_exe(std::vector<uint8_t>& file, std::string& error);
}  // namespace rt
