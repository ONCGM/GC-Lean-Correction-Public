#include "job.h"
#include "core/parser.h"
#include "core/surface.h"
#include "io/files.h"
#include <chrono>

namespace lean::job {
namespace {
using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}
}
Completion execute(Request request, std::stop_token stop)
{
    Completion done;
    done.request = std::move(request);
    const auto start = Clock::now();
    const auto& q = done.request;
    try {
        detail::check_cancel(stop);
        switch (q.kind) {
        case Kind::open:
            done.loaded = std::make_shared<const Source>(files::load(q.input_path, stop));
            done.input = preview::code(done.loaded->text);
            detail::check_cancel(stop);
            break;
        case Kind::calculate: {
            if (!q.source) throw std::runtime_error("No input loaded.");
            try { done.needs_area_choice = lean::needs_area_choice(*q.source, q.settings, stop); }
            catch (const detail::Failure&) { detail::check_cancel(stop); /* Calculate supplies source diagnostics. */ }
            if (done.needs_area_choice) break;
            auto snapshot = std::make_shared<Snapshot>();
            snapshot->revision = q.revision; snapshot->source = q.source; snapshot->settings = q.settings;
            snapshot->result = lean::calculate(*q.source, q.settings, stop);
            snapshot->calculation_ms = elapsed(start);
            detail::check_cancel(stop);
            const auto preparation = Clock::now();
            snapshot->diagnostics = preview::diagnostic_rows(snapshot->result);
            snapshot->counts = inspection_counts(snapshot->result);
            detail::check_cancel(stop);
            if (snapshot->result.success) {
                snapshot->output = preview::mapped_code(snapshot->result.output, snapshot->result.output_sources);
                snapshot->diff = preview::mapped_diff(q.source->text, snapshot->result.output, snapshot->result.output_sources);
            }
            detail::check_cancel(stop);
            snapshot->preparation_ms = elapsed(preparation);
            done.calculated = std::move(snapshot);
            break;
        }
        case Kind::export_gcode:
        case Kind::export_csv:
            if (!q.snapshot || !q.snapshot->source) throw std::runtime_error("No completed result to export.");
            if (q.kind == Kind::export_gcode)
                files::export_new(q.input_path, q.destination, *q.snapshot->source,
                                  q.snapshot->settings, q.snapshot->result, stop);
            else files::export_csv_new(q.destination, *q.snapshot->source, q.snapshot->result, stop);
            // Do not reinterpret a successful publication as cancelled.
            break;
        }
    } catch (const std::exception& error) {
        // Export failures (including partial publication) must always be reported.
        // check_cancel uses this exact message; a disk error is not cancellation.
        done.cancelled = stop.stop_requested() && std::string_view(error.what()) == "Calculation cancelled.";
        if (!done.cancelled) done.error = error.what();
    }
    done.elapsed_ms = elapsed(start);
    return done;
}
}
