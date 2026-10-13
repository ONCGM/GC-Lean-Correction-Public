# Reference fixtures
Copied without modifying bytes from the owner's Desktop on 10 October 2026.
The script is a historical reference, not an application/runtime dependency.
The fixtures retain the original exporter comments, including its source path.
| File | SHA-256 |
| --- | --- |
| original.gcode | 590FDBB37DFC003E6B0574EAEE79DD94590D4072947E279AADBB93AF63E71971 |
| reference.corrected.gcode | 2A874AA62F87051BF651D07D1E6A5DB19C2E7FE78A707F15367CA074D3AF0C6A |
| reference-script.mjs | 1BB6BE7478B6D5AF6B3DC14A2191CCFEBF609765265268947A07C489618D002B |
Reference settings: source pen-up 2, drawing Z -11.5, lower limit -15;
X range 0..120 with offsets 0..-2; Y range 0..250 with offsets 0..-0.5.
Continuous endpoint mode corrects 76 explicit drawing Z commands and inserts
842 Z words. Drawing Z spans -13.6116 through -11.7125 mm.
The C++ test compares every interpreted XY/Z endpoint against the reference,
checks source-byte retention, and separately exercises malformed input,
comments, modal state, clamping, repeat calculations, and export protection.

## Brush unipen: cube-shade physical test, 10 October 2026

The owner supplied `cube-shade.gcode`, `cube-shade.corrected.gcode`, and
`cube-shade.corrected.gcode.report.json` after a physical plot on a roughly
A4-sized piece, with X0 Y0 at bottom left. These files retain the tested
settings and output; do not replace them with an untested calibration.

Tested settings: X 0..220, offsets +0.15..-4; Y 0..280, offsets 0..-0.5 mm.
Source pen-up Z is 0 and drawing Z is -6; both height overrides are disabled.
Continuous endpoint correction is enabled, with minimum Z -15 and no maximum.
The report records 22 replaced Z words, 175 inserted, and 0 clamped, with
drawing Z spanning -10.1093..-6.0824 mm across 249 text lines.

The owner reported that the completed plot reproduced roughly 97% of the
picture, with one line missing contact height; this is an informal physical
assessment, not a measured software accuracy rate. Minor tuning remains.
The likely next X maximum offset is -4.25 to -4.5 mm instead of -4; that range
is a candidate adjustment, not a tested result or an updated fixture setting.

A separate read-only PowerShell check verified all 197 reported corrections
against the plane formula and exported Z, within four-decimal rounding, and
checked that XY, feeds, comments, and unchanged lines were preserved. This
fixture is now exercised by the compiled `preview_contract` test: it reproduces
the saved settings, compares complete output, and verifies all 197 diff pairs
and their source/output line mapping. Dedicated count/range and original-file
preservation assertions remain on the broader fixture checklist.

The physical test also prompted the future same-coordinate pen-lift
optimization recorded in ROADMAP.md. The existing fixture remains the
unoptimized reference.

## Owner clearance export - 12 October 2026

`clearance-owner.gcode` and `clearance-owner.corrected.gcode` preserve the owner's
synthetic linear-grid export with a 3x3 grid over 0..10 XY, center offset +5,
clearance 1, contact reference 0, boundary-value extension and maximum Z4.
Source line 6 needs Z6 but writes Z4, with a pre-lift before XY travel.
The preview regression checks unchanged output and warning links on lines 3/6.

## Owner servo-only sample - 13 October 2026

servo-joao.gcode is an unchanged copy of the owner-supplied
D:\C-Desktop\Plotter gcode\1Joao54_0001.gcode (49,079 bytes).
SHA-256: 8929442B501A7CF1B6D628666DAC9A6DFA488DDDC05E02D12871C37214B5FF35.
M03 S250 is pen up; M03 S90 is pen down. No Z words occur. The compatibility
regression verifies byte-identical decoded output, pauses/feeds, no invented Z,
export/report creation, input preservation and overwrite protection. Exporter
identity is unknown; this is not claimed as a Line & Form fixture.

## Confirmed Line & Form provenance - 13 October 2026

Owner supplied Downloads/cube-shade.gcode and confirmed it is uncompensated Line & Form output with export-configurable Z targets. SHA-256 663D1BFB38C2EEAD7ED5D335FA56238B68A9DE43F78A5A0B2DB9210D0DFF4ED0 matches existing cube-shade.gcode exactly; no duplicate retained. Source up/down are Z0/Z-6, drawing/travel/lower/lift feeds are 2000/6000/300/900 mm/min. feed_contract covers category overrides and unchanged compensated XYZ.
