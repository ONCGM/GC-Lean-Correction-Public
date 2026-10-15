#pragma once

#include "grid.h"
#include <cstddef>
#include <optional>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

// This module uses standard C++ only. It owns its data, not GUI controls.
namespace lean {

inline constexpr std::size_t max_input_bytes = 32 * 1024 * 1024;
inline constexpr double max_coordinate = 1'000'000'000.0;

struct Source {
    std::string name;
    std::string text; // Valid UTF-8 without a BOM; original line endings retained.
    std::string encoding;
    std::size_t byte_count{};
};

enum class Frequency { continuous, pen_down };

struct Axis {
    double minimum{};
    double maximum{120};
    double offset_min{};
    double offset_max{};
};

enum class Surface { plane, grid, smooth };
enum class Outside { ask, inside_only, edge, slope };

struct Settings {
    Surface surface{Surface::plane};
    Outside outside{Outside::ask};
    bool protect_travel{false};
    double clearance{1}, contact_z{0};
    bool local_influence{true};
    double smoothing{0};
    Grid grid{make_grid()};
    bool subdivide{false};
    double segment_length{3};
    double z_error{0.01};
    Axis x;
    Axis y{0, 250, 0, 0};
    double source_up{2};
    double drawing_z_max{0}; // Z <= this is drawing; source_up is travel.
    std::optional<double> override_up;
    std::optional<double> override_down;
    std::optional<double> minimum_z;
    std::optional<double> maximum_z;
    Frequency frequency{Frequency::continuous};
    bool assume_mm_absolute{true};
    bool skip_redundant_lifts{false};
    bool preserve_arcs{false}; // Native G17/G90 G2/G3; original XY/I/J/R words stay intact.
    bool allow_arc_mismatch{false}; // Explicitly accept uncertified drawing Z fit, never malformed XY.
    double arc_z_tolerance{0.01};
    bool convert_paths{false}; // Explicit G91 / G17 G2/G3 conversion to absolute G0/G1.
    double arc_tolerance{0.01}; // Maximum XY chord error in mm.
    bool servo_pen{false}; // Preserve M3/S; never invent Z for servo-only files.
    double servo_up{180}, servo_down{90};
    std::optional<double> drawing_feed, travel_feed, lowering_feed, lifting_feed;
    std::optional<double> z_speed_limit; // Component speed, mm/min, on final emitted geometry.
};

struct Diagnostic {
    std::size_t line{}; // One-based source line; zero denotes a job-level message.
    bool error{};
    std::string message;
    bool warning{}; // Actionable but exportable; error still blocks calculation.
};

struct Change {
    std::size_t source_line{};
    std::size_t output_line{};
    std::optional<int> source_n;
    std::optional<double> x;
    std::optional<double> y;
    double original_z{};
    double requested_z{};
    double written_z{};
    bool inserted{};
    bool clamped{};
    bool drawing{};
    std::string reason;
    bool omitted{}; // Axis words suppressed; written_z is the held actual Z.
    bool generated{};
    bool z_only{};
    double fraction{}; // Position along the original XY move for generated points.
};

struct SkippedLift {
    std::size_t lift_line{}, lower_line{};
    double x{}, y{};
    bool lower_omitted{};
};

struct Result {
    struct FeedChange {
        std::size_t source_line{}, output_line{};
        std::string category;
        std::optional<double> original_feed;
        std::optional<double> written_feed;
        bool rapid_converted{}, z_limited{}, restored{};
    };
    std::vector<FeedChange> feed_changes;
    std::shared_ptr<const Settings> feed_settings;
    std::shared_ptr<const Settings> compatibility_settings; // Replay original input before export.
    std::shared_ptr<const Settings> native_arc_settings;
    bool planned{};
    bool success{};
    bool cancelled{};
    std::string output;
    std::vector<Diagnostic> diagnostics;
    std::vector<Change> changes;
    std::size_t line_count{};
    std::size_t inserted{};
    std::size_t replaced{};
    std::size_t clamped{};
    std::size_t omitted{};
    std::vector<SkippedLift> skipped_lifts;
    std::optional<double> x_min, x_max, y_min, y_max;
    std::optional<double> drawing_min, drawing_max;
    std::vector<double> source_z_levels;
    std::vector<std::size_t> output_sources; // One source line per emitted line; empty means identity.
    std::size_t generated_moves{};
};

Source decode(std::string_view bytes, std::string name = {});
Settings example_settings();
void validate_settings(const Settings& settings);
double plane_offset(double x, double y, const Settings& settings);
Result calculate(const Source& source, const Settings& settings,
                 std::stop_token stop = {});
// Used again immediately before export to reject stale/tampered output.
void validate_output(const Source& source, const Result& result,
                     std::stop_token stop = {});
std::string make_report(const Source& source, const Settings& settings,
                        const Result& result, std::stop_token stop = {});
std::string number(double value, int decimals = 4);

} // namespace lean
