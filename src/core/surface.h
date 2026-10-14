#pragma once
#include "correction.h"
#include <array>
namespace lean
{
// Prepared once per job; fitted coefficients never replace calibration measurements.
class SurfaceModel
{
    Settings s_;
    std::vector<Triangle> mesh_;
    std::vector<double> weights_;
    double mean_{}, radius_{1}, scale_x_{1}, scale_y_{1}, gradient_bound_{}, curvature_bound_{},
        third_bound_{};
    double kernel(double distance) const;
    double raw(double x, double y) const;
    std::pair<double, double> gradient(double x, double y) const;

  public:
    double xmin{}, xmax{}, ymin{}, ymax{};
    double residual_max{}, residual_rms{};
    explicit SurfaceModel(const Settings &s, std::stop_token stop = {});
    bool inside(double x, double y) const;
    double offset(double x, double y, bool apply = true) const;
    double segment_offset(double x, double y, double rx, double ry) const;
    std::vector<double> crossings(double x0, double y0, double x1, double y1) const;
    double curvature(double x0, double y0, double x1, double y1) const;
    std::optional<double> arc_gradient_bound(const std::array<double,4>& bounds) const;
    double path_upper(double x0, double y0, double x1, double y1, std::stop_token stop) const;
};
bool needs_area_choice(const Source &, const Settings &, std::stop_token stop = {});
} // namespace lean
