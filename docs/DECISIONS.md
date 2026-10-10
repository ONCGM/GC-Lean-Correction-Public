# Decisions and proposed defaults

The interview ended after round 3. The owner confirmed C++ and later clarified
that transferable tools matter for future projects, without intending to port
this app. Confirmed entries below reflect that clarification. Proposed defaults
can change during implementation; USAGE.md states what is currently available.

## Confirmed

| ID | Decision |
| --- | --- |
| C01 | Personal use first, with room for future users; installed desktop app for Windows. Prefer tools and knowledge transferable to future projects; no commitment to port this app. |
| C02 | Implement the app fully in C++, including the UI and correction engine. Keep it simple, useful, and approachable for coding by hand. |
| C03 | Generic GRBL, interchangeable pens, various G-code-generating workflows, and millimeters. |
| C04 | Pick files, edit heights/limits, define a correction grid, interpolate, optionally preview, and export. |
| C05 | Calibration can cover the drawing or a reusable machine/work area. |
| C06 | Store Z offsets added to source/rebased G-code; allow independent pen-up/down overrides. No separate absolute-Z grid mode. |
| C07 | Start with zero correction at all points. Require inspection/edit confirmation of the four corners in grid mode. |
| C08 | Grid points expose coordinates, coordinate offsets, Z correction, and resulting height. The grid is the main workspace. |
| C09 | Moving a point must not cross another point. The earlier proposed 3/4-spacing restriction is superseded. |
| C10 | Boundary pinning defaults on, is toggleable, and unpinned edge/corner movement uses a temporary extra surrounding region. |
| C11 | Change overall rows/columns initially; preserve existing work when resizing. Individual row/column insertion and free points are future features. |
| C12 | Include reset and a selected-point neighbor-averaging button. |
| C13 | Keep the original easy X/Y slope mode; automatic fitted plane is not required. |
| C14 | Offer linear and smooth grid behavior, local/all-point influence, and exact/smoothed fitting. |
| C15 | Offer correction at pen-down only and continuous per-move correction, with optional subdivision controls. Preserve drawing XY precision. |
| C16 | Ask once for a job needing outside-area correction. If declined, correct inside only. If accepted, offer boundary-value or slope extension. |
| C17 | Optional pen-up protection raises only as needed; configurable clearance/maximum Z; inspect relevant crossings during travel. |
| C18 | Clamp values beyond Z limits, export, and list the actual affected lines. A count alone is insufficient. |
| C19 | Include optional feed customization for travel/writing and XY/Z-related motion categories. |
| C20 | Line & Form is highly configurable and has flexible export options, according to the owner. Treat it as a low compatibility concern and configure a supported export profile. |
| C21 | Use wxWidgets for the desktop UI in place of the earlier Qt proposal; the owner installed wxWidgets 3.3.3 and approved its integration on 9 October 2026. |
| C22 | Approved the first usable plane milestone: one file, editable plane/heights/limits, modal absolute-mm G0/G1 processing, line reporting, cancellation, and separate G-code/JSON export. Keep the drawing inside the calibrated rectangle until area policies are implemented. |

## Proposed defaults

Follow-up authorization on 10 October 2026: the owner accepted the current
layout/fixture slice and requested saved calibration profiles plus a simple
Settings dialog (window size, default calibration, and relevant existing
preferences), followed by the redundant pen-lift toggle. Both are implemented.
The editable grid is deferred until after these features. Profiles use
versioned JSON; optimization defaults off and preserves text-line positions.

