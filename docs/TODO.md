# Latest authorized slice — native G2/G3, 14 October 2026

- [x] Preserve native G17/G90 arcs and original XY/I/J/R words; compensate Z.
- [x] Check full-arc calibration error; add explicit warned Continue toggle.
- [x] Integrate source mapping, feed arc length, servo input, profiles and export validation.
- [x] Verify Windows wx Release build and all 10 CTest groups (14 October 2026).
- [ ] Owner GUI/physical plotting checks (NATIVE-ARCS.md); Debug/ASan not rerun.

Implementation and automated verification complete. Paused here at the owner's
request; changes remain local and uncommitted.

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
- [ ] Postponed by owner: save/load a profile and restart with the selected default.

## 3. Add the redundant pen-lift toggle

- [x] Skip redundant lift/lower cycles between consecutive strokes meeting at
      the same resolved XY, with no intervening XY movement.
- [x] Preserve necessary depth changes, feed settings, comments, and pauses.
- [x] Report skipped cycles and maintain source/output line mapping.
- [x] Verify toggle-off behavior in compiled tests. Default: off.
- [ ] Postponed by owner: GUI/physical check of the optional optimization.

See the detailed behavior and acceptance examples in ROADMAP.md. Do not reorder
strokes, bridge gaps, or optimize an excursion merely because it returns to
the starting coordinate.

## 4. Build the editable calibration grid

- [x] Start with a 2x2 grid and four corner confirmations.
- [x] Edit measurement coordinates and Z offsets.
- [x] Add boundary pinning, derived helper regions for unpinned boundaries,
      neighbor averaging, reset, and undo.
- [x] Prevent overlapping points or inverted cells.
- [x] Preserve measurements when resizing and keep removed measurements
      recoverable; report approximation when reducing grid detail.
- [x] Save and reload the complete grid.

## 5. Follow uneven surfaces

- [x] Add local linear interpolation between grid measurements.
- [x] Split drawing moves at grid boundaries.
- [x] Offer optional subdivisions with editable segment-length/error limits.
- [x] Preserve original XY geometry and endpoints.

Implementation includes automated geometry, persistence, mapping, and export checks.
Owner GUI checks are bundled in GRID-CHECKLIST.md and remain pending.

## 6. Handle drawing outside the calibrated area

- [x] Support inside-only correction.
- [x] Support extension using boundary values.
- [x] Support extension using boundary slopes.
- [x] Explain and report transitions at area boundaries.

## 7. Add pen-up clearance checks

- [x] Inspect the surface along the entire travel path.
- [x] Raise the pen where needed using editable clearance.
- [x] Report line-specific conflicts with maximum Z, including unmet clearance.

## 8. Add smooth surface modes

- [x] Provide nearby-point versus all-point influence.
- [x] Provide exact measurement fitting versus smoothing.
- [x] Show fitting residuals without changing stored measurements.
- [x] Test continuity, overshoot, accuracy, and performance.

Implementation is complete; owner GUI checks are in SURFACE-CHECKLIST.md.

## 9a. G-code reliability (next-work item 1a)

- [x] Preserve original XY words, omissions, endpoints and movement order;
      change Z only. Never silently repair, rescale or reorder XY.
- [x] Diagnose repeated X/Y words at the source line: suggest removing matching
      duplicates after review; require the intended coordinate for conflicts.
- [x] Warn when initial XY travel starts from an unknown controller position.
- [x] Give an actionable missing-XY diagnostic without inventing coordinates.
- [x] Reject unknown initial combined XY/Z transitions consistently in both pipelines.
- [x] Add regression coverage for XY spelling, omitted axes, zero-distance moves,
      source immutability and export tampering.
- [x] Saved edits first, then built Release and passed all six CTest groups.

Existing surface subdivision stays on the original straight XY segment with its
original endpoints; clearance adds Z-only moves. Existing redundant-lift
optimization remains opt-in. These are not XY repair features. A syntactically
valid coordinate typo cannot be identified without the intended drawing.

## 9b. G-code compatibility (next-work item 1b)

- [x] Add opt-in G91 conversion with known starting coordinates and absolute output.
- [x] Add G17 G2/G3, incremental I/J and signed R conversion (default XY tolerance 0.01 mm).
- [x] Add the owner-supplied servo-only Joao fixture (S250 up / S90 down), unchanged.
- [x] Owner confirmed Downloads/cube-shade.gcode as Line & Form output; its hash matches the existing cube-shade fixture. Joao exporter remains unknown.
- [x] Add explicit servo pen-control support for M03 S<value>, e.g. M03 S180
      for up and M03 S90 for down. Make these values configurable; do not
      silently interpret ordinary spindle commands as pen moves.
