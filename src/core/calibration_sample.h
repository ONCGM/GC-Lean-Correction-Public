#pragma once
#include "correction.h"

namespace lean {
// Geometry for the source routine only; never modifies measured calibration.
struct CalibrationSampleOptions {
    double xmin{}, xmax{190}, ymin{}, ymax{190}, inset{5};
};
CalibrationSampleOptions calibration_sample_defaults(const Settings& settings);
Grid calibration_sample_centers(const CalibrationSampleOptions& options);
// Uncorrected source template: nine radius-5 circles, row/column sewing and an X per cell.
// Calculate normally to apply the selected calibration before corrected export.
Source calibration_sample(const Settings& settings);
Source calibration_sample(const Settings& settings, const CalibrationSampleOptions& options);
}
