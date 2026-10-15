# Windows package candidate — 15 October 2026

Owner authorized rebuilding the final About credit placement and starting the
remaining packaging TODO. Also requested component detection/install prompts.

Implemented:
- Rebuilt Release with credits at the bottom of About and the ONCGM link.
- Added GCLean.exe, a static-runtime launcher. It detects missing required files,
  probes actual DLL loading, and displays an actionable failure message. It makes
  no automatic downloads or system changes. The full package supplies its runtimes.
- Added scripts/package-windows.ps1: Release build/tests, recursive x64 DLL audit,
  wx/CRT staging, matching upstream license notices, user docs, provenance,
  payload hashes and ZIP checksum. Only Windows dependencies remain external.
- Added scripts/verify-package.ps1: extract/check hashes, runtime-load probe using
  restricted PATH, and missing/damaged-runtime regressions in a disposable copy.
- Added packaging quick start, release notes, third-party notices and clean-Windows
  checklist. See docs/PACKAGING.md for repeatable packaging commands.

Candidate: out/packages/GC-Lean-Correction-0.2.0-windows-x64-candidate-20261015-171120.zip
SHA256: 864df07b7de7b6879afedc7f8ae78c277bedeb6342f762b366a76a9e82e302b6

Verification: Release desktop/launcher build and all 12 CTest groups passed
(1.61 s). Launcher has only Windows DLL imports. Archive/payload hashes passed;
DLL load probe passed in an extracted path with spaces and a non-ASCII character.
Missing runtime returns 2; damaged runtime returns 5; restored hashes passed.
The JSON verification report is alongside the ZIP. git diff --check passed.

Still pending: clean Windows extraction/GUI launch without development tools,
interactive GUI/display-scale checks, ASan GUI and IDE stepping, and outstanding
physical plotting checks. Windows Sandbox is not installed here. Restricted PATH
and a successful DLL load are not a clean-machine or interactive-GUI pass.
Package remains a local, unsigned candidate. No application distribution license
was selected, no installation was run, and no commit/push/publication occurred.
# Compact Settings / About / FAQ toolbar group — 15 October 2026

Owner requested a smaller Settings button and About plus FAQ/Explainer buttons
beside it. Disabled wxWrapSizer's default last-item stretching; all toolbar
buttons now retain their natural widths. Settings, About and FAQ / Explainer
share a compact group that wraps together. Help menu offers both information
screens as well. Dialogs are scrollable/resizable and fit the current display.

About describes the app and stack. FAQ covers opening/calculating/exporting,
calibration modes, inward circles and diagonal sewing, bounds/inset constraints,
profiles/jobs, remove/clear/reset scopes, source editing/backups, numbered files,
and disabled export. No external service or machine connection is used.

Verification: Release desktop rebuild succeeded; git diff --check passed.
No new tests were added for this UI-only follow-up. Visual confirmation remains
pending. Existing processing tests were not rerun; processing logic is unchanged.

# Part B tasks 1-3 — implemented; GUI checks pending, 15 October 2026

Owner authorized tasks 1, 2 and 3. Additional requirements supersede older
notes allowing circles outside the plot:

- Every drawing stroke must stay inside the selected plot borders. Radius-5 mm
  corner circles extend inward, with center inset at least 5 mm. Sewing lead-ins,
  lead-outs and connectors must also remain inside. Larger insets add margin.
- Add diagonal sewing: an X across each of the four cells between the 3x3
  centers, in addition to horizontal/vertical passes (eight diagonal strokes).
- Keep generation bounds/inset separate from measured calibration. Routine
  positions are sample locations; correction evaluates the existing surface
  there. Never move stored measurements to the inset positions.
- Fix summary/notebook overlap by laying out the results parent when the label
  changes, and rewrap from original text when its available width changes.
- Move remove/clear/reset controls into the top toolbar, grouped with | separators;
  wrap the toolbar when needed to retain access at narrower widths/display scales.
- Add Export calibration routine below Edit calibration grid. Use one modal with
  integrated bounds/inset/folder/filename controls, XY preview, centers, extents
  and source destination. Save source -> preview -> Calculate -> corrected Export.

