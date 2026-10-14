#pragma once
#include "correction.h"

namespace lean {
// A per-result view; no GUI or mutable application state. Counts may overlap.
struct InspectionCounts {
    std::size_t generated_xy{}, generated_z_only{}, omitted{}, clamped{}, warnings{}, errors{};
};
InspectionCounts inspection_counts(const Result& result);
// All change, feed and diagnostic rows, including diagnostics without a change.
// UTF-8, CRLF, quoted text fields; text cells are protected against CSV formulas.
std::string make_csv(const Source& source, const Result& result, std::stop_token stop = {});
}
