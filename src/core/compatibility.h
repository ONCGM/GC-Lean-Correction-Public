#pragma once
#include "correction.h"
namespace lean::detail {
// Display-only normalization; never replaces the editable source.
Source preview_source(const Source&, const Settings&, std::vector<std::size_t>&, std::stop_token);
Result compatible(const Source&, const Settings&, std::stop_token);
void validate_compatible(const Source&, const Result&, std::stop_token);
bool compatible_needs_area_choice(const Source&, const Settings&, std::stop_token stop = {});
}
