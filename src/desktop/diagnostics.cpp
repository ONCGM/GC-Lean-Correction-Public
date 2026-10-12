#include "diagnostics.h"
#include <algorithm>
#include <set>
namespace lean::preview
{
const char *severity_name(Severity s)
{
    return s == Severity::error ? "ERROR" : s == Severity::warning ? "WARNING" : "NOTE";
}
Diagnostics diagnostic_rows(const Result &r)
{
    Diagnostics out;
    for (const auto &d : r.diagnostics)
        out.messages.push_back({d.line,
                                d.error     ? Severity::error
                                : d.warning ? Severity::warning
                                            : Severity::note,
                                d.message});
    std::map<std::size_t, std::size_t> clamps;
    std::set<std::size_t> changed;
    if (r.success)
        for (const auto &c : r.changes)
        {
            changed.insert(c.source_line);
            if (c.clamped)
                ++clamps[c.source_line];
        }
    for (const auto &[line, count] : clamps)
        out.messages.push_back(
            {line, Severity::warning,
             "Z limit clamp: " + std::to_string(count) +
                 " value(s) limited. Compare Requested Z and Written Z in Changes."});
    std::stable_sort(out.messages.begin(), out.messages.end(),
                     [](const Message &a, const Message &b) { return a.severity > b.severity; });
    for (const auto &m : out.messages)
    {
        if (m.severity == Severity::note)
            continue;
        auto &txt = out.critical[m.line];
        if (!txt.empty())
            txt += " | ";
        txt += std::string(severity_name(m.severity)) + ": " + m.description;
        out.severity[m.line] = std::max(out.severity[m.line], m.severity);
    }
    for (const auto &[line, _] : out.critical)
        if (!changed.contains(line))
            out.extra_lines.push_back(line);
    return out;
}
} // namespace lean::preview
