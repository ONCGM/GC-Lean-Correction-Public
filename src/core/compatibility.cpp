#include "compatibility.h"
#include "parser.h"
#include "surface.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace lean::detail {
namespace {
// Normalize only explicitly enabled dialects. The established correction engine
// remains responsible for Z; Mapping reconnects its results to original lines.
constexpr double pi = std::numbers::pi;
struct Mapping {
    std::size_t source{};
    std::optional<int> n;
    double begin{}, end{1};
    bool added{};
};
struct Import {
    Source source;
    std::vector<Mapping> mapping;
    std::vector<Diagnostic> diagnostics;
    std::size_t lines{}, added{};
    bool has_z{}, drawing{};
};
std::string decimal(double v) {
    if (!std::isfinite(v) || std::abs(v) > max_coordinate)
        throw Failure(0, "Converted coordinate exceeds the finite +/-1e9 limit.");
    char b[512];
    const auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::fixed);
    if (r.ec != std::errc{}) throw Failure(0, "Cannot serialize converted coordinate.");
    return {b, r.ptr};
}
double sweep(double a, double b, bool clockwise) {
    double d = b - a;
    if (clockwise) { while (d >= 0) d -= 2*pi; }
    else { while (d <= 0) d += 2*pi; }
    return d;
}
Import normalize(const Source& source, const Settings& s, std::stop_token stop) {
    Import out;
    std::vector<Line> lines;
    std::string default_ending = "\n";
    bool found_ending = false;
    for (std::size_t pos = 0; pos < source.text.size();) {
        check_cancel(stop);
        if (lines.size() >= 250000) throw Failure(0, "Input exceeds 250,000 lines.");
        const auto next = source.text.find_first_of("\r\n", pos);
        const auto end = next == std::string::npos ? source.text.size() : next;
        auto after = end;
        if (after < source.text.size()) {
            ++after;
            if (source.text[end] == '\r' && after < source.text.size() && source.text[after] == '\n') ++after;
        }
        if (end-pos > 65536) throw Failure(lines.size()+1, "A text line exceeds 64 KiB.");
        Line l;
        l.text = std::string_view(source.text).substr(pos, end-pos);
        l.ending = std::string_view(source.text).substr(end, after-end);
        l.words = tokenize(l.text, lines.size()+1);
        if (!l.ending.empty() && !found_ending) { default_ending = l.ending; found_ending = true; }
        out.has_z = out.has_z || find_word(l, 'Z');
        lines.push_back(std::move(l)); pos = after;
    }
    out.lines = lines.size();
    out.source.name = source.name;
    out.source.encoding = "UTF-8";
    const auto append = [&](std::string_view text, std::string_view ending, Mapping map) {
        if (out.mapping.size() >= 250000 || out.source.text.size()+text.size()+ending.size() > max_input_bytes)
            throw Failure(map.source, "Converted input exceeds 250,000 lines or 32 MiB; increase arc tolerance or split the job.");
        out.source.text += text; out.source.text += ending; out.mapping.push_back(map);
    };
    bool relative = false, servo_active = false, ended = false;
    std::optional<bool> pen_up;
    std::optional<double> x, y, z, spindle;
    std::optional<int> motion;
    for (std::size_t index = 0; index < lines.size(); ++index) {
        check_cancel(stop);
        const auto& l = lines[index]; const auto n = index+1;
        if(ended && !l.words.empty()) throw Failure(n,"Executable words after M2/M30 are unsupported.");
        const auto bx=x, by=y, bz=z;
        std::array<bool,26> seen{}; std::set<int> groups;
        std::optional<int> source_n;
        bool explicit_motion=false, m3=false, arc_center_mode=false;
        std::vector<std::optional<std::string>> replacements(l.words.size());
        for (std::size_t j=0; j<l.words.size(); ++j) {
            const auto& w=l.words[j];
            if(w.letter=='M' && (w.value==2 || w.value==30)) ended=true;
            if (w.letter!='G' && w.letter!='M') {
                auto& duplicate=seen[static_cast<std::size_t>(w.letter-'A')];
                if (duplicate) throw Failure(n, "Repeated word letter on one line: " + std::string(1,w.letter) + ". Review the source block; no coordinate repair was applied.");
                duplicate=true;
            }
            if (w.letter=='N' && w.value>=0 && w.value==std::floor(w.value)) source_n=static_cast<int>(w.value);
            if (w.letter=='G') {
                int group=0;
                if (w.value==0 || w.value==1 || w.value==2 || w.value==3 || w.value==80) {
                    group=1; explicit_motion=true;
                    if (w.value==80) motion.reset(); else motion=static_cast<int>(w.value);
                    if (w.value==2 || w.value==3) {
                        if (!s.convert_paths) throw Failure(n,"Arc input needs the relative/arc conversion option.");
                        replacements[j]="G1";
                    }
                } else if (w.value==90 || w.value==91) {
                    group=5; relative=w.value==91;
                    if (relative) {
                        if (!s.convert_paths) throw Failure(n,"Relative input needs the relative/arc conversion option.");
                        replacements[j]="G90";
                    }
                } else if (w.value==91.1) {
                    if (!s.convert_paths) throw Failure(n,"G91.1 needs the arc conversion option.");
                    group=13; arc_center_mode=true; replacements[j]="";
                } else if (w.value==90.1) throw Failure(n,"Absolute arc centers G90.1 are unsupported; export incremental I/J centers (G91.1).");
                else if (!(w.value==4 || w.value==17 || w.value==21 || w.value==94 ||
                           w.value==40 || w.value==49 ||
                           (w.value>=54 && w.value<=59 && w.value==std::floor(w.value))))
                    throw Failure(n,"Unsupported G"+decimal(w.value)+": use millimeters, G17 XY arcs and supported work coordinates; transforms are not converted.");
                // Leave supported setup commands for the strict parser too.
                if (group && !groups.insert(group).second) throw Failure(n,"Conflicting commands in the same modal group.");
            }
            if (s.servo_pen && w.letter=='M') {
                if (w.value==3) { m3=true; servo_active=true; }
                if (w.value==4 || w.value==5)
                    throw Failure(n,"M4/M5 has no configured servo pen state. Use M03 with the configured up/down S value, or select Z-axis pen mode.");
            }
        }
        if (arc_center_mode) out.diagnostics.push_back({n,false,"G91.1 incremental I/J centers retained during arc conversion."});
        if (s.servo_pen) {
            if (const auto* sw=find_word(l,'S')) {
                if (sw->value<0 || sw->value>360) throw Failure(n,"Servo S must be within 0..360.");
                spindle=sw->value;
            }
            if (m3 || (servo_active && find_word(l,'S'))) {
                if (!spindle) throw Failure(n,"M03 servo pen command needs a known S value.");
                if (*spindle!=s.servo_up && *spindle!=s.servo_down)
                    throw Failure(n,"Unmapped servo S"+decimal(*spindle)+". Set the pen up/down values in G-code options; no pen state was guessed.");
                pen_up=*spindle==s.servo_up;
            }
        }
        const auto coordinate=[&](char axis, std::optional<double>& state) {
            if (const auto* w=find_word(l,axis)) {
                if (relative && !state) throw Failure(n,"Relative "+std::string(1,axis)+" needs a known absolute starting coordinate; initial coordinates are not assumed zero.");
                if (relative && w->value!=0 && *state+w->value==*state)
                    throw Failure(n,"Relative move is too small to resolve at this coordinate magnitude; no XY displacement was discarded.");
                state=relative ? *state+w->value : w->value;
                if (!std::isfinite(*state) || std::abs(*state)>max_coordinate)
                    throw Failure(n,"Resolved coordinate exceeds +/-1e9.");
                if (relative) for (std::size_t j=0;j<l.words.size();++j)
                    if (l.words[j].letter==axis) replacements[j]=std::string(1,axis)+decimal(*state);
            }
        };
        coordinate('X',x); coordinate('Y',y); coordinate('Z',z);
        const bool xy=find_word(l,'X') || find_word(l,'Y');
        const auto* iw=find_word(l,'I'); const auto* jw=find_word(l,'J'); const auto* rw=find_word(l,'R');
        const bool arc=motion && (*motion==2 || *motion==3) && (xy || find_word(l,'Z') || iw || jw || rw);
        if ((iw || jw || rw) && !arc) throw Failure(n,"I/J/R is only supported on an XY arc.");
        if (s.servo_pen && (xy || arc)) {
            if (!pen_up) throw Failure(n,"XY motion needs an established M03 servo pen state.");
            if (!*pen_up) {
                if (!x || !y) throw Failure(n,"Servo drawing needs known X and Y; position with the pen up first.");
                if (motion==0) throw Failure(n,"Rapid G0 while servo pen-down is unsupported; lift before travel.");
                out.drawing=true;
            }
            if (out.has_z) {
                if (!z) throw Failure(n,"Mixed servo/Z input needs an established source Z before XY motion.");
                const bool zu=std::abs(*z-s.source_up)<0.001;
                if ((!zu && *z>s.drawing_z_max) || zu!=*pen_up)
                    throw Failure(n,"Servo and Z pen states disagree. Check the source heights or select Z-axis pen mode if M03/S controls something else.");
            }
        }
        const auto rewrite=[&](std::string_view added) {
            std::string text; std::size_t pos=0;
            for (std::size_t j=0;j<l.words.size();++j) {
                const auto& w=l.words[j]; text+=l.text.substr(pos,w.begin-pos);
                text+=replacements[j] ? *replacements[j] : std::string(l.text.substr(w.begin,w.end-w.begin));
                pos=w.end;
            }
            text+=added; text+=l.text.substr(pos); return text;
        };
        if (!arc) {
            append(rewrite({}),l.ending,{n,source_n});
            continue;
        }
        if (!bx || !by || !x || !y) throw Failure(n,"An XY arc needs a known start and endpoint; position first.");
        // Operations on arc blocks would execute at ambiguous points after splitting.
        for (const auto& w:l.words)
            if (w.letter!='X' && w.letter!='Y' && w.letter!='Z' && w.letter!='I' && w.letter!='J' &&
                w.letter!='R' && w.letter!='F' && w.letter!='N' &&
                !(w.letter=='G' && (w.value==2 || w.value==3 || w.value==90 || w.value==91 || w.value==17 || w.value==91.1)))
                throw Failure(n,"Arc blocks may contain only G17/G90/G91/G91.1/G2/G3, XYZ, I/J or R, F, N and comments; put other commands on separate lines.");
        if (out.has_z && (!bz || !z)) throw Failure(n,"An arc needs a known starting Z.");
        if (bz && z && ((*bz>s.drawing_z_max && std::abs(*bz-s.source_up)>=0.001) ||
                        (*z>s.drawing_z_max && std::abs(*z-s.source_up)>=0.001)))
            throw Failure(n,"Arc Z is neither pen-up nor at/below the drawing threshold.");
        if (bz && z && (std::abs(*bz-s.source_up)<0.001)!= (std::abs(*z-s.source_up)<0.001))
            throw Failure(n,"An arc cannot combine XY with a pen-up/down transition; use separate lift/lower commands.");
        const double numeric_floor=64*std::numeric_limits<double>::epsilon()*
            std::max({1.0,std::abs(*bx),std::abs(*by),std::abs(*x),std::abs(*y)});
        if (numeric_floor>s.arc_tolerance/16) throw Failure(n,"Arc tolerance is too small for these coordinate magnitudes.");
        double cx{},cy{},radius{},angle{},turn{};
        const bool clockwise=*motion==2;
        if (rw) {
            if (iw || jw) throw Failure(n,"Specify either I/J or R for an arc, not both.");
            radius=std::abs(rw->value);
            const double dx=*x-*bx,dy=*y-*by,chord=std::hypot(dx,dy);
            if (chord==0 || radius==0 || chord>2*radius)
                throw Failure(n,"Invalid radius arc: R must reach distinct endpoints; full circles require I/J.");
            const double h=std::sqrt(std::max(0.0,(radius-chord/2)*(radius+chord/2)));
            for (double sign:{1.0,-1.0}) {
                cx=(*bx+*x)/2-sign*dy*h/chord; cy=(*by+*y)/2+sign*dx*h/chord;
                angle=std::atan2(*by-cy,*bx-cx);
                turn=sweep(angle,std::atan2(*y-cy,*x-cx),clockwise);
                if ((rw->value>=0 && std::abs(turn)<=pi+1e-12) || (rw->value<0 && std::abs(turn)>=pi-1e-12)) break;
            }
        } else {
            if (!iw && !jw) throw Failure(n,"An arc needs incremental I/J center offsets or R.");
            cx=*bx+(iw?iw->value:0); cy=*by+(jw?jw->value:0);
            radius=std::hypot(*bx-cx,*by-cy);
            const double mismatch=std::abs(radius-std::hypot(*x-cx,*y-cy));
            if (radius==0 || mismatch>std::min(s.arc_tolerance/4,std::max(1e-7,radius*1e-8)))
                throw Failure(n,"Arc start/end radii disagree or the center equals the start. Correct I/J or the endpoint in the exporter; no XY repair was applied.");
            angle=std::atan2(*by-cy,*bx-cx);
            turn=sweep(angle,std::atan2(*y-cy,*x-cx),clockwise);
        }
        if(64*std::numeric_limits<double>::epsilon()*std::max({1.0,radius,std::abs(cx),std::abs(cy)})>s.arc_tolerance/16)
            throw Failure(n,"Arc tolerance is too small for this center/radius magnitude.");
        // Reserve half the tolerance for endpoint/radius and floating-point effects.
        const double max_angle=std::min(pi/2,4*std::asin(std::sqrt(std::min(1.0,s.arc_tolerance/(4*radius)))));
        const double count=std::ceil(std::abs(turn)/max_angle);
        if (!std::isfinite(count) || count>250000 || count<1) throw Failure(n,"Arc subdivision exceeds supported limits; increase XY tolerance.");
        const auto segments=static_cast<std::size_t>(count);
        const auto* fw=find_word(l,'F');
        for (std::size_t k=1;k<segments;++k) {
            check_cancel(stop);
            const double t=static_cast<double>(k)/segments;
            std::string text="G1 X"+decimal(cx+radius*std::cos(angle+turn*t))+" Y"+decimal(cy+radius*std::sin(angle+turn*t));
            if (bz && z) text+=" Z"+decimal(std::lerp(*bz,*z,t));
            if (fw) text+=" "+std::string(l.text.substr(fw->begin,fw->end-fw->begin));
            text+=" ; converted arc segment";
            append(text,l.ending.empty()?std::string_view(default_ending):l.ending,
                   {n,source_n,static_cast<double>(k-1)/segments,t,true});
            ++out.added;
        }
        for (std::size_t j=0;j<l.words.size();++j) {
            const auto& w=l.words[j];
            if (w.letter=='I' || w.letter=='J' || w.letter=='R') replacements[j]="";
            if (w.letter=='X') replacements[j]="X"+decimal(*x);
            if (w.letter=='Y') replacements[j]="Y"+decimal(*y);
        }
        std::string extra;
        if (!explicit_motion) extra+=" G1";
        if (!find_word(l,'X')) extra+=" X"+decimal(*x);
        if (!find_word(l,'Y')) extra+=" Y"+decimal(*y);
        append(rewrite(extra),l.ending,{n,source_n,static_cast<double>(segments-1)/segments,1,false});
        out.diagnostics.push_back({n,false,"Arc converted to "+std::to_string(segments)+" straight segments; XY tolerance "+decimal(s.arc_tolerance)+" mm; original endpoint retained."});
    }
    out.source.byte_count=out.source.text.size();
    return out;
}
}

