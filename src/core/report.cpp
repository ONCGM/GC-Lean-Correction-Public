#include "correction.h"
#include "inspection.h"
#include "parser.h"

#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <algorithm>

namespace lean {
namespace {
std::string quote(std::string_view value)
{
    std::string out = "\"";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 0x20) {
            out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15];
        } else out += static_cast<char>(c);
    }
    return out + '"';
}

void optional(std::ostream& out, std::optional<double> value)
{
    if (value) out << *value;
    else out << "null";
}

void axis(std::ostream& out, const Axis& value)
{
    out << "{\"minimum\":" << value.minimum << ",\"maximum\":" << value.maximum
        << ",\"offset_min\":" << value.offset_min << ",\"offset_max\":" << value.offset_max << '}';
}
} // namespace

std::string make_report(const Source& source, const Settings& s, const Result& r, std::stop_token stop)
{
    if (!r.success) throw std::runtime_error("Only a successful calculation can be exported.");
    detail::check_cancel(stop);
    const auto counts = inspection_counts(r);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(17) << std::boolalpha;
    out << "{\n  \"schema_version\":3,\n  \"source\":" << quote(source.name)
        << ",\n  \"source_encoding\":" << quote(source.encoding)
        << ",\n  \"source_bytes\":" << source.byte_count
        << ",\n  \"source_lines\":" << r.line_count
        << ",\n  \"output_lines\":" << (r.output_sources.empty()?r.line_count:r.output_sources.size())
        << ",\n  \"output_encoding\":\"UTF-8 without BOM\",\n  \"settings\":{\n    \"x\":";
    axis(out, s.x);
    out << ",\n    \"y\":"; axis(out, s.y);
    out << ",\n    \"source_up\":" << s.source_up
        << ",\"drawing_z_max\":" << s.drawing_z_max
        << ",\n    \"override_up\":"; optional(out, s.override_up);
    out << ",\"override_down\":"; optional(out, s.override_down);
    out << ",\n    \"minimum_z\":"; optional(out, s.minimum_z);
    out << ",\"maximum_z\":"; optional(out, s.maximum_z);
    out << ",\n    \"frequency\":" << quote(s.frequency == Frequency::continuous ? "continuous_endpoints" : "pen_down_commands")
        << ",\n    \"assume_mm_absolute\":" << s.assume_mm_absolute
        << ",\n    \"skip_redundant_lifts\":" << s.skip_redundant_lifts
        << ",\n    \"surface\":" << quote(s.surface==Surface::smooth?"smooth_grid":s.surface==Surface::grid?"linear_grid":"plane")
        << ",\"subdivide\":" << s.subdivide << ",\"segment_length\":" << s.segment_length << ",\"z_error\":" << s.z_error;
    out << ",\n    \"outside\":" << quote(s.outside==Outside::ask?"ask":s.outside==Outside::inside_only?"inside_only":s.outside==Outside::edge?"edge":"slope")
        << ",\"protect_travel\":" << s.protect_travel << ",\"clearance\":" << s.clearance << ",\"contact_z\":" << s.contact_z
        << ",\"local_influence\":" << s.local_influence << ",\"smoothing\":" << s.smoothing;
    out << ",\n    \"preserve_arcs\":" << s.preserve_arcs
        << ",\"allow_arc_mismatch\":" << s.allow_arc_mismatch << ",\"arc_z_tolerance\":" << s.arc_z_tolerance;
    out << ",\n    \"convert_paths\":" << s.convert_paths << ",\"arc_tolerance\":" << s.arc_tolerance
        << ",\"servo_pen\":" << s.servo_pen << ",\"servo_up\":" << s.servo_up << ",\"servo_down\":" << s.servo_down;
    out << ",\n    \"drawing_feed\":"; optional(out,s.drawing_feed);
    out << ",\"travel_feed\":"; optional(out,s.travel_feed);
    out << ",\"lowering_feed\":"; optional(out,s.lowering_feed);
    out << ",\"lifting_feed\":"; optional(out,s.lifting_feed);
    out << ",\"z_speed_limit\":"; optional(out,s.z_speed_limit);
    out << ",\n    \"grid\":{\"rows\":"<<s.grid.rows<<",\"columns\":"<<s.grid.columns
        <<",\"xmin\":"<<s.grid.xmin<<",\"xmax\":"<<s.grid.xmax<<",\"ymin\":"<<s.grid.ymin<<",\"ymax\":"<<s.grid.ymax<<",\"pinned\":"<<s.grid.pinned<<",\"points\":[";
    for(std::size_t i=0;i<s.grid.points.size();++i){if(i)out<<',';const auto&p=s.grid.points[i];out<<"{\"nominal_x\":"<<p.nominal_x<<",\"nominal_y\":"<<p.nominal_y<<",\"x\":"<<p.x<<",\"y\":"<<p.y<<",\"offset\":"<<p.z<<",\"measured\":"<<p.measured<<",\"confirmed\":"<<p.confirmed<<'}';}
    out << "]}\n  },"
        << "\n  \"counts\":{\"replaced\":" << r.replaced << ",\"inserted\":" << r.inserted
        << ",\"clamped\":" << r.clamped << ",\"omitted_moves\":" << r.omitted
        << ",\"generated_moves\":"<<r.generated_moves
        << ",\"generated_xy_change_rows\":" << counts.generated_xy
        << ",\"generated_z_only_change_rows\":" << counts.generated_z_only
        << ",\"warning_messages\":" << counts.warnings
        << ",\"skipped_pen_lifts\":" << r.skipped_lifts.size() << "},\n  \"drawing_z_min\":";
    optional(out, r.drawing_min);
    out << ",\"drawing_z_max\":"; optional(out, r.drawing_max);
    out << ",\n  \"source_xy_bounds\":{\"x_min\":"; optional(out, r.x_min);
    out << ",\"x_max\":"; optional(out, r.x_max);
    out << ",\"y_min\":"; optional(out, r.y_min);
    out << ",\"y_max\":"; optional(out, r.y_max);
    out << '}';
    out << ",\n  \"source_z_levels\":[";
    for (std::size_t i = 0; i < r.source_z_levels.size(); ++i) {
        if (i) out << ',';
        out << r.source_z_levels[i];
    }
    out << "],\n  \"messages\":[";
    for (std::size_t i = 0; i < r.diagnostics.size(); ++i) {
        detail::check_cancel(stop);
        const auto& d = r.diagnostics[i];
        if (i) out << ',';
        out << "\n    {\"source_line\":" << d.line << ",\"error\":" << d.error
            << ",\"severity\":" << quote(d.error ? "error" : d.warning ? "warning" : "note")
            << ",\"message\":" << quote(d.message) << '}';
    }
    out << "\n  ],\n  \"skipped_pen_lifts\":[";
    const auto mapped=[&](std::size_t source_line){return r.output_sources.empty()?source_line:static_cast<std::size_t>(std::upper_bound(r.output_sources.begin(),r.output_sources.end(),source_line)-r.output_sources.begin());};
    for (std::size_t i = 0; i < r.skipped_lifts.size(); ++i) {
        const auto& cycle = r.skipped_lifts[i];
        if (i) out << ',';
        out << "\n    {\"source_lift_line\":" << cycle.lift_line << ",\"source_lower_line\":" << cycle.lower_line
            << ",\"output_lift_line\":" << mapped(cycle.lift_line) << ",\"output_lower_line\":" << mapped(cycle.lower_line)
            << ",\"x\":" << cycle.x << ",\"y\":" << cycle.y << ",\"lowering_omitted\":" << cycle.lower_omitted << '}';
    }
    out << "\n  ],\n  \"output_source_lines\":[";
    for(std::size_t i=0;i<r.output_sources.size();++i){if(i)out<<',';out<<r.output_sources[i];}
    out << "],\n  \"changes\":[";
    for (std::size_t i = 0; i < r.changes.size(); ++i) {
        detail::check_cancel(stop);
        const auto& c = r.changes[i];
        if (i) out << ',';
        out << "\n    {\"source_line\":" << c.source_line << ",\"output_line\":" << c.output_line
            << ",\"source_n\":";
        if (c.source_n) out << *c.source_n; else out << "null";
        out << ",\"x\":"; optional(out, c.x);
        out << ",\"y\":"; optional(out, c.y);
        out << ",\"original_z\":" << c.original_z << ",\"requested_z\":" << c.requested_z
            << ",\"written_z\":" << c.written_z << ",\"inserted\":" << c.inserted
            << ",\"clamped\":" << c.clamped << ",\"drawing\":" << c.drawing
            << ",\"omitted\":" << c.omitted << ",\"generated\":"<<c.generated<<",\"z_only\":"<<c.z_only<<",\"move_fraction\":"<<c.fraction<<",\"reason\":" << quote(c.reason) << '}';
    }
    out << "\n  ],\n  \"feed_changes\":[";
    for(std::size_t i=0;i<r.feed_changes.size();++i) {
        detail::check_cancel(stop);
        const auto& c=r.feed_changes[i];if(i)out<<',';
        out << "\n    {\"source_line\":" << c.source_line << ",\"output_line\":" << c.output_line
            << ",\"category\":" << quote(c.category) << ",\"original_modal_feed\":";
        optional(out,c.original_feed);out << ",\"written_modal_feed\":";optional(out,c.written_feed);
        out << ",\"rapid_converted\":" << c.rapid_converted << ",\"z_limited\":" << c.z_limited
            << ",\"restored\":" << c.restored << '}';
    }
    return out.str() + "\n  ]\n}\n";
}
} // namespace lean
