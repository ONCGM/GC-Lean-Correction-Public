#include "optimization.h"
#include <cmath>

namespace lean::detail {
namespace {
bool plain_motion(const Line& line)
{
    for (const auto& word : line.words)
        if (word.letter != 'N' && word.letter != 'F' && word.letter != 'X' &&
            word.letter != 'Y' && word.letter != 'Z' &&
            !(word.letter == 'G' && (word.value == 0 || word.value == 1))) return false;
    return true;
}

std::optional<std::size_t> matching_lower(const Program& program, std::size_t lift, std::stop_token stop)
{
    if (lift == 0 || lift >= program.lines.size()) return {};
    const auto& before = program.lines[lift - 1];
    const auto& up = program.lines[lift];
    if (!before.x || !before.y || !before.z || !up.has_z || up.has_x || up.has_y ||
        !up.z || *up.z - *before.z < 0.001 || !plain_motion(up)) return {};
    for (std::size_t j = lift + 1; j < program.lines.size(); ++j) {
        check_cancel(stop);
        const auto& line = program.lines[j];
        if (!plain_motion(line) || line.x != before.x || line.y != before.y || !line.z) return {};
        if (line.has_z && *line.z <= *up.z - 0.001) {
            if (line.has_x || line.has_y) return {};
            return j;
        }
        if (std::abs(*line.z - *up.z) >= 0.001) return {};
    }
    return {};
}
} // namespace

std::string without_axes(const Line& line)
{
    std::string text(line.text);
    // Keep every other word (especially G/F/N), comment, and text-line ending.
    for (auto it = line.words.rbegin(); it != line.words.rend(); ++it)
        if (it->letter == 'X' || it->letter == 'Y' || it->letter == 'Z')
            text.erase(it->begin, it->end - it->begin);
    return text;
}

std::vector<bool> permitted_omissions(const Program& source, const Result& result, std::stop_token stop)
{
    std::vector<bool> allowed(source.lines.size());
    std::size_t previous_lower = 0;
    for (const auto& cycle : result.skipped_lifts) {
        check_cancel(stop);
        if (cycle.lift_line <= previous_lower || cycle.lower_line > source.lines.size() ||
            cycle.lift_line == 0 || cycle.lower_line <= cycle.lift_line)
            throw std::runtime_error("Invalid skipped-lift mapping.");
        const auto lift = cycle.lift_line - 1, lower = cycle.lower_line - 1;
        if (matching_lower(source, lift, stop) != lower || source.lines[lift].x != cycle.x || source.lines[lift].y != cycle.y)
            throw std::runtime_error("Skipped lift crosses a move, operation, or invalid boundary.");
        for (auto i = lift; i <= lower; ++i)
            allowed[i] = source.lines[i].moves && (i != lower || cycle.lower_omitted);
        previous_lower = cycle.lower_line;
    }
    return allowed;
}

void optimize_lifts(const Program& source, const Settings& settings, Result& result, std::stop_token stop)
{
    if (!settings.skip_redundant_lifts) return;
    const auto corrected = parse(result.output, true, stop, settings.preserve_arcs);
    for (std::size_t i = 1; i < source.lines.size(); ++i) {
        check_cancel(stop);
        const auto& before = source.lines[i - 1]; const auto& up = source.lines[i];
        if (!before.z || *before.z > settings.drawing_z_max || !up.z ||
            std::abs(*up.z - settings.source_up) >= 0.001) continue;
        if (const auto lower = matching_lower(source, i, stop)) {
            if (*source.lines[*lower].z > settings.drawing_z_max) continue;
            const bool same_depth = corrected.lines[*lower].z == corrected.lines[i - 1].z;
            result.skipped_lifts.push_back({i + 1, *lower + 1, *up.x, *up.y, same_depth});
            i = *lower;
        }
    }
    if (result.skipped_lifts.empty()) return;
    const auto allowed = permitted_omissions(source, result, stop);
    std::string rewritten; rewritten.reserve(result.output.size());
    std::vector<Change> changes; changes.reserve(result.changes.size());
    std::size_t next_change = 0;
    std::optional<double> held;
    for (std::size_t i = 0; i < source.lines.size(); ++i) {
        check_cancel(stop);
        const auto& original = source.lines[i]; const auto& line = corrected.lines[i];
        const Change* change = next_change < result.changes.size() && result.changes[next_change].source_line == i + 1
            ? &result.changes[next_change++] : nullptr;
        if (allowed[i]) {
            if (!held) throw std::runtime_error("Skipped lift has no known held height.");
            Change omission;
            if (change) omission = *change;
            else omission = {i + 1, i + 1, original.n, original.x, original.y, *original.z,
                             *line.z, *held, false, false, false, {}};
            omission.written_z = *held; omission.inserted = false; omission.clamped = false; omission.omitted = true;
            omission.reason = original.has_z ? "Redundant pen motion skipped" : "Same-coordinate travel skipped";
            changes.push_back(std::move(omission));
            rewritten += without_axes(line);
        } else {
            if (line.has_z) held = line.z;
            if (change) changes.push_back(*change);
            rewritten += line.text;
        }
        rewritten += line.ending;
    }
    result.output = std::move(rewritten); result.changes = std::move(changes);
    result.inserted = result.replaced = result.clamped = result.omitted = 0;
    for (const auto& change : result.changes) {
        if (change.omitted) { ++result.omitted; continue; }
        change.inserted ? ++result.inserted : ++result.replaced;
        if (change.clamped) ++result.clamped;
    }
    result.diagnostics.push_back({0, false, std::to_string(result.skipped_lifts.size()) +
        " redundant pen-lift cycles skipped. Axis words were omitted; comments, feeds and text-line positions remain. See Changes/Diff and report for lines."});
}
} // namespace lean::detail
