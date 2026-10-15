#pragma once
#include "core/correction.h"
#include <filesystem>
namespace lean::files {
std::string encode_source(const Source& source);
// Refuses stale input; retains a uniquely named original backup before replacement.
Source save_input(const std::filesystem::path&,const Source& expected,std::string_view edited,std::stop_token stop = {});
}
