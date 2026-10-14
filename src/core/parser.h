#pragma once

#include "correction.h"
#include "arcs.h"

#include <stdexcept>

// Internal representation: views refer to the Source passed to parse().
// They never escape calculate()/validate_output(), so the source outlives them.
namespace lean::detail {

struct Failure : std::runtime_error {
    std::size_t line;
    Failure(std::size_t source_line, const std::string& message)
        : std::runtime_error(message), line(source_line) {}
};

struct Word {
    char letter{};
    double value{};
    std::size_t begin{}, end{};
};

struct Line {
    std::string_view text, ending;
    std::vector<Word> words;
    std::optional<double> x, y, z;
    std::optional<int> n;
    std::optional<int> motion;
    std::optional<Arc> arc;
    bool has_x{}, has_y{}, has_z{}, moves{};
    std::size_t insert_at{};
};

struct Program {
    std::vector<Line> lines;
    std::vector<Diagnostic> diagnostics;
    bool assumed_mm{}, assumed_absolute{};
};

void check_cancel(std::stop_token stop);
Program parse(std::string_view text, bool allow_assumptions,
              std::stop_token stop = {}, bool allow_arcs = false);
const Word* find_word(const Line& line, char letter);
std::vector<Word> tokenize(std::string_view text, std::size_t source_line);

} // namespace lean::detail
