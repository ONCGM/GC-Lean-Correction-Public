# Surface model implementation — 12 October 2026

The shared model evaluates plane, triangulated linear grid, and smooth radial
fits. Area scope remains the calibration rectangle. Shifted grid coordinates
are used as measurement locations; generated XY stays on the original path.

## Smooth fitting

Local influence uses compact Wendland C2 bases `(1-r)^4 (4r+1)` for r < 1.
All-point influence uses Gaussian `exp(-r*r)` bases. Coordinate distances are
normalized by nominal X/Y grid spacing, preventing long narrow grids from
becoming ill-conditioned solely because of their aspect ratio. Compact support
radius is 2.5 grid spacings; Gaussian radius is one spacing. Global Gaussian
influence is nonzero everywhere; local evaluation uses nearby supported bases.
Coefficients are solved jointly, so local influence is not strict edit isolation.

The mean measurement is the constant background. Solve `(K + lambda I)w = z-mean`
with Cholesky. Lambda 0 is exact; the user can choose 0..1 regularization. Exact
fits must meet 1e-7 mm measurement residual; near-singular systems are rejected
with an actionable message. Fits never overwrite stored measurements. Report
maximum and RMS residuals. This is regularization, separate from Average neighbors.

References consulted: [Fasshauer's meshfree text, Wendland functions](https://www.math.iit.edu/~fass/603_book.pdf)
and [SciPy RBFInterpolator's Gaussian/regularization description](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.RBFInterpolator.html).
This implementation is standalone C++20; SciPy is not a runtime dependency.

## Bounds and output

For normalized radial bases, conservative Hessian norm bounds are 60/radius^2
(Wendland) and 6/radius^2 (Gaussian), multiplied by the sum of absolute weights.
Third derivative bounds 500/radius^3 and 30/radius^3 cover tangent extension.
Physical bounds use the smaller physical axis scale. Along each smooth path
interval, chord error is at most M*length^2/8. Add the 0.00005 mm rounding budget
for drawing subdivision. Extra segment length is optional; smooth accuracy
subdivision is automatic in Continuous mode. Linear paths split at mesh/area
and clamp crossings. Inside-only side changes produce explicit Z transitions.

Smooth clearance refines intervals until the conservative peak bound is within
the configured Z error of sampled lower bounds. It uses the upper bound, never
just the samples. Linear clearance checks every piecewise-linear boundary and
both sides of discontinuities. Targets round upward to four decimals. Maximum-Z
clamps remain exportable with line-specific UNMET CLEARANCE diagnostics.

Slope extension continues the tangent from the nearest rectangle point. Linear
grid tangents can jump outside at changes of boundary triangle; those transitions
are split/reported. Smooth tangent extension is continuous at the rectangle edge.
Inside-only means zero surface offset outside, including for clearance; it cannot
estimate uncalibrated external obstacles. Unknown initial XY is marked unchecked;
the destination target can trigger a Z-only pre-lift, but the unknown path cannot
be certified. Contact reference is user-provided, not inferred from pen pressure.

The planner preserves source comments on anchors, emits no repeated source
operations, checks generated G1 feed availability, and validates modal replay,
XY geometry, canonical generated text, source anchors, and report mapping before
export. No machine communication. Limits: 250,000 generated/output lines and
32 MiB output, with bounded refinement and cancellation. Profiles/reports now use
schema 3; profile versions 1 and 2 are still readable.
