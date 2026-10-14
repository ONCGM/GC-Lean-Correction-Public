#pragma once
#include "correction.h"
#include <array>
#include <utility>

namespace lean::detail {
struct Line;
struct Arc {
    double x0{}, y0{}, x1{}, y1{}, cx{}, cy{}, radius{}, angle{}, turn{}, radial_error{};
    std::pair<double,double> point(double t) const;
    std::array<double,4> bounds() const; // xmin, xmax, ymin, ymax, including endpoints
    double length() const;
};
Arc read_arc(const Line&, double x0, double y0, std::size_t line);
struct ArcMatch { bool matched{}; double observed{}, bound{}; std::string reason; };
}
namespace lean { class SurfaceModel; }
namespace lean::detail {
ArcMatch match_arc(const Arc&, const SurfaceModel&, const Settings&, double source_start_z,
                   double source_end_z, double written_start_z, double written_end_z,
                   bool drawing, std::stop_token);
Result native_arcs(const Source&, const Settings&, std::stop_token);
void validate_native_arcs(const Source&, const Result&, std::stop_token);
}
