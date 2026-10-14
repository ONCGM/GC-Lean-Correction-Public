# Current sequence — 14 October 2026

Owner prioritized TODO 12 before TODO 11. The operation/snapshot boundary prepares
for multiple files and saved jobs. See INSPECTION.md and the latest HANDOFF.md.
The graphical overlay remains optional; Diff supplies before/after code inspection.

# Build roadmap

The aim is to learn by writing understandable code and finish a useful app. Each stage should have a runnable result, a few meaningful checks, and a short description of what is still unsupported. Complete the work in small slices rather than generating the entire application skeleton at once.

The feature stages below are part of the planned first release. A working early stage is a personal preview build, not completion of all the interview requirements. Optional drawing preview and explicitly deferred items do not block the first release.

## Preparation: set up the C++ toolchain and capture references

- Set up C++20, wxWidgets, and CMake. The Windows setup is complete; see DEVELOPMENT.md for versions and checks.
- gc_lean_core, gc_lean_files, and gc_lean_tests now accompany gc_lean_desktop. The core is independent of wxWidgets and OS APIs; the desktop UI is written in C++.
- Shared configure/build/test presets keep local toolchain paths outside versioned files. Windows is the delivery target; other app ports are not committed work.
- Copy the known-good script, original sample bytes, and corrected reference output into a clearly labeled regression-fixture directory. Retain the UTF-16 BOM.
- Record the original command/settings and source hash. Keep the script as a historical behavior reference; port its regression cases into compiled C++ tests so Node is not required to run the app or tests.
- Add a small fixture with separate Z, comments, omitted coordinates, and pen-up travel before tackling a large drawing.

Preparation is complete: the desktop launches, compiled core tests run through
CMake/CTest, and original fixture bytes/settings/hashes are versioned. There is
no machine communication. Portable tools are useful for future projects without
requiring Linux/macOS jobs for this app.

## Stage 1: a useful replacement for the command

Implemented in the 10 October plane milestone. See USAGE.md for its exact
contract and DEVELOPMENT.md for verification. It supports one original file,
editable plane/heights/limits, a virtual per-line report, cancellation, stale
result invalidation, and new-file G-code/JSON export. Drawing outside the
calibration rectangle is rejected until Stage 3. Saved settings are still future work.

Build file open/save, decoded input inspection, editable base heights/limits, and the original X/Y plane controls. Implement a modal G0/G1 parser, source-to-output line mapping, source Z tracking, and both pen-down-only and continuous endpoint correction. Begin with the known absolute-mm source family.

Include the clamp report immediately. It is part of the workflow, not a later summary screen.

Acceptance checks:

- The existing UTF-16 file loads without embedded NUL corruption.
- Comments containing XYZ/F/G words cannot change motion or compensation.
- The reference profile produces the same 76 explicit Z corrections and 842 continuous drawing updates, within the chosen Z serialization precision.
- Simple mode changes pen-down Z events without adding per-move drawing Z.
- Pen-up travel remains unchanged when its optional controls are off.
- Repeated calculations with the same original source/settings are identical.
- A forced clamp shows the exact source and output lines with requested/written values.

Suggested hand-coding slices: byte decoding; word lexer; modal position replay; plane evaluator; Z transformation; writer/report; then wire them to the window.

## Stage 2: editable grid and saved calibration

Named plane profiles and app preferences are now implemented as a separate
follow-up. The editable grid, archive persistence, local linear interpolation, and path splitting are now implemented (10 October 2026). Owner GUI verification is pending.

Build the main grid view and point inspector. Add regular row/column counts, nominal coordinates plus per-point shifts, pin toggles, corner confirmation, neighbor averaging, reset/undo, local linear interpolation, and JSON save/load.

Prototype the temporary helper region for unpinned boundaries. Keep helper points visually distinct and derived; do not let them change the selected correction scope.

Acceptance checks:

- A fresh 2x2 grid contains four zero offsets and requires four corner confirmations.
- Point edits update displayed effective XY and resulting height without moving drawing XY.
- Points cannot overlap, pass neighbors, or invert cells.
- Unpinning an edge/corner creates a valid temporary extension; re-pinning cleans up helpers.
- Average neighbors changes only the selected Z offset and can be undone.
- A 3x3 -> 5x5 -> 3x3 sequence preserves coincident edits and keeps removed measurements recoverable.
- Resizing down reports surface approximation rather than discarding measurements silently.
- Saving/reopening preserves settings, point identities, measurements, pin/confirmation states, and history required for resize recovery.

## Stage 3: continuous surface following and area policies

Add path/cell-boundary splitting, optional adaptive subdivisions, the three outside-area policies, clearance checks, and optional upper-Z clamping. Preserve XY geometry and extend reporting to generated segments.

