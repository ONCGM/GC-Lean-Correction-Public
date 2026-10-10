#include "preview.h"
#include <algorithm>

namespace lean::preview {
namespace {
std::string_view next_line(std::string_view& text)
{
    const auto end = text.find_first_of("\r\n");
    if (end == std::string_view::npos) {
        const auto line = text;
        text = {};
        return line;
    }
    const auto line = text.substr(0, end);
    const auto newline = text[end] == '\r' && end + 1 < text.size() && text[end + 1] == '\n' ? 2 : 1;
    text.remove_prefix(end + newline);
    return line;
}
void append(Document& doc, std::string_view text, std::size_t line, Kind kind)
{
    if (kind != Kind::context) doc.text += kind == Kind::removed ? "- " : "+ ";
    doc.text.append(text);
    doc.text += '\n';
    doc.rows.push_back({line, kind});
}
} // namespace

Document code(std::string_view input, std::size_t budget)
{
    Document doc;
    std::size_t line = 0;
    while (!input.empty()) {
        const auto content = next_line(input);
        if (content.size() + 1 > budget - doc.text.size() || doc.rows.size() == row_limit) {
            doc.shortened = true;
            break;
        }
        append(doc, content, ++line, Kind::context);
    }
    return doc;
}

Document diff(std::string_view input, std::string_view output, std::size_t budget)
{
    Document doc;
    std::size_t line = 0;
    while (!input.empty() || !output.empty()) {
        const bool has_input = !input.empty(), has_output = !output.empty();
        const auto before = next_line(input), after = next_line(output);
        ++line;
        if (has_input && has_output && before == after) continue;
        const auto bytes = (has_input ? before.size() + 3 : 0) + (has_output ? after.size() + 3 : 0);
        const auto rows = static_cast<std::size_t>(has_input) + static_cast<std::size_t>(has_output);
        if (bytes > budget - doc.text.size() || rows > row_limit - doc.rows.size()) {
            doc.shortened = true;
            break; // Keep each removed/added pair together and UTF-8 intact.
        }
        if (has_input) append(doc, before, line, Kind::removed);
        if (has_output) append(doc, after, line, Kind::added);
    }
    return doc;
}
std::optional<std::size_t> row_for_line(const Document& document, std::size_t line)
{
    if (document.rows.empty()) return std::nullopt;
    line = std::min(line, document.rows.back().line);
    const auto row = std::lower_bound(document.rows.begin(), document.rows.end(), line,
        [](const Row& candidate, std::size_t number) { return candidate.line < number; });
    return static_cast<std::size_t>(row - document.rows.begin());
}
} // namespace lean::preview
