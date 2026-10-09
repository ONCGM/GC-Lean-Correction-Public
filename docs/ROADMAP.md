# Build roadmap

The aim is to learn by writing understandable code and finish a useful app. Each stage should have a runnable result, a few meaningful checks, and a short description of what is still unsupported. Complete the work in small slices rather than generating the entire application skeleton at once.

The feature stages below are part of the planned first release. A working early stage is a personal preview build, not completion of all the interview requirements. Optional drawing preview and explicitly deferred items do not block the first release.

## Preparation: set up the C++ toolchain and capture references

- Set up C++20, wxWidgets, and CMake. The 9 October starter builds on Windows; see DEVELOPMENT.md for versions and checks. Other platforms remain unverified.
- Add gc_lean_core and gc_lean_tests alongside gc_lean_desktop when correction work begins. Keep the core independent of wxWidgets and OS APIs; write the desktop UI in C++.
- Add shared configure/build/test presets with local toolchain paths kept outside versioned files. Start on Windows and prepare the same workflow for Linux and macOS native builds.
- Copy the known-good script, original sample bytes, and corrected reference output into a clearly labeled regression-fixture directory. Retain the UTF-16 BOM.
- Record the original command/settings and source hash. Keep the script as a historical behavior reference; port its regression cases into compiled C++ tests so Node is not required to run the app or tests.
- Add a small fixture with separate Z, comments, omitted coordinates, and pen-up travel before tackling a large drawing.

Done when the C++ desktop shell launches, the C++ core tests run through the shared CMake/CTest workflow, and the original input bytes/settings are reproducible. Add a Linux build/test job early when repository infrastructure is available; validate macOS when an appropriate environment is available. This stage includes no machine communication.

## Stage 1: a useful replacement for the command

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

- A long line crossing an interior bump follows the surface when subdivision is on, and exhibits the documented endpoint-only behavior when it is off.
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

Add disabled-by-default feed overrides for drawing, travel, lowering, lifting, and the optional Z component-speed limit. Support independently processed input files, output naming, saved job/preset workflows, cancellable calculation, report export, and Windows installation packaging. Use the shared code/build workflow for Linux/macOS packages as those platforms are validated; Windows delivery can proceed first.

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
- Dedicated mappings for servo/spindle pen-control dialects.
- Broader coordinate transforms, inch workflows, and inverse-time feeds.
- Advanced 3D preview, drawing editing, and projected-XY-speed preservation.
- Additional platform installers after native validation; the portable C++ UI and build workflow are part of the initial architecture.
- Public distribution features, accounts, cloud sync, and automatic updates if they become useful.

## Next implementation slice

The wxWidgets starter window is implemented. Propose the next small slice for approval: a standard C++ plane-offset function and numerical tests. Then connect a tested core pipeline to Open/Save and the existing plane parameters in the desktop UI. Keep each slice small enough to understand in one sitting; add the grid editor against a working export engine.

