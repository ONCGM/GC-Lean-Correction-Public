# Preview, input repairs and multiple files — 14 October 2026

Use **Drawing preview** for read-only before/after XY grids and a shared Z graph.
Use **Edit input...** (Ctrl+E) to repair full input text and save back with a backup.
**Open G-code** accepts multiple files; select a file to calculate/export with its
own settings. **File > Save job as / Open saved job** retains source references
and calibration and detects changed source contents. See [WORKFLOW.md](WORKFLOW.md)
for limits, encoding behavior and the bundled GUI checks.

## Native circles — 14 October 2026

G-code compatibility now offers **Keep G2/G3 circles; change Z only**, plus an
explicit **Continue when arc Z cannot match calibration** toggle. The source XY,
center and radius words stay intact. See [NATIVE-ARCS.md](NATIVE-ARCS.md).

## Responsiveness and CSV export — 14 October 2026

Open, Calculate and Export run in the background. Cancel stops work before file
publication; a late Cancel may arrive after publication starts. Settings edits
invalidate calculated output. File > Export affected lines as CSV exports changes,
feed edits and diagnostics. See [INSPECTION.md](INSPECTION.md) for the GUI check.

# Feed controls - 13 October 2026

See [FEED-CONTROLS.md](FEED-CONTROLS.md) for the new optional feed overrides and Z-speed limit. Release build and all eight automated test groups passed; GUI checks remain pending. This supersedes older notes that feed controls are future work.

# Compatibility update - 13 October 2026

See [COMPATIBILITY.md](COMPATIBILITY.md) for the new pen-control picker, servo-only handling, relative moves and tolerance-bounded arcs. Release build and all seven automated test groups passed; manual GUI checks remain pending. This supersedes the older note that these features are only planned.

# Reliability update - 12 October 2026 (Release verified)

Correction preserves original XY words and endpoints. Existing surface splits
follow the original straight segments; this does not repair a drawing. Duplicate
X/Y words stop calculation with a source-line explanation and, for matching
values, a suggestion to review the block and retain one word. Conflicting values
require an intended coordinate from the owner/exporter. Nothing is autofixed.
Missing XY before drawing also blocks calculation with a positioning suggestion.
Initial XY travel has an unknown starting point and now produces a source-line
warning in either pipeline; output remains available if otherwise valid.
Establish the intended machine position before running it.

Servo M03 S pen-state interpretation, relative coordinates and arcs are planned
under compatibility item 1b; they are not implemented by this reliability edit.
M3/S remains ordinary pass-through metadata and does not establish source Z.

## Messages and source navigation - 12 October 2026

Messages spans the bottom of the right-side Changes/Input/Output/Diff area;
drag its divider to resize it. Settings use the full left column.

Entries read `Line 6 | WARNING | description` or `Job | NOTE | description`.
Errors and warnings come first. Click a source-line link (or select its message
with the keyboard and press Enter) to inspect that line. Success opens Diff;
blocked calculations open Input. Long messages wrap and remain selectable.

Changes includes a **Messages** column after **Result**. It repeats the relevant
critical messages on every generated/endpoint row for that source line. Select
a row to reveal the message below; double-click or press Enter to inspect code.
Errors/warnings without numerical changes still appear as diagnostic rows.
Unmet clearance and unknown initial travel are warnings; Z clamps are summarized
per source line. Warnings remain exportable. Messages preview is bounded to
200,000 bytes/10,000 entries; complete diagnostic data remains in the result/report.

# Surface/travel update — 12 October 2026

Use **Surface / travel options...** for outside-area policy, optional clearance,
contact reference, local/global smooth influence and smoothing amount (0 exact,
up to 1 regularized). Select **Smooth grid calibration** in the main selector.
Stored grid measurements remain unchanged. Maximum/RMS residuals appear in Messages.

Outside **Ask when needed** prompts once and retains the chosen policy in settings.
Inside-only applies zero surface offset outside and inserts explicit Z-only steps
at boundaries; overrides still apply. Edge extends nearest boundary values; slope
extends nearest boundary tangents. Simple mode holds correction during a stroke,
except inside-only area entries/exits, which apply/remove the held correction.

