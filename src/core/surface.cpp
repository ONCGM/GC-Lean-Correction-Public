#include "surface.h"
#include "compatibility.h"
#include "parser.h"
#include <algorithm>
#include <cmath>
#include <numeric>
namespace lean
{
namespace
{
void unique(std::vector<double> &v)
{
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
}
double cross(double ax, double ay, double bx, double by)
{
    return ax * by - ay * bx;
}
} // namespace
SurfaceModel::SurfaceModel(const Settings &s, std::stop_token stop) : s_(s)
{
    xmin = s.surface == Surface::plane ? s.x.minimum : s.grid.xmin;
    xmax = s.surface == Surface::plane ? s.x.maximum : s.grid.xmax;
    ymin = s.surface == Surface::plane ? s.y.minimum : s.grid.ymin;
    ymax = s.surface == Surface::plane ? s.y.maximum : s.grid.ymax;
    if (s.surface == Surface::plane)
        return;
    mesh_ = grid_triangles(s.grid);
    if (s.surface != Surface::smooth)
        return;
    const auto &p = s.grid.points;
    const auto n = p.size();
    scale_x_ = (xmax - xmin) / double(s.grid.columns - 1);
    scale_y_ = (ymax - ymin) / double(s.grid.rows - 1);
    radius_ = s.local_influence ? 2.5 : 1.0;
    mean_ = std::accumulate(p.begin(), p.end(), 0.0,
                            [](double a, const GridPoint &b) { return a + b.z; }) /
            double(n);
    std::vector<double> a(n * n), b(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        detail::check_cancel(stop);
        b[i] = p[i].z - mean_;
        for (std::size_t j = 0; j < n; ++j)
            a[i * n + j] =
                kernel(std::hypot((p[i].x - p[j].x) / scale_x_, (p[i].y - p[j].y) / scale_y_));
        a[i * n + i] += s.smoothing;
    }
    // Cholesky of positive definite radial kernels; reject ill-conditioned exact fits.
    for (std::size_t i = 0; i < n; ++i)
    {
        detail::check_cancel(stop);
        for (std::size_t j = 0; j <= i; ++j)
        {
            double v = a[i * n + j];
            for (std::size_t k = 0; k < j; ++k)
                v -= a[i * n + k] * a[j * n + k];
            if (i == j)
            {
                if (v < 1e-13)
                    throw detail::Failure(0, "Smooth fit is ill-conditioned. Use local influence "
                                             "or increase smoothing.");
                a[i * n + j] = std::sqrt(v);
            }
            else
                a[i * n + j] = v / a[j * n + j];
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
            b[i] -= a[i * n + j] * b[j];
        b[i] /= a[i * n + i];
    }
    weights_ = b;
    for (std::size_t i = n; i-- > 0;)
    {
        for (std::size_t j = i + 1; j < n; ++j)
            weights_[i] -= a[j * n + i] * weights_[j];
        weights_[i] /= a[i * n + i];
    }
    double sum = 0;
    for (double w : weights_)
        sum += std::abs(w);
    const double physical_radius = radius_ * std::min(scale_x_, scale_y_);
    gradient_bound_ = sum * (s.local_influence ? 20 : 2) / physical_radius;
    curvature_bound_ = sum * (s.local_influence ? 60 : 6) / (physical_radius * physical_radius);
    third_bound_ = sum * (s.local_influence ? 500 : 30) /
                   (physical_radius * physical_radius * physical_radius);
    for (const auto &q : p)
    {
        const double e = raw(q.x, q.y) - q.z;
        residual_max = std::max(residual_max, std::abs(e));
        residual_rms += e * e;
    }
    residual_rms = std::sqrt(residual_rms / double(n));
    if (!std::isfinite(residual_max) || (!s.smoothing && residual_max > 1e-7))
        throw detail::Failure(0, "Smooth fit cannot meet exact measurement tolerance.");
}
double SurfaceModel::kernel(double distance) const
{
    const double r = distance / radius_;
    if (!s_.local_influence)
        return std::exp(-r * r);
    if (r >= 1)
        return 0;
    return std::pow(1 - r, 4) * (4 * r + 1);
}
bool SurfaceModel::inside(double x, double y) const
{
    return x >= xmin && x <= xmax && y >= ymin && y <= ymax;
}
double SurfaceModel::raw(double x, double y) const
{
    if (s_.surface == Surface::plane)
        return plane_offset(x, y, s_);
    if (s_.surface == Surface::grid)
        return grid_offset(mesh_, x, y);
    double z = mean_;
    for (std::size_t i = 0; i < weights_.size(); ++i)
    {
        const auto &p = s_.grid.points[i];
        z += weights_[i] * kernel(std::hypot((x - p.x) / scale_x_, (y - p.y) / scale_y_));
    }
    return z;
}
std::pair<double, double> SurfaceModel::gradient(double x, double y) const
{
    if (s_.surface == Surface::plane)
        return {(s_.x.offset_max - s_.x.offset_min) / (xmax - xmin),
                (s_.y.offset_max - s_.y.offset_min) / (ymax - ymin)};
    if (s_.surface == Surface::grid)
    {
        for (const auto &t : mesh_)
        {
            const double ax = t.b.x - t.a.x, ay = t.b.y - t.a.y, bx = t.c.x - t.a.x,
                         by = t.c.y - t.a.y, d = cross(ax, ay, bx, by);
            const double u = cross(x - t.a.x, y - t.a.y, bx, by) / d,
                         v = cross(ax, ay, x - t.a.x, y - t.a.y) / d;
            if (u >= -1e-10 && v >= -1e-10 && u + v <= 1 + 1e-10)
                return {((t.b.z - t.a.z) * by - (t.c.z - t.a.z) * ay) / d,
                        (ax * (t.c.z - t.a.z) - bx * (t.b.z - t.a.z)) / d};
        }
        throw detail::Failure(0, "No boundary triangle for slope extension.");
    }
    double gx = 0, gy = 0;
    for (std::size_t i = 0; i < weights_.size(); ++i)
    {
        const auto &p = s_.grid.points[i];
        const double dx = x - p.x, dy = y - p.y,
                     r = std::hypot(dx / scale_x_, dy / scale_y_) / radius_;
        const double factor = s_.local_influence
                                  ? (r < 1 ? -20 * std::pow(1 - r, 3) / (radius_ * radius_) : 0)
                                  : -2 * std::exp(-r * r) / (radius_ * radius_);
        gx += weights_[i] * factor * dx / (scale_x_ * scale_x_);
        gy += weights_[i] * factor * dy / (scale_y_ * scale_y_);
    }
    return {gx, gy};
}
double SurfaceModel::offset(double x, double y, bool apply) const
{
    if (!apply)
        return 0;
    if (inside(x, y))
        return raw(x, y);
    if (s_.outside == Outside::ask)
        throw detail::Failure(
            0, "Drawing/travel leaves the calibration rectangle. Choose an outside-area policy.");
    if (s_.outside == Outside::inside_only)
        return 0;
    const double cx = std::clamp(x, xmin, xmax), cy = std::clamp(y, ymin, ymax);
    const double z = raw(cx, cy);
    if (s_.outside == Outside::edge)
        return z;
    const auto [gx, gy] = gradient(cx, cy);
    return z + gx * (x - cx) + gy * (y - cy);
}
double SurfaceModel::segment_offset(double x, double y, double rx, double ry) const
{
    if (inside(rx, ry))
        return raw(std::clamp(x, xmin, xmax), std::clamp(y, ymin, ymax));
    if (s_.outside == Outside::inside_only)
        return 0;
    if (s_.surface == Surface::grid && s_.outside == Outside::slope && !inside(rx, ry))
    {
        const double cx = std::clamp(x, xmin, xmax), cy = std::clamp(y, ymin, ymax);
        const auto [gx, gy] = gradient(std::clamp(rx, xmin, xmax), std::clamp(ry, ymin, ymax));
        return raw(cx, cy) + gx * (x - cx) + gy * (y - cy);
    }
    return offset(x, y);
}
std::vector<double> SurfaceModel::crossings(double x0, double y0, double x1, double y1) const
{
    std::vector<double> cuts{0, 1};
    for (double x : {xmin, xmax})
        if (x0 != x1)
        {
            const double t = (x - x0) / (x1 - x0);
            if (t > 0 && t < 1)
                cuts.push_back(t);
        }
    for (double y : {ymin, ymax})
        if (y0 != y1)
        {
            const double t = (y - y0) / (y1 - y0);
            if (t > 0 && t < 1)
                cuts.push_back(t);
        }
    unique(cuts);
    const auto areas = cuts;
    if (s_.surface == Surface::grid)
        for (std::size_t i = 1; i < areas.size(); ++i)
        {
            const double a = areas[i - 1], b = areas[i];
            const double ax = std::clamp(std::lerp(x0, x1, a), xmin, xmax),
                         ay = std::clamp(std::lerp(y0, y1, a), ymin, ymax),
                         bx = std::clamp(std::lerp(x0, x1, b), xmin, xmax),
                         by = std::clamp(std::lerp(y0, y1, b), ymin, ymax);
            for (double t : grid_crossings(mesh_, ax, ay, bx, by))
                if (t > 0 && t < 1)
                    cuts.push_back(std::lerp(a, b, t));
        }
    unique(cuts);
    return cuts;
}
double SurfaceModel::curvature(double x0, double y0, double x1, double y1) const
{
    if (s_.surface != Surface::smooth)
        return 0;
    const auto distance = [&](double x, double y) {
        return std::hypot(x - std::clamp(x, xmin, xmax), y - std::clamp(y, ymin, ymax));
    };
    return s_.outside == Outside::slope
               ? 3 * curvature_bound_ + std::max(distance(x0, y0), distance(x1, y1)) * third_bound_
               : curvature_bound_;
}
double SurfaceModel::path_upper(double x0, double y0, double x1, double y1,
                                std::stop_token stop) const
{
    auto cuts = crossings(x0, y0, x1, y1);
    double peak = -1e300;
    std::size_t count = 0;
    const auto point = [&](double t) {
        return std::pair{std::lerp(x0, x1, t), std::lerp(y0, y1, t)};
    };
    for (std::size_t i = 1; i < cuts.size(); ++i)
    {
        std::vector<std::pair<double, double>> pending{{cuts[i - 1], cuts[i]}};
        while (!pending.empty())
        {
            detail::check_cancel(stop);
            if (++count > 250000)
                throw detail::Failure(0, "Clearance refinement exceeds limit. Reduce job size or "
                                         "smooth-fit complexity.");
            const auto [a, b] = pending.back();
            pending.pop_back();
            const auto [ax, ay] = point(a);
            const auto [bx, by] = point(b);
            const auto [mx, my] = point((a + b) / 2);
            const bool apply = s_.outside != Outside::inside_only || inside(mx, my);
            const double za = segment_offset(ax, ay, mx, my), zb = segment_offset(bx, by, mx, my),
                         zm = segment_offset(mx, my, mx, my);
            const double lower = std::max({za, zb, zm});
            const double bound =
                std::max(za, zb) + (apply ? curvature(ax, ay, bx, by) : 0) *
                                       (std::pow(bx - ax, 2) + std::pow(by - ay, 2)) / 8;
            if (bound - lower <= s_.z_error || s_.surface != Surface::smooth)
            {
                peak = std::max(peak, bound);
                continue;
            }
            const double m = (a + b) / 2;
            if (m == a || m == b)
                throw detail::Failure(0, "Clearance interval precision exhausted.");
            pending.push_back({a, m});
            pending.push_back({m, b});
        }
    }
    return peak;
}
std::optional<double> SurfaceModel::arc_gradient_bound(const std::array<double,4>& b) const
{
    const bool contained=b[0]>=xmin && b[1]<=xmax && b[2]>=ymin && b[3]<=ymax;
    const bool disjoint=b[1]<xmin || b[0]>xmax || b[3]<ymin || b[2]>ymax;
    if(!contained && s_.outside==Outside::inside_only) {
        if(disjoint)return 0.;
        // A zero plane is continuous even across the calibration boundary.
        if(s_.surface==Surface::plane && s_.x.offset_min==0 && s_.x.offset_max==0 &&
           s_.y.offset_min==0 && s_.y.offset_max==0)return 0.;
        return {};
    }
    if(!contained && s_.outside==Outside::ask)return {};
    if(s_.surface==Surface::plane) {
        const auto [gx,gy]=gradient(xmin,ymin);return std::hypot(gx,gy);
    }
    if(s_.surface==Surface::grid) {
        if(!contained && s_.outside==Outside::slope)return {};
        double bound=0;
        for(const auto& t:mesh_) {
            const double ax=t.b.x-t.a.x,ay=t.b.y-t.a.y,bx=t.c.x-t.a.x,by=t.c.y-t.a.y;
            const double d=ax*by-ay*bx;
            bound=std::max(bound,std::hypot(((t.b.z-t.a.z)*by-(t.c.z-t.a.z)*ay)/d,
                (ax*(t.c.z-t.a.z)-bx*(t.b.z-t.a.z))/d));
        }
        return bound;
    }
    if(contained || s_.outside!=Outside::slope)return gradient_bound_;
    const double dx=std::max({0.,xmin-b[0],b[1]-xmax}),dy=std::max({0.,ymin-b[2],b[3]-ymax});
    return 2*gradient_bound_+curvature_bound_*std::hypot(dx,dy);
}
bool needs_area_choice(const Source &source, const Settings &s, std::stop_token stop)
{
    if (s.outside != Outside::ask)
        return false;
    if (!s.preserve_arcs && (s.convert_paths || s.servo_pen)) return detail::compatible_needs_area_choice(source,s,stop);
    const double xmin = s.surface == Surface::plane ? s.x.minimum : s.grid.xmin,
                 xmax = s.surface == Surface::plane ? s.x.maximum : s.grid.xmax,
                 ymin = s.surface == Surface::plane ? s.y.minimum : s.grid.ymin,
                 ymax = s.surface == Surface::plane ? s.y.maximum : s.grid.ymax;
    const auto p = detail::parse(source.text, s.assume_mm_absolute, stop, s.preserve_arcs);
    for (const auto &l : p.lines) {
        detail::check_cancel(stop);
        if(l.arc && l.z && (*l.z<=s.drawing_z_max || s.protect_travel)) {
            const auto b=l.arc->bounds();
            if(b[0]<xmin || b[1]>xmax || b[2]<ymin || b[3]>ymax)return true;
        }
        if (l.moves && l.x && l.y && l.z && (*l.z <= s.drawing_z_max || s.protect_travel) &&
            (*l.x < xmin || *l.x > xmax || *l.y < ymin || *l.y > ymax))
            return true;
    }
    return false;
}
} // namespace lean
