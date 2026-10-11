#include "subdivision.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>
namespace lean::detail
{
namespace
{
std::string coordinate(double value)
{
    char buffer[512];
    const auto r = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::fixed);
    if (r.ec != std::errc{})
        throw Failure(0, "Cannot serialize generated XY.");
    return {buffer, r.ptr};
}
double written(double requested, const Settings &s)
{
    if (!std::isfinite(requested) || std::abs(requested) > max_coordinate)
        throw Failure(0, "Calculated grid Z exceeds finite coordinate limits.");
    if (s.minimum_z)
        requested = std::max(requested, std::ceil(*s.minimum_z * 10000) / 10000);
    if (s.maximum_z)
        requested = std::min(requested, std::floor(*s.maximum_z * 10000) / 10000);
    const auto text = number(requested);
    double z{};
    const auto r =
        std::from_chars(text.data(), text.data() + text.size(), z, std::chars_format::fixed);
    if (r.ec != std::errc{} || (s.minimum_z && z < *s.minimum_z) ||
        (s.maximum_z && z > *s.maximum_z))
        throw Failure(0, "Cannot serialize grid Z within limits.");
    return z;
}
void plain(const Line &line, std::size_t n)
{
    for (const auto &w : line.words)
        if (w.letter != 'X' && w.letter != 'Y' && w.letter != 'Z' && w.letter != 'F' &&
            w.letter != 'N' && !(w.letter == 'G' && w.value == 1))
            throw Failure(n, "A subdivided drawing move must contain only G1, XYZ, F, N and "
                             "comments. Put other commands on separate lines.");
}
void unique(std::vector<double> &cuts)
{
    std::sort(cuts.begin(), cuts.end());
    // Retain distinct representable crossings, even very close ones. A fixed
    // parameter tolerance could erase a narrow surface feature on a long move.
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
}
} // namespace
std::string segment_text(const Line &original, double x, double y, double z)
{
    std::string text = "G1 X" + coordinate(x) + " Y" + coordinate(y) + " Z" + number(z);
    if (const auto *f = find_word(original, 'F'))
        text += " " + std::string(original.text.substr(f->begin, f->end - f->begin));
    return text + " ; grid segment";
}
void subdivide_grid(const Program &source, const Settings &s, Result &r, std::stop_token stop)
{
    if (s.surface != Surface::grid || s.frequency != Frequency::continuous)
        return;
    const auto mesh = grid_triangles(s.grid);
    const auto corrected = parse(r.output, true, stop);
    std::string output;
    output.reserve(r.output.size());
    std::vector<Change> changes;
    std::vector<std::size_t> mapping;
    std::size_t ci = 0;
    std::string ending = "\n";
    for (const auto &line : source.lines)
        if (!line.ending.empty())
        {
            ending = line.ending;
            break;
        }
    const auto append = [&](const std::string &text, std::string_view e, std::size_t src) {
        if (mapping.size() >= 250000 || output.size() + text.size() + e.size() > max_input_bytes)
            throw Failure(src, "Subdivided output exceeds 250,000 lines or 32 MiB. Increase the "
                               "segment length or reduce grid/input size.");
        output += text;
        output += e;
        mapping.push_back(src);
    };
    for (std::size_t i = 0; i < source.lines.size(); ++i)
    {
        check_cancel(stop);
        const auto &line = source.lines[i];
        const auto &final = corrected.lines[i];
        const Change *change = ci < r.changes.size() && r.changes[ci].source_line == i + 1
                                   ? &r.changes[ci++]
                                   : nullptr;
        if (i && change && !change->omitted && change->drawing && (line.has_x || line.has_y))
        {
            const auto &before = source.lines[i - 1];
            if (!before.x || !before.y || !before.z || !line.x || !line.y || !line.z)
                throw Failure(i + 1, "Subdivision needs known source coordinates.");
            const double x0 = *before.x, y0 = *before.y, dx = *line.x - x0, dy = *line.y - y0;
            const auto point = [&](double t) {
                return std::pair{std::lerp(x0, *line.x, t), std::lerp(y0, *line.y, t)};
            };
            const auto requested = [&](double t) {
                const auto [x, y] = point(t);
                return s.override_down.value_or(std::lerp(*before.z, *line.z, t)) +
                       grid_offset(mesh, x, y);
            };
            auto cuts = grid_crossings(mesh, x0, y0, *line.x, *line.y);
            // Clamping adds slope breaks even within a single linear triangle.
            const auto boundaries = cuts;
            for (std::size_t j = 1; j < boundaries.size(); ++j)
            {
                const double a = boundaries[j - 1], b = boundaries[j], za = requested(a),
                             zb = requested(b);
                for (const auto limit : {s.minimum_z, s.maximum_z})
                    if (limit && za != zb)
                    {
                        const double t = a + (b - a) * (*limit - za) / (zb - za);
                        if (t > a && t < b)
                            cuts.push_back(t);
                    }
            }
            unique(cuts);
            if (s.subdivide)
            {
                const auto base = cuts;
                for (std::size_t j = 1; j < base.size(); ++j)
                {
                    check_cancel(stop);
                    const double count =
                        std::ceil(std::hypot(dx, dy) * (base[j] - base[j - 1]) / s.segment_length);
                    if (count > 250000)
                        throw Failure(i + 1, "Subdivision would exceed the output limit. Increase "
                                             "max segment length.");
                    const auto n = static_cast<std::size_t>(std::max(1.0, count));
                    if (cuts.size() + n > 250000)
                        throw Failure(i + 1, "Too many generated segments in one move.");
                    for (std::size_t k = 1; k < n; ++k)
                        cuts.push_back(std::lerp(base[j - 1], base[j],
                                                 static_cast<double>(k) / static_cast<double>(n)));
                }
                unique(cuts);
            }
            if (cuts.size() > 2)
                plain(line, i + 1);
            if (s.subdivide)
            {
                for (std::size_t j = 1; j < cuts.size(); ++j)
                {
                    const double a = cuts[j - 1], b = cuts[j], mid = (a + b) / 2;
                    double target = requested(mid);
                    if (s.minimum_z)
                        target = std::max(target, *s.minimum_z);
                    if (s.maximum_z)
                        target = std::min(target, *s.maximum_z);
                    const double start =
                        j == 1 ? corrected.lines[i - 1].z.value_or(written(requested(a), s))
                               : written(requested(a), s);
                    if (std::abs((start + written(requested(b), s)) / 2 - target) >
                        s.z_error + 1e-8)
                        throw Failure(
                            i + 1,
                            "Requested Z-error tolerance cannot be met at output precision.");
                }
            }
            for (std::size_t j = 1; j + 1 < cuts.size(); ++j)
            {
                check_cancel(stop);
                const double t = cuts[j];
                const auto [x, y] = point(t);
                const double z = requested(t), w = written(z, s);
                const bool clamp =
                    (s.minimum_z && z < *s.minimum_z) || (s.maximum_z && z > *s.maximum_z);
                append(segment_text(line, x, y, w), line.ending.empty() ? ending : line.ending,
                       i + 1);
                Change generated{
                    i + 1,  mapping.size(),
                    line.n, x,
                    y,      std::lerp(*before.z, *line.z, t),
                    z,      w,
                    true,   clamp,
                    true,   clamp ? "Grid segment / Z limit clamp" : "Grid surface segment"};
                generated.generated = true;
                generated.fraction = t;
                changes.push_back(std::move(generated));
                ++r.generated_moves;
                ++r.inserted;
                if (clamp)
                    ++r.clamped;
                r.drawing_min = std::min(r.drawing_min.value_or(w), w);
                r.drawing_max = std::max(r.drawing_max.value_or(w), w);
            }
        }
        append(std::string(final.text), final.ending, i + 1);
        if (change)
        {
            auto c = *change;
            c.output_line = mapping.size();
            changes.push_back(std::move(c));
        }
    }
    r.output = std::move(output);
    r.changes = std::move(changes);
    r.output_sources = std::move(mapping);
    if (r.generated_moves)
        r.diagnostics.push_back(
            {0, false,
             std::to_string(r.generated_moves) +
                 " drawing segments added at grid/clamp boundaries and requested subdivisions. "
                 "Original endpoints are retained; output lines now use explicit source mapping."});
}
void validate_subdivided(const Source &source, const Result &r, std::stop_token stop)
{
    const auto input = parse(source.text, true, stop), output = parse(r.output, true, stop);
    if (r.output_sources.size() != output.lines.size())
        throw Failure(0, "Invalid subdivision output mapping size.");
    Result collapsed;
    collapsed.skipped_lifts = r.skipped_lifts;
    std::size_t out = 0, ci = 0, generated = 0;
    std::string default_ending = "\n";
    for (const auto &line : input.lines)
        if (!line.ending.empty())
        {
            default_ending = line.ending;
            break;
        }
    for (std::size_t i = 0; i < input.lines.size(); ++i)
    {
        check_cancel(stop);
        if (out >= output.lines.size() || r.output_sources[out] != i + 1)
            throw Failure(i + 1, "Missing source line in subdivision mapping.");
        const auto &original = input.lines[i];
        double previous = 0;
        while (out + 1 < output.lines.size() && r.output_sources[out + 1] == i + 1)
        {
            if (!i || ci >= r.changes.size())
                throw Failure(i + 1, "Unexpected generated move.");
            const auto &c = r.changes[ci++];
            const auto &before = input.lines[i - 1];
            const auto &line = output.lines[out];
            if (!c.generated || !c.drawing || c.omitted || c.source_line != i + 1 ||
                c.output_line != out + 1 || !std::isfinite(c.fraction) || c.fraction <= previous ||
                c.fraction >= 1 || !before.x || !before.y || !original.x || !original.y ||
                !(original.has_x || original.has_y) || original.motion != 1)
                throw Failure(i + 1, "Invalid generated move report.");
            plain(original, i + 1);
            const double x = std::lerp(*before.x, *original.x, c.fraction),
                         y = std::lerp(*before.y, *original.y, c.fraction);
            if (c.x != x || c.y != y || line.x != x || line.y != y || line.z != c.written_z ||
                line.motion != 1 || line.text != segment_text(original, x, y, c.written_z) ||
                line.ending !=
                    (original.ending.empty() ? std::string_view(default_ending) : original.ending))
                throw Failure(i + 1, "Generated move changed XY geometry, feed, height, or text.");
            previous = c.fraction;
            ++out;
            ++generated;
        }
        if (ci < r.changes.size() && r.changes[ci].output_line == out + 1)
        {
            auto c = r.changes[ci++];
            if (c.source_line != i + 1 || c.generated)
                throw Failure(i + 1, "Invalid endpoint mapping.");
            c.output_line = i + 1;
            collapsed.changes.push_back(c);
        }
        collapsed.output += output.lines[out].text;
        collapsed.output += output.lines[out].ending;
        ++out;
    }
    if (out != output.lines.size() || ci != r.changes.size() || generated != r.generated_moves)
        throw Failure(0, "Unmatched subdivision lines or records.");
    validate_output(source, collapsed, stop);
}
} // namespace lean::detail
