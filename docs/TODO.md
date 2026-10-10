# GC-Lean remaining work

Reference checklist saved on 10 October 2026. The first usable plane-compensation
milestone is complete. The order below is suggested; this checklist records
future work and does not authorize implementation of every item.

See [ROADMAP.md](ROADMAP.md) for stages, [PRODUCT-SPEC.md](PRODUCT-SPEC.md) for
requirements, [DECISIONS.md](DECISIONS.md) for decisions and proposed defaults,
and [HANDOFF.md](HANDOFF.md) for session context. [USAGE.md](USAGE.md) defines
what the current build actually supports.

## Immediate: layout improvements (authorized 10 October 2026)

- [x] Add Diff as an extra tab containing Input / Output / Diff columns.
- [x] Retain the individual Changes, Input, and Output tabs.
- [x] Move Messages to the bottom left only, below the settings.
- [x] Add line-number gutters to every code pane, including the diff.
- [x] Verify the Debug build, existing correction tests, and bounded diff/line mapping.
- [x] Confirm the running GUI layout and populated gutters/diff from the owner's screenshot.
- [x] Set the default outer window size to 1080x720 pixels; if either dimension
      exceeds the display work area, use 85% of both work-area dimensions.
- [x] Owner accepted the layout/window-size slice for now; exhaustive small-display testing is deferred.
- [x] Add a default-on Sync scrolling toggle for all three Diff panes, with
      file-line alignment and horizontal synchronization.
- [x] Owner accepted the scroll-sync slice for now.

The original layout Debug build and all 3 CTest checks passed. The owner reports manual launch
works; the assistant launch did not display a window. The owner's screenshot
confirms the three code columns, line numbers, diff colors, retained tabs, and
bottom-left Messages. The subsequent profiles/optimization slice rebuilt
Debug and Release successfully, with all 4 CTest checks passing.

These layout changes take priority over the suggested sequence below.

## 1. Add the brush test to automated regression tests

- [x] Exercise the cube-shade fixture with its saved settings (preview_contract).
- [x] Owner accepted fixture coverage as sufficient, with minor physical testing on their side.
- [x] Keep the physically tested X maximum offset of -4 mm as the reference.
      Record any later successful -4.25/-4.5 calibration separately; those
      candidate values are not yet verified.

## 2. Save and load calibration profiles

- [x] Add named profiles for pens, workpieces, and work areas.
- [x] Store rectangle, plane offsets, source heights, overrides, limits, and
      correction mode.
- [x] Use versioned JSON and validate loaded settings.
- [x] Add Settings for window size, startup calibration, and default Diff synchronization.
- [ ] Owner GUI check: save/load a profile and restart with the selected default.

## 3. Add the redundant pen-lift toggle

- [x] Skip redundant lift/lower cycles between consecutive strokes meeting at
      the same resolved XY, with no intervening XY movement.
- [x] Preserve necessary depth changes, feed settings, comments, and pauses.
- [x] Report skipped cycles and maintain source/output line mapping.
- [x] Verify toggle-off behavior in compiled tests. Default: off.
- [ ] Owner GUI/physical check of the optional optimization.

See the detailed behavior and acceptance examples in ROADMAP.md. Do not reorder
strokes, bridge gaps, or optimize an excursion merely because it returns to
the starting coordinate.

## 4. Build the editable calibration grid

- [ ] Start with a 2x2 grid and four corner confirmations.
- [ ] Edit measurement coordinates and Z offsets.
- [ ] Add boundary pinning, derived helper regions for unpinned boundaries,
      neighbor averaging, reset, and undo.
- [ ] Prevent overlapping points or inverted cells.
- [ ] Preserve measurements when resizing and keep removed measurements
      recoverable; report approximation when reducing grid detail.
- [ ] Save and reload the complete grid.

## 5. Follow uneven surfaces

- [ ] Add local linear interpolation between grid measurements.
- [ ] Split drawing moves at grid boundaries.
- [ ] Offer optional subdivisions with editable segment-length/error limits.
- [ ] Preserve original XY geometry and endpoints.

## 6. Handle drawing outside the calibrated area

- [ ] Support inside-only correction.
- [ ] Support extension using boundary values.
- [ ] Support extension using boundary slopes.
- [ ] Explain and report transitions at area boundaries.

## 7. Add pen-up clearance checks

- [ ] Inspect the surface along the entire travel path.
- [ ] Raise the pen where needed using editable clearance.
- [ ] Report line-specific conflicts with maximum Z, including unmet clearance.

## 8. Add smooth surface modes

- [ ] Provide nearby-point versus all-point influence.
- [ ] Provide exact measurement fitting versus smoothing.
- [ ] Show fitting residuals without changing stored measurements.
- [ ] Test continuity, overshoot, accuracy, and performance.

## 9. Expand G-code compatibility

- [ ] Add deliberate support for relative coordinates.
- [ ] Add explicit arc handling/conversion with a stated tolerance.
- [ ] Add more real exporter fixtures, including suitable Line & Form output.
- [ ] Keep diagnostics clear for unsupported commands and coordinate
      transformations as support expands.

## 10. Add feed controls

- [ ] Add optional drawing, travel, lowering, and lifting feed overrides.
- [ ] Add an optional Z component-speed limit for combined moves.
- [ ] Restore modal feeds correctly between movement categories.

## 11. Support multiple files and saved jobs

- [ ] Provide independent settings/results and error handling per file.
- [ ] Save source references and processing settings.
- [ ] Detect changed source contents when reopening jobs.
- [ ] Keep physical calibration coordinates unchanged when switching drawings.

## 12. Improve responsiveness and inspection

- [ ] Proposed improvement: move file opening/export off the UI thread.
- [ ] Investigate the previously observed temporary pause if reproducible;
      its cause remains unconfirmed.
- [ ] Extend reports for subdivisions, omitted moves, and clearance issues.
- [ ] Optional: add a drawing overlay and before/after view.
- [ ] Add CSV export for the affected-lines report.

## 13. Package and verify the Windows application

- [ ] Bundle required runtimes and license notices.
- [ ] Test installation and launch without development tools.
- [ ] Complete ASan GUI interaction and IDE debugging checks.
- [ ] Run release checks covering geometry, calibration persistence, feeds,
      cancellation, and export.

Existing Debug, Release, and ASan core/file checks passed for the plane
milestone. The owner already confirmed Release GUI export of both output
files; do not repeat that check solely to recover context.

## Deferred ideas

These are not required implementation steps for the current slice.

- [ ] Insert individual grid rows/columns and arbitrary measurement points.
- [ ] Automatically fit a plane from measurements.
- [ ] Combine a slope plane with grid residual corrections.
- [ ] Support dedicated servo/spindle pen-control dialects.
- [ ] Support broader coordinate transforms, inch workflows, and inverse-time feeds.
- [ ] Add advanced 3D preview, drawing editing, and projected XY-speed preservation.
- [ ] Consider machine control, streaming, and automated probing only under a
      separate future authorization; no machine communication is currently authorized.
- [ ] Consider other operating systems or public-distribution features if requested.

## Recommended next slice

The owner accepted layout/fixture work and authorized profiles/settings followed
by pen-lift optimization; both are implemented. The editable grid is next, but
explicitly deferred until after this slice. Prepare it for review before
implementation. Keep Git local; no push is authorized.