Implemented and saved locally. Release and Debug desktop builds succeeded;
all 12 CTest groups passed in each (1.52 s / 9.75 s). The completion contract
checks inward circle centers/radii, all source paths within borders (including
fractional bounds), exactly two diagonal strokes per cell, invalid dimensions,
plane/grid defaults, independent generation options, unchanged measured settings,
and source/export/job filename counters. git diff --check passed.

Manual GUI verification remains pending: the Computer Use app launch approval
timed out before a window could be inspected. No visual confirmation is claimed.
ASan was not rerun for this slice. Existing physical/IDE checks remain open.

Owner UI checks:
1. Load and Calculate without resizing; verify the summary does not overlap
   tabs or the table. Repeat with longer summaries and narrower windows.
2. Check all toolbar controls remain accessible at the normal display scale.
3. Open Export calibration routine; verify current unsaved bounds are prefilled.
   For 0..190 with inset 5, expect centers 5/95/185 and extents 0..190, with four
   diagonal Xs. Try inset below 5 and undersized bounds: saving must be disabled.
4. Change routine bounds/inset, save a source, then Calculate/Export. Existing
   calibration measurements must remain unchanged. Cancel must write no source.

Packaging remains outside this slice. No commit or push performed.

# Part B calibration export modal — final clarification, 14 October 2026

Owner explicitly requested saving this requirement. The visible Export calibration
routine button must open ONE unified modal with an integrated options pane,
not separate summary/options/save steps.

- Put plot size/bounds, point inset from the plot edges, and output folder/filename
  controls in a pane inside this same modal. A Browse control may choose a folder;
  the chosen destination stays visible/editable in the modal.
- On opening, prefill values from the currently filled-in calibration controls:
  active grid bounds in grid modes, current X/Y bounds in plane mode. Respect
  unsaved values currently shown in the application, not just the last saved profile.
- Show the resulting nine point centers, 5 mm-radius circle extents, two sewing
  passes through each center, and output destination in this unified workflow.
- Validate size/inset together so the nine points remain distinct and the layout
  is meaningful. Show when circles extend beyond the requested plot area.
- Keep these generation options separate from active calibration measurements;
  never silently move/rescale stored measurements or overwrite active calibration.
  Resolve how inset sample positions relate to the existing measured grid and
  correction interpolation explicitly during implementation.
- Preserve filename counters and paired report naming. Make clear whether the
  selected destination receives the source template or corrected output, and
  retain preview/calculation validation before corrected export. Current behavior
  saves a source template first, then Calculate/Export creates corrected output.
- Reuse the existing circle/sewing generator where applicable; remove the need
  for a separate summary dialog plus separate Save As dialog for this routine.

This is planned Part B work only. No application code changed in this notes turn.

# Part B priorities from final screenshot — 14 October 2026

Owner requested notes for the next session only; do not implement during this
wrap-up. Complete these UI adjustments before packaging:

1. Fix layout after loading a file / publishing calculation results. Screenshot
   shows the multiline results summary overlapping notebook tabs and the table
   header. Owner reports resizing the window normalizes it. Inspect layout/size
   invalidation after content changes; try the appropriate child/parent Layout
   and refresh after updating labels, rather than assuming repaint alone fixes
   geometry. Verify without a manual resize, including display scaling and
   longer summaries. Cause remains unconfirmed; screenshot is evidence of the
   visible overlap, not proof of a specific fix.
2. Move Remove selected file, Clear job / start fresh, and Reset profile /
   calibration from their separate row into the top toolbar. Group controls by
   usage/function with simple vertical-bar separator characters (|). Keep all
   controls reachable at the normal window size and display scaling; check
   toolbar fit after adding the buttons.
3. Add a visible "Export calibration routine..." button directly BELOW
   "Edit calibration grid..." and BEFORE "Surface / travel options..." in the
   left settings panel. Connect it to the existing 3x3 circle/sewing sample
   workflow; do not create a second generator. The current entry is under
   Job > Create 3x3 calibration sample, which the owner could not find. Preserve
   preview/calculate/export behavior and explain that the first save is the
   uncorrected source template before corrected export.

Then continue Part B: runtime/license packaging, clean Windows verification,
release documentation/checksum. Earlier unconfirmed GUI/physical/IDE checks
remain explicitly open. Part A implementation is saved; no code changes made
for this screenshot feedback.

