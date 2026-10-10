#include "desktop/preview.h"
#include "io/files.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Expected fixture directory");
        using namespace lean::preview;
        const auto lines = code("first\r\n\r\nlast\rtail");
        require(lines.text == "first\n\nlast\ntail\n" && lines.rows.size() == 4 &&
                lines.rows.back().line == 4, "Mixed endings, blank lines or final line lost");
        require(diff("same\r\n", "same\n").rows.empty(), "Newline normalization produced a false change");
        const auto changed = diff("a\nb\n", "a\nc\n");
        require(changed.text == "- b\n+ c\n" && changed.rows.size() == 2 &&
                changed.rows[0].line == 2 && changed.rows[1].line == 2 &&
                changed.rows[0].kind == Kind::removed && changed.rows[1].kind == Kind::added,
                "Changed line mapping or markers incorrect");
        const auto bounded = diff("a\nb\n", "a\nc\n", 7);
        require(!row_for_line(Document{}, 1), "Empty scroll target should have no row");
        const auto sparse = diff("a\nb\nc\nd\ne\n", "a\nB\nc\nd\nE\n");
        require(row_for_line(sparse, 1) == 0 && row_for_line(sparse, 2) == 0 &&
                row_for_line(sparse, 3) == 2 && row_for_line(sparse, 5) == 2 &&
                row_for_line(sparse, 999) == 2,
                "Scroll mapping failed for gaps, paired rows or preview end");
        require(row_for_line(lines, 3) == 2, "Full-code scroll target has wrong row");
        require(bounded.shortened && bounded.rows.empty(), "Diff budget split a change pair");
        const auto unicode = code("\xc3\xa7\nnext", 3);
        require(unicode.text == "\xc3\xa7\n" && unicode.shortened, "Unicode or complete-line boundary broken");
        require(code("anything", 0).shortened && code("").rows.empty(), "Empty/zero-budget preview failed");
        require(diff("a\n", "a\nb").text == "+ b\n", "Output-only line mapping failed");
        std::string many;
        for (std::size_t i = 0; i <= row_limit; ++i) many += '\n';
        const auto capped = code(many);
        require(capped.shortened && capped.rows.size() == row_limit, "Row limit not enforced");

        const std::filesystem::path fixtures = argv[1];
        const auto source = lean::files::load(fixtures / "cube-shade.gcode");
        const auto expected = lean::files::load(fixtures / "cube-shade.corrected.gcode");
        lean::Settings settings;
        settings.x = {0, 220, 0.15, -4}; settings.y = {0, 280, 0, -0.5};
        settings.source_up = 0; settings.drawing_z_max = -6; settings.minimum_z = -15;
        const auto result = lean::calculate(source, settings);
        require(result.success && result.output == expected.text, "Cube fixture output changed");
        const auto comparison = diff(source.text, result.output);
        require(!comparison.shortened && comparison.rows.size() == 394 && result.changes.size() == 197,
                "Cube diff did not retain all 197 change pairs");
        for (std::size_t i = 0; i < result.changes.size(); ++i)
            require(comparison.rows[i * 2].line == result.changes[i].source_line &&
                    comparison.rows[i * 2 + 1].line == result.changes[i].output_line,
                    "Cube diff source/output line mapping mismatch");
        std::cout << "Preview bounds, Unicode, line/scroll mapping and cube diff passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
