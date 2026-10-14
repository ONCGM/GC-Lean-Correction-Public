#pragma once
#include "core/inspection.h"
#include "diagnostics.h"
#include "preview.h"
#include <filesystem>

namespace lean::job {
// Each operation owns its input/settings identity. A future job list can retain
// one Snapshot per file without sharing MainFrame's mutable controls.
struct Snapshot {
    std::size_t revision{};
    Settings settings;
    std::shared_ptr<const Source> source;
    Result result;
    preview::Document output, diff;
    preview::Diagnostics diagnostics;
    InspectionCounts counts;
    double calculation_ms{}, preparation_ms{};
};
enum class Kind { open, calculate, export_gcode, export_csv };
struct Request {
    Kind kind{Kind::calculate};
    std::size_t revision{};
    std::filesystem::path input_path, destination;
    std::shared_ptr<const Source> source;
    Settings settings;
    std::shared_ptr<const Snapshot> snapshot;
};
struct Completion {
    Request request;
    std::shared_ptr<const Source> loaded;
    preview::Document input;
    std::shared_ptr<Snapshot> calculated;
    bool needs_area_choice{}, cancelled{};
    std::string error;
    double elapsed_ms{};
};
// Runs on a worker, contains errors, and never accesses GUI objects.
Completion execute(Request request, std::stop_token stop = {});
}
