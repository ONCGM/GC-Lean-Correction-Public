#include "correction.h"
#include "parser.h"
#include "optimization.h"
#include "subdivision.h"
#include "planner.h"
#include "compatibility.h"
#include "feeds.h"
#include "arcs.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace lean {
namespace {
void valid_number(double value, const char* label)
{
    if (!std::isfinite(value) || std::abs(value) > max_coordinate)
        throw detail::Failure(0, std::string(label) + " must be finite and within +/-1e9.");
}

void validate_settings_impl(const Settings& s)
{
    for (const auto& f : {s.drawing_feed,s.travel_feed,s.lowering_feed,s.lifting_feed,s.z_speed_limit})
        if(f && (!std::isfinite(*f) || *f<0.0001 || *f>1e9))
            throw detail::Failure(0,"Enabled feeds and Z speed limit must be 0.0001..1e9 mm/min.");
    if(s.preserve_arcs && s.convert_paths)
        throw detail::Failure(0,"Choose native arcs or linear path conversion, not both.");
    if(!std::isfinite(s.arc_z_tolerance) || s.arc_z_tolerance<0.0001 || s.arc_z_tolerance>10)
        throw detail::Failure(0,"Native arc Z tolerance must be 0.0001..10 mm.");
    if (!std::isfinite(s.arc_tolerance) || s.arc_tolerance < 0.000001 || s.arc_tolerance > 10)
        throw detail::Failure(0, "Arc XY tolerance must be 0.000001..10 mm.");
    if (!std::isfinite(s.servo_up) || !std::isfinite(s.servo_down) ||
        s.servo_up < 0 || s.servo_up > 360 || s.servo_down < 0 || s.servo_down > 360 ||
        s.servo_up == s.servo_down)
        throw detail::Failure(0, "Servo up/down values must be distinct and within 0..360.");
    validate_grid(s.grid);
    valid_number(s.clearance,"Clearance");valid_number(s.contact_z,"Contact reference");
    if(s.clearance<0 || !std::isfinite(s.smoothing) || s.smoothing<0 || s.smoothing>1)
        throw detail::Failure(0,"Clearance must be nonnegative and smoothing must be 0..1.");
    if(!std::isfinite(s.segment_length)||s.segment_length<0.000001||s.segment_length>1e9||!std::isfinite(s.z_error)||s.z_error<0.0001||s.z_error>1e9)
        throw detail::Failure(0,"Subdivision length must be 0.000001..1e9 mm and Z error 0.0001..1e9 mm.");
    for (const auto& axis : {s.x, s.y}) {
        valid_number(axis.minimum, "Area minimum");
        valid_number(axis.maximum, "Area maximum");
        valid_number(axis.offset_min, "Offset");
        valid_number(axis.offset_max, "Offset");
        if (axis.maximum <= axis.minimum)
            throw detail::Failure(0, "Each calibration maximum must exceed its minimum.");
    }
    valid_number(s.source_up, "Source pen-up Z");
    valid_number(s.drawing_z_max, "Drawing Z threshold");
    if (s.drawing_z_max >= s.source_up - 0.001)
        throw detail::Failure(0, "Drawing Z threshold must be below the source pen-up Z.");
    for (const auto& value : {s.override_up, s.override_down, s.minimum_z, s.maximum_z})
        if (value) valid_number(*value, "Height/limit");
    if (s.override_up && s.override_down && *s.override_up <= *s.override_down)
        throw detail::Failure(0, "Pen-up override must exceed the pen-down override.");
    if (s.minimum_z && s.maximum_z &&
        std::ceil(*s.minimum_z * 10000) > std::floor(*s.maximum_z * 10000))
        throw detail::Failure(0, "Z limits have no valid value at four-decimal output precision.");
}

bool inside(double x, double y, const Settings& s)
{
    if(s.surface==Surface::grid) return x>=s.grid.xmin && x<=s.grid.xmax && y>=s.grid.ymin && y<=s.grid.ymax;
    return x >= s.x.minimum && x <= s.x.maximum &&
           y >= s.y.minimum && y <= s.y.maximum;
}

enum class Pen { up, down };

Pen classify(double z, const Settings& s, std::size_t line)
{
    if (std::abs(z - s.source_up) < 0.001) return Pen::up;
    if (z <= s.drawing_z_max) return Pen::down;
    throw detail::Failure(line, "Source Z " + number(z) +
        " is neither pen-up nor at/below the drawing threshold. Adjust the source pen-height profile.");
}

void extend(std::optional<double>& low, std::optional<double>& high, double value)
{
    low = low ? std::min(*low, value) : value;
    high = high ? std::max(*high, value) : value;
}

double serialized_z(double requested, const Settings& settings)
{
    valid_number(requested, "Calculated Z");
    // Move limits inward to the representable output grid before rounding.
    // Otherwise, e.g. rounding -1.23455 to -1.2346 could violate a lower limit.
    double value = requested;
    if (settings.minimum_z)
        value = std::max(value, std::ceil(*settings.minimum_z * 10000) / 10000);
    if (settings.maximum_z)
        value = std::min(value, std::floor(*settings.maximum_z * 10000) / 10000);
    const auto text = number(value);
    double written{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                       written, std::chars_format::fixed);
    if (parsed.ec != std::errc{} ||
        (settings.minimum_z && written < *settings.minimum_z) ||
        (settings.maximum_z && written > *settings.maximum_z))
        throw detail::Failure(0, "Could not serialize Z within the selected limits.");
    return written;
}
} // namespace

