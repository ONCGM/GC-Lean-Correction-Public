#include "planner.h"
#include "optimization.h"
#include "surface.h"
#include <algorithm>
#include <charconv>
#include <cmath>
namespace lean::detail
{
namespace
{
double serialize(double z, const Settings &s)
{
    if (!std::isfinite(z) || std::abs(z) > max_coordinate)
        throw Failure(0, "Calculated Z exceeds coordinate limits.");
    if (s.minimum_z)
        z = std::max(z, std::ceil(*s.minimum_z * 10000) / 10000);
    if (s.maximum_z)
        z = std::min(z, std::floor(*s.maximum_z * 10000) / 10000);
    const auto str = number(z);
    double out{};
    std::from_chars(str.data(), str.data() + str.size(), out);
    return out;
}
std::string decimal(double v)
{
    char b[512];
    const auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::fixed);
    if (r.ec != std::errc{})
        throw Failure(0, "Coordinate formatting failed.");
    return {b, r.ptr};
}
std::string anchor(const Line &l, double z)
{
    std::string out(l.text);
    const auto *w = find_word(l, 'Z');
    if (w)
        out.replace(w->begin, w->end - w->begin, "Z" + number(z));
    else
        out.insert(l.insert_at, " Z" + number(z));
    return out;
}
void plain(const Line &l, std::size_t n)
{
    for (const auto &w : l.words)
        if (w.letter != 'X' && w.letter != 'Y' && w.letter != 'Z' && w.letter != 'F' &&
            w.letter != 'N' && !(w.letter == 'G' && (w.value == 0 || w.value == 1)))
            throw Failure(n, "Split/clearance moves need G0/G1, XYZ, F, N and comments only; put "
                             "other commands on separate lines.");
}
std::string generated(const Line &l, const Change &c)
{
    std::string out = "G" + std::to_string(l.motion.value_or(1));
    if (!c.z_only)
        out += " X" + decimal(*c.x) + " Y" + decimal(*c.y);
    out += " Z" + number(c.written_z);
    if (const auto *f = find_word(l, 'F'))
        out += " " + std::string(l.text.substr(f->begin, f->end - f->begin));
    return out + (c.z_only ? " ; surface Z transition" : " ; surface segment");
}
} // namespace
Result plan(const Source &source, const Settings &s, std::stop_token stop)
{
    Result r;
    r.planned = true;
    const auto p = parse(source.text, s.assume_mm_absolute, stop, s.preserve_arcs);
    r.line_count = p.lines.size();
    r.diagnostics = p.diagnostics;
    SurfaceModel surface(s, stop);
    if (s.surface == Surface::smooth)
        r.diagnostics.push_back(
            {0, false,
             "Smooth fit residuals: maximum " + number(surface.residual_max, 7) + " mm; RMS " +
                 number(surface.residual_rms, 7) + " mm. Stored measurements unchanged."});
    if (p.assumed_mm)
        r.diagnostics.push_back(
            {0, false, "Import assumption used: millimeters where G21 was omitted."});
    if (p.assumed_absolute)
        r.diagnostics.push_back(
            {0, false, "Import assumption used: absolute coordinates where G90 was omitted."});
    r.diagnostics.push_back(
        {0, false,
         s.protect_travel ? "Travel protection uses the contact reference plus clearance and "
                            "conservative surface bounds. Review any unmet-clearance lines."
                          : "Pen-up clearance is not checked."});
    r.diagnostics.push_back({0, false,
                             "Calibration must use the same work coordinate frame. Source "
                             "duration/line-count comments are not recalculated."});
    std::string ending = "\n";
    for (const auto &l : p.lines)
        if (!l.ending.empty())
        {
            ending = l.ending;
            break;
        }
    const auto append = [&](std::string_view text, std::string_view e, std::size_t n) {
        if (r.output_sources.size() >= 250000 ||
            r.output.size() + text.size() + e.size() > max_input_bytes)
            throw Failure(n, "Planned output exceeds 250,000 lines or 32 MiB.");
        r.output += text;
        r.output += e;
        r.output_sources.push_back(n);
    };
    std::optional<double> emitted, feed, held_correction;
    std::optional<bool> previous_down;
    // Preserve the existing same-coordinate lift optimization through a source-sized
    // endpoint pass, then keep its omission decisions during expanded planning.
    Result optimized;
    if (s.skip_redundant_lifts)
    {
        for (std::size_t i = 0; i < p.lines.size(); ++i)
        {
            check_cancel(stop);
            const auto &l = p.lines[i];
            std::string text(l.text);
            if (l.moves && l.z && l.x && l.y &&
                (l.has_z || (*l.z <= s.drawing_z_max && s.frequency == Frequency::continuous)))
            {
                const bool down = *l.z <= s.drawing_z_max;
                const double target =
                    down ? s.override_down.value_or(*l.z) + surface.offset(*l.x, *l.y)
                         : s.override_up.value_or(*l.z);
                const double w = serialize(target, s);
                text = anchor(l, w);
                optimized.changes.push_back({i + 1, i + 1, l.n, l.x, l.y, *l.z, target, w, false,
                                             false, down, "Correction"});
            }
            optimized.output += text;
            optimized.output += l.ending;
        }
        optimize_lifts(p, s, optimized, stop);
        r.skipped_lifts = optimized.skipped_lifts;
    }
    const auto omitted = permitted_omissions(p, r, stop);
    for (std::size_t i = 0; i < p.lines.size(); ++i)
    {
        check_cancel(stop);
        const auto &l = p.lines[i];
        const std::size_t n = i + 1;
        if (const auto *f = find_word(l, 'F'))
            feed = f->value;
        if (!l.moves)
        {
            append(l.text, l.ending, n);
            continue;
        }
        if (!l.z)
            throw Failure(n, "Motion has unknown source Z; establish pen height first.");
        const bool up = std::abs(*l.z - s.source_up) < 0.001, down = *l.z <= s.drawing_z_max;
        if (!up && !down)
            throw Failure(n, "Source Z is neither pen-up nor at/below drawing threshold.");
        if ((l.has_x || l.has_y || l.arc) && l.has_z && (!previous_down || down != *previous_down))
            throw Failure(n, "Combined XY and pen-up/down transition is unsupported. Use separate "
                             "lift/lower commands.");
        if (down && (!l.x || !l.y))
            throw Failure(n, "Drawing needs known X and Y. Establish the intended X and Y while the pen is up before lowering; no XY repair was applied.");
        if (down && l.motion == 0)
            throw Failure(n, "Rapid G0 while pen-down is unsupported.");
        if (l.x)
        {
            r.x_min = std::min(r.x_min.value_or(*l.x), *l.x);
            r.x_max = std::max(r.x_max.value_or(*l.x), *l.x);
        }
        if (l.y)
        {
            r.y_min = std::min(r.y_min.value_or(*l.y), *l.y);
            r.y_max = std::max(r.y_max.value_or(*l.y), *l.y);
        }
        if (l.has_z && r.source_z_levels.size() < 100 &&
            std::find(r.source_z_levels.begin(), r.source_z_levels.end(), *l.z) ==
                r.source_z_levels.end())
            r.source_z_levels.push_back(*l.z);
        const auto record = [&](double requested, double x, double y, double t, bool gen,
                                bool stationary, std::string reason) {
            const double w = serialize(requested, s);
            const bool clamp = (s.minimum_z && requested < *s.minimum_z) ||
                               (s.maximum_z && requested > *s.maximum_z);
            Change c{n,
                     r.output_sources.size() + 1,
                     l.n,
                     x,
                     y,
                     *l.z,
                     requested,
                     w,
                     gen || !l.has_z,
                     clamp,
                     down,
                     std::move(reason)};
            c.generated = gen;
            c.fraction = t;
            c.z_only = stationary;
            if (!gen)
            {
                c.x = l.x;
                c.y = l.y;
            }
            else if (stationary && t == 0 && i)
            {
                c.x = p.lines[i - 1].x;
                c.y = p.lines[i - 1].y;
            }
            if (clamp)
                c.reason += " / Z limit clamp";
            if (gen)
            {
                plain(l, n);
                if (l.motion == 1 && (!feed || *feed <= 0))
                    throw Failure(n, "Generated G1 motion needs a positive source F feed. Set a "
                                     "feed before this move.");
                append(generated(l, c), l.ending.empty() ? std::string_view(ending) : l.ending, n);
                ++r.generated_moves;
            }
            r.changes.push_back(c);
            c.inserted ? ++r.inserted : ++r.replaced;
            if (clamp)
                ++r.clamped;
            emitted = w;
            if (down)
            {
                r.drawing_min = std::min(r.drawing_min.value_or(w), w);
                r.drawing_max = std::max(r.drawing_max.value_or(w), w);
            }
            return w;
        };
        if (omitted[i])
        {
            if (!emitted)
                throw Failure(n, "Skipped lift has no held height.");
            Change c{n,        r.output_sources.size() + 1,
                     l.n,      l.x,
                     l.y,      *l.z,
                     *emitted, *emitted,
                     false,    false,
                     down,     "Redundant pen motion skipped"};
            c.omitted = true;
            r.changes.push_back(c);
            ++r.omitted;
            append(without_axes(l), l.ending, n);
            previous_down = down;
            continue;
        }
        if(l.arc) {
            if(!i || !p.lines[i-1].z || !emitted)
                throw Failure(n,"Native arc needs an established source and emitted Z before the move.");
            const double source_start=*p.lines[i-1].z;
            if((std::abs(source_start-s.source_up)<0.001)!=up)
                throw Failure(n,"An arc cannot combine XY and a pen-up/down transition; use a separate lift/lower.");
            const auto b=l.arc->bounds();
            r.x_min=std::min(*r.x_min,b[0]);r.x_max=std::max(*r.x_max,b[1]);
            r.y_min=std::min(*r.y_min,b[2]);r.y_max=std::max(*r.y_max,b[3]);
            if(!down && !s.protect_travel && !s.override_up) {
                append(l.text,l.ending,n);
                if(l.has_z)emitted=l.z;
                previous_down=down;
                continue;
            }
            const double requested=down ? s.override_down.value_or(*l.z)+surface.offset(*l.x,*l.y) :
                (s.protect_travel ? std::max(s.override_up.value_or(*l.z),*emitted) : s.override_up.value_or(*l.z));
            const double written=serialize(requested,s);
            bool accepted=true;
            if(down || s.protect_travel) {
                const auto match=match_arc(*l.arc,surface,s,source_start,*l.z,*emitted,written,down,stop);
                accepted=match.matched;
                if(!accepted) {
                    const std::string reason="Native arc cannot match calibration: "+match.reason+
                        "; observed "+number(std::max(0.,match.observed),6)+" mm; allowed Z error "+number(s.arc_z_tolerance,6)+" mm.";
                    if(!down)throw Failure(n,"Native travel arc clearance cannot be certified. Lift higher before the arc or review travel settings. The drawing-mismatch toggle does not waive clearance.");
                    if(!s.allow_arc_mismatch)throw Failure(n,reason+" Enable Continue when arc Z cannot match calibration to retain the original circle with endpoint-only Z correction.");
                    r.diagnostics.push_back({n,false,"ARC Z MISMATCH ACCEPTED: "+reason+" Original G2/G3 and XY/I/J/R retained; only endpoint Z is corrected.",true});
                } else r.diagnostics.push_back({n,false,"Native arc retained: full-path "+std::string(down?"Z error":"clearance deficit")+
                    " bound "+number(match.bound,6)+" mm. XY/I/J/R unchanged."});
            }
            // One source arc remains one emitted arc. Never subdivide it into XY chords.
            if(down || s.protect_travel || s.override_up || l.has_z) {
                const double w=record(requested,*l.x,*l.y,1,false,false,
                    down?(accepted?"Native arc Z correction":"Native arc Z correction / mismatch accepted"):"Native travel arc Z");
                append(anchor(l,w),l.ending,n);
            } else append(l.text,l.ending,n);
            previous_down=down;
            continue;
        }
        const bool xy = l.has_x || l.has_y;
        const bool known_start = i && p.lines[i - 1].x && p.lines[i - 1].y;
        const double x = l.x.value_or(0), y = l.y.value_or(0),
                     x0 = known_start ? *p.lines[i - 1].x : x,
                     y0 = known_start ? *p.lines[i - 1].y : y;
        const double base = down ? s.override_down.value_or(*l.z) : s.override_up.value_or(*l.z);
        std::optional<double> final_z;
        if (down)
        {
            if (!surface.inside(x, y) || (known_start && !surface.inside(x0, y0)))
                r.diagnostics.push_back({n, false,
                                         "Outside-area policy applied to drawing; review boundary "
                                         "transitions in Changes."});
            if (l.has_z || !held_correction)
                held_correction = surface.offset(x, y);
            if (xy && known_start)
            {
                const auto cuts = surface.crossings(x0, y0, x, y);
                const auto point = [&](double t) {
                    return std::pair{std::lerp(x0, x, t), std::lerp(y0, y, t)};
                };
                for (std::size_t j = 1; j < cuts.size(); ++j)
                {
                    const double a = cuts[j - 1], b = cuts[j];
                    const auto [rx, ry] = point((a + b) / 2);
                    if (s.frequency == Frequency::pen_down && s.outside == Outside::inside_only &&
                        surface.inside(rx, ry))
                    {
                        const double prior = j > 1 ? (cuts[j - 2] + a) / 2 : 0;
                        const auto [px, py] = point(prior);
                        if (!surface.inside(px, py))
                        {
                            const auto [entryx, entryy] = point(a);
                            held_correction = surface.offset(entryx, entryy);
                        }
                    }
                    const auto request = [&](double t) {
                        const auto [px, py] = point(t);
                        const double depth = s.override_down.value_or(
                            std::lerp(p.lines[i - 1].z.value_or(*l.z), *l.z, t));
                        const double offset =
                            s.frequency == Frequency::continuous
                                ? surface.segment_offset(px, py, rx, ry)
                                : (s.outside == Outside::inside_only && !surface.inside(rx, ry)
                                       ? 0
                                       : *held_correction);
                        return depth + offset;
                    };
                    const auto [ax, ay] = point(a);
                    if (emitted && *emitted != serialize(request(a), s))
                    {
                        record(request(a), ax, ay, a, true, true,
                               "Area/surface boundary transition");
                        r.diagnostics.push_back({n, false,
                                                 "Z-only surface transition at X" + number(ax) +
                                                     " Y" + number(ay) + "; XY path retained."});
                    }
                    std::vector<std::pair<double, double>> todo{{a, b}};
                    std::size_t count = 0;
                    while (!todo.empty())
                    {
                        check_cancel(stop);
                        if (++count > 250000)
                            throw Failure(n, "Surface subdivision limit exceeded.");
                        const auto [u, v] = todo.back();
                        todo.pop_back();
                        const auto [ux, uy] = point(u);
                        const auto [vx, vy] = point(v);
                        const double length = std::hypot(vx - ux, vy - uy);
                        const double zu = request(u), zv = request(v);
                        const double curvature = s.frequency == Frequency::continuous
                                                     ? surface.curvature(ux, uy, vx, vy)
                                                     : 0;
                        const double error = curvature * length * length / 8 + 0.00005;
                        // Clamps are piecewise-linear for linear surfaces; split at their exact
                        // crossings.
                        double split = (u + v) / 2;
                        bool need = (s.subdivide && length > s.segment_length * (1 + 1e-12)) ||
                                    (s.surface == Surface::smooth && error > s.z_error);
                        for (auto limit : {s.minimum_z, s.maximum_z})
                            if (limit && zu != zv)
                            {
                                const double t = u + (v - u) * (*limit - zu) / (zv - zu);
                                if (t > u + 1e-12 * (v - u) && t < v - 1e-12 * (v - u))
                                {
                                    split = t;
                                    need = true;
                                    break;
                                }
                            }
                        if (need)
                        {
                            if (split <= u || split >= v)
                                throw Failure(n, "Subdivision precision exhausted.");
                            todo.push_back({split, v});
                            todo.push_back({u, split});
                            continue;
                        }
                        if (v < 1)
                            record(zv, vx, vy, v, true, false, "Surface segment");
                        else
                            final_z = zv;
                    }
                }
                // Boundary itself belongs to the inside area; record the final side change
                // explicitly.
                const double endpoint =
                    s.frequency == Frequency::continuous
                        ? base + surface.offset(x, y)
                        : base + ((s.outside == Outside::inside_only && !surface.inside(x, y))
                                      ? 0
                                      : *held_correction);
                if (final_z && serialize(*final_z, s) != serialize(endpoint, s))
                    record(*final_z, x, y, 1, true, false, "Boundary approach");
                final_z = endpoint;
            }
            else
                final_z = base + surface.offset(x, y);
        }
        else if (s.protect_travel)
        {
            if (xy && !known_start)
                r.diagnostics.push_back(
                    {n, false,
                     "UNCHECKED INITIAL TRAVEL: starting XY is unknown; only destination clearance "
                     "can be evaluated. Position safely before running this file.", true});
            if (!l.x || !l.y)
            {
                if (xy)
                    throw Failure(n, "Clearance needs known XY.");
                final_z = base;
            }
            else
            {
                const double target = std::max(base, s.contact_z + s.clearance +
                                                         surface.path_upper(x0, y0, x, y, stop));
                // Keep any existing extra lift through travel; never lower during XY.
                const double requested =
                    std::ceil((xy ? std::max(target, emitted.value_or(base)) : target) * 10000) /
                    10000;
                const double w = serialize(requested, s);
                if (xy && (!emitted || w > *emitted))
                    record(requested, x0, y0, 0, true, true, "Pen-up clearance pre-lift");
                final_z = requested;
                if (w + 1e-9 < target)
                    r.diagnostics.push_back({n, false,
                                             "UNMET CLEARANCE: required Z " + number(target) +
                                                 ", written Z " + number(w) +
                                                 " after maximum-Z limit.", true});
            }
        }
        else if (l.has_z && s.override_up)
            final_z = base;
        std::string text(l.text);
        if (final_z)
        {
            const double w =
                record(*final_z, x, y, 1, false, false,
                       down ? "Surface correction"
                            : (s.protect_travel ? "Pen-up clearance" : "Pen-up override"));
            text = anchor(l, w);
        }
        else if (l.has_z)
            emitted = l.z;
        append(text, l.ending, n);
        if (down && emitted)
        {
            r.drawing_min = std::min(r.drawing_min.value_or(*emitted), *emitted);
            r.drawing_max = std::max(r.drawing_max.value_or(*emitted), *emitted);
        }
        previous_down = down;
    }
    if (!r.drawing_min)
        throw Failure(0, "No drawing moves match the source pen-height profile.");
    validate_plan(source, r, stop, s.preserve_arcs);
    r.success = true;
    return r;
}
void validate_plan(const Source &source, const Result &r, std::stop_token stop, bool allow_arcs)
{
    const auto input = parse(source.text, true, stop, allow_arcs), out = parse(r.output, true, stop, allow_arcs);
    const auto omissions = permitted_omissions(input, r, stop);
    if (out.lines.size() != r.output_sources.size())
        throw Failure(0, "Invalid planned output mapping.");
    std::size_t at = 0, ci = 0, generated_count = 0;
    std::optional<double> z;
    std::string ending = "\n";
    for (const auto &l : input.lines)
        if (!l.ending.empty())
        {
            ending = l.ending;
            break;
        }
    for (std::size_t i = 0; i < input.lines.size(); ++i)
    {
        check_cancel(stop);
        const auto &l = input.lines[i];
        double fraction = 0;
        if (at >= out.lines.size() || r.output_sources[at] != i + 1)
            throw Failure(i + 1, "Missing planned source anchor.");
        while (at + 1 < out.lines.size() && r.output_sources[at + 1] == i + 1)
        {
            if (!i || ci >= r.changes.size())
                throw Failure(i + 1, "Unexpected generated line.");
            const auto &c = r.changes[ci++];
            const auto &prev = input.lines[i - 1];
            if (!c.generated || c.omitted || c.source_line != i + 1 || c.output_line != at + 1 ||
                !std::isfinite(c.fraction) || c.fraction < fraction || c.fraction > 1 || !l.x ||
                !l.y || !l.moves || !std::isfinite(c.written_z))
                throw Failure(i + 1, "Invalid generated report.");
            plain(l, i + 1);
            std::optional<double> x, y;
            if (c.z_only && c.fraction == 0)
            {
                x = prev.x;
                y = prev.y;
            }
            else
            {
                if (!prev.x || !prev.y)
                    throw Failure(i + 1, "Generated XY needs known start coordinates.");
                x = std::lerp(*prev.x, *l.x, c.fraction);
                y = std::lerp(*prev.y, *l.y, c.fraction);
            }
            if (c.x != x || c.y != y || out.lines[at].x != x || out.lines[at].y != y ||
                out.lines[at].z != c.written_z || out.lines[at].motion != l.motion ||
                out.lines[at].text != generated(l, c) ||
                out.lines[at].ending != (l.ending.empty() ? std::string_view(ending) : l.ending))
                throw Failure(i + 1, "Generated move changed geometry, feed, text or height.");
            fraction = c.fraction;
            z = c.written_z;
            ++at;
            ++generated_count;
        }
        std::string expected(l.text);
        if (ci < r.changes.size() && r.changes[ci].output_line == at + 1)
        {
            const auto &c = r.changes[ci++];
            if (c.generated || c.source_line != i + 1 || !std::isfinite(c.written_z))
                throw Failure(i + 1, "Invalid source anchor report.");
            if (c.omitted)
            {
                if (!omissions[i] || !z || *z != c.written_z)
                    throw Failure(i + 1, "Invalid omission.");
                expected = without_axes(l);
            }
            else
            {
                expected = anchor(l, c.written_z);
                z = c.written_z;
            }
        }
        else if (l.has_z)
            z = l.z;
        const auto &a = out.lines[at];
        if (expected != a.text || l.ending != a.ending || a.x != l.x || a.y != l.y ||
            a.motion != l.motion || a.z != z)
            throw Failure(i + 1, "Source anchor changed geometry, modal state, text or height.");
        ++at;
    }
    if (at != out.lines.size() || ci != r.changes.size() || generated_count != r.generated_moves)
        throw Failure(0, "Unmatched planned records.");
}
} // namespace lean::detail
