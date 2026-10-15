#pragma once
#include "core/correction.h"
#include <filesystem>
namespace lean::sessions {
inline constexpr std::size_t max_files=16, max_bytes=64*1024*1024;
struct Entry {
    std::filesystem::path path;
    Settings settings;
    std::shared_ptr<const Source> source;
    std::string status;
};
std::string serialize(const std::vector<Entry>&);
std::vector<Entry> parse(std::string_view,std::stop_token stop = {});
std::vector<Entry> load(const std::filesystem::path&,std::stop_token stop = {});
void save(const std::filesystem::path&,const std::vector<Entry>&,std::stop_token stop = {});
}
