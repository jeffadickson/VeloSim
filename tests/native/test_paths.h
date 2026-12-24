#pragma once
#include <chrono>
#include <filesystem>
#include <string>

// A file in the system's temporary folder. The name differs in every run, so runs can overlap.
inline std::string temp_path(const std::string& name) {
    static const auto run = std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    return (std::filesystem::temp_directory_path() / ("velosim_" + run + "_" + name)).string();
}
