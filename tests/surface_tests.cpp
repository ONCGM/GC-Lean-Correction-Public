#include "core/correction.h"
#include "core/parser.h"
#include "core/surface.h"
#include "io/profiles.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace lean;
void require(bool b, const char *m)
{
    if (!b)
        throw std::runtime_error(m);
}
void near(double a, double b, double eps = 1e-6)
{
    if (std::abs(a - b) > eps)
        throw std::runtime_error("Unexpected value " + std::to_string(a) + " vs " +
                                 std::to_string(b));
}
Result run(const std::string &text, const Settings &s)
{
    auto r = calculate(decode(text), s);
    if (!r.success)
    {
        std::string msg;
        for (auto &d : r.diagnostics)
            msg += d.message + "\n";
        throw std::runtime_error(msg);
    }
    validate_output(decode(text), r);
    return r;
}
int main(int argc, char **argv)
{
    try
    {
        Settings s;
        s.x = {0, 10, 1, 3};
        s.y = {0, 10, 0, 0};
        s.outside = Outside::inside_only;
        const std::string crossing =
            "G21 G90\nG0 Z2\nG0 X-5 Y5\nG1 Z-1 F100\nX15 ; endpoint\nG0 Z2\n";
        auto r = run(crossing, s);
        require(r.generated_moves >= 4, "Boundary splitting missing");
        auto p = detail::parse(r.output, true);
        bool enter = false, leave = false;
        for (auto &c : r.changes)
            if (c.z_only)
            {
                if (c.x == 0)
                {
                    near(c.written_z, 0);
                    enter = true;
                }
                if (c.x == 10)
                {
                    near(c.written_z, -1);
                    leave = true;
                }
            }
        require(enter && leave, "Inside-only Z transitions missing");
        near(*p.lines[p.lines.size() - 2].z, -1);
        s.outside = Outside::edge;
        r = run(crossing, s);
        near(r.changes.front().written_z, 0);
        near(r.changes.back().written_z, 2);
        s.outside = Outside::slope;
        r = run(crossing, s);
        near(r.changes.front().written_z, -1);
        near(r.changes.back().written_z, 3);
        s.outside = Outside::ask;
        require(needs_area_choice(decode(crossing), s), "Outside preflight missed job");
        require(!calculate(decode(crossing), s).success, "Ask must not silently extend");
        s.outside = Outside::inside_only;
        s.override_down = -2;
        s.frequency = Frequency::pen_down;
        r = run(crossing, s);
        near(r.changes.back().written_z, -2);
        s = Settings{};
        s.surface = Surface::grid;
        s.grid = make_grid(3, 3, 0, 10, 0, 10);
        for (auto &q : s.grid.points)
            q.confirmed = true;
        s.grid.points[4].z = 5;
        s.outside = Outside::edge;
        s.protect_travel = true;
        const std::string travel = "G21 G90\nG0 Z2\nG0 X0 Y5\nG1 Z-1 F100\nG0 Z2\nG0 X10 Y5 ; "
                                   "travel over center\nG1 Z-1\nG0 Z2\n";
        r = run(travel, s);
        bool lift = false;
        for (auto &c : r.changes)
            if (c.source_line == 6 && c.z_only)
            {
                near(c.requested_z, 6);
                near(*c.x, 0);
                lift = true;
            }
        require(lift, "Travel failed to pre-lift over internal bump");
        s.maximum_z = 4;
        r = run(travel, s);
        bool unmet = false;
        for (auto &d : r.diagnostics)
            if (d.line == 6 && d.message.find("UNMET CLEARANCE") != std::string::npos)
                unmet = true;
        require(unmet && r.clamped, "Clearance clamp must be reported and exportable");
        s.maximum_z.reset();
        s.surface = Surface::smooth;
        for (bool local : {true, false})
            for (double smoothing : {0.0, 0.2})
            {
                s.local_influence = local;
                s.smoothing = smoothing;
                SurfaceModel model(s);
                if (!smoothing)
                    for (auto &q : s.grid.points)
                        near(model.offset(q.x, q.y), q.z, 1e-7);
                else
                    require(model.residual_max > 0, "Smoothing did not report residual");
                auto before = s.grid.points;
                r = run(travel, s);
                require(s.grid.points == before, "Fitting edited measurements");
                double upper = model.path_upper(0, 5, 10, 5, {});
                for (int i = 0; i <= 1000; ++i)
                    require(model.offset(i / 100.0, 5) <= upper + 1e-9,
                            "Clearance bound misses smooth peak");
                const std::string draw = "G21 G90\nG0 Z2\nG0 X0 Y5\nG1 Z-1 F100\nX10\nG0 Z2\n";
                s.protect_travel = false;
                r = run(draw, s);
                auto parsed = detail::parse(r.output, true);
                for (std::size_t k = 1; k < parsed.lines.size(); ++k)
                {
                    auto &a = parsed.lines[k - 1];
                    auto &b = parsed.lines[k];
                    if (r.output_sources[k] != 5 || !a.x || !a.y || !a.z || !b.x || !b.y || !b.z)
                        continue;
                    for (int j = 1; j < 10; ++j)
                    {
                        double t = j / 10.0, x = std::lerp(*a.x, *b.x, t),
                               y = std::lerp(*a.y, *b.y, t), z = std::lerp(*a.z, *b.z, t);
                        require(std::abs(z - (-1 + model.offset(x, y))) <= s.z_error + 0.0001,
                                "Smooth drawing error exceeded");
                    }
                }
                auto json = profiles::serialize({"advanced", s});
                require(profiles::serialize(profiles::parse(json)) == json,
                        "Advanced profile roundtrip failed");
                s.protect_travel = true;
            }
        s.surface = Surface::grid;
        s.protect_travel = false;
        s.outside = Outside::inside_only;
        s.skip_redundant_lifts = true;
        r = run("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F100\nG1 X2\nG0 Z2\nG1 Z-1\nG1 X4\nG0 Z2\n", s);
        require(r.skipped_lifts.size() == 1, "Advanced planner lost redundant-lift optimization");
        auto tampered = r;
        tampered.output.replace(tampered.output.find("X4"), 2, "X9");
        bool rejected = false;
        try
        {
            validate_output(
                decode(
                    "G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F100\nG1 X2\nG0 Z2\nG1 Z-1\nG1 X4\nG0 Z2\n"),
                tampered);
        }
        catch (...)
        {
            rejected = true;
        }
        require(rejected, "Tampered geometry accepted");
        s = Settings{};
        s.x = {0, 10, 0, 2};
        s.y = {0, 10, 0, 0};
        s.outside = Outside::edge;
        s.skip_redundant_lifts = true;
        r = run("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F100\nX2\nG0 Z2\nG1 Z-1.4\nX4\nG0 Z2\n", s);
        bool preserved_depth = false;
        for (auto &c : r.changes)
            if (c.source_line == 7 && !c.omitted)
            {
                near(c.written_z, -1);
                preserved_depth = true;
            }
        require(preserved_depth, "Optimization erased required depth change");
        s = Settings{};
        s.surface = Surface::smooth;
        s.grid = make_grid(3, 3, 0, 10, 0, 10);
        for (auto &q : s.grid.points)
            q.confirmed = true;
        s.grid.points[4].z = 5;
        s.outside = Outside::edge;
        // Shifted measurement coordinates remain supported by both smooth fits.
        s.surface = Surface::smooth;
        s.grid.points[4].x = 4.25;
        s.grid.points[4].y = 5.75;
        s.smoothing = 0;
        for (bool local : {true, false})
        {
            s.local_influence = local;
            SurfaceModel model(s);
            for (auto &q : s.grid.points)
                near(model.offset(q.x, q.y), q.z, 1e-7);
        }

        // Maximum supported grid, unequal physical spacing, exact fits and finite overshoot.
        s.grid = make_grid(16, 16, 0, 120, 0, 250);
        for (auto &q : s.grid.points)
        {
            q.confirmed = true;
            q.z = std::sin(q.x / 30) * std::cos(q.y / 45);
        }
        for (bool local : {true, false})
        {
            s.local_influence = local;
            SurfaceModel model(s);
            for (auto &q : s.grid.points)
                near(model.offset(q.x, q.y), q.z, 1e-7);
            for (int i = 1; i < 50; ++i)
            {
                double x = i * 2.0, y = i * 4.0;
                double value = model.offset(x, y);
                require(std::isfinite(value) && std::abs(value) < 5, "Unbounded smooth overshoot");
                near(model.offset(x - 1e-7, y), model.offset(x + 1e-7, y), 1e-5);
            }
        }
        s = Settings{};
        s.surface = Surface::grid;
        s.grid = make_grid(3, 3, 0, 10, 0, 10);
        for (auto &q : s.grid.points)
        {
            q.confirmed = true;
            q.z = q.x * q.y / 20;
        }
        for (auto policy : {Outside::inside_only, Outside::edge, Outside::slope})
        {
            s.outside = policy;
            SurfaceModel model(s);
            double upper = model.path_upper(-10, -5, 15, 20, {});
            for (int i = 0; i <= 1000; ++i)
            {
                double t = i / 1000.0;
                require(model.offset(std::lerp(-10., 15., t), std::lerp(-5., 20., t)) <=
                            upper + 1e-7,
                        "Linear extension clearance bound misses peak");
            }
            run("G21 G90\r\nG0 Z2\r\nG0 X-10 Y-5\r\nG1 Z-1 F100\r\nX15 Y20 ; preserve", s);
        }
        s.surface = Surface::smooth;
        for (bool local : {true, false})
        {
            s.local_influence = local;
            SurfaceModel model(s);
            double upper = model.path_upper(-2, 2, 12, 8, {});
            for (int i = 0; i <= 1000; ++i)
            {
                double t = i / 1000.0;
                require(model.offset(std::lerp(-2., 12., t), std::lerp(2., 8., t)) <= upper + 1e-7,
                        "Smooth slope clearance bound misses peak");
            }
        }
        // Clearance must round upward, not silently lose a fraction of the minimum.
        s = Settings{};
        s.outside = Outside::edge;
        s.protect_travel = true;
        s.contact_z = 2.00001;
        s.clearance = 1;
        r = run(travel, s);
        for (auto &c : r.changes)
            if (!c.drawing && c.source_line >= 3)
                require(c.written_z >= 3.00001, "Clearance rounded below requested height");
        // Explicitly retain v2 migration, with new options defaulting off/ask.
        auto v2 = profiles::serialize({"old", Settings{}});
        auto a = v2.find(",\n  \"outside\"");
        auto b = v2.find(",\n  \"grid_rows\"", a);
        v2.erase(a, b - a);
        v2.replace(v2.find("\"schema_version\":6"), 18, "\"schema_version\":2");
        auto old = profiles::parse(v2);
        require(old.settings.outside == Outside::ask && !old.settings.protect_travel,
                "v2 migration changed defaults");
        std::stop_source cancellation;
        cancellation.request_stop();
        require(calculate(decode(travel), s, cancellation.get_token()).cancelled,
                "Cancellation ignored");
        if (argc > 1)
        {
            std::filesystem::path dir = argv[1];
            std::filesystem::create_directories(dir);
            s = Settings{};
            s.x = {0, 10, 1, 3};
            s.y = {0, 10, 0, 0};
            s.outside = Outside::inside_only;
            std::ofstream(dir / "area-demo.gcode") << crossing;
            std::ofstream(dir / "area-demo.profile.json")
                << profiles::serialize({"Area crossing demo", s});
            s.surface = Surface::grid;
            s.grid = make_grid(3, 3, 0, 10, 0, 10);
            for (auto &q : s.grid.points)
                q.confirmed = true;
            s.grid.points[4].z = 5;
            s.outside = Outside::edge;
            s.protect_travel = true;
            std::ofstream(dir / "clearance-demo.gcode") << travel;
            std::ofstream(dir / "clearance-demo.profile.json")
                << profiles::serialize({"Clearance bump demo", s});
            r = run(travel, s);
            std::ofstream(dir / "clearance-demo.report.json") << make_report(decode(travel), s, r);
        }
        std::cout << "Area transitions, clearance bounds/clamps, smooth exact/regularized fits, "
                     "shifted points, persistence, geometry and cancellation passed.\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
