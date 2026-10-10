#pragma once
#include "core/correction.h"
#include <filesystem>

namespace lean::profiles {
struct Profile { std::string name; Settings settings; };
struct Preferences {
    int window_width{1080}, window_height{720};
    bool sync_scrolling{true};
    std::string default_profile;
};
std::string decimal(double value);
std::string serialize(const Profile& profile);
Profile parse(std::string_view json);
std::string serialize(const Preferences& preferences);
Preferences parse_preferences(std::string_view json);
std::string read(const std::filesystem::path& path);
void save(const std::filesystem::path& path, std::string_view json, bool replace);
} // namespace lean::profiles
