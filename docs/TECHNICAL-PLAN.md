# Technical plan

The owner has confirmed C++ for the complete app and prefers a multi-platform workflow. Windows is the first delivery target, and a Windows-only release is acceptable. This document proposes toolkit/build choices within that requirement.

## C++ desktop stack

Use C++20, Qt 6 Widgets, and CMake as the proposed starting stack. Write both UI layout/behavior and the correction engine in C++. Keep CMake and JSON for build configuration and saved data. Qt Widgets includes desktop controls, model/view facilities, and interactive 2D graphics suitable for the point grid ([Qt Widgets documentation](https://doc.qt.io/qt-6/qtwidgets-index.html)).

| Layer | Proposed choice | Purpose |
| --- | --- | --- |
| Language | C++20 | One application language for the engine, UI, and tests. |
| UI | Qt 6 Widgets, code-defined layouts | Grid canvas, point inspector, forms, file dialogs, and reports. |
| Engine | Standard C++ library target | Portable parsing, geometry, correction, and reporting logic. |
| Build | CMake with shared presets | Repeatable configure/build/test steps across native toolchains. |
| Tests | C++ tests, proposed Qt Test harness, registered with CTest | Reuse the selected toolkit for tests while keeping the engine itself independent of Qt. |
| Settings/report I/O | Qt adapters around versioned JSON and engine data | Platform-appropriate paths and storage without exposing UI types in core APIs. |

Qt documents building C++ Widgets applications with CMake in its [CMake guide](https://doc.qt.io/qt-6/cmake-get-started.html); [Qt Test](https://doc.qt.io/qt-6/qttest-index.html) supplies the proposed test harness. Select and pin a mutually compatible Qt release, compiler, CMake version, and preset schema during setup. The previous JavaScript script remains a historical behavior reference; the app and its regression tests run as compiled C++.

The planning-session PATH check did not find CMake, cl, or gcc. Check installed IDE/Qt kits and compiler environments before concluding they need installation. Toolchain installation is an implementation setup task.

## Multi-platform workflow

Build native binaries from one codebase on each target OS. Qt lists supported Windows, Linux, and macOS configurations, with compiler/OS details depending on its release ([supported platforms](https://doc.qt.io/qt-6/supported-platforms.html)). This supports the desired workflow without requiring a single Windows machine to cross-compile every package.

- Windows: first development and delivery target; use a supported MSVC/Qt combination.
- Linux: add a matching GCC or Clang build and test run early when a runner is available.
- macOS: use an appropriate Apple Clang/Qt build environment when available; validate before claiming support.
- Keep OS-specific packaging and integrations in small adapters. Use standard filesystem/Qt path APIs and platform settings locations, with no hard-coded Desktop paths in application behavior.
- Track shared CMakePresets.json configuration. Keep local Qt/compiler paths in untracked CMakeUserPresets.json; this split follows the [CMake preset guidance](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html).
- Use the same configure, build, and test preset workflow from the command line or a CMake-capable IDE. IDE selection does not change the project format.
- Add CI build/test jobs when the repository and runners are available. Compare geometry and diagnostics using the same fixtures across platforms, allowing only declared numeric/output tolerances.

Windows delivery need not wait for Linux/macOS installers. Keep source/build portability in the initial design, and document which platforms have actually been built and tested.

## Small, readable architecture

Use three CMake targets initially: gc_lean_core, gc_lean_desktop, and gc_lean_tests, organized under src/core, src/desktop, and tests. The core uses standard C++ types and has no Qt or OS-specific API dependency. The desktop and test-harness targets link their own Qt components. Keep file dialogs, settings storage, and UI concerns out of the numerical engine. Avoid a plugin framework or a large dependency-injection setup at the start.

| Component | Responsibility |
| --- | --- |
| GCodeReader / lexer | Decode bytes; retain raw lines, word spans, comments, and source identity. |
| ModalInterpreter | Produce uncorrected moves with known/unknown coordinates, units, modes, source feed, and pen state. |
| CalibrationGrid | Store points, validate topology, manage confirmation, resizing, and snapshots. |
| SurfaceModel | Evaluate offsets at physical XY positions; expose cell/path boundaries and data needed to bound heights. |
| CorrectionPlanner | Apply rebasing, correction frequency, area policy, subdivision, clearance, and Z limits. |
| FeedPlanner | Resolve movement-category feeds and component speed limits. |
| GCodeWriter | Emit valid motion words, preserve unchanged text, and build source-to-output mappings. |
| ProcessingReport | Own diagnostics, requested/written values, settings snapshot, and output mapping. |
| Desktop UI | Grid drawing, point inspector, settings, files, progress/cancel, and results. |

Use ordinary C++ classes, value types, RAII ownership, and pure calculation functions. Add a small SurfaceModel interface only where interchangeable algorithms help. Define the widget layouts directly in C++, with a dedicated grid view and a point inspector. The same processing result should drive the optional preview and exported file.

## Processing pipeline

1. Read original bytes and detect encoding before tokenizing.
2. Lex and interpret the source into immutable moves and events.
3. Establish the source pen-up/down mapping and selected work-coordinate frame.
4. Apply optional base-height overrides to nominal moves.
5. Build a surface from a frozen calibration/settings snapshot.
6. Find area crossings and, for continuous correction, surface-cell crossings and required subdivisions.
7. Evaluate drawing Z; plan optional clearance travel and boundary transitions.
8. Clamp calculated Z to the selected limits and record each affected source/output event.
9. Resolve feeds and write output, accounting for modal changes introduced by generated commands.
10. Parse the generated output again and verify geometry, limits, feeds, and source mapping before marking it ready.

Never reparse the preview output as the source for a second correction. A new calculation starts from the immutable original. Keep the source modal state and emitted modal state separate: generated G1 moves or F words must not change the meaning of later untouched source lines.

## Input and G-code contract

The engine must understand modal coordinates rather than match each line independently. GRBL has separate motion, units, distance, plane, and feed modes; the app's supported subset must be explicit. See the [GRBL modal-state documentation](https://github.com/gnea/grbl/wiki/Grbl-v1.1-Commands) and [supported-command list](https://github.com/gnea/grbl/wiki).

| Input feature | Planned policy |
| --- | --- |
| UTF-8, BOM-marked UTF-16 LE/BE | Detect automatically; reject malformed decoding with a useful diagnostic. |
| LF/CRLF, parentheses, semicolon comments | Preserve correctly; numbers inside comments never affect state. |
| G0/G1, G90, G21, modal/omitted XYZ, separate Z | Core support from the first usable build. |
| Missing units/distance declaration | Use a visible saved import assumption, initially mm/absolute; record it in the report. |
| Unknown initial XY/Z | Keep unknown until established; do not invent zero coordinates for compensation. |
| Single initial G54..G59 selection | Support when calibration and source share that work frame. |
| G91 | Add tested relative-motion interpretation before claiming support; an early build reports affected lines. |
| G2/G3 in the XY plane | Preserve when correction stays compatible; otherwise offer explicit tolerance-controlled linearization. |
| G4 and known non-motion M commands | Preserve and interpret their effect on program flow; never repeat them on every inserted segment. |
| G20, G93, probing, changing offsets, G53, G28/G30, tool compensation | Initially report as unsupported for correction unless the relevant semantics are implemented and tested. |
| Spindle/servo-only pen control, macros, checksums, unknown dialects | Do not guess that they are Z-controlled pen strokes. Explain the unsupported construct with source lines. |

Do not silently pass through a command that makes later coordinates or pen state unknowable. Parsing failures may prevent correction; ordinary Z-limit events follow the user's clamp-and-export rule.

Capture an actual fixture from each available workflow to document supported export settings. The owner identifies Line & Form as highly configurable, so aligning its exports with the supported profile is expected to be straightforward; it needs no special adapter or dedicated compatibility milestone. The existing GRBL-Plotter UTF-16 sample is the first verified fixture.

## Surface and grid mathematics

### Simple plane

Inside the calibration area, use normalized X/Y positions and the existing independent endpoint offsets:

    u = (x - xMin) / (xMax - xMin)
    v = (y - yMin) / (yMax - yMin)
    offset = xOffsetMin + (xOffsetMax - xOffsetMin) * u
           + yOffsetMin + (yOffsetMax - yOffsetMin) * v

The area policy determines treatment outside the range: zero correction, edge clamping of u/v, or extrapolation. Reject zero-width/height areas. Apply height overrides before adding this offset.

### Grid geometry

Store stable point IDs, row/column, nominal XY, XY displacement, Z offset, pinned/confirmed state, and whether the value was measured or derived. Calculations use nominal XY plus displacement. Drawing XY does not inherit these displacements.

Validate each coordinate edit against neighbor ordering and non-degenerate, non-crossing cells. Reject an invalid edit while retaining the last valid state. The bound is determined by neighboring points/topology, not an arbitrary 75% distance cap.

For unpinned boundary points, prototype a temporary surrounding ring of cells based on local spacing. Use it only for interpolation support: it must not silently enlarge the user's selected correction scope. Helper values are derived from the boundary extension rule and never counted as confirmed measurements. Rebuild helpers after edits rather than persisting them as new user points. Validate this interpretation with corner/edge examples before finalizing the geometry code.

### Interpolation choices

- Local linear: propose piecewise planar interpolation over a stable triangulation of valid grid cells. It honors sample values and supports displaced points. Use consistent shared edges to avoid cracks; make the diagonal convention deterministic.
- Global smooth: investigate a thin-plate radial-basis surface with an affine term. Zero regularization provides exact fitting; positive regularization permits smoothing. These properties are described in the [SciPy RBF documentation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.RBFInterpolator.html). This is a mathematical reference, not a Python runtime dependency.
- Local smooth: select a continuous local patch method during the surface spike, using overlapping neighborhoods and shared/blended boundaries. A naive switch to a different nearest-point set can create seams; it must pass continuity and sample-fitting tests before release.

Expose behavior through Plane, Linear grid, and Smooth grid controls, plus Nearby/All points and Match/Smooth where meaningful. Do not expose misleading combinations that the engine cannot implement. Local/global smoothing belongs to the planned first release, with the exact library/patch method chosen by the bounded numerical spike.

Keep source measurements separate from fitted values. Show fit residuals in smoothing mode. Detect overshoot, duplicate points, nearly singular layouts, and invalid results before writing motion. Numerical libraries, if needed, should sit behind the surface module so the rest of the app stays straightforward.

### Resize and average

Resizing snapshots the old grid and surface. Match unchanged physical points exactly; initialize other active nodes by sampling the previous surface. Archive unmatched measurements and coordinate edits in the saved project. A downsize cannot preserve every old degree of freedom in its active mesh, so expose the approximation and support undo/restoration.

Average neighbors proposes the arithmetic mean of the selected point's immediate valid grid neighbors, excluding the point itself and temporary helper points. It changes only that point's Z offset, is explicit and undoable, and does not change pinning or coordinates.

## Motion, boundaries, and precision

Use double precision for geometry and retain source numeric text for unchanged words. Format G-code with invariant decimal points, independent of host OS or locale. Preserve all original absolute XY endpoint words whenever only Z/F changes. Generated coordinates receive enough digits to satisfy the selected tolerance; do not impose the script's four-decimal formatting on existing XY.

For a subdivided straight move, calculate every point from its original endpoints and parameter t, not by repeatedly adding rounded increments. Force the last point to the original endpoint. For relative output, track emitted position and make the final increment close exactly to the original accumulated target at output precision.

Split at real area and interpolation-cell boundaries before adaptive refinement. Check Z variation between samples, with a hard maximum segment length as well as an error target. A midpoint test alone can miss a curved bump. Report a subdivision/depth limit instead of claiming the target tolerance was achieved.

Simple mode holds the correction established at pen-down, respecting subsequent explicit source Z commands. Inside-only area boundaries are an exception: crossing out removes the surface offset; crossing back in establishes a new one. Do not carry inside correction through an outside segment just because the stroke is continuous.

For a discontinuous inside-only boundary, end the XY portion exactly at the crossing, emit a Z-only transition at that XY, and continue outside at zero surface offset. Map both lines to the original source move and report the transition. This preserves path geometry while making the Z discontinuity explicit.

Arcs cannot generally represent an arbitrary surface correction by changing only an endpoint Z. Conversion is opt-in, with a separate editable XY chord-error tolerance and preserved final endpoint. The approach is consistent with tolerance-based arc segmentation in [GRBL's motion implementation](https://github.com/gnea/grbl/blob/master/grbl/motion_control.c). Exact arc preservation and finite polyline approximation must be described distinctly in results.

## Clearance and feeds

For an enabled clearance check, the proposed target for a travel is the greater of configured pen-up Z and the maximum estimated contact height along that travel plus the chosen clearance. Examine relevant cell/area crossings and intervening surface variation. Prefer a pre-lift to that height before XY travel, keeping the height through the move; this also avoids a diagonal lift scraping the start of a raised area. Never lower below configured pen-up Z.

Use conservative interval bounds or sufficiently bounded numerical refinement for smooth surfaces. Ordinary preview samples are not a clearance guarantee. If a maximum-Z clamp prevents the requested clearance, emit the clamped result and a prominent line-specific unmet-clearance diagnostic, honoring the requested export policy.

GRBL motion uses a path feed and distinguishes rapid from feed motion ([GRBL parser source](https://github.com/gnea/grbl/blob/master/grbl/gcode.c)). Proposed override behavior:

- Preserve source feeds by default.
- Assign drawing, travel, lowering, and lifting overrides by classified move type.
- A travel-speed override converts affected G0 moves to controlled G1 moves. Restore the required source motion mode afterward.
- For combined XYZ drawing, an optional maximum Z component speed limits the single path feed: F <= zSpeedMax * segmentLength3D / abs(deltaZ), when deltaZ is nonzero.
- Category feed controls are path feeds. Exact preservation of projected XY speed would require another explicit mode and is deferred.
- Re-emit F when changing categories so a lowering feed does not leak into drawing or vice versa. Restore source feed behavior when an override ends.

## Persistence, export, and responsiveness

Use versioned JSON for presets and saved jobs. Store grid values/history, scope/frame, base heights, interpolation, segmentation, clearance, feeds, and outside policy. A preset is independent of file paths; a job can additionally reference input files and their hashes. Reopening can detect changed source files rather than silently reusing old results.

Process in a background task with cancellation. Tag results with the input/settings revision and discard stale completions. Write export to a temporary file and complete the rename only after output validation. Reports use final one-based output text-line numbers, with one-to-many mappings for generated segments. Retain original comments on the appropriate source anchor once, not on every split segment.

Use platform-appropriate per-user application settings storage and an eventual per-user Windows installer. A portable development build can precede installation packaging. Package Linux/macOS builds after native validation, keeping platform deployment details outside the core. Benchmark realistic file/grid sizes before setting visible limits; never silently reduce precision or truncate a file to meet a performance target.
