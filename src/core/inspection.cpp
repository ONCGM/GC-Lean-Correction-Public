#include "inspection.h"
#include "parser.h"
#include <array>
#include <charconv>
#include <limits>
#include <stdexcept>

namespace lean {
InspectionCounts inspection_counts(const Result& r)
{
    InspectionCounts counts;
    if (r.success) for (const auto& c : r.changes) {
        if (c.generated) ++(c.z_only ? counts.generated_z_only : counts.generated_xy);
        counts.omitted += c.omitted;
        counts.clamped += c.clamped;
    }
    for (const auto& d : r.diagnostics) {
        counts.errors += d.error;
        counts.warnings += d.warning && !d.error;
    }
    return counts;
}
namespace {
std::string cell(std::string_view value)
{
    std::string out = "\"";
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first != std::string_view::npos && std::string_view("=+-@").find(value[first]) != std::string_view::npos)
        out += '\'';
    for (const char c : value) { if (c == '"') out += '"'; out += c; }
    return out + '"';
}
std::string decimal(std::optional<double> v)
{
    if (!v) return {};
    char buffer[64];
    const auto converted = std::to_chars(buffer, buffer + sizeof(buffer), *v,
        std::chars_format::general, std::numeric_limits<double>::max_digits10);
    if (converted.ec != std::errc{}) throw std::runtime_error("Cannot format CSV number.");
    return {buffer, converted.ptr};
}
}
std::string make_csv(const Source& source, const Result& r, std::stop_token stop)
{
    if (!r.success) throw std::runtime_error("Calculate successfully before exporting CSV.");
    std::string out = "source,row_type,source_line,output_line,source_n,x,y,original_z,requested_z,written_z,inserted,clamped,drawing,omitted,generated,z_only,move_fraction,category,original_feed,written_feed,rapid_converted,z_limited,restored,severity,description\r\n";
    using Row = std::array<std::string, 25>;
    const auto append = [&](Row row) {
        detail::check_cancel(stop);
        row[0] = cell(source.name);
        for (std::size_t i = 0; i < row.size(); ++i) { if (i) out += ','; out += row[i]; }
        out += "\r\n";
    };
    for (const auto& c : r.changes) {
        Row row{};
        row[1] = "change"; row[2] = std::to_string(c.source_line); row[3] = std::to_string(c.output_line);
        row[4] = c.source_n ? std::to_string(*c.source_n) : "";
        row[5] = decimal(c.x); row[6] = decimal(c.y);
        row[7] = decimal(c.original_z); row[8] = decimal(c.requested_z); row[9] = decimal(c.written_z);
        row[10] = c.inserted ? "true" : "false"; row[11] = c.clamped ? "true" : "false";
        row[12] = c.drawing ? "true" : "false"; row[13] = c.omitted ? "true" : "false";
        row[14] = c.generated ? "true" : "false"; row[15] = c.z_only ? "true" : "false";
        row[16] = decimal(c.fraction); row[24] = cell(c.reason);
        append(std::move(row));
    }
    for (const auto& f : r.feed_changes) {
        Row row{}; row[1] = "feed"; row[2] = std::to_string(f.source_line); row[3] = std::to_string(f.output_line);
        row[17] = cell(f.category); row[18] = decimal(f.original_feed); row[19] = decimal(f.written_feed);
        row[20] = f.rapid_converted ? "true" : "false"; row[21] = f.z_limited ? "true" : "false";
        row[22] = f.restored ? "true" : "false";
        append(std::move(row));
    }
    for (const auto& d : r.diagnostics) {
        Row row{}; row[1] = "diagnostic"; row[2] = std::to_string(d.line);
        row[23] = d.error ? "error" : d.warning ? "warning" : "note"; row[24] = cell(d.message);
        append(std::move(row));
    }
    detail::check_cancel(stop);
    return out;
}
}
