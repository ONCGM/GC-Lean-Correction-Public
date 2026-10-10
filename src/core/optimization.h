#pragma once
#include "parser.h"

namespace lean::detail {
std::string without_axes(const Line& line);
std::vector<bool> permitted_omissions(const Program& source, const Result& result, std::stop_token stop);
void optimize_lifts(const Program& source, const Settings& settings, Result& result, std::stop_token stop);
} // namespace lean::detail
