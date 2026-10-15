#include "job.h"
#include "core/parser.h"
#include "core/surface.h"
#include "core/calibration_sample.h"
#include "io/files.h"
#include "io/input_edit.h"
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
        case Kind::open_job:
            done.entries=sessions::load(q.input_path,stop);
            for(const auto& entry:done.entries)done.entry_drawings.push_back(entry.source?drawing::prepare(*entry.source,entry.settings,{},stop):drawing::Plot{});
            break;
        case Kind::save_job:
            done.request.destination=files::available_name(q.destination,false,stop);
            sessions::save(q.destination,q.entries,stop);
            break;
        case Kind::create_sample: {
            auto sample=q.sample_options ? calibration_sample(q.settings,*q.sample_options) : calibration_sample(q.settings);
            done.request.destination=files::available_name(q.destination,false,stop);
            done.request.input_path=q.destination;
            sample.name=files::utf8_path(q.destination);
            done.loaded=std::make_shared<const Source>(std::move(sample));
            done.input=preview::code(done.loaded->text);
            done.drawing=drawing::prepare(*done.loaded,q.settings,{},stop);
            detail::check_cancel(stop);
            files::save_document(q.destination,done.loaded->text,false);
            break;
        }
        case Kind::save_input:
            if(!q.source)throw std::runtime_error("No input to save.");
            done.loaded=std::make_shared<const Source>(files::save_input(q.input_path,*q.source,q.edited,stop));
            done.input=preview::code(done.loaded->text);
            // Saving an invalid program is useful for incremental repairs.
            done.drawing=drawing::prepare(*done.loaded,q.settings);
            break;
        case Kind::open:
            done.loaded = std::make_shared<const Source>(files::load(q.input_path, stop));
            done.input = preview::code(done.loaded->text);
            done.drawing = drawing::prepare(*done.loaded,q.settings,{},stop);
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
            snapshot->before = drawing::prepare(*q.source,q.settings,{},stop);
            detail::check_cancel(stop);
            if (snapshot->result.success) {
                snapshot->output = preview::mapped_code(snapshot->result.output, snapshot->result.output_sources);
                snapshot->diff = preview::mapped_diff(q.source->text, snapshot->result.output, snapshot->result.output_sources);
                auto output_settings=q.settings;
                output_settings.convert_paths=false;
                output_settings.source_up=q.settings.override_up.value_or(q.settings.source_up);
                // Corrected drawing depths can cross the original threshold.
                output_settings.drawing_z_max=snapshot->result.drawing_max.value_or(q.settings.drawing_z_max);
                snapshot->after=drawing::prepare(Source{"Output",snapshot->result.output,"UTF-8",snapshot->result.output.size()},output_settings,snapshot->result.output_sources,stop);
            }
            detail::check_cancel(stop);
            snapshot->preparation_ms = elapsed(preparation);
            done.calculated = std::move(snapshot);
            break;
        }
        case Kind::export_gcode:
        case Kind::export_csv:
            if (!q.snapshot || !q.snapshot->source) throw std::runtime_error("No completed result to export.");
            done.request.destination=files::available_name(q.destination,q.kind==Kind::export_gcode,stop);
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
