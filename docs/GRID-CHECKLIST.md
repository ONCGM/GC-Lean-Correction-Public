# Bundled grid / surface GUI check

Automated verification complete: Debug, Release, and AddressSanitizer each pass
all five CTest checks. Use the normal Release build for the checks below.

Use `out/build/windows-wx/Release/gc_lean_desktop.exe`. No GUI automation or
screenshots were used during implementation. Earlier startup-profile and
physical pen-lift checks remain postponed.

1. **Editor:** choose Linear grid calibration and open Edit calibration grid.
   Confirm four corners, edit a center point in a 3x3 grid, change its XY/Z,
   average/reset/undo, and try boundary pinning. Invalid crossing edits should
   leave the prior grid intact. Resize 3x3 -> 2x2 -> 3x3; the center measurement
   should recover. Save/load a grid profile and confirm the values remain.
2. **Known numerical example:** open `out/build/windows-wx/test-artifacts/grid-demo.gcode`
   and load `grid-demo.profile.json` from the same directory. Calculate with
   Continuous mode. Expect **one generated segment**, at X5 Y5 Z1.0000, between
   original endpoints at drawing Z -1.0000. Enable Extra subdivisions with max
   length 1 mm: expect **nine generated segments**. This is a synthetic file
   for inspecting the app, not a workpiece calibration.
3. **Inspection/export:** double-click generated Changes rows, compare the
   Input/Output/Diff gutters, and try synchronized scrolling. Export with a new
   name; inspect the G-code and JSON report. Original endpoints/comments must
   remain, with extra lines mapped to the originating source line.

Report any layout, interaction, or result issue together. A screenshot is only
needed if a visual problem is difficult to describe. Physical plotting can wait.
