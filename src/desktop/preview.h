#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lean::preview {
inline constexpr std::size_t byte_limit = 200'000;
inline constexpr std::size_t row_limit = 10'000;
enum class Kind { context, removed, added };
struct Row {
    std::size_t line; // One-based input/output line, not the diff display row.
    Kind kind;
    std::size_t source_line{}; // Alignment anchor; zero means the displayed line.
};
struct Document {
    std::string text;
    std::vector<Row> rows;
    bool shortened{};
};
Document code(std::string_view input, std::size_t budget = byte_limit);
// The current correction pipeline preserves text-line alignment. This is a
// positional comparison, not a general edit-distance diff for reordered code.
Document diff(std::string_view input, std::string_view output,
              std::size_t budget = byte_limit);
Document mapped_code(std::string_view output,const std::vector<std::size_t>& sources,std::size_t budget=byte_limit);
Document mapped_diff(std::string_view input,std::string_view output,const std::vector<std::size_t>& sources,std::size_t budget=byte_limit);
// First row at/after this file line; beyond the preview, use the last line's
// first row. Removed/added pairs therefore anchor at the removed row.
std::optional<std::size_t> row_for_line(const Document& document, std::size_t line);
} // namespace lean::preview