Travel protection is off by default. When enabled, pre-lift to the largest contact
reference + surface offset + clearance along the known travel, or configured pen-up
height, whichever is higher. Maximum-Z conflicts remain exportable and are marked
UNMET CLEARANCE. Unknown initial XY is explicitly unchecked. Inside-only provides
no outside surface estimate. Generated G1 transitions require a positive source F.

See [SURFACE-CHECKLIST.md](SURFACE-CHECKLIST.md) for demos and
[SURFACE-IMPLEMENTATION.md](SURFACE-IMPLEMENTATION.md) for numerical bounds/limits.

# Using surface compensation

This development build processes one file locally. It does not connect to a
controller or move a machine. Plane, linear-grid, and smooth-grid correction, outside-area policies, and optional pen-up clearance are available. Feed overrides remain future work.

## First run with the reference drawing

1. Run `out/build/windows-wx/Release/gc_lean_desktop.exe`.
2. Choose **Open G-code** and select the original `output.gcode` on the Desktop
   (or `tests/fixtures/original.gcode`).
3. Click **Load example calibration**. This explicitly loads X 0–120 with
   offsets 0 to -2 mm, Y 0–250 with offsets 0 to -0.5 mm, source pen-up Z 2,
   drawing Z at/below -11.5, and minimum corrected Z -15.
4. Click **Calculate**. Expect **76 Z words written, 842 added, 0 clamped**,
   with drawing Z from **-13.6116 to -11.7125 mm**.
5. Inspect **Changes** and **Messages** at bottom left. Double-clicking a Changes
   row opens **Diff** and selects its code lines, if they fit in the previews.
6. Choose **Export** and a new filename. The app saves that G-code file and
   a report alongside it: `name.corrected.gcode.report.json`.

The example describes the historical fixture, not a calibration measurement
of any new workpiece. For another file, enter the appropriate area, offsets,
and source heights before calculating. The calibration must use the same work
coordinate frame as the G-code.

## What the controls mean

The four plane offsets are added together after interpolation along each axis:

```text
u = (X - Xmin) / (Xmax - Xmin)
v = (Y - Ymin) / (Ymax - Ymin)
offset = XoffsetMin + (XoffsetMax - XoffsetMin) * u
       + YoffsetMin + (YoffsetMax - YoffsetMin) * v
requested Z = source drawing Z (or its override) + offset
```

Both X and Y maximums must exceed their minimums. All drawing moves must stay
inside this rectangle unless an outside-area policy is selected. Travel protection is optional.

**Source pen heights** classify the original file. A Z value within less than
0.001 mm of Pen-up Z is up; a value at/below the drawing threshold is down.
Values between those ranges are rejected with a source-line message. Multiple
original drawing depths are preserved unless **Override drawing Z** is on.
Source classification always uses original Z, not the corrected height.

The independent overrides replace the drawing base height or explicit pen-up
Z commands. The optional minimum/maximum apply to corrected Z values, including
an enabled pen-up override. Untouched original pen-up values are preserved.
Enable optional pen-up clearance in Surface / travel options.

**Continuous** evaluates every drawing endpoint, inserting Z if necessary.
**Simple** changes only explicit drawing Z commands; later drawing moves hold
that emitted height until another explicit Z command. Plane mode can generate area-boundary transitions when an outside-area policy is active. Continuous grid mode splits drawing moves as described below.

Changed Z words use four decimal places. A limit between representable values
is moved inward before serialization so rounding cannot write beyond it.
Requested and written values remain visible. Near a rounding tie, C++ output
can differ from the old JavaScript reference by 0.0001 mm; the tests separately
check that each unclamped result is within half a quantum of its requested Z.
Original XY words, feeds, comments, and line endings retain their source text,
except redundant motion words omitted by the optional optimization below.
Old duration/count comments remain source metadata, not recalculated estimates.

## Saved calibration and app settings