- [x] Specify servo input/output behavior, mixed servo/Z input and unknown S
      handling; preserve XY and report unsupported/ambiguous pen states.
- [x] Cover servo transitions, repeated states, comments, pauses, modal S,
      source/output mapping and export validation with regression fixtures.
- [x] Keep diagnostics clear for unsupported commands and coordinate
      transformations as support expands.

Implemented 13 October 2026; Release build and all seven CTest groups passed.
The pen-control picker keeps M03/S unrelated in Z-axis mode. Servo pen mode
preserves commands and never invents Z; mixed servo/Z must agree during XY.
See COMPATIBILITY.md. Owner GUI/physical checks remain pending.

## 10. Add feed controls

- [x] Add optional drawing, travel, lowering, and lifting feed overrides.
- [x] Add an optional Z component-speed limit for combined moves.
- [x] Restore modal feeds correctly between movement categories (including G0/G1 restoration).

Implemented 13 October 2026. Release build and all eight CTest groups passed.
Feed controls default off and are saved in schema-5 profiles; versions 1-4 remain readable.
Owner GUI/physical checks are bundled in FEED-CONTROLS.md and remain pending.

## 11. Support multiple files and saved jobs

- [ ] Provide independent settings/results and error handling per file.
- [ ] Save source references and processing settings.
- [ ] Detect changed source contents when reopening jobs.
- [ ] Keep physical calibration coordinates unchanged when switching drawings.

## 12. Improve responsiveness and inspection

Prioritized before TODO 11 by owner on 14 October 2026.

- [x] Move G-code opening/export, area preflight and report preparation off the UI thread.
- [x] Investigate pause paths and add phase timings; original pause is not reproduced.
- [x] Extend reports for subdivisions, omitted moves, and clearance issues.
- [ ] Optional: graphical drawing overlay. Existing Diff supplies before/after code inspection.
- [x] Add CSV export including feed edits and diagnostic-only lines.
- [x] Build Release and pass all nine automated test groups; independently parse CSV/JSON.
- [ ] Owner GUI checks in INSPECTION.md.

Per-operation input/settings snapshots prepare for independent multi-file jobs.
See INSPECTION.md for cancellation/publication behavior and limitations.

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
- Servo M03 S support is implemented under 9b (item 1b).
- [ ] Support broader coordinate transforms, inch workflows, and inverse-time feeds.
- [ ] Add advanced 3D preview, drawing editing, and projected XY-speed preservation.
- [ ] Consider machine control, streaming, and automated probing only under a
      separate future authorization; no machine communication is currently authorized.
- [ ] Consider other operating systems or public-distribution features if requested.

## Current continuation

On 12 October the owner accepted the grid layout for now, confirmed the visible
nine-segment demo and successful GUI export, and authorized outside-area handling,
pen-up clearance, and smooth surfaces. All three are implemented. Individual
undo/resize/profile/scroll checks were not explicitly confirmed by screenshots.
See HANDOFF.md for final verification and SURFACE-CHECKLIST.md for the bundled
new GUI checks. Earlier postponed checks remain postponed. Keep Git local; no push.

## Diagnostics/layout follow-up - 12 October 2026

- [x] Put Messages beneath the full results tab area, with a draggable divider.
- [x] Add Messages after Result in Changes and associate critical messages by source.
- [x] Add compact severity/description entries and clickable source navigation.
- [x] Preserve errors without numerical changes and keep failed output unavailable.
- [ ] Owner GUI check of layout, divider, line links, and error-only rows.

## Latest UI follow-up, 12 October 2026

- [x] Link critical diagnostics to Changes and full-width Messages under results.
- [x] Add visible three-dot Messages resize grip (owner screenshot confirmed dots).
- [x] Share X/Y bounds between compensation modes; apply pending bounds on grid resize.
- [x] Rename Set bounds and preserve/archive measurements without scaling them.
- [x] Move profile/example buttons to the top row.
- [x] Build Release and pass all six automated test groups after these changes.
- [ ] Owner check: top-row layout, shared bounds when switching modes, grid Cancel/Undo.