Settings example_settings()
{
    Settings s;
    s.x = {0, 120, 0, -2};
    s.y = {0, 250, 0, -0.5};
    s.source_up = 2;
    s.drawing_z_max = -11.5;
    s.minimum_z = -15;
    return s;
}

void validate_settings(const Settings& settings) { validate_settings_impl(settings); }

double plane_offset(double x, double y, const Settings& s)
{
    return s.x.offset_min + (s.x.offset_max - s.x.offset_min) *
        ((x - s.x.minimum) / (s.x.maximum - s.x.minimum)) +
        s.y.offset_min + (s.y.offset_max - s.y.offset_min) *
        ((y - s.y.minimum) / (s.y.maximum - s.y.minimum));
}

Result calculate(const Source& source, const Settings& settings, std::stop_token stop)
{
    Result result;
    try {
        detail::check_cancel(stop);
        validate_settings(settings);
        if (detail::feeds_enabled(settings)) return detail::with_feeds(source,settings,stop);
        if (settings.preserve_arcs) return detail::native_arcs(source,settings,stop);
        if (settings.convert_paths || settings.servo_pen)
            return detail::compatible(source, settings, stop);
        if(settings.surface!=Surface::plane && !corners_confirmed(settings.grid))
            throw detail::Failure(0,"Inspect and confirm all four grid corners before calculating.");
        if(settings.outside!=Outside::ask || settings.protect_travel || settings.surface==Surface::smooth)
            return detail::plan(source,settings,stop);
        const auto mesh=settings.surface==Surface::grid?grid_triangles(settings.grid):std::vector<Triangle>{};
        const auto program = detail::parse(source.text, settings.assume_mm_absolute, stop);
        result.line_count = program.lines.size();
        result.diagnostics = program.diagnostics;
        if (program.assumed_mm)
            result.diagnostics.push_back({0, false, "Import assumption used: millimeters where G21 was omitted."});
        if (program.assumed_absolute)
            result.diagnostics.push_back({0, false, "Import assumption used: absolute coordinates where G90 was omitted."});
        result.diagnostics.push_back({0, false,
            "Calibration must use the same work coordinate frame as this file. Pen-up clearance is not checked."});
        result.diagnostics.push_back({0, false,
            "Original duration/line-count comments are retained as source metadata, not recalculated estimates."});
        result.output.reserve(source.text.size());
        std::optional<double> previous_x, previous_y, emitted_z;
        std::optional<Pen> previous_pen;
        for (std::size_t i = 0; i < program.lines.size(); ++i) {
            detail::check_cancel(stop);
            const auto& line = program.lines[i];
            const auto line_number = i + 1;
            std::string rewritten(line.text);
            if (line.moves) {
                if (line.x) extend(result.x_min, result.x_max, *line.x);
                if (line.y) extend(result.y_min, result.y_max, *line.y);
                if (!line.z)
                    throw detail::Failure(line_number, "Motion has unknown source Z; establish the pen height first.");
                const auto pen = classify(*line.z, settings, line_number);
                if ((line.has_x || line.has_y) && line.has_z &&
                    (!previous_pen || *previous_pen != pen))
                    throw detail::Failure(line_number,
                        "Combined XY and pen-up/down transition is unsupported. Use a separate lift/lower command.");
                if (line.has_z) {
                    if (std::find(result.source_z_levels.begin(), result.source_z_levels.end(), *line.z) ==
                        result.source_z_levels.end()) {
                        if (result.source_z_levels.size() < 100)
                            result.source_z_levels.push_back(*line.z);
                    }
                }
                const bool drawing = pen == Pen::down;
                if (drawing) {
                    if (!line.x || !line.y)
                        throw detail::Failure(line_number, "Drawing needs known X and Y; initial coordinates are not assumed zero. Establish the intended X and Y while the pen is up before lowering; no XY repair was applied.");
                    if (line.motion == 0)
                        throw detail::Failure(line_number, "Rapid G0 while pen-down is unsupported; lift before rapid travel.");
                    if (!inside(*line.x, *line.y, settings) ||
                        ((line.has_x || line.has_y) && previous_pen == Pen::down &&
                         (!previous_x || !previous_y || !inside(*previous_x, *previous_y, settings))))
                        throw detail::Failure(line_number,
                            "Drawing leaves the calibration rectangle. Enlarge/recalibrate it; outside-area correction is not implemented.");
                }
                const bool correct_drawing = drawing &&
                    (line.has_z || settings.frequency == Frequency::continuous);
                const bool correct_up = !drawing && line.has_z && settings.override_up.has_value();
                if (correct_drawing || correct_up) {
                    const double base = drawing ? settings.override_down.value_or(*line.z)
                                                : *settings.override_up;
                    const double requested = base +
                        (drawing ? (settings.surface==Surface::grid?grid_offset(mesh,*line.x,*line.y):plane_offset(*line.x, *line.y, settings)) : 0);
                    const double written = serialized_z(requested, settings);
                    const bool clamped =
                        (settings.minimum_z && requested < *settings.minimum_z) ||
                        (settings.maximum_z && requested > *settings.maximum_z);
                    const auto* word = detail::find_word(line, 'Z');
                    const auto z_word = "Z" + number(written);
                    if (word) {
                        rewritten.replace(word->begin, word->end - word->begin, z_word);
                    } else {
                        rewritten.insert(line.insert_at, " " + z_word);
                    }
                    // Report every evaluated drawing endpoint, including zero
                    // offsets, so the requested/written heights stay inspectable.
                    result.changes.push_back({line_number, line_number, line.n,
                        line.x, line.y, *line.z, requested, written, !word,
                        clamped, drawing,
                        clamped ? "Z limit clamp" : (drawing ? (settings.surface==Surface::grid?"Grid correction":"Plane correction") : "Pen-up override")});
                    result.inserted += word ? 0 : 1;
                    result.replaced += word ? 1 : 0;
                    result.clamped += clamped ? 1 : 0;
                    emitted_z = written;
                } else if (line.has_z) {
                    emitted_z = line.z;
                }
                if (drawing && emitted_z)
                    extend(result.drawing_min, result.drawing_max, *emitted_z);
                previous_x = line.x; previous_y = line.y; previous_pen = pen;
            }
            result.output += rewritten;
            result.output += line.ending;
        }
        if (!result.drawing_min)
            throw detail::Failure(0, "No drawing moves match the source pen-height profile.");
        detail::optimize_lifts(program, settings, result, stop);
        detail::subdivide_grid(program, settings, result, stop);
        if (result.clamped)
            result.diagnostics.push_back({0, false, std::to_string(result.clamped) +
                " endpoints were clamped. Review their source/output lines in Changes before exporting."});
        detail::check_cancel(stop);
        // A second modal replay verifies the emitted path rather than assuming
        // that string edits preserved the motion correctly.
        validate_output(source, result, stop);
        result.success = true;
    } catch (const detail::Failure& error) {
        result.cancelled = stop.stop_requested();
        result.diagnostics.push_back({error.line, true, error.what()});
        result.output.clear();
    } catch (const std::exception& error) {
        result.diagnostics.push_back({0, true, error.what()});
        result.output.clear();
    }
    return result;
}