| ID | Default and reason |
| --- | --- |
| P01 | Development baseline: C++20, wxWidgets with UI/layouts written in C++, CMake presets, and CTest with a C++ test executable. Implemented core/file tests do not depend on the GUI toolkit. |
| P02 | Local/offline file processing; no controller connection in the first release. This keeps the scope aligned with the requested workflow. |
| P03 | A fresh calibration starts with zero offsets and source heights preserved. Offer the current script settings as a named example preset rather than silently applying them to every job. |
| P04 | Begin in Plane mode with continuous endpoint correction, matching the repaired script. Remember the user's later selection. Grid mode can enable subdivision with editable initial targets of 1 mm maximum length and 0.01 mm Z error. |
| P05 | Average neighbors means set the selected point's Z offset to the mean of its immediate real neighbors, diagonals included. Do not alter the neighbors or their coordinates. |
| P06 | Temporary boundary support is a derived helper-cell ring. It does not change selected scope, calibration identity, or corner-confirmation requirements. |
| P07 | Resize preserves coincident measurements, samples the old surface for new nodes, archives unmatched edits, and supports undo. Display measured versus derived values. |
| P08 | Plane and grid are alternate modes; preserve each mode's settings when switching. Combining them is deferred. |
| P09 | Surface fitting does not overwrite measurements. Smoothing amount is zero in exact mode; the selected-point averaging button is a separate edit. |
| P10 | Outside-area refusal affects surface correction only. Explicit base-height/feed overrides remain job-wide. Split path crossings and report any necessary Z-only step. |
| P11 | Optional clearance is initially disabled. When enabled, propose a 1 mm minimum above the displayed contact reference, with editable reference/clearance. Optional upper Z has no invented machine-specific default. |
| P12 | For travel across calibration cells/area boundaries, evaluate the traversed surface and pre-lift if necessary. A maximum-Z conflict remains exportable and is reported as unmet clearance. |
| P13 | All feed overrides initially disabled. Offer drawing, travel, lowering, lifting, and a Z-component ceiling. Derive missing generated-move feeds from source where possible, otherwise require a job value in the app. |
| P14 | Presets and jobs use versioned JSON. Process multiple files independently; never silently rescale an existing physical calibration when switching files. |
| P15 | Default output is name.corrected.gcode, UTF-8 without BOM, preserving source newline style. Export a JSON report and optionally an affected-lines CSV. |
| P16 | Report source text line, optional N word, output line/range, XY, original/requested/written Z, limit, and reason. |
| P17 | Implement an explicit command subset; reject ambiguous/unsupported motion interpretation. Limit clamping remains separate from parse/coordinate errors. |
| P18 | Optional arc conversion requires a visible XY tolerance and opt-in. A proposed initial chord-error setting is 0.005 mm, subject to fixture validation and always editable. |
| P19 | English UI initially, per-user settings/install, no automatic updater requirement. Use platform-neutral paths/settings APIs and a portable development build before installer work. |
| P20 | Windows-only development/delivery scope for now. Keep core types standard C++ and platform details isolated; another OS requires a separate decision and native verification. |

These numeric suggestions are starting settings for implementation and testing, not measured limits or guaranteed clearances for the owner's machine.

## Engineering details to settle with examples/tests

These are implementation tasks, not another interview round:

1. Validate the helper-cell interpretation of a temporary extra square using shifted corners and edges. Keep scope separate from helper geometry.
2. Select the local smooth patch method and global solver after the bounded surface comparison in Stage 4. Require continuity, exact-fit behavior, editable smoothing, and usable path-height bounds.
3. Define tolerance-aware point matching for resize recovery and robust topology checks, including near-coincident points.
4. Define source pen-state profiles from actual files. Multiple Z levels must not be flattened or classified solely by comments.
5. Maintain a verified wxWidgets/C++20/compiler combination and record dependency versions. Select platform-specific packaging and C++ numerical dependencies while keeping the product behavior shared.
6. Set performance limits from measured file/grid sizes. Do not sacrifice precision silently to make a large file appear successful.

## Reference facts from the repair

The original sample is UTF-16 LE with a BOM; reading it as UTF-8 caused coordinate recognition to fail. Semicolon comments with Windows line endings also needed correction. The original algorithm only rewrote existing Z words, so the repaired script added Z to pen-down XY moves from the uncorrected source depth.

The script repair passed six automated tests, including a full-file endpoint
check. For the supplied file/profile, it modified 76 explicit pen-down commands,
inserted Z on 842 drawing moves, preserved 314 other lines, and produced drawing
Z from -13.6116 to -11.7125. The bytes and hashes are now versioned under
tests/fixtures and checked by the compiled C++ suite. These counts apply only to
that drawing/profile. Four-decimal rounding can differ from JavaScript by one
quantum at a tie; each unclamped C++ value is independently checked against its
requested height within half a quantum.
