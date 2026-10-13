# Feed controls - 13 October 2026

Source/tests/UI were saved before building. Release build and all eight CTest groups passed, including eight feed-specific cases. GUI/physical checks remain pending.

Use **Feed controls...** in the left settings column. Each field has its own
checkbox, off by default. Units are mm/min; accepted values are 0.0001..1e9.
Unchecked fields preserve source modal feeds. Profiles use schema 5, retaining
versions 1-4 with every new feed field disabled.

- Drawing: XY movement with the pen down.
- Travel: XY movement with the pen up.
- Lowering / lifting: actual negative / positive Z-only movement after correction.
  For an initial Z command with unknown start, pen state selects the category and
  a source-line warning explains the assumption. No starting Z is invented.
- Maximum Z speed: limits the Z component on the final emitted path, including
  compensated drawing, grid/arc subdivisions, clamps and clearance transitions.

If a G0 move needs an override or Z cap, it becomes G1: F cannot control G0.
Other rapid moves retain G0, including implicit modal rapid commands after a
converted move. The source modal F is tracked independently from emitted F;
leaving an override restores the feed the source would have used. Existing source
G1 still needs a valid positive feed; overrides do not repair malformed input.
XY/Z endpoints, line order, comments, S commands and dwell times remain intact.

For a known move, F <= Z_limit * sqrt(dx^2+dy^2+dz^2) / abs(dz). A pure Z move is
capped directly. Unknown starts use a conservative F <= Z_limit; mixed movement
with unknown start produces a warning. Caps are rounded down to four decimals.
Zero-Z-displacement moves need no Z cap. These are commanded speeds; controller
acceleration and hardware limits remain controller responsibilities.

Servo-only jobs use drawing/travel overrides based on the selected servo pen
mode. Lowering/lifting/Z-speed settings do not change S values or add Z. The
existing Z-axis picker still treats unrelated M03/S as unrelated. Generated
segments are handled after compensation and lift optimization finish.

Messages identify changed output lines and source links; the summary counts feed
edits. JSON reports include feed_changes with category, original/written modal F,
rapid conversion, Z limit and restoration flags. An F stored while in G0 is only
a modal value, not the rapid speed. Before export, original source/settings are
replayed and the entire output/report must match.

## Line & Form fixture

The owner confirmed C:\Users\Pereira\Downloads\cube-shade.gcode is a Line & Form
export with configurable Z targets and no compensation. SHA-256 is
663D1BFB38C2EEAD7ED5D335FA56238B68A9DE43F78A5A0B2DB9210D0DFF4ED0, identical to
existing tests/fixtures/cube-shade.gcode. No duplicate fixture was retained.
It uses up Z0, down Z-6, drawing F2000, travel F6000, lowering F300, lifting F900.

## Bundled owner checks

1. Open cube-shade, set source up Z0 and drawing threshold Z-6; use appropriate
   physical calibration bounds. In Feed controls enable one or more categories.
2. Calculate and inspect Diff and Messages: XY/Z endpoints should match a run
   with the same compensation and feeds off; only F and justified G0/G1 differ.
3. Export to a new path and inspect feed_changes in the report.
4. Save/reload a profile; confirm checked controls/values. Cancel in the feed
   dialog must leave settings unchanged. Existing manual/physical checks remain
   separate; no machine communication was performed.