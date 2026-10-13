#include "core/correction.h"
#include "core/parser.h"
#include "io/files.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <locale>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
namespace {
void require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}
void near(double actual, double expected, double tolerance = 0.0000001)
{
    require(std::abs(actual - expected) <= tolerance,
        "Expected " + lean::number(expected, 8) + ", got " + lean::number(actual, 8));
}
template<class Operation>
void throws(Operation operation)
{
    bool caught = false;
    try { operation(); } catch (const std::exception&) { caught = true; }
    require(caught, "Expected an exception.");
}
std::string messages(const lean::Result& result)
{
    std::string text;
    for (const auto& d : result.diagnostics) text += d.message + '\n';
    return text;
}
void success(const lean::Result& result) { require(result.success, messages(result)); }
void fails(const std::string& text, const std::string& message,
           lean::Settings settings = {})
{
    const auto result = lean::calculate(lean::decode(text), settings);
    require(!result.success && result.output.empty(), "Invalid input produced exportable output.");
    require(messages(result).find(message) != std::string::npos,
        "Wrong error; expected " + message + ", got " + messages(result));
}
lean::Settings small_plane()
{
    lean::Settings s;
    s.x = {0, 10, 0, -1};
    s.y = {0, 10, 0, -0.5};
    return s;
}
const std::string stroke =
    "G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F500\nX10 Y10 F2000\nG0 Z2\nM30\n";

std::string bytes(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot read test file.");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
void write(const fs::path& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary);
    file << text;
    if (!file) throw std::runtime_error("Cannot write test artifact.");
}
struct Temporary {
    fs::path path;
    explicit Temporary(const fs::path& parent)
    {
        std::random_device random;
        path = parent / ("io-check-" + std::to_string(random()));
        require(fs::create_directory(path), "Cannot create exclusive test directory.");
    }
    ~Temporary()
    {
        std::error_code ignored;
        for (fs::directory_iterator it(path, ignored), end; !ignored && it != end; it.increment(ignored))
            fs::remove(it->path(), ignored);
        fs::remove(path, ignored);
    }
};
} // namespace

