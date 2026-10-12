#pragma once
#include <array>
#include <cstddef>
#include <vector>

namespace lean
{
struct GridPoint
{
    double nominal_x{}, nominal_y{}, x{}, y{}, z{};
    bool measured{}, confirmed{};
    bool operator==(const GridPoint &) const = default;
};
struct Grid
{
    std::size_t rows{2}, columns{2};
    double xmin{}, xmax{120}, ymin{}, ymax{250};
    bool pinned{true};
    std::vector<GridPoint> points;
    std::vector<GridPoint> archived;
};
struct Triangle
{
    GridPoint a, b, c;
    bool helper{};
};
Grid make_grid(std::size_t rows = 2, std::size_t columns = 2, double xmin = 0, double xmax = 120,
               double ymin = 0, double ymax = 250);
void validate_grid(const Grid &grid);
bool corners_confirmed(const Grid &grid);
std::vector<Triangle> grid_triangles(const Grid &grid);
double grid_offset(const std::vector<Triangle> &mesh, double x, double y);
std::vector<double> grid_crossings(const std::vector<Triangle> &mesh, double x0, double y0,
                                   double x1, double y1);
Grid resize_grid(const Grid &grid, std::size_t rows, std::size_t columns);
Grid resize_grid(const Grid &grid, std::size_t rows, std::size_t columns,
                 double xmin, double xmax, double ymin, double ymax);
void pin_grid(Grid &grid);
void average_point(Grid &grid, std::size_t index);
} // namespace lean
