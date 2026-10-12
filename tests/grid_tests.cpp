#include "core/grid.h"
#include "io/profiles.h"
#include "core/parser.h"
#include "desktop/preview.h"
#include "io/files.h"
#include <filesystem>
#include <fstream>
#include <cmath>
#include <iostream>
#include <stdexcept>
void require(bool c, const char *m)
{
    if (!c)
        throw std::runtime_error(m);
}
void near(double a, double b)
{
    require(std::abs(a - b) < 1e-8, "Incorrect interpolation");
}
template <class F> void rejects(F f)
{
    bool rejected = false;
    try
    {
        f();
    }
    catch (const std::exception &)
    {
        rejected = true;
    }
    require(rejected, "Invalid grid accepted");
}
int main(int argc, char **argv)
{
    try
    {
        require(argc == 3, "Expected fixture and artifact paths");
        auto g = lean::make_grid(3, 3, 0, 10, 0, 10);
        lean::validate_grid(g);
        require(!lean::corners_confirmed(g), "New corners already confirmed");
        for (auto &p : g.points)
        {
            p.z = 2 * p.x + 3 * p.y;
            p.confirmed = true;
            p.measured = true;
        }
        near(lean::grid_offset(lean::grid_triangles(g), 2, 7), 25);
        g.points[4].x = 4;
        g.points[4].y = 6;
        g.points[4].z = 26;
        lean::validate_grid(g);
        near(lean::grid_offset(lean::grid_triangles(g), 4, 6), 26);
        auto reduced = lean::resize_grid(g, 2, 2);
        require(reduced.archived.size() == 5, "Lost removed measurements");
        auto restored = lean::resize_grid(reduced, 3, 3);
        require(restored.points[4] == g.points[4], "Lost displaced measurement on resize");
        g.pinned = false;
        g.points[0].x = 1;
        g.points[0].y = 1;
        lean::validate_grid(g);
        require(std::isfinite(lean::grid_offset(lean::grid_triangles(g), 0, 0)),
                "Helpers do not cover scope");
        auto pinned = g;
        lean::pin_grid(pinned);
        near(pinned.points[0].x, 0);
        require(!pinned.points[0].confirmed, "Moved corner remained confirmed");
        auto bad = g;
        bad.points[4].x = 100;
        rejects([&] { lean::validate_grid(bad); });
        bad = g;
        bad.points[4] = bad.points[0];
        rejects([&] { lean::validate_grid(bad); });
        auto bump = lean::make_grid(3, 3, 0, 10, 0, 10);
        bump.points[4].z = 10;
        near(lean::grid_offset(lean::grid_triangles(bump), 5, 5), 10);
        auto cuts = lean::grid_crossings(lean::grid_triangles(bump), 0, 5, 10, 5);
        require(cuts.size() == 3, "Missing grid boundary crossing");
        near(cuts[1], 0.5);
        auto steep=lean::make_grid(2,2,0,1,0,1);steep.points[2].z=1e9;
        const double close_height=lean::grid_offset(lean::grid_triangles(steep),0.5,0.5+1e-11);
        require(close_height>0.0099 && close_height<0.0101,"Wrong triangle selected near a steep edge");
        const auto close_cuts=lean::grid_crossings(lean::grid_triangles(steep),0,1e-13,1,0);
        require(close_cuts.size()>2 && close_cuts[1]>0 && close_cuts[1]<1e-12,"Close boundary crossing discarded");
        const auto wide=lean::make_grid(2,2,-1e9,1e-6,0,1e9);
        lean::validate_grid(wide);require(wide.points[1].x==1e-6,"Original scope endpoint lost precision");
        lean::average_point(bump, 4);
        near(bump.points[4].z, 0);
        lean::profiles::Profile profile{"grid", {}};
        profile.settings.grid = reduced;
        profile.settings.surface = lean::Surface::grid;
        auto json = lean::profiles::serialize(profile);
        require(lean::profiles::serialize(lean::profiles::parse(json)) == json,
                "Grid profile roundtrip failed");
        auto large = lean::make_grid(16, 16);
        lean::validate_grid(large);
        rejects([] { lean::make_grid(17, 2); });
        lean::Settings settings;
        settings.surface = lean::Surface::grid;
        settings.grid = lean::make_grid(3, 3, 0, 10, 0, 10);
        settings.grid.points[4].z = 2;
        const auto source = lean::decode(
            "G21 G90\r\nG0 Z2\r\nG0 X0 Y5\r\nG1 Z-1 F100\r\nN20 G1 X10 F300 ; original endpoint");
        require(!lean::calculate(source, settings).success, "Unconfirmed grid accepted");
        for (auto &point : settings.grid.points)
            point.confirmed = true;
        auto result = lean::calculate(source, settings);
        if (!result.success)
            for (const auto &d : result.diagnostics)
                std::cerr << d.message << '\n';
        require(result.success && result.generated_moves == 1, "Center bump was not followed");
        near(*result.drawing_max, 1);
        require(result.output.ends_with("N20 G1 X10 F300 Z-1.0000 ; original endpoint"),
                "Endpoint text changed");
        require(result.output.find("G1 X5 Y5 Z1.0000 F300 ; grid segment\r\n") != std::string::npos,
                "Generated geometry/feed/ending differs");
        lean::validate_output(source, result);
        auto badresult = result;
        badresult.output.replace(badresult.output.find("X5 Y5"), 5, "X6 Y5");
        rejects([&] { lean::validate_output(source, badresult); });
        badresult = result;
        badresult.output_sources.back() = 4;
        rejects([&] { lean::validate_output(source, badresult); });
        badresult = result;
        for (auto &c : badresult.changes)
            if (c.generated)
                c.fraction = 0.1;
        rejects([&] { lean::validate_output(source, badresult); });
        auto diff = lean::preview::mapped_diff(source.text, result.output, result.output_sources);
        require(!diff.shortened && !diff.rows.empty(), "Mapped diff missing");
        auto code = lean::preview::mapped_code(result.output, result.output_sources);
        require(lean::preview::row_for_line(code, 5) == 4, "Generated-line alignment failed");
        settings.subdivide = true;
        settings.segment_length = 1;
        result = lean::calculate(source, settings);
        require(result.success && result.generated_moves == 9,
                "Maximum segment length not applied");
        settings.maximum_z = 0;
        result = lean::calculate(source, settings);
        require(result.success && result.clamped > 0 && *result.drawing_max <= 0,
                "Grid clamp failed");
        settings.subdivide = false;
        result = lean::calculate(source, settings);
        require(result.success && result.generated_moves == 3, "Clamp crossings not split");
        settings.maximum_z.reset();
        settings.frequency = lean::Frequency::pen_down;
        result = lean::calculate(source, settings);
        require(result.success && result.generated_moves == 0,
                "Simple mode unexpectedly subdivided");
        settings.frequency = lean::Frequency::continuous;
        const auto depth = lean::decode("G21 G90\nG0 Z2\nG0 X0 Y5\nG1 Z-1 F100\nG1 X10 Z-3\n");
        result = lean::calculate(depth, settings);
        require(result.success, "Source depth ramp failed");
        for (const auto &c : result.changes)
            if (c.generated)
            {
                near(c.original_z, -2);
                near(c.requested_z, 0);
            }
        const auto operations = lean::decode("G21 G90\nG0 Z2\nG0 X0 Y5\nG1 Z-1 F100\nM3 G1 X10\n");
        require(!lean::calculate(operations, settings).success,
                "Mixed operation reordered by subdivision");
        settings.subdivide = true;
        settings.segment_length = 0.000001;
        require(!lean::calculate(source, settings).success, "Unbounded subdivision accepted");
        std::stop_source cancelled;
        cancelled.request_stop();
        require(lean::calculate(source, settings, cancelled.get_token()).cancelled,
                "Cancellation lost");
        const auto cube = lean::files::load(std::filesystem::path(argv[1]) / "cube-shade.gcode");
        lean::Settings cube_settings;
        cube_settings.surface = lean::Surface::grid;
        cube_settings.grid = lean::make_grid(3, 3, 0, 220, 0, 280);
        cube_settings.x = {0, 220, 0.15, -4};
        cube_settings.y = {0, 280, 0, -0.5};
        cube_settings.source_up = 0;
        cube_settings.drawing_z_max = -6;
        cube_settings.minimum_z = -15;
        for (auto &p : cube_settings.grid.points)
        {
            p.z = lean::plane_offset(p.x, p.y, cube_settings);
            p.confirmed = true;
        }
        for (bool optimize : {false, true})
        {
            cube_settings.skip_redundant_lifts = optimize;
            const auto r = lean::calculate(cube, cube_settings);
            require(r.success && r.generated_moves > 0, "Cube grid calculation failed");
            lean::validate_output(cube, r);
            require(r.skipped_lifts.size() == (optimize ? 5 : 0),
                    "Subdivision changed optimization behavior");
            for (const auto &c : r.changes)
                if (c.drawing && !c.omitted)
                {
                    near(c.requested_z,
                         c.original_z + lean::plane_offset(*c.x, *c.y, cube_settings));
                    require(std::abs(c.written_z - c.requested_z) <= 0.000050001,
                            "Grid precision lost");
                }
        }
        // Changing the shared area never scales physical measurements.
        auto bounds_source = lean::make_grid(3, 3, 0, 10, 0, 10);
        for (auto &p : bounds_source.points) {
            p.z = p.x + p.y;
            p.measured = p.confirmed = true;
        }
        const auto expanded = lean::resize_grid(bounds_source, 3, 3, 0, 20, 0, 20);
        require(expanded.xmax == 20 && expanded.ymax == 20, "Entered bounds were lost");
        require(expanded.points[4] == bounds_source.points[8],
                "Bounds change moved or discarded a matching measurement");
        require(!expanded.points.back().confirmed && expanded.points.back().z == 0,
                "New outside corner must require calibration");
        const auto resized_bounds = lean::resize_grid(expanded, 4, 4);
        require(resized_bounds.xmax == 20 && resized_bounds.ymax == 20,
                "Row resize restored old bounds");
        const auto recovered_bounds = lean::resize_grid(expanded, 3, 3, 0, 10, 0, 10);
        require(recovered_bounds.points == bounds_source.points,
                "Restoring bounds failed to recover archived measurements");
        rejects([&] { lean::resize_grid(bounds_source, 3, 3, 0, 0, 0, 10); });
        const auto artifacts = std::filesystem::path(argv[2]);
        std::filesystem::create_directories(artifacts);
        settings.subdivide = false;
        settings.segment_length = 1;
        const auto demo = lean::calculate(source, settings);
        require(demo.success, "Demo failed");
        lean::profiles::save(artifacts / "grid-demo.profile.json",
                             lean::profiles::serialize({"Synthetic grid demo", settings}), true);
        lean::profiles::save(artifacts / "grid-demo.gcode", source.text, true);
        const auto export_path = artifacts / "grid-demo.corrected.gcode";
        if (std::filesystem::exists(export_path))
            std::filesystem::remove(export_path);
        auto report_path = export_path;
        report_path += ".report.json";
        if (std::filesystem::exists(report_path))
            std::filesystem::remove(report_path);
        lean::files::export_new(artifacts / "grid-demo.gcode", export_path, source, settings, demo);
        require(lean::files::load(export_path).text == demo.output, "Grid export changed output");
        rejects([&] {
            lean::files::export_new(artifacts / "grid-demo.gcode", export_path, source, settings,
                                    demo);
        });
        auto shifted = lean::make_grid(3, 3, 0, 10, 0, 10);
        shifted.pinned = false;
        shifted.points[0].x = 1;
        shifted.points[0].y = 1;
        shifted.points[0].z = 2;
        lean::validate_grid(shifted);
        settings.grid = shifted;
        for (auto &p : settings.grid.points)
            p.confirmed = true;
        const auto edge = lean::decode("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F100\nG1 X10 Y10\n");
        const auto edge_result = lean::calculate(edge, settings);
        require(edge_result.success, "Unpinned support path failed");
        lean::validate_output(edge, edge_result);
        auto tiny_diff =
            lean::preview::mapped_diff(source.text, demo.output, demo.output_sources, 20);
        require(tiny_diff.shortened, "Mapped diff ignored byte limit");
        std::cout << "Grid interpolation, topology, helper coverage, resizing, archive and "
                     "persistence passed.\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