Use **Save profile...** to save the current calibration as a named `.json` file,
and **Load profile...** to apply one. Profiles store both plane and grid calibrations, the rectangle, offsets,
source heights, optional overrides/limits, correction mode, import assumptions,
and pen-lift optimization toggle. Numeric precision is preserved. Invalid or
unsupported profiles are rejected before changing the current settings.
Loading a valid profile invalidates the previous result; calculate again.
Profile files use a versioned, flat JSON schema and are limited to 1 MiB. Version 3 adds outside-area, clearance and smooth-fit options. Versions 1 and 2 remain readable; new profiles require the updated app.

Open **Settings...** in the toolbar or Job menu for window width/height,
default Diff scroll synchronization, and a startup calibration profile. Save
a profile first, then Browse to it to make it the default. Clear the path to
start with neutral settings. Selecting a startup profile does not replace the
current job's calibration; use Load profile for that. Window size and sync
preferences apply immediately and on later launches.

App preferences are stored in `%LOCALAPPDATA%\GCLeanCorrection\preferences.json`.
Profiles live wherever you save them. Writes are staged before replacing an
existing file. Missing or invalid startup profiles are reported in Messages,
with neutral settings used instead. Edits to calibration are saved only through
Save profile, not automatically.

## Calibration grid and uneven surfaces

Select **Linear grid calibration**, then **Edit calibration grid...**. Plane
offsets and grid measurements remain separate, but X/Y coordinate minima and maxima
are shared across plane, linear grid and smooth grid modes and saved in profiles.
Older profiles use their active compensation mode's area when loaded.
A fresh grid has 2x2 points and zero offsets. Select points in the XY diagram
or the row/column list. **Apply / confirm point** confirms the inspected point;
editing and applying its values also confirms it. All four corners must be
confirmed before calculation. Interior confirmation is optional.

The inspector shows nominal XY, actual XY, coordinate shifts, and Z offset.
Its reference Z is the drawing override (when enabled), otherwise the source
drawing threshold, plus the offset; actual source depths can differ. Moving a
measurement point changes the interpolation surface, never the drawing's XY.
Invalid edits (crossed neighbors, overlapping or folded cells) are rejected.

**Pin boundaries** defaults on: corners stay fixed, edge points stay on their
boundary, and interior points may move without folding the grid. Unpinning
adds gray dashed helper cells with heights extended from the corresponding
boundary measurements. Helpers are recalculated, not saved as measurements.
They do not enlarge the blue calibration scope; drawing outside that scope
uses the selected outside-area policy. Re-pinning projects boundary points onto the scope
and clears confirmation for points whose coordinates change.

**Resize / recover** changes rows/columns (2..16 each). Matching nominal
locations retain their measurements and coordinate shifts; new locations
sample the previous surface. Removed points are archived (up to 2048) and
recovered when their nominal locations return. Reducing detail approximates
the old surface. A resize that would make restored geometry invalid is rejected.
The archive is saved in the profile. **Undo grid edit** keeps the last 32 edits
while the dialog is open. **Average neighbors** changes only the selected Z,
using its immediate real neighbors including diagonals. Reset operations can
be undone. **Set bounds** applies the entered area, retaining measurements at matching nominal
locations and archiving displaced points. New points inside the previous area are
interpolated; new outside points start at zero and need confirmation. Measurements
are never rescaled. Resize / recover and OK also apply pending bounds.
Click OK to apply the edited grid to the job; Cancel discards dialog changes.
Save a profile explicitly to retain the calibration after closing the app.

Continuous grid mode interpolates linearly on two triangles per cell, using
the same lower-left to upper-right diagonal. Drawing moves split at triangle
edges and at Z-limit crossings so an interior bump cannot be missed just
because both original endpoints have the same height. Original XY endpoint
words, feeds, comments, N words and line endings are retained. Generated XY
uses decimal text that round-trips to the computed double; generated Z uses
four decimals. Original drawing-depth ramps are interpolated along each move.

