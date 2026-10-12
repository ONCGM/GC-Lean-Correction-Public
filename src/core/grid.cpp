#include "grid.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lean
{
namespace
{
double cross(double ax, double ay, double bx, double by)
{
    return ax * by - ay * bx;
}
double area(const GridPoint &a, const GridPoint &b, const GridPoint &c)
{
    return cross(b.x - a.x, b.y - a.y, c.x - a.x, c.y - a.y);
}
void finite(double x)
{
    if (!std::isfinite(x) || std::abs(x) > 1e9)
        throw std::runtime_error("Grid values must be finite and within +/-1e9.");
}
void dimensions(std::size_t rows, std::size_t cols)
{
    if (rows < 2 || cols < 2 || rows > 16 || cols > 16)
        throw std::runtime_error("Grid dimensions must be 2..16.");
}
std::vector<Triangle> mesh(const std::vector<GridPoint> &p, std::size_t rows, std::size_t cols,
                           bool ring)
{
    std::vector<Triangle> out;
    for (std::size_t r = 0; r + 1 < rows; ++r)
        for (std::size_t c = 0; c + 1 < cols; ++c)
        {
            const auto &a = p[r * cols + c];
            const auto &b = p[r * cols + c + 1];
            const auto &d = p[(r + 1) * cols + c];
            const auto &e = p[(r + 1) * cols + c + 1];
            const bool helper = ring && (r == 0 || c == 0 || r + 2 == rows || c + 2 == cols);
            // A convex cell gives both triangles a consistent orientation.
            const double scale =
                std::max({std::hypot(b.x - a.x, b.y - a.y), std::hypot(d.x - a.x, d.y - a.y),
                          std::hypot(e.x - a.x, e.y - a.y)});
            const double eps = std::max(1e-16, scale * scale * 1e-12);
            if (area(a, b, e) <= eps || area(b, e, d) <= eps || area(e, d, a) <= eps ||
                area(d, a, b) <= eps)
                throw std::runtime_error(
                    "Grid points overlap or create a folded/near-degenerate cell.");
            out.push_back({a, b, e, helper});
            out.push_back({a, e, d, helper});
        }
    return out;
}
} // namespace
Grid make_grid(std::size_t rows, std::size_t cols, double xmin, double xmax, double ymin,
               double ymax)
{
    dimensions(rows, cols);
    for (double x : {xmin, xmax, ymin, ymax})
        finite(x);
    if (xmax - xmin < 1e-6 || ymax - ymin < 1e-6)
        throw std::runtime_error("Grid bounds need a positive span of at least 0.000001 mm.");
    Grid g;
    g.rows = rows;
    g.columns = cols;
    g.xmin = xmin;
    g.xmax = xmax;
    g.ymin = ymin;
    g.ymax = ymax;
    for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t c = 0; c < cols; ++c)
        {
            const double x = std::lerp(xmin, xmax, static_cast<double>(c) / static_cast<double>(cols - 1));
            const double y = std::lerp(ymin, ymax, static_cast<double>(r) / static_cast<double>(rows - 1));
            g.points.push_back({x, y, x, y, 0, false, false});
        }
    return g;
}
std::vector<Triangle> grid_triangles(const Grid &g)
{
    if (g.pinned)
        return mesh(g.points, g.rows, g.columns, false);
    double loX = g.xmin, hiX = g.xmax, loY = g.ymin, hiY = g.ymax;
    for (const auto &p : g.points)
    {
        loX = std::min(loX, p.x);
        hiX = std::max(hiX, p.x);
        loY = std::min(loY, p.y);
        hiY = std::max(hiY, p.y);
    }
    const double dx = (g.xmax - g.xmin) / static_cast<double>(g.columns - 1),
                 dy = (g.ymax - g.ymin) / static_cast<double>(g.rows - 1);
    loX -= dx;
    hiX += dx;
    loY -= dy;
    hiY += dy;
    const auto rows = g.rows + 2, cols = g.columns + 2;
    std::vector<GridPoint> p(rows * cols);
    for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t c = 0; c < cols; ++c)
        {
            const auto rr = std::clamp(r, std::size_t{1}, g.rows) - 1,
                       cc = std::clamp(c, std::size_t{1}, g.columns) - 1;
            auto q = g.points[rr * g.columns + cc];
            if (c == 0)
                q.x = loX;
            if (c + 1 == cols)
                q.x = hiX;
            if (r == 0)
                q.y = loY;
            if (r + 1 == rows)
                q.y = hiY;
            finite(q.x);
            finite(q.y);
            p[r * cols + c] = q;
        }
    return mesh(p, rows, cols, true);
}
void validate_grid(const Grid &g)
{
    dimensions(g.rows, g.columns);
    const auto regular = make_grid(g.rows, g.columns, g.xmin, g.xmax, g.ymin, g.ymax);
    if (g.points.size() != g.rows * g.columns || g.archived.size() > 2048)
        throw std::runtime_error("Invalid grid point count or archive exceeds 2048 measurements.");
    for (const auto &p : g.archived)
        for (double x : {p.x, p.y, p.z, p.nominal_x, p.nominal_y})
            finite(x);
    for (std::size_t i = 0; i < g.points.size(); ++i)
    {
        const auto &p = g.points[i];
        const auto &n = regular.points[i];
        for (double x : {p.x, p.y, p.z, p.nominal_x, p.nominal_y})
            finite(x);
        if (p.nominal_x != n.x || p.nominal_y != n.y)
            throw std::runtime_error(
                "Grid nominal coordinates do not match its bounds/dimensions.");
        const auto r = i / g.columns, c = i % g.columns;
        if (g.pinned && ((c == 0 && p.x != g.xmin) || (c + 1 == g.columns && p.x != g.xmax) ||
                         (r == 0 && p.y != g.ymin) || (r + 1 == g.rows && p.y != g.ymax)))
            throw std::runtime_error("Pinned boundary points must stay on their boundary.");
        if (c && p.x <= g.points[i - 1].x)
            throw std::runtime_error("Grid X coordinates must increase across each row.");
        if (r && p.y <= g.points[i - g.columns].y)
            throw std::runtime_error("Grid Y coordinates must increase along each column.");
    }
    // Positive convex cells and a simple boundary prevent global mesh overlap.
    std::vector<GridPoint> boundary;
    for (std::size_t c = 0; c < g.columns; ++c)
        boundary.push_back(g.points[c]);
    for (std::size_t r = 1; r < g.rows; ++r)
        boundary.push_back(g.points[r * g.columns + g.columns - 1]);
    for (std::size_t c = g.columns - 1; c-- > 0;)
        boundary.push_back(g.points[(g.rows - 1) * g.columns + c]);
    for (std::size_t r = g.rows - 1; --r > 0;)
        boundary.push_back(g.points[r * g.columns]);
    for (std::size_t i = 0; i < boundary.size(); ++i)
        for (std::size_t j = i + 2; j < boundary.size(); ++j)
        {
            if (i == 0 && j + 1 == boundary.size())
                continue;
            const auto &a = boundary[i];
            const auto &b = boundary[(i + 1) % boundary.size()];
            const auto &c = boundary[j];
            const auto &d = boundary[(j + 1) % boundary.size()];
            if (area(a, b, c) * area(a, b, d) <= 0 && area(c, d, a) * area(c, d, b) <= 0 &&
                std::max(std::min(a.x, b.x), std::min(c.x, d.x)) <=
                    std::min(std::max(a.x, b.x), std::max(c.x, d.x)) &&
                std::max(std::min(a.y, b.y), std::min(c.y, d.y)) <=
                    std::min(std::max(a.y, b.y), std::max(c.y, d.y)))
                throw std::runtime_error("Grid boundary intersects itself.");
        }
    (void)grid_triangles(g);
}
bool corners_confirmed(const Grid &g)
{
    return g.points.size() == g.rows * g.columns && g.points.front().confirmed &&
           g.points[g.columns - 1].confirmed && g.points[(g.rows - 1) * g.columns].confirmed &&
           g.points.back().confirmed;
}
double grid_offset(const std::vector<Triangle> &triangles, double x, double y)
{
    GridPoint p;
    p.x = x;
    p.y = y;
    double best_margin = -1e-10, boundary_value = 0;
    bool boundary_candidate = false;
    for (const auto &t : triangles)
    {
        const double den = area(t.a, t.b, t.c), u = area(p, t.b, t.c) / den,
                     v = area(t.a, p, t.c) / den, w = 1 - u - v;
        if (u >= 0 && v >= 0 && w >= 0)
            return u * t.a.z + v * t.b.z + w * t.c.z;
        // Prefer an actually containing triangle over a neighboring triangle
        // that only falls within roundoff tolerance. On a shared edge, clamp
        // tiny negative weights rather than extrapolating a steep surface.
        const double margin = std::min({u, v, w});
        if (margin >= best_margin)
        {
            best_margin = margin;
            const double a = std::max(0.0, u), b = std::max(0.0, v), c = std::max(0.0, w);
            boundary_value = (a * t.a.z + b * t.b.z + c * t.c.z) / (a + b + c);
            boundary_candidate = true;
        }
    }
    if (boundary_candidate) return boundary_value;
    throw std::runtime_error("Point lies outside the grid interpolation support.");
}
std::vector<double> grid_crossings(const std::vector<Triangle> &triangles, double x0, double y0,
                                   double x1, double y1)
{
    std::vector<double> ts{0, 1};
    const double dx = x1 - x0, dy = y1 - y0;
    for (const auto &t : triangles)
        for (const auto &edge : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
        {
            const double ex = edge.second.x - edge.first.x, ey = edge.second.y - edge.first.y;
            const double den = cross(dx, dy, ex, ey);
            if (den == 0)
                continue;
            const double qx = edge.first.x - x0, qy = edge.first.y - y0;
            const double u = cross(qx, qy, ex, ey) / den, v = cross(qx, qy, dx, dy) / den;
            if (u > 0 && u < 1 && v >= -1e-10 && v <= 1 + 1e-10)
                ts.push_back(u);
        }
    std::sort(ts.begin(), ts.end());
    ts.erase(std::unique(ts.begin(), ts.end()), ts.end());
    return ts;
}
Grid resize_grid(const Grid &old, std::size_t rows, std::size_t cols)
{
    return resize_grid(old, rows, cols, old.xmin, old.xmax, old.ymin, old.ymax);
}
Grid resize_grid(const Grid &old, std::size_t rows, std::size_t cols,
                 double xmin, double xmax, double ymin, double ymax)
{
    validate_grid(old);
    auto g = make_grid(rows, cols, xmin, xmax, ymin, ymax);
    g.pinned = old.pinned;
    g.archived = old.archived;
    const auto triangles = grid_triangles(old);
    const auto same = [](const GridPoint &a, const GridPoint &b) {
        return std::abs(a.nominal_x - b.nominal_x) <= 1e-9 &&
               std::abs(a.nominal_y - b.nominal_y) <= 1e-9;
    };
    for (const auto &p : old.points)
        if (std::none_of(g.points.begin(), g.points.end(),
                         [&](const auto &q) { return same(p, q); }))
        {
            std::erase_if(g.archived, [&](const auto &q) { return same(p, q); });
            g.archived.push_back(p);
        }
    for (auto &p : g.points)
    {
        const auto previous = std::find_if(old.points.begin(), old.points.end(),
                                           [&](const auto &q) { return same(p, q); });
        const auto archived = std::find_if(g.archived.begin(), g.archived.end(),
                                           [&](const auto &q) { return same(p, q); });
        const auto nx = p.nominal_x, ny = p.nominal_y;
        if (previous != old.points.end())
            p = *previous;
        else if (archived != g.archived.end())
        {
            p = *archived;
            g.archived.erase(archived);
        }
        else if (p.x >= old.xmin && p.x <= old.xmax &&
                 p.y >= old.ymin && p.y <= old.ymax)
            p.z = grid_offset(triangles, p.x, p.y);
        p.nominal_x = nx;
        p.nominal_y = ny;
    }
    validate_grid(g);
    return g;
}
void pin_grid(Grid &g)
{
    auto candidate = g;
    candidate.pinned = true;
    for (std::size_t i = 0; i < candidate.points.size(); ++i)
    {
        auto &p = candidate.points[i];
        const auto r = i / g.columns, c = i % g.columns;
        const auto x = p.x, y = p.y;
        if (c == 0)
            p.x = g.xmin;
        if (c + 1 == g.columns)
            p.x = g.xmax;
        if (r == 0)
            p.y = g.ymin;
        if (r + 1 == g.rows)
            p.y = g.ymax;
        if (p.x != x || p.y != y)
        {
            p.measured = false;
            p.confirmed = false;
        }
    }
    validate_grid(candidate);
    g = std::move(candidate);
}
void average_point(Grid &g, std::size_t i)
{
    if (i >= g.points.size())
        throw std::runtime_error("Invalid selected point.");
    const auto r = static_cast<int>(i / g.columns), c = static_cast<int>(i % g.columns);
    double total = 0;
    int count = 0;
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc)
        {
            const int rr = r + dr, cc = c + dc;
            if ((dr || dc) && rr >= 0 && cc >= 0 && rr < static_cast<int>(g.rows) &&
                cc < static_cast<int>(g.columns))
            {
                total += g.points[rr * g.columns + cc].z;
                ++count;
            }
        }
    g.points[i].z = total / count;
    g.points[i].measured = false;
    g.points[i].confirmed = true;
}
} // namespace lean