void validate_output(const Source& source, const Result& result, std::stop_token stop)
{
    if (result.feed_settings) { detail::validate_feeds(source,result,stop); return; }
    if (result.native_arc_settings) { detail::validate_native_arcs(source,result,stop); return; }
    if (result.compatibility_settings) { detail::validate_compatible(source, result, stop); return; }
    if(result.planned) {detail::validate_plan(source,result,stop);return;}
    if(!result.output_sources.empty()) { detail::validate_subdivided(source,result,stop); return; }
    const auto input = detail::parse(source.text, true, stop);
    const auto output = detail::parse(result.output, true, stop);
    const auto allowed_omissions = detail::permitted_omissions(input, result, stop);
    if (input.lines.size() != output.lines.size())
        throw std::runtime_error("Output validation failed: text-line mapping changed.");
    std::size_t change_index = 0;
    std::optional<double> expected_z;
    for (std::size_t i = 0; i < input.lines.size(); ++i) {
        detail::check_cancel(stop);
        const auto& before = input.lines[i];
        const auto& after = output.lines[i];
        if (before.x != after.x || before.y != after.y ||
            before.motion != after.motion || before.ending != after.ending)
            throw std::runtime_error("Output validation failed: XY, motion, or line endings changed.");
        std::string expected(before.text);
        if (change_index < result.changes.size() && result.changes[change_index].source_line == i + 1) {
            const auto& change = result.changes[change_index++];
            if (change.output_line != i + 1 || !std::isfinite(change.written_z))
                throw std::runtime_error("Output validation failed: invalid report mapping.");
            if (change.omitted) {
                if (!allowed_omissions[i] || !expected_z || change.written_z != *expected_z)
                    throw std::runtime_error("Output validation failed: invalid omitted motion.");
                expected = detail::without_axes(before);
            } else {
                if (allowed_omissions[i]) throw std::runtime_error("Output validation failed: missing omitted motion.");
                const auto* word = detail::find_word(before, 'Z');
                const auto z_word = "Z" + number(change.written_z);
                if (word) expected.replace(word->begin, word->end - word->begin, z_word);
                else expected.insert(before.insert_at, " " + z_word);
                expected_z = change.written_z;
            }
        } else if (before.has_z) {
            if (allowed_omissions[i]) throw std::runtime_error("Output validation failed: missing skipped-line report.");
            expected_z = before.z;
        }
        if (allowed_omissions[i] && (after.has_x || after.has_y || after.has_z))
            throw std::runtime_error("Output validation failed: omitted axis remains.");
        if (expected != after.text || after.z != expected_z)
            throw std::runtime_error("Output validation failed: unexpected text or emitted Z.");
    }
    if (change_index != result.changes.size())
        throw std::runtime_error("Output validation failed: unmatched report entries.");
}
} // namespace lean
