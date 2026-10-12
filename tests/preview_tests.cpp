#include "desktop/preview.h"
#include "desktop/diagnostics.h"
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
        lean::Result diagnostic_result;diagnostic_result.success=true;
        diagnostic_result.diagnostics={{0,false,"General note"},{6,false,"Unmet clearance",true},{3,false,"Unknown initial travel",true},{10,true,"Invalid motion"}};
        lean::Change first;first.source_line=6;first.output_line=6;first.clamped=true;
        diagnostic_result.changes={first,first};diagnostic_result.changes.back().output_line=7;
        auto messages=diagnostic_rows(diagnostic_result);
        require(messages.messages.front().severity==Severity::error,"Errors must precede notes");
        require(messages.critical.at(6).find("Unmet clearance")!=std::string::npos&&messages.critical.at(6).find("2 value(s)")!=std::string::npos,"Generated rows lost source warning or clamp grouping");
        require(messages.extra_lines==std::vector<std::size_t>{3,10},"Diagnostics without Changes rows must remain inspectable");
        require(!messages.critical.contains(0),"Informational job note incorrectly marked critical");
        diagnostic_result.success=false;messages=diagnostic_rows(diagnostic_result);
        require(messages.extra_lines==std::vector<std::size_t>{3,6,10},"Failed results must expose diagnostics without stale output changes");
        require(messages.critical.at(6).find("value(s)")==std::string::npos,"Failed result exposed stale clamp records");
        diagnostic_result.diagnostics={{0,true,"Invalid settings"}};messages=diagnostic_rows(diagnostic_result);
        require(messages.extra_lines==std::vector<std::size_t>{0},"Job error invented or lost source line");
        lean::Settings clearance;clearance.surface=lean::Surface::grid;
        clearance.grid=lean::make_grid(3,3,0,10,0,10);for(auto&point:clearance.grid.points)point.confirmed=true;
        clearance.grid.points[4].z=5;clearance.protect_travel=true;clearance.maximum_z=4;clearance.outside=lean::Outside::edge;
        const auto owner_source=lean::files::load(std::filesystem::path(argv[1])/"clearance-owner.gcode");
        const auto owner_output=lean::files::load(std::filesystem::path(argv[1])/"clearance-owner.corrected.gcode");
        const auto owner_result=lean::calculate(owner_source,clearance);
        require(owner_result.success&&owner_result.output==owner_output.text,"Owner's exported clearance fixture changed");
        const auto owner_messages=diagnostic_rows(owner_result);
        require(owner_messages.critical.at(6).find("UNMET CLEARANCE")!=std::string::npos&&owner_messages.critical.at(3).find("UNCHECKED INITIAL TRAVEL")!=std::string::npos,"Owner fixture warnings not linked to source lines");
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
