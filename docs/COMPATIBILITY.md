# Native arc option — 14 October 2026

Use **Keep G2/G3 circles; change Z only** to retain source arcs without chords.
**Continue when arc Z cannot match calibration** is off by default; enabling it
keeps unmatched drawing arcs with endpoint Z correction and a warning. See
[NATIVE-ARCS.md](NATIVE-ARCS.md) for supported formats, Z tolerance and checks.
Older sections below describe the separate linear conversion option.

# G-code compatibility - 13 October 2026

Source and regression edits were saved before building. Release build and all seven CTest groups passed. GUI/physical checks remain pending.

## Pen control picker

Open **G-code compatibility...** in the left settings column.

- **Z axis (M03 / S controls something else)** is the default. Existing Z height
  classification applies. M3/S may control a spindle or unrelated servo and is
  preserved without interpreting it as pen state (the servo 360 limit does not
  apply to unrelated spindle speeds).
- **M03 / S controls the pen** enables configurable up/down values, each 0..360,
  distinct. Defaults are 180 up / 90 down. The owner's Joao sample uses **250 up
  / 90 down**. Unknown values and M4/M5 are rejected instead of guessing a state.
  Modal S is supported: S can be established before M3; after M3, S-only changes
  update the pen state. Comments and dwell commands remain intact.
- Servo-only input receives no invented Z, compensation, clearance, overrides or
  lift optimization. With path conversion and feed overrides off, supported source stays byte-for-byte
  identical after decoding. The exported report identifies the no-Z behavior.
- If servo pen mode is selected and the source contains Z, the source Z profile
  is used for compensation and servo/Z states must agree during XY moves. Z-only
  positioning can precede a separate servo command. Choose Z-axis mode when the
  servo controls something else. There is no conversion from S values to Z.

## Relative moves and arcs

**Convert relative moves and XY arcs to absolute G0/G1** is explicit and off by default. G91 axes require known absolute starting coordinates; no initial zero
is assumed. G90/G91 changes are resolved in block order semantics, and output
uses G90. Absolute straight-move XY text remains intact; relative values change
spelling to preserve their resolved physical endpoints.

G17 XY arcs G2/G3 support incremental I/J centers (including G91.1), signed R,
modal arcs, full circles using I/J, and helical depth changes within a pen state.
Default XY plane is G17. Positive R chooses the minor arc; negative R the major
arc. Full circles with R are ambiguous and rejected. G90.1, G18/G19, inch units,
coordinate transforms, multi-turn P arcs and combined XY/pen transitions remain
unsupported with explicit diagnostics. Put non-motion operations on separate arc
blocks. Arc commands are deliberately replaced with G1 chords; this is an
explicit compatibility conversion, not an XY repair.

XY tolerance defaults to **0.01 mm**, configurable 0.000001..10 mm. The chord
calculation reserves half the tolerance for numerical/endpoint effects. Original
endpoints are retained. Inconsistent I/J radii are rejected (maximum radial
mismatch min(tolerance/4, max(1e-7 mm, radius*1e-8))). Conversion is bounded to
250,000 lines and 32 MiB and supports cancellation. Tolerances below numerical
resolution or impossible arcs block output rather than silently changing a path.
Source comments and line endings are retained on their endpoint blocks; inserted
segments use that block's line ending, or the file's first line ending.

Converted output is passed through the existing Z correction/surface pipeline.
Each output line and diagnostic maps to the original source. At export the
original input is processed again with captured settings, and output plus report
must match exactly. This also validates servo-only exports. Profile schema 4
persists the picker, S values and arc tolerance; versions 1/2/3 still load with
conversion off and Z-axis pen control.

## Verification and remaining coverage

The new compatibility_contract includes relative closure and Z deltas, CW/CCW,
I/J and signed R, full circles, modal/helical arcs, independent chord-error checks,
invalid/ambiguous commands, mapping/export tampering, grid/smooth integration,
profile migration, cancellation and the owner's complete servo fixture/export.
A real Line & Form sample has not been supplied; do not label synthetic inputs
as exporter fixtures. Physical machine checks and the new dialog remain owner
checks. No controller communication is performed.

Arc semantics reference: https://www.linuxcnc.org/docs/2.8/html/gcode/g-code.html
## Owner GUI check (bundled)

1. Open the supplied Joao file. In G-code compatibility choose M03 / S pen,
   set up 250 and down 90, and leave path conversion off. Calculate: expect no Z
   range/changes, a servo-only message and identical output. Export to a new file.
2. Change up to 180: expect a linked Line 1 unmapped-S250 error and no output.
3. Save/reload a profile and confirm the picker, S values, conversion switch and
   tolerance return. Cancel in the dialog must leave the prior settings intact.
4. For existing Z jobs select Z axis; M03/S remains unrelated. Arc/relative jobs
   require path conversion and known initial positions. Review mapped Diff and
   per-arc conversion messages before any owner-run physical test.

Update: feed controls are now available; see FEED-CONTROLS.md. The owner confirmed
Downloads/cube-shade.gcode is Line & Form output and matches the existing fixture.
The earlier missing-Line-&-Form coverage note is superseded.