Proposed initial subdivision controls are maximum length 1 mm and Z approximation target 0.01 mm. These are editable engineering starting values, not measured machine guarantees. Preserve existing endpoint text; generate intermediate coordinates with sufficient precision.

Acceptance checks:

- Continuous grid correction follows an interior bump by always splitting at triangle boundaries. Optional extra subdivisions enforce maximum XY length; Simple mode corrects explicit Z commands only.
- Generated straight segments remain collinear with the source and end at its exact original endpoint at output precision.
- Crossings with both endpoints outside still receive inside-only correction for the inside portion.
- Declining extension leaves outside surface correction at zero; edge and slope extension produce their respective documented results.
- Boundary Z transitions map back to the source line and appear in results.
- Clearance detects a raised area crossed between travel endpoints, including grid/area-boundary crossings.
- Pen-up correction never lowers below configured pen-up height.
- Insufficient maximum Z is clamped and exported with line-specific unmet-clearance diagnostics.
- Reaching a subdivision resource limit is reported; the app does not silently claim the requested quality.

## Stage 4: smooth surfaces and compatibility hardening

Complete a small numerical comparison before choosing the smooth-surface implementation. Compare a flat field, tilted plane, single bump, saddle, irregularly shifted grid, and edge/corner cases. Measure continuity, sample residuals, overshoot, computation time, and available height bounds.

Deliver both nearby and all-point influence and the exact-versus-smoothed fit setting. Keep the simple slope mode accessible. A local/global toggle must correspond to actual different behavior, not only a UI label.

Also expand input support deliberately: add relative-coordinate tests, explicit arc handling, and examples from additional available exporters. For Line & Form, use its configurable export options to match the supported profile and add a fixture; it is a low compatibility concern rather than a special integration project. Make unsupported cases precise and actionable.

Acceptance checks:

- Exact fit reproduces each real sample within a stated numerical tolerance.
- Smoothing leaves stored measurements unchanged and exposes fit residuals.
- No visible/numerical jumps appear merely because a query crossed a local-patch boundary.
- Displaced grid coordinates affect the surface at their actual locations.
- Flat and sloped reference cases behave consistently across applicable models.
- Arc conversion is explicit, respects the selected chord-error bound, and preserves the final endpoint; no conversion occurs silently.
- Relative-coordinate subdivision reaches the source target without accumulating drift.
- An unsupported coordinate transform produces source-line diagnostics rather than a guessed correction.

If an algorithm fails these checks, resolve the implementation or narrow the available preview build clearly. Do not remove an agreed release feature merely to call the release finished.

## Stage 5: feeds, multiple files, and installation

Add disabled-by-default feed overrides for drawing, travel, lowering, lifting,
and the optional Z component-speed limit. Extend the existing cancellable
calculation/report export to multiple independently processed files, saved
jobs/presets, and Windows installation packaging.

A simple drawing overlay and before/after code view are useful optional additions after the grid workflow works. A full 3D viewer is not required.

Acceptance checks:

- A Z lowering feed never carries into the next drawing move accidentally.
- A travel override handles rapid-to-feed conversion and restores modal behavior afterward.
- The Z component-speed limit reduces the path feed correctly on steep compensated segments.
- Multiple files retain their own result status and source/output mapping. Invalid files do not corrupt valid outputs.
- Machine-area calibration is never silently rescaled for a new file.
- An edited setting cannot export stale results from a previous calculation.
- Cancellation leaves input and final output files intact.
- Reopening a saved job detects changed source contents.
- The installed C++ application launches without a development terminal, with its required wxWidgets and compiler runtime files packaged.
- On each platform claimed as supported, the shared presets build and test successfully, the grid/file workflow passes a native smoke check, and the package opens on that platform.

## Release verification

Use focused tests that protect motion behavior, numerical accuracy, and stored user measurements. Prioritize tests of invariants and real fixtures over tests that only repeat the implementation.

| Area | Required evidence |
| --- | --- |
| Parsing | UTF encodings, Windows comments/newlines, modal axes, explicit/implicit Z, source units/modes, and unknown-state rejection. |
| Geometry | Original endpoints, line collinearity, arc tolerance where enabled, relative-motion closure, and no grid-to-drawing XY displacement. |
| Surface | Exact sample fit, flat/plane reproduction, local continuity, smoothing residuals, and extrapolation behavior. |
| Grid editing | No topology inversion; confirmations; average/reset undo; resize preservation and restore. |
| Limits | Requested and clamped Z with actual source/output lines, including generated segments and clearance conflicts. |
| Feeds | Category transitions, modal restoration, rapid override, and combined-axis speed bounds. |
| Export | Repeatable output, reparse checks, original-input retention, newline/comment handling, and complete diagnostics mapping. |
| UI/persistence | Native scaling on each tested platform, keyboard numeric edits, save/reopen, cancellation, and stale-result prevention. |
| Portability | Shared C++ source and CMake presets, portable paths/encoding/locale handling, equivalent fixture results, and recorded platform build/test status. |

