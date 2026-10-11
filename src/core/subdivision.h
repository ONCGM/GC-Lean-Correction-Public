#pragma once
#include "parser.h"
namespace lean::detail
{
void subdivide_grid(const Program &source, const Settings &settings, Result &result,
                    std::stop_token stop);
void validate_subdivided(const Source &source, const Result &result, std::stop_token stop);
std::string segment_text(const Line &original, double x, double y, double z);
} // namespace lean::detail
