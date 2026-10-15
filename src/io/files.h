#pragma once

#include "core/correction.h"

#include <filesystem>

namespace lean::files {
Source load(const std::filesystem::path& path, std::stop_token stop = {});
std::string utf8_path(const std::filesystem::path& path);
// Select a free name, incrementing a trailing .N before the extension.
// Publication still refuses collisions introduced after selection.
std::filesystem::path available_name(const std::filesystem::path& requested,
                                     bool paired_report = false, std::stop_token stop = {});
// Complete staged write; replacement is opt-in for profiles/preferences only.
void save_document(const std::filesystem::path& path, std::string_view text, bool replace);
// Never overwrites existing files. The JSON name is output + ".report.json".
// A filesystem failure may leave one fully written file; the error names it.
void export_new(const std::filesystem::path& input,
                const std::filesystem::path& output,
                const Source& source, const Settings& settings, const Result& result,
                std::stop_token stop = {});
// Cancellation is honored until publication begins; publication then completes.
void export_csv_new(const std::filesystem::path& output, const Source& source,
                    const Result& result, std::stop_token stop = {});
} // namespace lean::files
