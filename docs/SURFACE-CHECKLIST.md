# Outside area, travel clearance, and smooth surfaces — quick GUI check

Use the normal Release executable after the 12 October update. These are synthetic
inspection files, not a physical workpiece calibration. No plotting is needed.

Automated verification: Debug, Release, and AddressSanitizer each passed 6/6 tests.

Demo directory: `out/build/windows-wx/test-artifacts`.

1. **Outside area:** open `area-demo.gcode` and load `area-demo.profile.json`.
   Calculate. In Changes, expect inside-only transitions at X0 Y5 (Z -1 to 0)
   and X10 Y5 (Z 2 to -1). Original final X15 Y5 stays Z -1.
   In **Surface / travel options**, choose boundary values: final drawing Z 2.
   Choose boundary slopes: final drawing Z 3. Set **Ask when needed** and
   Calculate: choose once for the job, then Calculate again without another prompt.
2. **Clearance:** open `clearance-demo.gcode`, load `clearance-demo.profile.json`.
   Calculate: source travel line 6 should have a **pre-lift to Z6 at X0 Y5**,
   before traveling to X10 Y5. Enable maximum Z = 4: calculation stays exportable,
   but Messages must show **UNMET CLEARANCE** for line 6 and Changes shows clamps.
   Disable the maximum afterwards. The initial positioning move is explicitly
   marked unchecked because its starting XY is unknown.
3. **Smooth surfaces:** using that calibration, choose **Smooth grid calibration**.
   In Surface / travel options, compare Local neighbors and All points, first
   smoothing 0, then 0.2. Messages shows maximum/RMS fit residuals (near zero for
   exact fitting). Reopen the grid: original stored heights must be unchanged.
   Save/load a profile and confirm surface mode, area policy, clearance/reference,
   influence and smoothing survive. The grid dialog's Z-error value controls
   smooth subdivision; maximum segment length is optional.
4. **Inspection:** double-click a generated segment/pre-lift row; check Diff and
   synchronized scrolling, then export under a new name. Confirm original
   comments/endpoints appear once and generated rows map to their source lines.

Report issues together by step number. Earlier startup-profile and physical
pen-lift checks remain postponed. GUI interaction has not been automated.
