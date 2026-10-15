#include "desktop/job.h"
#include "io/files.h"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

namespace fs = std::filesystem;
using namespace lean;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
job::Completion run(std::shared_ptr<const Source> source, Settings settings, std::size_t revision = 7)
{
    job::Request request; request.source = std::move(source); request.settings = settings; request.revision = revision;
    return job::execute(std::move(request));
}
int main(int argc, char** argv)
{
    try {
        require(argc == 3, "Expected fixture and artifact directories");
        const fs::path fixtures = argv[1];
        const auto directory = fs::path(argv[2]) / ("inspection-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(directory);
        job::Request open; open.kind = job::Kind::open; open.input_path = fixtures / "cube-shade.gcode";
        auto loaded = job::execute(open);
        require(loaded.error.empty() && loaded.loaded && !loaded.input.rows.empty(), "Background open/preview failed");
        Settings settings; settings.x = {0,220,0.15,-4}; settings.y = {0,280,0,-0.5};
        settings.source_up = 0; settings.drawing_z_max = -6; settings.minimum_z = -15;
        const auto first = run(loaded.loaded, settings);
        require(first.calculated && first.calculated->result.success, "Fixture calculation failed");
        require(first.calculated->result.output == files::load(fixtures / "cube-shade.corrected.gcode").text,
                "Background pipeline changed fixture output");
        require(first.calculated->revision == 7 && first.calculated->source == loaded.loaded &&
                first.calculated->diff.rows.size() == 394, "Job identity or prepared diff lost");
        settings.skip_redundant_lifts = true;
        const auto second = run(loaded.loaded, settings, 8);
        require(second.calculated && second.calculated->result.success && second.calculated->result.omitted > 0,
                "Optimized job failed");
        require(!first.calculated->settings.skip_redundant_lifts && first.calculated->result.omitted == 0,
                "Settings/results leaked between job snapshots");
        require(second.calculated->counts.omitted == second.calculated->result.omitted,
                "Omitted report count incorrect");
        const auto bad = run(std::make_shared<const Source>(decode("G21\nG90\nG1 X1 X2 Y0 Z0\n")), Settings{});
        require(bad.calculated && !bad.calculated->result.success && !bad.calculated->diagnostics.critical.empty(),
                "Failed calculation lost source diagnostics");
        require(first.calculated->result.success, "Failed job invalidated a different result");
        std::cout << "PASS independent snapshots, fixture geometry, errors and prepared inspection\n";

        auto outside = std::make_shared<const Source>(decode("G21\nG90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F600\nG1 X130 Y0\n"));
        const auto choose = run(outside, Settings{});
        require(choose.needs_area_choice && !choose.calculated && choose.error.empty(), "Preflight skipped area decision");
        Settings inside; inside.outside = Outside::inside_only;
        require(run(outside, inside).calculated->result.success, "Area decision did not resume calculation");
        std::stop_source cancelled; cancelled.request_stop();
        for (auto kind : {job::Kind::open, job::Kind::calculate, job::Kind::export_gcode, job::Kind::export_csv}) {
            job::Request request = open; request.kind = kind; request.source = loaded.loaded;
            request.settings = settings; request.snapshot = first.calculated; request.destination = directory / "cancelled.gcode";
            auto done = job::execute(request, cancelled.get_token());
            require(done.cancelled && done.error.empty() && !done.loaded && !done.calculated,
                    "Cancelled operation exposed data or a false failure");
            require(!fs::exists(request.destination), "Cancelled operation published output");
        }
        std::cout << "PASS area decision and cancellation across all operation types\n";

        Settings clearance; clearance.surface = Surface::grid; clearance.grid = make_grid(3,3,0,10,0,10);
        for (auto& p : clearance.grid.points) p.confirmed = true;
        clearance.grid.points[4].z = 5; clearance.protect_travel = true; clearance.maximum_z = 4; clearance.outside = Outside::edge;
        auto travel = run(std::make_shared<const Source>(files::load(fixtures / "clearance-owner.gcode")), clearance);
        require(travel.calculated && travel.calculated->result.success, "Clearance fixture failed");
        const auto& result = travel.calculated->result;
        require(travel.calculated->counts.generated_z_only > 0 && travel.calculated->counts.clamped > 0 &&
                travel.calculated->diagnostics.critical.at(6).find("UNMET CLEARANCE") != std::string::npos,
                "Clearance/pre-lift/clamp inspection lost");
        const auto csv = make_csv(*travel.calculated->source, result);
        require(csv.find("UNMET CLEARANCE") != std::string::npos && csv.find("Pen-up clearance pre-lift") != std::string::npos &&
                csv.find(",diagnostic,3,") != std::string::npos, "CSV lost clearance and diagnostic-only rows");
        auto escaped = result;
        escaped.diagnostics.push_back({0,false," =HYPERLINK(\"x\",\"y\")\r\nUnicode: ç",true});
        const auto tricky = make_csv(decode("", "@source,\"ç\""), escaped);
        require(tricky.find("\"'@source,\"\"ç\"\"\"") != std::string::npos &&
                tricky.find("\"' =HYPERLINK(\"\"x\"\",\"\"y\"\")\r\nUnicode: ç\"") != std::string::npos,
                "CSV escaping, Unicode or formula protection failed");
        files::save_document(directory / "escaped.csv", tricky, false);
        const auto json = make_report(*travel.calculated->source, clearance, result);
        require(json.find("\"generated_z_only_change_rows\":") != std::string::npos &&
                json.find("\"warning_messages\":") != std::string::npos, "JSON inspection counts missing");
        std::cout << "PASS generated moves, omissions, clearance, CSV escaping and JSON counts\n";

        job::Request export_request; export_request.kind = job::Kind::export_gcode;
        export_request.snapshot = first.calculated; export_request.input_path = open.input_path;
        export_request.destination = directory / "corrected.gcode";
        auto saved = job::execute(export_request);
        require(saved.error.empty() && !saved.cancelled && fs::exists(export_request.destination.string()+".report.json"),
                "Background export did not publish both files");
        require(files::load(export_request.destination).text == first.calculated->result.output, "Export changed output");
        auto collision = job::execute(export_request);
        require(collision.error.empty() && collision.request.destination!=export_request.destination &&
                files::load(collision.request.destination).text==first.calculated->result.output &&
                fs::exists(collision.request.destination.string()+".report.json") &&
                files::load(export_request.destination).text == first.calculated->result.output,
                "Export overwrote an existing file");
        export_request.kind = job::Kind::export_csv; export_request.snapshot = travel.calculated;
        export_request.destination = directory / "clearance.csv";
        require(job::execute(export_request).error.empty(), "CSV export failed");
        require(files::load(export_request.destination).text == csv, "CSV export changed report");
        const auto repeated_csv=job::execute(export_request);
        require(repeated_csv.error.empty() && repeated_csv.request.destination!=export_request.destination &&
                files::load(export_request.destination).text==csv && files::load(repeated_csv.request.destination).text==csv,
                "CSV export overwrote an existing file");
        auto tampered = std::make_shared<job::Snapshot>(*first.calculated);
        tampered->result.output += "G1 X123 Y456\n";
        export_request.snapshot = tampered; export_request.destination = directory / "tampered.csv";
        require(!job::execute(export_request).error.empty() && !fs::exists(export_request.destination),
                "CSV export accepted tampered geometry");
        for (const auto& entry : fs::directory_iterator(directory))
            require(!entry.is_directory(), "Export leaked a staging directory");
        require(files::load(open.input_path).text == loaded.loaded->text, "Original input was modified");
        std::cout << "PASS export snapshots, collision protection, validation and staging cleanup\n";

        // A realistic large single-file workload, without timing-dependent assertions.
        std::string large = "G21\nG90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F600\n";
        for (int i = 0; i < 100000; ++i) large += i % 2 ? "G1 X1 Y1\n" : "G1 X2 Y2\n";
        auto big_source = std::make_shared<const Source>(decode(large, "large-demo"));
        Settings neutral; neutral.outside = Outside::inside_only;
        neutral.x.offset_max = 1;
        const auto big = run(big_source, neutral);
        require(big.calculated && big.calculated->result.success && big.calculated->output.shortened &&
                big.calculated->output.rows.size() <= preview::row_limit, "Large job previews not bounded");
        std::cout << "BENCH 100000 moves: calculation/preflight " << big.calculated->calculation_ms
                  << " ms, inspection preparation " << big.calculated->preparation_ms << " ms\n";
        job::Request background; background.source = big_source; background.settings = neutral;
        std::atomic<bool> started{};
        job::Completion stopped;
        std::jthread worker([&](std::stop_token stop) { started = true; stopped = job::execute(background, stop); });
        while (!started.load()) std::this_thread::yield();
        worker.request_stop(); worker.join();
        require(stopped.cancelled && !stopped.calculated, "Worker cancellation exposed a completed large result");
        std::cout << "PASS bounded large-file inspection and worker cancellation\n";
        std::cout << "Artifacts: " << files::utf8_path(directory) << '\n';
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