**Extra subdivisions** optionally limits XY segment length (default 1 mm).
The Z-error target defaults to 0.01 mm and has a minimum of 0.0001 mm. Linear
triangle pieces are already exact before output rounding; the target checks
serialized height error rather than introducing surface smoothing. Z clamps
remain exportable and appear on every affected generated/endpoint record.
**Simple** mode holds correction between explicit drawing Z commands, with
inside-only entry/exit transitions when needed. Smooth Continuous mode automatically subdivides to the Z-error tolerance; optional maximum-length subdivision also applies.

For a move requiring splits, keep operations such as M3 and mode declarations
on separate lines; the subdivided move may contain G1, XYZ, F, N and comments.
A mixed-operation block is rejected with its source line rather than reordered.
Pen-lift optimization remains available and is applied before subdivision.

Changes and schema-3 JSON reports distinguish generated segments from endpoint
changes, record position along the source move, and map every output line to
its source. Diff and synchronized scrolling use that mapping. Existing plane
G-code output is unchanged. See GRID-CHECKLIST.md for the bundled GUI checks.

## Skip redundant pen lifts

**Skip redundant pen lifts** starts off and is saved with the calibration.
When enabled, consecutive strokes at exactly the same resolved XY can continue
without lifting. There must be no intervening XY travel, dwell/pause, spindle
command, or other operation. Returning to the same point after travelling
elsewhere does not qualify. Omitted/modal coordinates are resolved before
comparison; near-but-different points are not joined.

Lift and same-coordinate travel axis words are omitted. The lowering axis word
is also omitted if the corrected height is already held; otherwise the required
depth adjustment remains. Feed/motion-mode words, comments, and text-line
positions remain, so no G-code renumbering or diff alignment is needed.
An original comment such as `(Pen up)` can remain on a line whose motion was
omitted; comments still describe the original file.

The summary counts skipped lift cycles. Changes marks omitted motion with the
actual held Z, and Diff shows the removed words. The JSON report includes cycle
boundaries, omitted-line records, and separate omitted-move counts. These are
not counted as written/inserted Z words. Turning the toggle off restores normal
correction; every calculation still starts from the original.

## Supported file profile

- UTF-8 (with or without BOM), or BOM-marked UTF-16 LE/BE; malformed text is rejected.
- Absolute millimeter G0/G1 with omitted/modal axes, positive known G1 feed,
  semicolon/parenthesis comments, and optional N line numbers.
- Establish source Z before XY travel, and known X/Y before drawing.
  Use separate lift/lower commands when changing between pen-up and drawing.
- G21, G90, G17, G94, G40; G49 only before motion; one initial G54–G59 frame.
  G80 clears the motion mode and requires G0/G1 before subsequent axes.
- G4 with nonnegative P and no axes; M0/M1/M2/M30, M3/M4/M5, M8/M9, and
  nonnegative S are preserved. Pen state must still be expressed with Z.
- Missing G21/G90 uses the visible **Assume mm / absolute if omitted** option
  and produces a report note. Turn it off to require explicit declarations.

Arcs, relative/inch moves, probing, offset changes, other coordinate transforms,
unknown commands, rapid G0 while drawing, mixed XY/pen-state transitions, and
executable words after M2/M30 block calculation with an explanation. Unsupported
syntax is not silently passed through. This profile is intentionally limited
to the first usable plane build.

Resource limits are 32 MiB input bytes, 250,000 text lines, 64 KiB per line,
128 words per line, and numeric magnitudes at most 1e9. Exceeding a limit is an
error. Each code preview shows at most 200,000 UTF-8 bytes and 10,000 rows,
ending at complete lines (complete removed/added pairs in Diff). Export keeps the complete validated output. Grid output is also bounded to 32 MiB and 250,000 lines; exceeding either limit blocks the calculation with a message. Messages/report include source XY bounds and up to
100 distinct source Z levels for inspection.

## Calculation and export behavior

Every calculation starts from the loaded original, so Calculate does not
accumulate correction. Editing settings invalidates the previous result and
disables Export. Cancel requests the worker to stop; stale completions are
discarded. Source and settings remain separate from the displayed output.

Changes shows source/output text-line numbers, optional N, XY, original Z,
requested Z, written Z, and the correction/clamp reason. Source/output numbers
are one-based; grid-generated moves have their own output lines and retain the original source-line reference. Limit clamps remain
exportable and are marked in the table and JSON report.

