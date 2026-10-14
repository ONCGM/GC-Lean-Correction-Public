#include "parser.h"

#include <array>
#include <charconv>
#include <cmath>
#include <set>

namespace lean::detail {
namespace {
bool space(char c) { return c == ' ' || c == '\t'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
char upper(char c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }

std::vector<Word> lex(std::string_view text, std::size_t line_number)
{
    std::vector<Word> words;
    for (std::size_t i = 0; i < text.size();) {
        if (space(text[i])) { ++i; continue; }
        if (text[i] == ';') break;
        if (text[i] == '(') {
            ++i;
            while (i < text.size() && text[i] != ')') {
                if (text[i] == '(')
                    throw Failure(line_number, "Nested parentheses are unsupported.");
                ++i;
            }
            if (i == text.size())
                throw Failure(line_number, "Unclosed parenthesis comment.");
            ++i;
            continue;
        }
        const auto begin = i;
        const char letter = upper(text[i++]);
        if (letter < 'A' || letter > 'Z')
            throw Failure(line_number, "Expected a G-code word; macros/checksums are unsupported.");
        while (i < text.size() && space(text[i])) ++i;
        const auto start = i;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) ++i;
        std::size_t digits = 0;
        while (i < text.size() && digit(text[i])) { ++i; ++digits; }
        if (i < text.size() && text[i] == '.') {
            ++i;
            while (i < text.size() && digit(text[i])) { ++i; ++digits; }
        }
        if (digits == 0)
            throw Failure(line_number, "Missing numeric value after a word letter.");
        const auto numeric_start = text[start] == '+' ? start + 1 : start;
        double value{};
        const auto converted = std::from_chars(text.data() + numeric_start,
            text.data() + i, value, std::chars_format::fixed);
        if (converted.ec != std::errc{} || converted.ptr != text.data() + i ||
            !std::isfinite(value) || std::abs(value) > max_coordinate)
            throw Failure(line_number, "Invalid number or magnitude above the supported 1e9 limit.");
        words.push_back({letter, value, begin, i});
        if (words.size() > 128)
            throw Failure(line_number, "More than 128 words on one line.");
    }
    return words;
}
} // namespace

std::vector<Word> tokenize(std::string_view text, std::size_t source_line)
{
    return lex(text, source_line);
}

void check_cancel(std::stop_token stop)
{
    if (stop.stop_requested()) throw Failure(0, "Calculation cancelled.");
}

const Word* find_word(const Line& line, char letter)
{
    for (const auto& word : line.words)
        if (word.letter == letter) return &word;
    return nullptr;
}

Program parse(std::string_view text, bool allow_assumptions, std::stop_token stop, bool allow_arcs)
{
    Program program;
    std::optional<double> x, y, z;
    std::optional<int> motion;
    bool mm = false, absolute = false, moved = false, ended = false;
    std::optional<int> work_frame;
    std::optional<double> feed;
    for (std::size_t offset = 0; offset < text.size();) {
        check_cancel(stop);
        if (program.lines.size() >= 250'000)
            throw Failure(0, "Input exceeds the supported 250,000 text lines.");
        const auto line_number = program.lines.size() + 1;
        const auto start_x = x, start_y = y;
        const auto next = text.find_first_of("\r\n", offset);
        const auto end = next == std::string_view::npos ? text.size() : next;
        auto after = end;
        if (after < text.size()) {
            ++after;
            if (text[end] == '\r' && after < text.size() && text[after] == '\n') ++after;
        }
        if (end - offset > 65'536)
            throw Failure(line_number, "A text line exceeds the supported 64 KiB length.");
        Line line;
        line.text = text.substr(offset, end - offset);
        line.ending = text.substr(end, after - end);
        line.words = lex(line.text, line_number);
        offset = after;
        if (ended && !line.words.empty())
            throw Failure(line_number, "Executable words after M2/M30 are unsupported.");
        std::array<bool, 26> seen{};
        std::set<int> groups;
        bool dwell = false, cancel_motion = false;
        bool program_end = false;
        for (const auto& word : line.words) {
            line.insert_at = word.end;
            if (word.letter != 'G' && word.letter != 'M') {
                auto& duplicate = seen[static_cast<std::size_t>(word.letter - 'A')];
                if (duplicate) {
                    if (word.letter == 'X' || word.letter == 'Y') {
                        const auto* first = find_word(line, word.letter);
                        const std::string axis(1, word.letter);
                        throw Failure(line_number, "Repeated word letter on one line: " + axis +
                            (first->value == word.value
                                ? ". Matching values; suggested fix: review this block and keep one " + axis + " word."
                                : ". Conflicting coordinates; choose the intended " + axis + " in the source/exporter. The intended path cannot be inferred.") +
                            " No XY repair was applied.");
                    }
                    throw Failure(line_number, "Repeated word letter on one line.");
                }
                duplicate = true;
            }
            if (word.letter == 'G' || word.letter == 'M') {
                if(allow_arcs && word.letter=='G' && word.value==91.1) {
                    if(!groups.insert(13).second)throw Failure(line_number,"Conflicting arc-center commands.");
                    continue;
                }
                if (word.value != std::floor(word.value))
                    throw Failure(line_number, "Fractional G/M commands are unsupported.");
                const int command = static_cast<int>(word.value);
                int group = 0;
                if (word.letter == 'G') {
                    switch (command) {
                    case 0: case 1: motion = command; group = 1; break;
                    case 2: case 3:
                        if(!allow_arcs)throw Failure(line_number,"Unsupported G"+std::to_string(command)+": enable native arcs or path conversion.");
                        motion=command;group=1;break;
                    case 4: dwell = true; group = 2; break;
                    case 17: group = 3; break;
                    case 21: mm = true; group = 4; break;
                    case 90: absolute = true; group = 5; break;
                    case 94: group = 6; break;
                    case 40: group = 7; break;
                    case 49:
                        if (moved) throw Failure(line_number, "G49 is only supported before motion.");
                        group = 8; break;
                    case 54: case 55: case 56: case 57: case 58: case 59:
                        if (moved || (work_frame && *work_frame != command))
                            throw Failure(line_number, "Work-frame changes are unsupported.");
                        work_frame = command; group = 9; break;
                    case 80: motion.reset(); cancel_motion = true; group = 1; break;
                    default:
                        throw Failure(line_number, "Unsupported G" + std::to_string(command) +
                            ": use absolute millimeter G0/G1 paths (no arcs, relative moves, probing or offsets).");
                    }
                } else {
                    switch (command) {
                    case 0: case 1: group = 10; break;
                    case 2: case 30: program_end = true; group = 10; break;
                    case 3: case 4: case 5: group = 11; break;
                    case 8: case 9: group = 12; break;
                    default: throw Failure(line_number, "Unsupported M" + std::to_string(command) + ".");
                    }
                }
                if (!groups.insert(group).second)
                    throw Failure(line_number, "Conflicting commands in the same modal group.");
            } else {
                switch (word.letter) {
                case 'X': x = word.value; line.has_x = true; break;
                case 'Y': y = word.value; line.has_y = true; break;
                case 'Z': z = word.value; line.has_z = true; break;
                case 'F':
                    if (word.value <= 0) throw Failure(line_number, "Feed F must be positive.");
                    feed = word.value; break;
                case 'S':
                    if (word.value < 0) throw Failure(line_number, "Spindle S must not be negative.");
                    break;
                case 'N':
                    if (word.value < 0 || word.value != std::floor(word.value))
                        throw Failure(line_number, "Line number N must be a nonnegative integer.");
                    line.n = static_cast<int>(word.value); break;
                case 'I': case 'J': case 'R':
                    if(!allow_arcs)throw Failure(line_number,"Arc words need native arcs or path conversion.");
                    break;
                case 'P': break; // Validated after G4, independent of word order.
                default:
                    throw Failure(line_number, std::string("Unsupported word ") + word.letter + ".");
                }
            }
        }
        const bool centers=find_word(line,'I') || find_word(line,'J') || find_word(line,'R');
        if(centers && motion!=2 && motion!=3)throw Failure(line_number,"I/J/R is only supported on an XY arc.");
        line.moves = line.has_x || line.has_y || line.has_z || centers;
        const auto* p = find_word(line, 'P');
        if ((dwell && (!p || p->value < 0 || line.moves)) || (!dwell && p))
            throw Failure(line_number, "G4 requires nonnegative P and no axis words; P is only supported with G4.");
        if (line.moves) {
            if (cancel_motion || !motion)
                throw Failure(line_number, "Axis words require an established G0/G1 motion mode.");
            if (!mm || !absolute) {
                if (!allow_assumptions)
                    throw Failure(line_number, "Declare G21 and G90 before motion, or enable the visible import assumption.");
                program.assumed_mm = program.assumed_mm || !mm;
                program.assumed_absolute = program.assumed_absolute || !absolute;
            }
            if (*motion != 0 && !feed)
                throw Failure(line_number, "G1 requires a known positive feed F.");
            moved = true;
        }
        line.x = x; line.y = y; line.z = z; line.motion = motion;
        if(line.moves && (motion==2 || motion==3)) {
            if(!start_x || !start_y || !x || !y)throw Failure(line_number,"Native arc needs known starting X/Y; position first.");
            for(const auto& w:line.words)
                if(w.letter!='X' && w.letter!='Y' && w.letter!='Z' && w.letter!='I' && w.letter!='J' &&
                   w.letter!='R' && w.letter!='F' && w.letter!='N' &&
                   !(w.letter=='G' && (w.value==2 || w.value==3 || w.value==17 || w.value==90 || w.value==91.1)))
                    throw Failure(line_number,"Native arc blocks support G17/G90/G91.1/G2/G3, XYZ, I/J or R, F, N and comments only.");
            line.arc=read_arc(line,*start_x,*start_y,line_number);
        }
        if ((line.has_x || line.has_y) && (!start_x || !start_y))
            program.diagnostics.push_back({line_number, false,
                "XY START UNKNOWN: this move depends on the controller's initial position; "
                "its full XY path cannot be verified. Establish the intended starting position "
                "before running. No starting coordinate or XY repair was invented.", true});
        program.lines.push_back(std::move(line));
        ended = ended || program_end;
    }
    if (!moved) throw Failure(0, "No supported motion found in the input.");
    return program;
}
} // namespace lean::detail