Source preview_source(const Source& source, const Settings& s, std::vector<std::size_t>& mapping, std::stop_token stop) {
    auto imported=normalize(source,s,stop);
    for(const auto& m:imported.mapping) mapping.push_back(m.source);
    return std::move(imported.source);
}

Result compatible(const Source& source, const Settings& s, std::stop_token stop) {
    auto imported=normalize(source,s,stop);
    Result r;
    const auto remap=[&](std::size_t n) { return n ? imported.mapping.at(n-1).source : 0; };
    if (s.servo_pen && !imported.has_z) {
        Program p;
        try { p=parse(imported.source.text,s.assume_mm_absolute,stop); }
        catch (const Failure& e) { throw Failure(remap(e.line),e.what()); }
        if (!imported.drawing) throw Failure(0,"No servo pen-down drawing moves found.");
        r.output=imported.source.text; r.success=true;
        r.diagnostics=p.diagnostics;
        if(p.assumed_mm) r.diagnostics.push_back({0,false,"Import assumption used: millimeters where G21 was omitted."});
        if(p.assumed_absolute) r.diagnostics.push_back({0,false,"Import assumption used: absolute coordinates where G90 was omitted."});
        for (const auto& l:p.lines) {
            if(l.x) {r.x_min=std::min(r.x_min.value_or(*l.x),*l.x);r.x_max=std::max(r.x_max.value_or(*l.x),*l.x);}
            if(l.y) {r.y_min=std::min(r.y_min.value_or(*l.y),*l.y);r.y_max=std::max(r.y_max.value_or(*l.y),*l.y);}
        }
        r.diagnostics.push_back({0,false,"Servo-only input: M03/S and pauses preserved. Source feeds are retained unless optional feed controls are enabled. No Z compensation, clearance, height overrides or lift optimization applied because the source contains no Z."});
    } else {
        auto inner=s; inner.convert_paths=false; inner.servo_pen=false;
        // Servo pen state changes remain barriers to the existing lift optimizer.
        r=calculate(imported.source,inner,stop);
    }
    for (auto& d:r.diagnostics) d.line=remap(d.line);
    for (auto& c:r.changes) {
        const auto& m=imported.mapping.at(c.source_line-1);
        c.source_line=m.source; c.source_n=m.n;
        if (m.added || m.begin!=0) {
            c.fraction=c.generated?std::lerp(m.begin,m.end,c.fraction):m.end;
            c.generated=c.generated || m.added;
            c.reason="Arc conversion / "+c.reason;
        }
    }
    for(auto& c:r.skipped_lifts) {c.lift_line=remap(c.lift_line);c.lower_line=remap(c.lower_line);}
    if(r.output_sources.empty() && r.success)
        for(const auto& m:imported.mapping) r.output_sources.push_back(m.source);
    else for(auto& n:r.output_sources) n=remap(n);
    r.line_count=imported.lines; r.generated_moves+=imported.added;
    if(r.success) {
        r.diagnostics.insert(r.diagnostics.end(),imported.diagnostics.begin(),imported.diagnostics.end());
        if(s.convert_paths) r.diagnostics.push_back({0,false,"Path conversion enabled: relative coordinates resolved to absolute; XY arcs become tolerance-bounded G1 segments. No coordinate repair was inferred."});
    }
    r.compatibility_settings=std::make_shared<const Settings>(s);
    return r;
}

void validate_compatible(const Source& source, const Result& result, std::stop_token stop) {
    // Recompute from immutable source/settings, rather than trusting converted XY
    // stored in a report. calculate() validates the inner linear result and does
    // not call this outer replay, so this does not recurse indefinitely.
    if(!result.compatibility_settings) throw Failure(0,"Missing compatibility settings.");
    const auto& s=*result.compatibility_settings;
    const auto expected=calculate(source,s,stop);
    check_cancel(stop);
    if(!expected.success || !result.success || expected.output!=result.output ||
       make_report(source,s,expected)!=make_report(source,s,result))
        throw Failure(0,"Output validation failed: compatibility replay changed output, geometry, commands or source/report mapping.");
}
bool compatible_needs_area_choice(const Source& source,const Settings& s,std::stop_token stop) {
    const auto imported=normalize(source,s,stop);
    if(s.servo_pen && !imported.has_z) return false;
    auto inner=s;inner.convert_paths=false;inner.servo_pen=false;
    try { return needs_area_choice(imported.source,inner,stop); }
    catch(const Failure& e) {throw Failure(e.line?imported.mapping.at(e.line-1).source:0,e.what());}
}
}