int main(int argc, char** argv)
{
    // Preserve progress in CTest logs even if a later test hangs or crashes.
    std::cout << std::unitbuf;
    if (argc != 3) { std::cerr << "Usage: gc_lean_tests fixture-directory artifact-directory\n"; return 2; }
    const fs::path fixture_dir = argv[1], artifacts = argv[2];
    fs::create_directories(artifacts);
    int failures = 0, cases = 0;
    const auto run = [&](const char* name, const std::function<void()>& test) {
        ++cases;
        std::cout << "RUN  " << name << '\n';
        try { test(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& error) {
            ++failures; std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        }
    };

    run("UTF encodings, Unicode comments and line endings", [] {
        require(lean::decode("\xef\xbb\xbfG90\r\n").text == "G90\r\n", "UTF-8 BOM.");
        const std::string le("\xff\xfeG\0" "9\0" "0\0" "\r\0\n\0", 12);
        const std::string be("\xfe\xff\0G\0" "9\0" "0\0\r\0\n", 12);
        require(lean::decode(le).text == "G90\r\n", "UTF-16 LE.");
        require(lean::decode(be).text == "G90\r\n", "UTF-16 BE.");
        const std::string emoji("\xff\xfe\x3d\xd8\x00\xde", 6);
        require(lean::decode(emoji).text == "\xf0\x9f\x98\x80", "Surrogate pair.");
        throws([] { lean::decode(std::string("\xff\xfeG", 3)); });
        throws([] { lean::decode(std::string("\xff\xfe\x00\xd8", 4)); });
        throws([] { lean::decode(std::string("\xff\xfe\x00\xdc", 4)); });
        throws([] { lean::decode("\xc0\xaf"); });
        throws([] { lean::decode("\xed\xa0\x80"); });
        throws([] { lean::decode("\xf4\x90\x80\x80"); });
        throws([] { lean::decode(std::string("G\0", 2)); });
    });
    run("Independent X/Y plane and continuous endpoints", [] {
        const auto result = lean::calculate(lean::decode(stroke), small_plane());
        success(result);
        require(result.replaced == 1 && result.inserted == 1, "Wrong correction counts.");
        near(result.changes[0].written_z, -1);
        near(result.changes[1].written_z, -2.5);
        require(result.output.find("X10 Y10 F2000 Z-2.5000") != std::string::npos, "Endpoint correction missing.");
        require(result.output.find("G0 Z2\nM30") != std::string::npos, "Pen-up changed.");
    });
    run("Simple mode holds the pen-down correction", [] {
        auto s = small_plane(); s.frequency = lean::Frequency::pen_down;
        const auto result = lean::calculate(lean::decode(stroke), s);
        success(result);
        require(result.inserted == 0 && result.replaced == 1, "Simple mode added drawing Z.");
        require(result.output.find("X10 Y10 F2000\n") != std::string::npos, "Drawing text changed.");
        near(*result.drawing_max, -1);
        near(*result.drawing_min, -1);
    });
    run("Comments, compact words, modal axes, case and N mapping", [] {
        const std::string input =
            "g21g90\r\ng0z2\r\ng0x0.000y0.000\r\n"
            "N7g1z-1f500 (X999 G91 Z4)\r\nx10 ; Y999 Z3 G2\r\ny10 (cafe)\r\nG0Z2\r\n";
        const auto result = lean::calculate(lean::decode(input), small_plane());
        success(result);
        require(result.changes[0].source_n == 7, "Lost N word.");
        near(result.changes[1].written_z, -2);
        near(result.changes[2].written_z, -2.5);
        require(result.output.find("x10 Z-2.0000 ; Y999 Z3 G2\r\n") != std::string::npos, "Comment/CRLF changed.");
        require(result.output.find("g0x0.000y0.000") != std::string::npos, "Original XY precision changed.");
    });
    run("Different original drawing depths and independent overrides", [] {
        auto s = small_plane();
        const auto source = lean::decode("G21G90\nG0Z2\nG0X0Y0\nG1Z-1F500\nX5Z-2\nG0Z2\n");
        auto result = lean::calculate(source, s);
        success(result);
        near(result.changes[1].original_z, -2);
        near(result.changes[1].written_z, -2.5);
        s.override_down = -3;
        result = lean::calculate(source, s);
        success(result); near(result.changes[1].written_z, -3.5);
        require(result.output.find("G0Z2") != std::string::npos, "Disabled up override changed travel.");
        s.override_up = 4;
        result = lean::calculate(source, s);
        success(result);
        require(result.output.find("G0Z4.0000") != std::string::npos, "Up override missing.");
    });
    run("Clamp diagnostics and exact source/output mapping", [] {
        auto s = small_plane(); s.minimum_z = -1.5;
        const auto result = lean::calculate(lean::decode(stroke), s);
        success(result);
        require(result.clamped == 1, "Expected one clamp.");
        const auto& c = result.changes[1];
        require(c.clamped && c.source_line == 5 && c.output_line == 5, "Clamp mapping wrong.");
        near(c.requested_z, -2.5); near(c.written_z, -1.5);
        s.maximum_z = -1.7;
        require(!lean::calculate(lean::decode(stroke), s).success, "Reversed limits accepted.");
    });
    run("Four-decimal rounding stays within limits", [] {
        auto s = small_plane(); s.minimum_z = -1.23455;
        auto r = lean::calculate(lean::decode(stroke), s);
        success(r); require(r.changes[1].written_z >= *s.minimum_z, "Rounded below floor.");
        s.minimum_z.reset(); s.maximum_z = -1.23455;
        r = lean::calculate(lean::decode(stroke), s);
        success(r); require(r.changes[0].written_z <= *s.maximum_z, "Rounded above ceiling.");
    });
    run("Unsupported commands cannot leak into modal state", [] {
        for (const auto* command : {"G91", "G20", "G2", "G3", "G53", "G92", "G10", "G28", "G93"})
            fails(std::string(command) + '\n' + stroke, "Unsupported");
        fails("G38.2\n" + stroke, "Fractional");
        fails("G21G90\nG0Z2\nG0X0Y0\nG55\nG1Z-1F500\n", "Work-frame");
        fails(stroke + "(after end)\nG0 X0\n", "after M2/M30");
        fails("G21G90\nG0Z2\nG0X0Y0\nG1Z-1\n", "feed F");
        fails("G21G90\nG0Z2\nG0X0Y0\nG0Z-1\n", "Rapid G0");
    });
    run("Unknown initial state and ambiguous pen heights", [] {
        fails("G21G90\nG0X0Y0\n", "unknown source Z");
        fails("G21G90\nG1Z-1F500\n", "known X and Y");
        fails("G21G90\nZ2\n", "motion mode");
        fails("G21G90\nG0Z1\n", "pen-height profile");
        fails("G21G90\nG0Z2\nG0X0Y0\nG1X1Z-1F500\n", "Combined XY");
    });
    run("Malformed input and duplicate modal/axis words", [] {
        fails("G0 X1 X2\n", "Repeated");
        fails("G0G1Z2F1\n", "modal group");
        fails("G0 X\n", "Missing numeric");
        fails("G0 X1e3\n", "Unsupported word E");
        fails("(unclosed\n", "Unclosed");
        fails("(a(b)c)\n", "Nested");
        fails("G0 X1*99\n", "checksums");
        fails("G0 Z2\nG4 P-1\n", "G4 requires");
        fails("G0 Z2\nP1\n", "G4 requires");
    });
    run("Explicit import assumptions and harmless non-motion commands", [] {
        const auto source = lean::decode("G54\nG90\nG0Z2\nG0X0Y0\nM3 S1000\nG4 P0.2\nG1Z-1F500\nG0Z2\nM5\nM30\n");
        auto s = small_plane();
        auto result = lean::calculate(source, s);
        success(result);
        require(messages(result).find("millimeters") != std::string::npos, "Missing import assumption.");
        s.assume_mm_absolute = false;
        require(!lean::calculate(source, s).success, "Implicit units accepted without consent.");
    });
    run("Calibration bounds and degenerate/non-finite settings", [] {
        auto s = small_plane(); s.x.maximum = 9;
        fails(stroke, "calibration rectangle", s);
        s.x.maximum = 0; fails(stroke, "maximum must exceed", s);
        s = small_plane(); s.x.offset_max = std::nan("");
        fails(stroke, "finite", s);
    });
    run("Repeatability and output tamper detection", [] {
        const auto source = lean::decode(stroke);
        const auto a = lean::calculate(source, small_plane());
        const auto b = lean::calculate(source, small_plane());
        success(a); success(b);
        require(a.output == b.output && source.text == stroke, "Accumulated correction.");
        auto bad = a;
        bad.output.replace(bad.output.find("X10"), 3, "X11");
        throws([&] { lean::validate_output(source, bad); });
        bad = a; bad.output.replace(bad.output.find("F2000"), 5, "F3000");
        throws([&] { lean::validate_output(source, bad); });
    });
    run("XY reliability diagnostics never repair the source", [] {
        for (const auto policy : {lean::Outside::ask, lean::Outside::edge}) {
            auto s = small_plane(); s.outside = policy;
            for (const auto axis : {std::string("X"), std::string("Y")}) {
                const auto text = "G21 G90\nG0 Z2\nG0 " + axis + "1 " + axis + "1\n";
                const auto source = lean::decode(text);
                const auto r = lean::calculate(source, s);
                require(!r.success && r.output.empty() && source.text == text,
                        "Duplicate XY was repaired or made exportable.");
                require(!r.diagnostics.empty() && r.diagnostics.back().line == 3 &&
                        messages(r).find("keep one " + axis) != std::string::npos,
                        "Matching duplicate needs a source-line repair suggestion.");
                fails("G21 G90\nG0 Z2\nG0 " + axis + "1 " + axis + "2\n",
                      "intended path cannot be inferred", s);
            }
            // Header/comment lines must not make an unknown pen state appear known.
            fails("G21 G90\n; header\nG0 X0 Y0 Z2\nG1 Z-1 F100\n",
                  "Combined XY", s);
            fails("G21 G90\nG0 Z2\nG0 X0\nG1 Z-1 F100\n",
                  "Establish the intended X and Y", s);
            const auto source = lean::decode(stroke);
            const auto r = lean::calculate(source, s);
            success(r);
            bool warned = false;
            for (const auto& d : r.diagnostics)
                if (d.line == 3 && d.warning && d.message.find("XY START UNKNOWN") != std::string::npos)
                    warned = true;
            require(warned, "Initial XY travel must identify its unverifiable start.");
            require(source.text == stroke, "Diagnostics changed original source.");
        }
    });
    run("Faithful XY text, axis omission and motion order in both pipelines", [] {
        const std::string text =
            "g21g90\r\ng0z2\r\ng0 x+00.000 y.0 ; origin\r\n"
            "g1z-1f500\r\nx+01.250 (keep XY)\r\ny2.500 ; omitted X\r\n"
            "x+01.250 y2.500 ; zero distance\r\nx0 y0\r\ng0z2\r\nM30";
        const auto source = lean::decode(text);
        const auto before = lean::detail::parse(source.text, true);
        for (const auto policy : {lean::Outside::ask, lean::Outside::edge}) {
            auto s = small_plane(); s.outside = policy;
            const auto r = lean::calculate(source, s);
            success(r);
            const auto after = lean::detail::parse(r.output, true);
            require(before.lines.size() == after.lines.size(), "Unexpected move insertion/removal.");
            for (std::size_t i = 0; i < before.lines.size(); ++i) {
                const auto& a = before.lines[i]; const auto& b = after.lines[i];
                require(a.x == b.x && a.y == b.y && a.motion == b.motion && a.ending == b.ending,
                        "XY path, motion order or line endings changed.");
                for (char axis : {'X', 'Y'}) {
                    const auto* x = lean::detail::find_word(a, axis);
                    const auto* y = lean::detail::find_word(b, axis);
                    require(bool(x) == bool(y), "An omitted XY word was inserted or removed.");
                    if (x && y) require(a.text.substr(x->begin, x->end-x->begin) ==
                                        b.text.substr(y->begin, y->end-y->begin), "Original XY spelling changed.");
                }
            }
            auto bad = r;
            bad.output.replace(bad.output.find("x+01.250"), 8, "x+01.251");
            throws([&] { lean::validate_output(source, bad); });
            // Even a numerically equal rewrite must be rejected.
            bad = r;
            bad.output.replace(bad.output.find("x+01.250"), 8, "X1.25000");
            throws([&] { lean::validate_output(source, bad); });
        }
    });
    run("Cancellation", [] {
        std::stop_source stop;
        stop.request_stop();
        const auto r = lean::calculate(lean::decode(stroke), small_plane(), stop.get_token());
        require(r.cancelled && !r.success && r.output.empty(), "Cancellation produced output.");
    });
    run("Output decimal points ignore locale", [] {
        struct Comma : std::numpunct<char> { char do_decimal_point() const override { return ','; } };
        const auto old = std::locale();
        std::locale::global(std::locale(old, new Comma));
        const auto r = lean::calculate(lean::decode(stroke), small_plane());
        std::locale::global(old);
        success(r);
        require(r.output.find("Z-2.5000") != std::string::npos, "Locale changed numeric output.");
    });
    run("Full UTF-16 reference and original XY preservation", [&] {
        const auto source = lean::files::load(fixture_dir / "original.gcode");
        const auto original_bytes = bytes(fixture_dir / "original.gcode");
        require(source.encoding == "UTF-16 LE (BOM)", "Fixture encoding changed.");
        const auto expected = lean::files::load(fixture_dir / "reference.corrected.gcode");
        const auto r = lean::calculate(source, lean::example_settings());
        success(r);
        require(r.replaced == 76 && r.inserted == 842 && r.clamped == 0, "Reference counts changed.");
        near(*r.drawing_min, -13.6116); near(*r.drawing_max, -11.7125);
        for (const auto& change : r.changes)
            near(change.written_z, change.requested_z, 0.0000500001);
        const auto golden = lean::detail::parse(expected.text, true);
        const auto actual = lean::detail::parse(r.output, true);
        require(actual.lines.size() == golden.lines.size(), "Reference line count changed.");
        for (std::size_t i = 0; i < actual.lines.size(); ++i) {
            require(actual.lines[i].x == golden.lines[i].x && actual.lines[i].y == golden.lines[i].y,
                    "Reference XY mismatch at line " + std::to_string(i + 1));
            require(actual.lines[i].z.has_value() == golden.lines[i].z.has_value(), "Unknown Z differs.");
            // The two runtimes can round opposite ways at a four-decimal tie.
            // Include floating representation error around exactly one quantum.
            if (actual.lines[i].z) near(*actual.lines[i].z, *golden.lines[i].z, 0.0001000001);
        }
        require(bytes(fixture_dir / "original.gcode") == original_bytes, "Input bytes changed.");
        auto named_source = source;
        named_source.name = "unicode-\xc3\xa7\\quoted\"file\n.gcode";
        write(artifacts / "fixture.report.json", lean::make_report(named_source, lean::example_settings(), r));
        write(artifacts / "fixture.corrected.gcode", r.output);
    });
    run("New-file export, Unicode paths and overwrite protection", [&] {
        Temporary temp(artifacts);
        const auto input = temp.path / fs::path(u8"origina\u00e7\u00e3o.gcode");
        const auto output = temp.path / fs::path(u8"corre\u00e7\u00e3o.gcode");
        write(input, stroke);
        const auto source = lean::files::load(input);
        const auto s = small_plane();
        const auto r = lean::calculate(source, s);
        success(r);
        throws([&] { lean::files::export_new(input, input, source, s, r); });
        lean::files::export_new(input, output, source, s, r);
        require(bytes(input) == stroke && bytes(output) == r.output, "Export content mismatch.");
        auto report = output; report += ".report.json";
        require(fs::exists(report), "Report not exported.");
        throws([&] { lean::files::export_new(input, output, source, s, r); });
        require(bytes(output) == r.output, "Existing output overwritten.");
        const auto other = temp.path / "other.gcode";
        auto existing_report = other; existing_report += ".report.json";
        write(existing_report, "keep me");
        throws([&] { lean::files::export_new(input, other, source, s, r); });
        require(!fs::exists(other) && bytes(existing_report) == "keep me", "Report collision changed files.");
        auto bad = r; bad.output += "G0 X999\n";
        throws([&] { lean::files::export_new(input, temp.path / "bad.gcode", source, s, bad); });
        require(!fs::exists(temp.path / "bad.gcode"), "Unvalidated output published.");
    });
    run("Redundant pen lifts preserve modal feeds, comments and line mapping", [] {
        const auto source = lean::decode("G21 G90\r\nG1 Z2 F900\r\nX0 Y0 F2000\r\nZ-1 F300\r\nX10 Y10 F2000\r\nG0 Z2 F900 (lift)\r\nG0 X10 Y10 F6000 ; same XY\r\nG1 Z-1 F300 (lower)\r\nX5 Y5 F2000\r\nG1 Z2 F900\r\nM30\r\n");
        auto settings = small_plane(); const auto baseline = lean::calculate(source, settings); success(baseline);
        settings.skip_redundant_lifts = true;
        const auto result = lean::calculate(source, settings); success(result);
        require(result.skipped_lifts.size() == 1 && result.omitted == 3, "Expected one cycle with three omitted motions.");
        require(result.skipped_lifts[0].lower_omitted, "Equal-depth lowering should be omitted.");
        const auto output = lean::detail::parse(result.output, true);
        for (std::size_t i = 5; i <= 7; ++i) {
            require(!output.lines[i].moves && output.lines[i].ending == "\r\n", "Omitted command still moves or lost newline.");
            near(*output.lines[i].z, -2.5);
        }
        require(result.output.find("F900 (lift)") != std::string::npos && result.output.find("F6000 ; same XY") != std::string::npos &&
                result.output.find("F300 (lower)") != std::string::npos, "Modal feed/comment lost.");
        require(lean::calculate(source, settings).output == result.output, "Optimization accumulates on repeat.");
        auto bad = result; bad.skipped_lifts[0].lift_line = 3; throws([&] { lean::validate_output(source, bad); });
        bad = result; bad.skipped_lifts.clear(); throws([&] { lean::validate_output(source, bad); });
        settings.skip_redundant_lifts = false;
        require(lean::calculate(source, settings).output == baseline.output, "Toggle-off output changed.");
    });
    run("Pen-lift optimization retains depth changes and rejects barriers/gaps", [] {
        const std::string prefix = "G21 G90\nG1 Z2 F900\nX0 Y0 F2000\nZ-1 F300\nX10 Y10 F2000\nG0 Z2 F900\n";
        const std::string tail = "G1 Z-1 F300\nX5 Y5 F2000\nG1 Z2 F900\nM30\n";
        auto settings = small_plane(); settings.skip_redundant_lifts = true;
        for (const auto* barrier : {"M0\n", "M3\n", "S100\n", "G4 P0\n", "G21\n", "G0 X9 Y10\nG0 X10\n", "G0 X9.9999 Y10\n"}) {
            const auto result = lean::calculate(lean::decode(prefix + barrier + tail), settings); success(result);
            require(result.skipped_lifts.empty(), "Optimized across a barrier or a real XY move.");
        }
        const auto modal = lean::calculate(lean::decode(prefix + "(comment)\n\nG0 X10 F6000\n" + tail), settings); success(modal);
        require(modal.skipped_lifts.size() == 1, "Modal Y or comments prevented valid join.");
        const auto depth = lean::calculate(lean::decode(prefix + "G0 X10 Y10\nG1 Z-1.3 F300\nX5 Y5 F2000\nG1 Z2 F900\nM30\n"), settings); success(depth);
        require(depth.skipped_lifts.size() == 1 && !depth.skipped_lifts[0].lower_omitted && depth.omitted == 2, "Depth adjustment omitted.");
        require(depth.output.find("Z-2.8000 F300") != std::string::npos, "Required corrected lowering lost.");
        settings.frequency = lean::Frequency::pen_down;
        const auto simple = lean::calculate(lean::decode(prefix + "G0 X10 Y10\n" + tail), settings); success(simple);
        require(!simple.skipped_lifts[0].lower_omitted, "Simple-mode held height flattened.");
        settings.frequency = lean::Frequency::continuous; settings.override_up = 3; settings.maximum_z = 2.5;
        const auto limits = lean::calculate(lean::decode(prefix + "G0 X10 Y10\n" + tail), settings); success(limits);
        require(limits.clamped == 2, "Omitted up move still counted as clamped/written.");
    });
    run("Cube fixture optimized export and complete report", [&] {
        const auto source = lean::files::load(fixture_dir / "cube-shade.gcode");
        const auto original = bytes(fixture_dir / "cube-shade.gcode");
        lean::Settings settings;
        settings.x = {0, 220, 0.15, -4}; settings.y = {0, 280, 0, -0.5};
        settings.source_up = 0; settings.drawing_z_max = -6; settings.minimum_z = -15;
        const auto baseline = lean::calculate(source, settings); success(baseline);
        settings.skip_redundant_lifts = true;
        const auto result = lean::calculate(source, settings); success(result);
        require(!result.skipped_lifts.empty() && result.omitted > 0, "Cube fixture did not exercise optimization.");
        near(*result.drawing_min, *baseline.drawing_min); near(*result.drawing_max, *baseline.drawing_max);
        lean::validate_output(source, result);
        Temporary temp(artifacts);
        const auto output = temp.path / "cube.optimized.gcode";
        lean::files::export_new(fixture_dir / "cube-shade.gcode", output, source, settings, result);
        require(bytes(output) == result.output && bytes(fixture_dir / "cube-shade.gcode") == original, "Optimized export changed source or output.");
        write(artifacts / "cube.optimized.report.json", lean::make_report(source, settings, result));
        write(artifacts / "cube.optimized.gcode", result.output);
        std::cout << "Cube: " << result.skipped_lifts.size() << " lift cycles skipped, " << result.omitted << " axis commands omitted.\n";
    });
    std::cout << cases - failures << '/' << cases << " test groups passed.\n";
    return failures == 0 ? 0 : 1;
}
