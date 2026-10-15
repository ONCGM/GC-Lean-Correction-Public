#pragma once
#include "correction.h"

namespace lean {
// Uncorrected source template: nine radius-5 circles, then row/column sewing.
// Calculate normally to apply the selected calibration before corrected export.
Source calibration_sample(const Settings& settings);
}