# Part A UI follow-up implemented — 14 October 2026

The two owner UI requests below are now implemented, not pending development.

Verification of this UI follow-up: Release, Debug and ASan desktop builds succeeded; all 12 CTest groups passed in each (1.42 s / 10.48 s / 22.97 s). No sanitizer errors in automated tests. These tests cover the reused save/persistence/export behavior; interactive GUI confirmation remains pending. git diff --check passed.



- Visible buttons below the file selector: Remove selected file, Clear job /
  start fresh, and Reset profile / calibration; matching menu actions remain.
- Remove selected file removes only its job entry, with a draft-discard prompt
  when necessary. It never deletes the original file.
- Clear job closes every loaded entry, discards in-memory job settings/drafts
  after confirmation and restores program defaults. Disk files, saved profiles,
  saved jobs and startup preferences are unchanged.
- Reset profile / calibration restores all current processing/calibration
  settings to program defaults after confirmation. It invalidates the selected
  file's result, keeps that input loaded, and leaves other files/settings and
  startup-profile preference unchanged. Default segment length remains 3 mm.
- Input tab now has Edit here, Save back and Cancel edit. Editing loads the full
  source rather than the truncated preview, with line numbers, undo and the
  source's newline mode. The separate editor remains available.
- Entering inline edit invalidates output. Switching files, settings changes,
  job operations, calculation and export are disabled until Save/Cancel finishes.
  Save uses the existing worker, encoding/newline handling, external-change
  detection and .before-edit.N.bak backup. Failed saves retain editable text.
  Cancel restores any pre-existing retained draft and never writes the source.
  Closing with an active edit asks before discarding it. Recalculate afterward.

Manual GUI confirmation is still pending for these new controls. Brief check:
1. On a copy, edit in Input > Edit here; Cancel and confirm disk unchanged.
2. Edit again, Save back; confirm backup and changed source, then recalculate.
3. Confirm file switching/export are disabled during an active edit; simulate
   external source modification and verify a failed save keeps the draft.
4. Reset current calibration, remove one file, then clear a two-file job; verify
   scopes above and unchanged disk files. Check the extra action row fits.

Code and notes are saved locally; prior changes preserved, no commit or push.
Part B packaging remains for a separate session. Do not implement these two UI
requests again; collect manual feedback, fix any confirmed issues, then package.
Older notes below describe earlier checkpoints and are superseded where needed.

# Active Part A checkpoint — 14 October 2026

Implemented: 3 mm startup default, nine radius-5 mm circles with horizontal
and vertical sewing through every center (two crossings each), and automatic
filename counters for exports/sample sources/saved jobs. The sample replaces
previous tap wording below. See PART-A-CHECKPOINT.md for behavior, tiles evidence,
owner checklist and the separate Part B handoff. GUI/physical checks are not
complete until owner results are recorded. Packaging is reserved for Part B.
# Current authorized order — 14 October 2026

1. Graphical before/after preview with XY grid and Z graph.
2. Input G-code editing and save-back for repairs.
3. TODO 11: independent files and saved jobs.
4. Verification.

Implemented in this order. Release, Debug and ASan each built and passed all 11 test groups. Owner GUI/physical checks remain; see WORKFLOW.md.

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

- [x] Provide independent settings/results and error handling per file.
- [x] Save source references and processing settings.
- [x] Detect changed source contents when reopening jobs.
- [x] Keep physical calibration coordinates unchanged when switching drawings.

## 12. Improve responsiveness and inspection

Prioritized before TODO 11 by owner on 14 October 2026.

- [x] Move G-code opening/export, area preflight and report preparation off the UI thread.
- [x] Investigate pause paths and add phase timings; original pause is not reproduced.
- [x] Extend reports for subdivisions, omitted moves, and clearance issues.
- [x] Read-only before/after XY preview and shared Z progress graph (WORKFLOW.md). Existing Diff retains code comparison.
- [x] Add CSV export including feed edits and diagnostic-only lines.
- [x] Build Release and pass all nine automated test groups; independently parse CSV/JSON.
- [ ] Owner GUI checks in INSPECTION.md.

