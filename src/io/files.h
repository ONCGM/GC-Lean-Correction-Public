#pragma once

#include "core/correction.h"

#include <filesystem>

namespace lean::files {
Source load(const std::filesystem::path& path);
std::string utf8_path(const std::filesystem::path& path);
// Never overwrites existing files. The JSON name is output + ".report.json".
// A filesystem failure may leave one fully written file; the error names it.
void export_new(const std::filesystem::path& input,
                const std::filesystem::path& output,
                const Source& source, const Settings& settings, const Result& result);
} // namespace lean::files
