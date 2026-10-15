#pragma once
#include "core/correction.h"
namespace lean::drawing {
struct Point { double x{}, y{}; std::optional<double> z; double progress{}; };
struct Segment { Point a,b; bool drawing{}, xy_known{true}; };
struct Plot {
    std::vector<Segment> segments;
    std::optional<double> xmin,xmax,ymin,ymax,zmin,zmax;
    std::string note;
    bool sampled{};
};
// Bounded display geometry only. Progress uses original source-line order, not seconds.
Plot prepare(const Source&, const Settings&, const std::vector<std::size_t>& mapping = {}, std::stop_token stop = {});
}