Export produces UTF-8 without BOM and preserves original line endings. It
refuses an existing output or report filename, including the input filename.
Files are validated and fully staged before publication. On Windows, publication
also refuses a destination created concurrently. The pair is not one atomic
transaction: if the G-code is saved but report publication fails, the app
reports that partial success and leaves the completed G-code intact.

The **Changes**, **Input**, and **Output** tabs remain available. **Diff** adds
three side-by-side columns: original input, corrected output, and changed lines
only. Removed input lines are red with a minus sign; added output lines are
green with a plus sign. Every code pane has one-based file line numbers;
Diff repeats the relevant input/output line number for each pair. The comparison groups generated output segments with their original input line. Gutters retain actual input/output numbers; scrolling aligns by the source-line mapping.
Code views are read-only.

**Sync scrolling** in the Diff tab starts enabled. Scrolling any of its three
panes links the others vertically by file line and horizontally by scroll
position. For an unchanged line, the changes-only Diff follows the next changed
line (or its final change at the end). Preview and scrollbar limits still apply.
Turn the toggle off for independent scrolling; turning it on aligns to Input.
The separate Input and Output tabs are not linked by this toggle.

**Messages** spans the bottom of the results section, below Changes/Input/Output/Diff,
with a draggable three-dot divider. Settings scroll independently on smaller windows.
Ctrl+O opens, F5 calculates, and Ctrl+S exports. The left/right divider and
result columns can be resized. Save calibration explicitly as a profile and
choose a startup profile in Settings to reuse it between runs.

The default outer size is 1080x720 pixels, editable in Settings. If either dimension exceeds
the usable area of the display under the pointer, the window starts at 85% of
that area's width and height, centered there. The usable area excludes the
taskbar; the minimum size also adapts so it cannot defeat this fallback.

Load profile, Save profile and Load example calibration are on the top row beside
the file and calculation buttons.

## Calibration coverage sample and numbered exports

Use **Export calibration routine...**, directly below **Edit calibration grid...**.
The Job menu opens the same dialog. One window contains plot bounds, center inset,
output folder/filename, an XY preview, nine center coordinates and drawing extents.
Bounds start from the current controls, including unsaved values. A folder Browse
button is available; saving does not open a second Save As dialog.

The routine draws nine radius-5 mm circles, horizontal and vertical serpentine
passes through their centers, and an X in each of the four cells between centers
(eight diagonal strokes, with the pen lifted between diagonals). All paths remain
inside the selected plot borders. The default 5 mm center inset puts corner circles
against the borders, extending inward; larger insets add margin. Each dimension
must be at least twice the inset plus 20 mm so circles do not overlap. With bounds
0..190 mm and inset 5 mm, center coordinates are 5, 95 and 185 mm; extents are 0..190.

These options change only the generated routine. Existing measured coordinates
and offsets are unchanged. Plane, linear-grid and smooth-grid calibrations use
their normal correction at the generated positions; the measured grid need not
be regular or 3x3. Enlarging the routine beyond calibration coverage still requires
the normal outside-area policy. Z-axis pen mode is required.

**Save source and preview** writes an uncorrected template and opens it. Inspect
Drawing preview, then Calculate and Export to produce corrected G-code and its
paired report. Existing filenames get incrementing counters. The dialog displays
the selected source destination; if another file takes that name before saving,
the worker selects the next available name and the loaded input shows that path.
Repeated corrected exports and saved jobs likewise preserve existing files.
New-session segment length defaults to 3 mm; saved settings retain explicit values.

Remove selected file, Clear job / start fresh and Reset profile / calibration now
belong to the top toolbar, separated into groups with `|`. The toolbar wraps as
needed. Result summaries rewrap and lay out their panel after content changes.

Settings, About and FAQ / Explainer form a compact toolbar group. About describes the application; FAQ / Explainer contains the workflow and answers about calibration, file handling and exports. Both are also available from Help. Information dialogs scroll and resize; toolbar buttons retain natural widths when wrapping.