Automated file validation does not establish physical calibration. A user-run test plot can follow when the owner is ready to try the installed app; no streaming or machine motion is part of this plan's delivery.

## Listed for later

- Insert one row or column without rebuilding the whole grid.
- Add arbitrary standalone measurement points.
- Automatic best-fit plane from measurements.
- Stack a slope plane with grid residual corrections.
- Automated probing and machine control/streaming.
- Servo M03 S mappings moved into compatibility item 1b; see TODO.md.
- Broader coordinate transforms, inch workflows, and inverse-time feeds.
- Advanced 3D preview, drawing editing, and projected-XY-speed preservation.
- Other OS ports/installers only if later requested; the current tool choices remain useful across projects.
- Public distribution features, accounts, cloud sync, and automatic updates if they become useful.

## Future optimization: skip redundant pen lifts

Requested by the owner on 10 October 2026 after the brush unipen cube-shade
plot, then explicitly authorized after saved profiles. Implemented as
**Skip redundant pen lifts**, default off. Source text-line slots and G/F/N
words remain while redundant axis words are omitted; required depth changes
are retained. The checks below describe the implemented contract; physical
validation remains an owner check.

When enabled, inspect every consecutive stroke boundary. If the pen lifts
and then lowers to begin the next stroke at the same resolved X/Y coordinate,
with no intervening XY movement, omit the redundant up/down swing and continue
directly into the next drawing segment. A same-coordinate travel command can
be part of this sequence. Merely returning to the same XY after travelling
elsewhere does not qualify; do not reorder strokes or bridge a gap.

Engineering requirements to settle and verify when implementing:

- Resolve modal/omitted coordinates and pen state from executable words;
  comments alone do not establish equivalence. Proposed first scope is exact
  resolved XY equality, with no proximity-based joining.
- Preserve intended drawing-depth changes and effective corrected Z at the
  join; retain any necessary Z adjustment rather than flattening depths.
- Preserve required modal/feed effects even when removing a motion command,
  so a lift, travel, or lowering feed cannot accidentally become drawing feed.
- Do not optimize across pauses/dwells, tool or spindle changes, program ends,
  coordinate-system changes, or other operations requiring the original state.
- Preserve comments and original input. Report skipped cycles and affected
  source lines, with accurate output mapping for omitted commands.
- Disabling the toggle retains existing behavior. Repeated calculations start
  from original input; toggling invalidates previous output like other settings.

Acceptance examples should cover the cube-shade shared endpoints, a
same-coordinate travel command, omitted axes, a real XY gap, an excursion that
returns to the starting XY, changed drawing depth, modal feed changes, and an
intervening pause. Add a separate optimized expectation while preserving the
owner's physically tested, unoptimized fixture.

## Next implementation slice

The plane pipeline, profiles/settings, and optional redundant-lift optimization
are implemented. The owner deferred the editable grid until after this slice.
The owner later authorized the grid and continuous surface-following work; broader milestones do not
complete all planned product features.

## Reliability before compatibility - 12 October 2026

The owner split the next G-code work into 1a reliability and 1b compatibility.
1a preserves XY geometry, original words and movement order, changes Z only,
and reports XY problems with small manual repair suggestions where defensible.
It does not infer intended coordinates or perform automatic drawing repair.
Existing collinear surface subdivision and Z-only clearance remain available.

1b retains relative-coordinate and tolerance-bounded arc support in the plan and
adds explicitly configured M03 S servo pen control (example up 180/down 90).
Servo values are machine-specific; ordinary spindle input must not silently
be reinterpreted. Define how servo input maps to Z compensation/output before
implementation, including mixed input, unknown values and modal S behavior.
Edit and save source/tests/docs before building so a usage interruption leaves a
reviewable checkpoint. No machine communication or pushing is authorized.

## Compatibility delivered - 13 October 2026

1b now implements opt-in relative and XY arc conversion plus the pen-control
picker and configurable M03 S values. Servo commands stay unchanged; no Z is
invented for servo-only files. Z-axis mode leaves unrelated M03/S alone.
See COMPATIBILITY.md for supported arc forms, limits and verification. The
owner-supplied Joao servo fixture is covered; real Line & Form output is pending.


## Feed controls delivered - 13 October 2026

TODO 10 is implemented: optional drawing/travel/lowering/lifting overrides,
final-geometry Z component limits, controlled G0-to-G1 conversion and modal
feed/motion restoration. All controls default off. Profiles are schema 5 with
v1-v4 migration. Release and all eight CTest groups passed. See FEED-CONTROLS.md.
The owner confirmed the existing cube-shade fixture's Line & Form provenance.
Next implementation is multiple files and saved jobs; not started this session.