Per-operation input/settings snapshots prepare for independent multi-file jobs.
See INSPECTION.md for cancellation/publication behavior and limitations.

## 13. Package and verify the Windows application

- [x] Bundle required runtimes and license notices (15 October package candidate).
- [ ] Test installation and launch without development tools.
- [ ] Complete ASan GUI interaction and IDE debugging checks.
- [x] Run automated release checks covering geometry, calibration persistence, feeds,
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

# Completion plan additions — 14 October 2026

- [x] Set new-session maximum segment length to 3 mm (core and desktop defaults).
      Keep the existing permitted range, 0.01 mm Z-error default, and explicit
      saved profile/job values unchanged. Existing 1 mm profiles still load as 1 mm.
- [x] Part A: bounded check of Alternating-tiles physical feedback (slower lines,
      slight wobble). Export uses 1 mm subdivisions: 1,631 drawing moves become
      24,174 at unchanged F2000. Travel override reduces F6000 to F2000.
      Saved tiles.gcjob settings differ from the supplied profile/export.
- [x] Part A: add a calibration sample export using the current 3x3 physical grid,
      with nine fixed positions corresponding to the user's GRBL-Plotter-style
      corners, edge midpoints and center reference. Preserve the current work
      coordinate frame and physical bounds; do not scale to drawing bounds.
      Allow recording a height at each of the nine points in the existing grid.
      Export a 5 mm-radius circle at each point, followed by a
      horizontal and vertical serpentine connection through all nine centers (two crossings per point).
      Use explicit user-selected pen-up/contact heights and feeds; apply the
      chosen calibration to the coverage path. Preview/label the visit order.
      This produces a G-code file only; machine communication is not authorized.
- [x] Final implementation before release validation/package: when an export
      filename exists, increment its trailing counter until both G-code and
      paired report names are available; preserve existing files.

Part A remains verification, confirmed fixes, the calibration sample export,
and final Release/Debug/ASan plus owner GUI/physical checks. Part B remains
repeatable Windows packaging, clean-machine verification and final documentation.
Aim for two sessions; record unresolved evidence rather than claiming untested checks.
Verification for the 3 mm default: Release desktop rebuilt and all 11 CTest groups passed. Debug/ASan were not rerun for this default-only change.

Part A automated verification: Release/Debug/ASan desktop builds and all 12 test groups passed in each. Owner GUI/physical and IDE checks remain open; see PART-A-CHECKPOINT.md. Part B is reserved for a separate session.

# Owner GUI feedback and wrap-up — 14 October 2026

Owner reports the tested workflow "works decent" and the app complains when
calibrations are inappropriate. Exact combinations/actions were not recorded;
this is general positive GUI feedback, not a pass for every checklist item or
confirmation that every diagnostic was correct. No specific reproducible defect
was supplied. Owner likes the separate input-editor window.

Requested follow-ups (recorded only; no implementation in this wrap-up):
- [ ] Add discoverable buttons/actions to remove a loaded file and reset/clear
      a loaded profile, calibration, or job. File > Remove selected file from job
      already exists; improve discoverability and define distinct reset scopes.
      Keep file removal separate from deletion on disk and preserve unsaved edits.
- [ ] Allow simple editing directly in the Input tab as well as the existing
      separate editor. Reuse draft/save/cancel, backup, source-change detection
      and output invalidation behavior; do not silently save or export stale output.

Evidence pool (all under C:\Users\Pereira\Downloads; exact combinations unknown):
- Alternating-tiles.corrected.gcode.report.json
- tiles.gcjob
- Alternating-tiles.gcode
- tiles-calibration.gc-profile.json
- Alternating-tiles.corrected.3.gcode
- Alternating-tiles.corrected.3.gcode.report.json
- Alternating-tiles.corredted.2.gcode
- Alternating-tiles.corredted.2.gcode.report.json

No further evidence analysis was requested/performed during this wrap-up.
Owner requested saving notes and stopping this part to conserve usage (35%).
Part A implementation and automated checks remain saved; detailed unconfirmed
GUI/physical/IDE checks remain open. Next session: review these two UI requests
before packaging, and reconcile their scope with Part B. Packaging has not started.
