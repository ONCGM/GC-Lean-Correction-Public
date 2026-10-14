#pragma once
#include "parser.h"
namespace lean::detail
{
Result plan(const Source &, const Settings &, std::stop_token);
void validate_plan(const Source &, const Result &, std::stop_token, bool allow_arcs = false);
} // namespace lean::detail
