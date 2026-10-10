# Product specification

Status: requirements from the completed interview, with remaining defaults identified in [DECISIONS.md](DECISIONS.md).

The plane milestone is implemented; [USAGE.md](USAGE.md) defines its narrower
current behavior. Grid/surface editing, persistence, clearance, feeds, and
installation below remain planned features.

## Purpose and scope

An installed desktop app, implemented entirely in C++, for the owner's generic
GRBL pen plotter. Windows is the development and delivery target. The owner
prefers transferable tools for future projects, without planning to port this
app. The app compensates for table unevenness or a writing surface at an
offset/tilt. All calibration is in millimeters. Measurements can be typed from
observations, notes, or caliper readings; values must be quick to edit for each
pen and workpiece.

Source workflows include Inkscape, AxiDraw-related workflows, [Line & Form](https://appliedcraft.com/lineandform/), GRBL-Plotter, and similar tools. The owner confirms that Line & Form has extensive configurable export options, making it a low compatibility concern. Use those options to produce a supported G-code profile and retain a representative fixture; a dedicated Line & Form adapter is not planned. Compatibility remains defined by the actual exported commands.

The planned app processes files locally. Machine connection, G-code streaming, homing, and automatic probing are outside the first release. This boundary is a proposed scope default; the requested workflow ends at exporting a file.

## Main workflow

1. Pick one or more G-code files. Inspect detected encoding, units, coordinate bounds, Z levels, and parsing issues.
2. Choose a reusable machine/work-area calibration or an area covering the drawing. Keep its coordinate frame visible.
3. Preserve source heights or enable editable pen-up and pen-down overrides. Set Z limits.
4. Select the simple X/Y plane or the editable grid. In grid mode, inspect or edit all four corners at least once.
5. Choose correction at pen-down only or continuous correction, with optional subdivision of drawing moves.
6. Optionally set feed overrides and extra pen-up clearance.
7. Calculate. Inspect the resulting heights, affected source lines, and any area-boundary choices. A G-code drawing overlay is optional.
8. Export corrected G-code and an associated line report. Keep input files unchanged by default.

Grid values, overrides, and processing results belong to the selected file/job. A setting change invalidates calculated output visibly, so export cannot accidentally use an earlier configuration.

## Interface

| Area | Contents |
| --- | --- |
| Files | Input files, selected file, status, and output name. |
| Main workspace | Grid with X/Y axes and point heights; optional surface colors and drawing overlay. |
| Point inspector | Original X/Y, X/Y offsets, effective X/Y, Z correction, resulting drawing height, pin state, confirmation, and Average neighbors. |
| Job settings | Source/override heights, bounds, plane/grid mode, correction frequency, limits, feeds, and clearance. |
| Results | Diagnostics table linked to source/output lines; optional before/after G-code view. |
| Main actions | Open, load/save preset, reset, calculate, and export. |

Advanced options can be collapsed. The initial screen should make the simple plane and basic grid usable without configuring every advanced control. Numeric entry and keyboard navigation should work without dragging points.

## Heights and correction

- Grid values are Z offsets added to G-code height, rather than absolute destination heights.
- New points start with zero offset. The UI can also display base drawing Z plus offset, so the initial grid appears at the base height.
- Editable pen-up and pen-down overrides rebase the drawing independently of surface correction.
- With overrides disabled, preserve original drawing-depth changes and always calculate from the original decoded input.
- Never add a new correction to already corrected results during repeated Calculate operations.
- Pen-up/down recognition uses source Z state and an explicit job profile. Comments can assist detection, but cannot be the only source of motion state.

The current settings are useful as a named example preset: pen-up 2 mm, source pen-down -11.5 mm, lower Z limit -15 mm, X offset 0 to -2 mm across X=0..120, and Y offset 0 to -0.5 mm across Y=0..250. They are editable job values, not universal calibration defaults.

## Grid and point editing

Rows and columns count points, with a minimum of two in each direction. Start with the four corners. Every point has a value; there are no blank cells.

- A point has a nominal grid coordinate and an editable X/Y offset. These change the measurement location used for correction, not the drawing's X/Y geometry.
- A point must not move past another point or fold/cross neighboring cells. There is no fixed three-quarter-spacing limit; the final interview explicitly replaced that interpretation.
- Boundary points are pinned by default. Pinning can be disabled.
- Moving an unpinned edge/corner uses a temporary extra surrounding square/cell region. The proposed implementation is a derived outer ring of helper cells; details are recorded as an engineering interpretation in the technical plan.
- Clicking a point opens all its editable values. Editing or explicitly inspecting a corner confirms it. The four real corners must be confirmed before grid-mode export, even if their offsets remain zero.
- Include point reset and whole-grid reset. Resets and other grid edits should be undoable.
- Average neighbors is an explicit action on the selected point. Proposed meaning: replace that point's Z offset with the mean of its immediate existing neighbors, including diagonals; leave its coordinates and neighboring measurements unchanged.

### Resizing without starting over

Initially, adding/removing detail means changing the overall row or column count. Preserve coincident points exactly and derive new values from the previous surface so a resize does not reset the calibration to zero. Retain displaced/removed measurements in the project history, with one-step undo. Keep manually entered values available even when a coarser grid cannot represent all of them.

A resize can approximate an old complex surface; it must not promise mathematical equality at every location. Report the maximum sampled change and distinguish measured values from values inherited by interpolation. Moving a confirmed point or replacing its inherited identity clears its confirmation; unchanged corner confirmations remain valid.

Inserting individual rows/columns or freely placed points is future work, not required in the first release.

## Surface modes

| Control | Required behavior |
| --- | --- |
| Simple plane | Independent X/Y slope settings, following the original script's easy setup. No automatic best-fit plane is required. |
| Grid linear | Straightforward interpolation from nearby grid values. |
| Smooth surface | Curved interpolation, with local-neighbor or all-point influence. |
| Match / smooth measurements | Either honor entered heights exactly or allow a selectable amount of smoothing. Keep stored measurements intact. |

The user's description of full lerp/Bezier expresses a preference for simple versus broader smooth influence. It does not commit the implementation to a particular Bezier formula. The numerical choice must support shifted measurement coordinates and clear behavior at cell boundaries.

Simple plane and grid are alternate surface definitions in the first release. A stacked plane-plus-grid-residual feature is future work unless it becomes necessary during implementation. Average neighbors edits one stored value; surface smoothing changes only the calculated surface. These are separate operations.

## Correction along a drawing

Simple mode calculates corrected height at a pen-down event and holds it for the stroke until the next relevant source Z command or lift. It reproduces the original script's basic use case.

Continuous mode recalculates Z along each drawing move. The user can choose existing endpoints only or enable intermediate segments with editable length/error limits. Original XY endpoints and the original path must be preserved. Calibration-point offsets must never translate, scale, or reshape the drawing.

For straight paths, generated points lie on the same line. Arc handling requires an explicit compatibility policy: preserve arcs where correction permits it, otherwise offer conversion with a stated XY tolerance. Never describe an approximated arc as mathematically unchanged.

## Selected area and outside behavior

When drawing or travel crosses the selected correction area's boundary, show a job-level choice:

- Do not extend: apply surface correction inside only and use zero surface correction outside. Other enabled job-wide overrides remain in effect.
- Extend using edge values: continue the nearest boundary correction beyond the area.
- Extend using slope: extrapolate the selected surface beyond the area.

Do not ask for each individual line. List affected lines and apply the choice consistently to the job. A machine calibration retains physical coordinates; loading a different drawing must not silently stretch it.

If inside-only correction creates a jump in Z at the boundary, preserve the XY crossing and report the generated boundary transition. The technical plan defines a Z-only transition at the crossing. This may leave a visible mark and should be visible in results, rather than hidden by an invented fade or XY detour.

## Pen-up clearance and Z limits

Pen-up surface protection is optional. When enabled, keep at least the configured pen-up Z and raise further only if the corrected surface requires it. Provide editable clearance and an optional maximum Z. In particular, inspect the surface crossed during travel through calibration/area boundaries, rather than checking only endpoints.

The job's drawing/contact reference is an estimate of the surface, especially with a compressible pen. Clearance calculations must use the displayed reference consistently; they cannot infer the actual table or pen compression automatically.

For calculated values beyond Z limits, clamp, export, and report the affected lines. A count alone is insufficient. A clearance target above the optional maximum is also clamped and reported as unmet clearance; it must not be described as successfully protected. Invalid input syntax or an uninterpretable coordinate system is a separate parsing failure, not a value that can be clamped.

## Feed controls

Provide independent optional settings for drawing, pen-up XY travel, Z lowering, and Z lifting, plus an optional Z-speed ceiling during combined drawing moves. Every override starts disabled so the source behavior remains the baseline.

These controls represent move categories and component limits, not separate simultaneous feed words for each axis. The technical plan describes the single-F calculation and how a rapid travel override is implemented. Generated boundary/clearance Z moves must use a resolved Z feed from the job or source; missing feed information is reported explicitly.

## Export and reporting

Proposed output naming is input-name.corrected.gcode. Default to UTF-8 without a BOM and preserve the source newline style. Store the chosen configuration and detailed results in a neighboring JSON report; offer CSV for the affected-line table.

Each reported event includes input file, one-based source text line, source N word if present, output line or range, XY location, original Z, requested Z, written Z, reason, and the applicable limit. The output mapping must survive inserted segments, added Z-only moves, and arc conversion.

The report should also identify assumptions about units/initial state, area extension, feed conversions, generated points, and any unsupported commands. Preserve source comments where possible. Metadata comments about original duration or line count must not be presented as recalculated results.

## Completion criteria

The first release is complete when the owner can launch the installed C++ app
on Windows, load representative files, edit and retain calibration, use each
agreed correction mode, export without a script command, and inspect the exact
lines affected by limits. Keep calculation logic independent of UI/platform
details; Linux/macOS packages are not delivery requirements. Optional
code/drawing preview should improve the workflow without being required to use
the grid.
