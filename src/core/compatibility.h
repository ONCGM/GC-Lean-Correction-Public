#pragma once
#include "correction.h"
namespace lean::detail {
Result compatible(const Source&, const Settings&, std::stop_token);
void validate_compatible(const Source&, const Result&, std::stop_token);
bool compatible_needs_area_choice(const Source&, const Settings&);
}
