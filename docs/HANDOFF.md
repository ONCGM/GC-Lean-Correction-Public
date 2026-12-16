# Session wrap-up — 15 October 2026

Owner requested stopping after wrap-up with 9% usage remaining. Implementation,
packaging, checksums and verification results are recorded below. No additional
build/test run was needed for this documentation-only wrap-up.

Next session: collect clean-Windows and interactive GUI results using the bundled
CLEAN-WINDOWS-CHECKLIST.md, fix confirmed issues, then reassess release readiness.
Do not repeat completed implementation or call runtime probing a clean-machine pass.
Outstanding ASan GUI/IDE and physical checks remain explicitly pending.

The working tree was clean when this wrap-up began. This handoff note is the only
new change made during wrap-up; no assistant commit or push was performed.
The delivered ZIP, checksum, verification JSON, quick start and checklist also
remain in the Codex chat outputs folder. Project package location is below.
# Windows package candidate — 15 October 2026

Owner authorized rebuilding the final About credit placement and starting the
remaining packaging TODO. Also requested component detection/install prompts.

Implemented:
- Rebuilt Release with credits at the bottom of About and the ONCGM link.
- Added GCLean.exe, a static-runtime launcher. It detects missing required files,
  probes actual DLL loading, and displays an actionable failure message. It makes
  no automatic downloads or system changes. The full package supplies its runtimes.
- Added scripts/package-windows.ps1: Release build/tests, recursive x64 DLL audit,
  wx/CRT staging, matching upstream license notices, user docs, provenance,
  payload hashes and ZIP checksum. Only Windows dependencies remain external.
- Added scripts/verify-package.ps1: extract/check hashes, runtime-load probe using
  restricted PATH, and missing/damaged-runtime regressions in a disposable copy.
- Added packaging quick start, release notes, third-party notices and clean-Windows
  checklist. See docs/PACKAGING.md for repeatable packaging commands.

Candidate: out/packages/GC-Lean-Correction-0.2.0-windows-x64-candidate-20261015-171120.zip
SHA256: 864df07b7de7b6879afedc7f8ae78c277bedeb6342f762b366a76a9e82e302b6

Verification: Release desktop/launcher build and all 12 CTest groups passed
(1.61 s). Launcher has only Windows DLL imports. Archive/payload hashes passed;
DLL load probe passed in an extracted path with spaces and a non-ASCII character.
Missing runtime returns 2; damaged runtime returns 5; restored hashes passed.
The JSON verification report is alongside the ZIP. git diff --check passed.

Still pending: clean Windows extraction/GUI launch without development tools,
interactive GUI/display-scale checks, ASan GUI and IDE stepping, and outstanding
physical plotting checks. Windows Sandbox is not installed here. Restricted PATH
and a successful DLL load are not a clean-machine or interactive-GUI pass.
Package remains a local, unsigned candidate. No application distribution license
was selected, no installation was run, and no commit/push/publication occurred.
# Compact Settings / About / FAQ toolbar group — 15 October 2026

Owner requested a smaller Settings button and About plus FAQ/Explainer buttons
beside it. Disabled wxWrapSizer's default last-item stretching; all toolbar
buttons now retain their natural widths. Settings, About and FAQ / Explainer
share a compact group that wraps together. Help menu offers both information
screens as well. Dialogs are scrollable/resizable and fit the current display.

About describes the app and stack. FAQ covers opening/calculating/exporting,
calibration modes, inward circles and diagonal sewing, bounds/inset constraints,
profiles/jobs, remove/clear/reset scopes, source editing/backups, numbered files,
and disabled export. No external service or machine connection is used.

Verification: Release desktop rebuild succeeded; git diff --check passed.
No new tests were added for this UI-only follow-up. Visual confirmation remains
pending. Existing processing tests were not rerun; processing logic is unchanged.

# Part B tasks 1-3 — implemented; GUI checks pending, 15 October 2026

Owner authorized tasks 1, 2 and 3. Additional requirements supersede older
notes allowing circles outside the plot:

- Every drawing stroke must stay inside the selected plot borders. Radius-5 mm
  corner circles extend inward, with center inset at least 5 mm. Sewing lead-ins,
  lead-outs and connectors must also remain inside. Larger insets add margin.
- Add diagonal sewing: an X across each of the four cells between the 3x3
  centers, in addition to horizontal/vertical passes (eight diagonal strokes).
- Keep generation bounds/inset separate from measured calibration. Routine
  positions are sample locations; correction evaluates the existing surface
  there. Never move stored measurements to the inset positions.
- Fix summary/notebook overlap by laying out the results parent when the label
  changes, and rewrap from original text when its available width changes.
- Move remove/clear/reset controls into the top toolbar, grouped with | separators;
  wrap the toolbar when needed to retain access at narrower widths/display scales.
- Add Export calibration routine below Edit calibration grid. Use one modal with
  integrated bounds/inset/folder/filename controls, XY preview, centers, extents
  and source destination. Save source -> preview -> Calculate -> corrected Export.

Implemented and saved locally. Release and Debug desktop builds succeeded;
all 12 CTest groups passed in each (1.52 s / 9.75 s). The completion contract
checks inward circle centers/radii, all source paths within borders (including
fractional bounds), exactly two diagonal strokes per cell, invalid dimensions,
plane/grid defaults, independent generation options, unchanged measured settings,
and source/export/job filename counters. git diff --check passed.

Manual GUI verification remains pending: the Computer Use app launch approval
timed out before a window could be inspected. No visual confirmation is claimed.
ASan was not rerun for this slice. Existing physical/IDE checks remain open.

Owner UI checks:
1. Load and Calculate without resizing; verify the summary does not overlap
   tabs or the table. Repeat with longer summaries and narrower windows.
2. Check all toolbar controls remain accessible at the normal display scale.
3. Open Export calibration routine; verify current unsaved bounds are prefilled.
   For 0..190 with inset 5, expect centers 5/95/185 and extents 0..190, with four
   diagonal Xs. Try inset below 5 and undersized bounds: saving must be disabled.
4. Change routine bounds/inset, save a source, then Calculate/Export. Existing
   calibration measurements must remain unchanged. Cancel must write no source.

Packaging remains outside this slice. No commit or push performed.

# Part B calibration export modal — final clarification, 14 October 2026

Owner explicitly requested saving this requirement. The visible Export calibration
routine button must open ONE unified modal with an integrated options pane,
not separate summary/options/save steps.

- Put plot size/bounds, point inset from the plot edges, and output folder/filename
  controls in a pane inside this same modal. A Browse control may choose a folder;
  the chosen destination stays visible/editable in the modal.
- On opening, prefill values from the currently filled-in calibration controls:
  active grid bounds in grid modes, current X/Y bounds in plane mode. Respect
  unsaved values currently shown in the application, not just the last saved profile.
- Show the resulting nine point centers, 5 mm-radius circle extents, two sewing
  passes through each center, and output destination in this unified workflow.
- Validate size/inset together so the nine points remain distinct and the layout
  is meaningful. Show when circles extend beyond the requested plot area.
- Keep these generation options separate from active calibration measurements;
  never silently move/rescale stored measurements or overwrite active calibration.
  Resolve how inset sample positions relate to the existing measured grid and
  correction interpolation explicitly during implementation.
- Preserve filename counters and paired report naming. Make clear whether the
  selected destination receives the source template or corrected output, and
  retain preview/calculation validation before corrected export. Current behavior
  saves a source template first, then Calculate/Export creates corrected output.
- Reuse the existing circle/sewing generator where applicable; remove the need
  for a separate summary dialog plus separate Save As dialog for this routine.

This is planned Part B work only. No application code changed in this notes turn.

# Part B priorities from final screenshot — 14 October 2026

Owner requested notes for the next session only; do not implement during this
wrap-up. Complete these UI adjustments before packaging:

1. Fix layout after loading a file / publishing calculation results. Screenshot
   shows the multiline results summary overlapping notebook tabs and the table
   header. Owner reports resizing the window normalizes it. Inspect layout/size
   invalidation after content changes; try the appropriate child/parent Layout
   and refresh after updating labels, rather than assuming repaint alone fixes
   geometry. Verify without a manual resize, including display scaling and
   longer summaries. Cause remains unconfirmed; screenshot is evidence of the
   visible overlap, not proof of a specific fix.
2. Move Remove selected file, Clear job / start fresh, and Reset profile /
   calibration from their separate row into the top toolbar. Group controls by
   usage/function with simple vertical-bar separator characters (|). Keep all
   controls reachable at the normal window size and display scaling; check
   toolbar fit after adding the buttons.
3. Add a visible "Export calibration routine..." button directly BELOW
   "Edit calibration grid..." and BEFORE "Surface / travel options..." in the
   left settings panel. Connect it to the existing 3x3 circle/sewing sample
   workflow; do not create a second generator. The current entry is under
   Job > Create 3x3 calibration sample, which the owner could not find. Preserve
   preview/calculate/export behavior and explain that the first save is the
   uncorrected source template before corrected export.

Then continue Part B: runtime/license packaging, clean Windows verification,
release documentation/checksum. Earlier unconfirmed GUI/physical/IDE checks
remain explicitly open. Part A implementation is saved; no code changes made
for this screenshot feedback.

# Part A UI follow-up implemented — 14 October 2026

The two owner UI requests below are now implemented, not pending development.

Verification of this UI follow-up: Release, Debug and ASan desktop builds succeeded; all 12 CTest groups passed in each (1.42 s / 10.48 s / 22.97 s). No sanitizer errors in automated tests. These tests cover the reused save/persistence/export behavior; interactive GUI confirmation remains pending. git diff --check passed.



- Visible buttons below the file selector: Remove selected file, Clear job /
  start fresh, and Reset profile / calibration; matching menu actions remain.
- Remove selected file removes only its job entry, with a draft-discard prompt
  when necessary. It never deletes the original file.
- Clear job closes every loaded entry, discards in-memory job settings/drafts
  after confirmation and restores program defaults. Disk files, saved profiles,
  saved jobs and startup preferences are unchanged.
- Reset profile / calibration restores all current processing/calibration
  settings to program defaults after confirmation. It invalidates the selected
  file's result, keeps that input loaded, and leaves other files/settings and
  startup-profile preference unchanged. Default segment length remains 3 mm.
- Input tab now has Edit here, Save back and Cancel edit. Editing loads the full
  source rather than the truncated preview, with line numbers, undo and the
  source's newline mode. The separate editor remains available.
- Entering inline edit invalidates output. Switching files, settings changes,
  job operations, calculation and export are disabled until Save/Cancel finishes.
  Save uses the existing worker, encoding/newline handling, external-change
  detection and .before-edit.N.bak backup. Failed saves retain editable text.
  Cancel restores any pre-existing retained draft and never writes the source.
  Closing with an active edit asks before discarding it. Recalculate afterward.

Manual GUI confirmation is still pending for these new controls. Brief check:
1. On a copy, edit in Input > Edit here; Cancel and confirm disk unchanged.
2. Edit again, Save back; confirm backup and changed source, then recalculate.
3. Confirm file switching/export are disabled during an active edit; simulate
   external source modification and verify a failed save keeps the draft.
4. Reset current calibration, remove one file, then clear a two-file job; verify
   scopes above and unchanged disk files. Check the extra action row fits.

Code and notes are saved locally; prior changes preserved, no commit or push.
Part B packaging remains for a separate session. Do not implement these two UI
requests again; collect manual feedback, fix any confirmed issues, then package.
Older notes below describe earlier checkpoints and are superseded where needed.

# Owner GUI feedback and wrap-up — 14 October 2026

Owner reports the tested workflow "works decent" and the app complains when
calibrations are inappropriate. Exact combinations/actions were not recorded;
this is general positive GUI feedback, not a pass for every checklist item or
confirmation that every diagnostic was correct. No specific reproducible defect
was supplied. Owner likes the separate input-editor window.

Requested follow-ups (recorded only; no implementation in this wrap-up):
- [ ] Add discoverable buttons/actions to remove a loaded file and reset/clear
      a loaded profile, calibration, or job. File > Remove selected file from job
      already exists; improve discoverability and define distinct reset scopes.
      Keep file removal separate from deletion on disk and preserve unsaved edits.
- [ ] Allow simple editing directly in the Input tab as well as the existing
      separate editor. Reuse draft/save/cancel, backup, source-change detection
      and output invalidation behavior; do not silently save or export stale output.

Evidence pool (all under C:\Users\Pereira\Downloads; exact combinations unknown):
- Alternating-tiles.corrected.gcode.report.json
- tiles.gcjob
- Alternating-tiles.gcode
- tiles-calibration.gc-profile.json
- Alternating-tiles.corrected.3.gcode
- Alternating-tiles.corrected.3.gcode.report.json
- Alternating-tiles.corredted.2.gcode
- Alternating-tiles.corredted.2.gcode.report.json

No further evidence analysis was requested/performed during this wrap-up.
Owner requested saving notes and stopping this part to conserve usage (35%).
Part A implementation and automated checks remain saved; detailed unconfirmed
GUI/physical/IDE checks remain open. Next session: review these two UI requests
before packaging, and reconcile their scope with Part B. Packaging has not started.

# Part A saved — 14 October 2026

Read PART-A-CHECKPOINT.md first. Implemented the 3 mm startup default, regular
3x3 calibration sample (nine radius-5 mm circles plus horizontal and vertical
sewing, two crossings per center), and numbered exports/CSV/sample sources/jobs.
Menu: Job > Create 3x3 calibration sample. Source is saved/loaded, then the normal
Calculate/Export workflow applies calibration; extents extend 5 mm beyond grid.
Release, Debug and ASan desktop builds succeeded; all 12 CTest groups passed in
each. No sanitizer errors in automated tests. GUI/physical/IDE checks remain
pending and are bundled in the checkpoint. Tiles comparison: 1 mm -> 3 mm lowers
added moves 22,543 -> 8,928, same reported Z range. Physical wobble not resolved
by evidence alone. Downloads inputs/profile/job were not modified.

User requested a separate next session for Part B: package with runtimes/licenses,
verify on clean Windows, finalize release docs/checksum. Collect pending manual
results first; don't label them passed without evidence. Keep changes local;
prior uncommitted work preserved, no commit/push. Packaging has not started.

Earlier checkpoints below are historical where superseded.

# Workflow checkpoint — 14 October 2026

Owner authorized preview, input editing, TODO 11 and verification in that order.
Implemented the read-only before/after XY preview and shared Z progress graph,
full-source editor with encoding preservation/backups/external-change checks, and
independent per-file settings/results plus saved jobs with changed-source detection.
See WORKFLOW.md for exact limits and bundled owner checks.

Release, Debug and AddressSanitizer desktop builds succeeded; each passed all
11 CTest groups (including workflow_contract). No sanitizer errors were reported.
Final desktop builds include the close-during-save state handling fix. Core tests
were not repeated for that UI-only fix. GUI/physical and IDE stepping checks
remain pending; no computer-use automation or screenshots were used.

The usual Release executable is rebuilt. Current changes remain local and
uncommitted by the assistant. Prior work is now in owner commit d448e56.
Save job uses new filenames; no automatic session save or batch export was added.
Z plots use source progress, not estimated seconds.
Existing local uncommitted changes preserved. No push or machine communication.

# Native arc checkpoint — 14 October 2026

Owner requested native G2/G3 with exact original XY/center/radius words, Z-only
compensation, and a toggle to continue if the arc cannot fit calibration. Added
opt-in native mode, full-path Z checking (0.01 mm default), and explicit warned
continuation. Legacy linear conversion remains available. Native mode also covers
servo-only arcs and feed control using arc length. Schema 6 persists the options.

Verification completed on 14 October 2026 after the usage-limit interruption:
the Windows wx Release build succeeded and all 10 CTest groups passed, including
native_arc_contract and the existing inspection coverage. Implementation and
automated verification are complete. GUI/physical plotting checks remain pending;
Debug/ASan were not rerun. See NATIVE-ARCS.md for scope, error bounds, limitations
and owner checks. Prior TODO 12 changes are preserved. Changes remain local and
uncommitted. No work on TODO 11, machine communication or push. Owner requested
verification/documentation only and a stop here for now.

# Responsiveness / inspection checkpoint — 14 October 2026

Owner moved TODO 12 before TODO 11. Background requests capture source/settings
and return independent snapshots. Open/export, area preflight and inspection
preparation move off the UI thread. Added CSV, richer labels/counts and timings.
See INSPECTION.md for behavior, limitations and owner GUI checks.

Release desktop built successfully and all 9 CTest groups passed on 14 October
2026. The new inspection suite covers independent snapshots, fixture output,
source diagnostics, area choice, cancellation, bounded 100,000-move inspection,
CSV escaping/clearance, export collision/tamper rejection and staging cleanup.
Independent Python csv/json parsing confirmed 25 intact CSV columns, multiline
Unicode/quoted text and the additive JSON counts. Benchmark: 545 ms calculation /
preflight and 22 ms inspection preparation (single local Release run, no GUI timing).
Debug/ASan were not rerun. GUI checks in INSPECTION.md remain pending.

The prior pause has not been reproduced. Optional graphical overlay stays deferred; existing
Diff supplies code comparison. TODO 11 remains next. Changes are saved but uncommitted. Keep Git local; no push.

# Feed-control checkpoint - 13 October 2026

Owner authorized current next item 1 (TODO 10): drawing/travel/lowering/lifting
feeds, optional Z component-speed cap and restoration. Working tree was clean at
start. Code, UI, tests and docs saved before building per the continuing preference.

Implemented a final feed pass after the validated compensation/compatibility
pipeline. It preserves XYZ, converts controlled G0 to G1, restores source modal
feeds/motion, uses corrected segment geometry for Z caps, and records per-line
feed changes. Feed controls dialog and schema-5 profiles (v1-4 readable) added.
Export replays the original source with captured settings, including feed edits.

Owner's Downloads/cube-shade.gcode is confirmed Line & Form output, with up Z0 /
down Z-6. SHA-256 663D1BFB38C2EEAD7ED5D335FA56238B68A9DE43F78A5A0B2DB9210D0DFF4ED0
matches the existing tests/fixtures/cube-shade.gcode; no duplicate kept. Added
feed_contract with category/restoration, cap geometry, optimization, generated
segments, servo-only, real Line & Form, persistence and tamper/cancellation cases.

Validation: Release build and all eight CTest groups passed (eight feed-specific cases). Debug/ASan not rerun. See
FEED-CONTROLS.md for semantics and bundled owner checks. No GUI/physical checks
claimed. Changes uncommitted; keep Git local, no push. Multiple files/jobs and
responsiveness/packaging remain future work.

# Compatibility checkpoint - 13 October 2026

1b implementation and tests saved before building, per owner. Previous 1a edits
were still uncommitted at session start; preserved. New implementation normalizes
opt-in G91 and G17 G2/G3 (I/J or R) into absolute linear moves, then applies the
existing correction pipeline and remaps diagnostics/results to original lines.
Export replays original input/settings to reject altered output or reports.

Owner clarified: servo commands stay; no Z is invented for servo-only files.
Picker distinguishes Z-axis pen / unrelated M03 S device from M03 S pen control.
Servo pen values are configurable 0..360. Mixed servo/Z requires agreement during
XY motion. Added G-code compatibility dialog and profile schema 4 (v1-v3 readable).
Fixed result summary for a successful servo-only job with no drawing Z range.

Owner sample: D:\C-Desktop\Plotter gcode\1Joao54_0001.gcode, copied read-only into
tests/fixtures/servo-joao.gcode. It uses S250 up/S90 down, no Z. Both SHA-256 values:
8929442B501A7CF1B6D628666DAC9A6DFA488DDDC05E02D12871C37214B5FF35.

Validation: Release build and all seven CTest groups passed, including the new
compatibility_contract (9 subgroups). Used the documented child-process PATH/Path
normalization. Original Joao file remains unchanged. Debug/ASan not rerun. See
COMPATIBILITY.md for precise support and owner UI checks. Real Line & Form output
remains missing; no physical or GUI verification claimed. No commit/push performed.

# Reliability checkpoint - 12 October 2026

Owner committed the preceding work; the working tree was clean at this session's
start. Owner requested 1a reliability / 1b compatibility, adding M03 S servo input
to 1b, and editing before builds because usage is limited.

Saved 1a edits: source-line duplicate-XY repair suggestions (no automatic repair),
unknown initial XY travel warnings in both pipelines, actionable missing-XY
errors, and a planner fix rejecting combined XY/Z with unknown initial pen state
even after headers/comments. Added two regression groups for diagnostic behavior
and exact XY word/modal-omission/order preservation plus export tamper rejection.
Existing grid/surface geometry validation remains in place.

Validation: Release build succeeded and all six CTest groups passed after edits
were saved. The known duplicate PATH/Path environment issue recurred; the
documented child-process normalization resolved it. No system settings changed.
Debug/ASan and manual GUI checks were not rerun. Changes remain uncommitted.
1b is recorded in TODO.md/ROADMAP.md, not implemented. Servo mapping must be
explicit/configurable (180 up, 90 down are examples); do not assume a spindle
command is a pen command. Relative moves/arcs remain unsupported.
Keep Git local; no push. Earlier manual checks remain postponed.

## Built and saved: shared calibration bounds (2026-10-12)

- Owner subsequently authorized building and saving progress. Release build succeeded; all six Release CTest groups passed on 2026-10-12. Debug/ASan were not rerun for the latest bounds/toolbar changes.
- Load profile, Save profile and Load example calibration moved from the left settings column to the top toolbar beside the file/calculation actions; existing handlers retained.
- Grid button renamed Set bounds. Resize and OK apply pending bounds; inspector refreshes preserve edited bounds.
- Main coordinate minima/maxima are shared across plane, linear and smooth modes. Accepting grid edits updates the main controls. Older profiles use the active mode's area on load.
- Bounds changes keep matching physical measurements, archive displaced nominal locations, interpolate new locations within the previous area, and leave new outside points zero/unconfirmed. Measurements are never scaled.
- Added grid regression cases for expansion, row resizing, archive recovery, and invalid bounds. These passed with the full Release suite. Manual verification remains for mode switching, dialog Cancel/Undo, pending bounds and the top-row button layout.

Grip follow-up: the owner's screenshot showed the tooltip but no dots. Replaced
the custom native-sash painting with a dedicated 16-DIP handle strip above the
Messages heading, containing three 4-DIP dots and direct drag handling. Uses
system colors, a vertical-resize cursor, mouse capture and pane-size limits.
The owner's subsequent screenshot confirmed visible dots; direct grip interaction still needs a manual check. No GUI automation used.

Owner confirmed Messages resizing works. Added a centered three-dot grip on the
actual divider, with native dragging retained and a resize tooltip. Release build
succeeded for this cosmetic follow-up; no extra tests or GUI automation were run.

# Current status - linked diagnostics and Messages layout, 12 October 2026

Owner requested critical messages in a new Changes column after Result, matching
quick-read messages with source links, then confirmed moving Messages below the
entire results tab area while giving settings the full left-column height.

Implemented:
- Right-side results/Messages splitter, default Messages height 180 DIP and a
  draggable divider. Settings occupy the full left pane.
- Changes has a Messages column, warning/error row colors, and diagnostic-only
  rows when no numerical change exists (including failed calculations).
- Messages uses line | severity | description, prioritizes errors/warnings,
  wraps text, supports clickable source links and keyboard Enter navigation.
  Selecting an affected Change highlights its message; activation opens code.
- Explicit warning severity for unmet clearance and unchecked initial travel;
  per-source clamp summaries appear in both views. Report adds severity while
  retaining the existing error boolean and schema version.
- Owner's exported linear-grid clearance test required Z6, wrote Z4 on source
  line 6, and pre-lifted before travel. Preserved as clearance-owner fixtures and
  checked for unchanged output plus warning/source association. The screenshot
  showed a later smooth calculation; the saved export itself was linear-grid.
- Debug, Release, and AddressSanitizer each passed 6/6 CTest groups. The Release executable is rebuilt; no sanitizer errors were reported. GUI interaction remains unverified by the assistant.
- GUI interaction remains for the owner; no computer use or screenshots taken.
- Owner closed the app for rebuilding. Work remains saved but uncommitted.

Quick manual check: calculate clearance-demo with maximum Z4, confirm warnings
on source lines 3 and 6 in both views, click Line 6, and drag the Messages divider.
An invalid command should show an error row that opens Input, without stale output.

All sections below are historical and superseded where they conflict.

# Current status � outside area, clearance, smooth surfaces, 12 October 2026

Owner authorized these three features, with implementation order chosen by the
assistant. Implemented in the working tree; no commit or push performed.

- Outside: ask once, inside-only, edge-value and tangent/slope extension. Drawing
  crossings preserve XY and report explicit Z transitions where needed.
- Optional travel protection uses a contact reference and configurable clearance,
  conservative interior height bounds, pre-lifts, and line-specific unmet-clearance
  diagnostics after maximum-Z clamping. Unknown initial travel is marked unchecked.
- Smooth grid: local compact and all-point Gaussian fits, exact or 0..1 smoothing,
  residual reporting, preserved measurements, automatic bounded subdivision.
- Schema-3 profiles retain new controls and read v1/v2. Generated moves preserve
  source mapping, comments and modal feeds; redundant-lift optimization retained.
- New UI: Smooth grid calibration and Surface / travel options button.
- New regression group: surface_contract. Demo files and bundled manual checks
  are in docs/SURFACE-CHECKLIST.md. Numerical notes: SURFACE-IMPLEMENTATION.md.
- Final Debug, Release, and AddressSanitizer builds each passed all 6/6 CTest groups. No sanitizer errors were reported. The Release executable is updated. Exported demo JSON was parsed independently and the Z6 pre-lift/source mapping confirmed. GUI checks remain for the owner.
- Grid screenshots accepted for layout and showed 9 segments and successful export.
  Do not infer all older interaction checks passed. Earlier postponed tests remain
  postponed. No computer use/screenshots; owner will perform bundled GUI checks.
- Both old Release processes were closed by the owner for rebuilding.
- Next development item after this slice: expanded G-code compatibility; not started.

All sections below are historical and superseded where they conflict.

# Current status — grid and surface following, 10 October 2026

The owner authorized the editable grid and uneven-surface following. Both are
implemented in the working tree. Prior manual profile/startup and physical
optimization checks are explicitly postponed. Do not use computer use or take
screenshots; ask the owner for a screenshot only if needed. Bundle any necessary
questions and stop for their answer. Bundle GUI checks at the end.

- Grid editor: XY diagram, numeric actual/shift/Z entry, corner confirmation,
  pinning/helpers, 2..16 dimensions, averaging/reset, 32-edit dialog undo,
  measurement-preserving resize, and up to 2048 archived points.
- Version-2 profiles retain plane/grid settings and archive; v1 remains readable.
- Continuous grid follows triangle/clamp boundaries, optionally subdivides by
  length, interpolates source depth ramps, and preserves original XY endpoints.
- Changes, Diff/sync, reports and export use explicit source/output mapping.
- Final Debug, Release, and AddressSanitizer builds passed all 5/5 CTest checks each. No sanitizer errors were reported. The normal Release executable includes the final fixes. GUI/physical interaction remains unverified by the assistant.
- Synthetic GUI files are under `out/build/windows-wx/test-artifacts/grid-demo*`.
  Owner checks are bundled in `docs/GRID-CHECKLIST.md`.
- The attempt to commit the editor checkpoint failed on `.git/index.lock` access.
  No lock was deleted. Work is saved but uncommitted; no push was attempted.
- Next unimplemented feature is outside-area handling, not authorized by this
  request. Scope remains inside the calibration rectangle with no clearance checks.

Owner's latest instruction: save the status and test instructions in Markdown.
They will test and continue after the five-hour usage reset, likely tomorrow.
Finish only the already-running verification and documentation; do not start
any next feature or repeat earlier postponed manual checks.

All handoff sections below are historical and may describe superseded state.

# Session handoff — 10 October 2026

## Current follow-up: profiles, app settings, and pen-lift optimization

After commit `ed5e97a` (Diff check added), the owner accepted the layout and
fixture work for now, authorized saved profiles/Settings immediately, then
redundant pen lifts, and deferred the grid until after those. Both features
are implemented; these newer changes are not committed by the assistant.

- Load/Save profile uses validated version-1 JSON with full numeric precision.
- Settings controls window size, startup profile, and default Diff sync.
  Preferences live in `%LOCALAPPDATA%\GCLeanCorrection\preferences.json`.
- Skip redundant pen lifts defaults off, is saved in profiles, and preserves
  needed Z changes, feed/mode words, comments, and line positions. Changed
  motion words are removed only across exact same-XY, operation-free joins.
- Cube fixture: 5 lift cycles / 15 motion commands skipped; 17 replaced Z,
  175 inserted, no clamps, unchanged drawing range. Full details are exported.
- Debug and Release builds and all 4 CTest checks passed, including 20 core
  groups and profile persistence/validation tests. ASan verification is pending.
- New profile/settings GUI interaction and physical optimized plotting remain
  owner checks; prior screenshots verified only the earlier layout.

Use the normal Release executable for the new features. See USAGE.md and
TODO.md. Grid work has not started. Older milestone notes below are historical.

The first usable plane-compensation milestone is complete. The owner committed
it locally as **`9102710` — `First Version`**, verified with a clean working tree
before these handoff notes. No push was performed. The owner will continue in a
new session; no next feature has been started.

These notes are saved in the project at the owner's request. A separate vault
was not located or updated. This handoff and the accompanying README/development
note updates were added after `9102710`; the assistant has not committed them.

## Resume here

1. Read this note and [USAGE.md](USAGE.md), then check current Git status/log.
2. Consult [DEVELOPMENT.md](DEVELOPMENT.md) for build commands, compiler setup,
   environment workarounds, and source-code entry points.
3. Prepare a concrete proposal for the next slice and wait for approval before
   implementing. **Saved plane-calibration profiles** are the recommended next
   step; they have been proposed, not approved or implemented.

## Working agreement

- Keep development understandable for an owner learning C++. They now prefer
  faster practical progress and fewer teaching pauses than during setup.
- Prepare, explain, obtain approval, then implement. Show clear CLI commands
  before running command groups; the owner's command preview is poor.
- Pay attention to memory ownership: RAII, standard containers, bounded inputs,
  and appropriate tests. No machine communication or streaming is authorized.
- Local Git only. Commits are allowed; pushing is not. The owner made the latest
  commit. Assistant Git writes previously failed on `.git/index.lock` permissions;
  this is not evidence of a stale lock that should be deleted.
- Windows is the only delivery target. Transferable tools matter for future
  projects; the owner does not intend to port this app.

## What is implemented

- One-file open, decoded input inspection, editable X/Y rectangle and plane
  offsets, source pen-height classification, optional height overrides/Z limits.
- Continuous drawing-endpoint correction or simple explicit pen-down Z correction.
- UTF-8/BOM-marked UTF-16 LE/BE, modal absolute-mm G0/G1 parsing, comments,
  omitted axes, and source-line errors for unsupported input.
- Preserve original XY/feed words, comments, and line endings. Changed Z words
  use four decimals; every calculation starts from immutable original input.
- Background calculation, cancellation, stale-result invalidation, bounded
  previews, and a virtual table of original/requested/written Z and line mapping.
- New-file G-code plus `.report.json` export, revalidation, staged writes, and
  protection against overwriting the source or existing output/report files.
- Versioned reference fixtures and compiled C++ core/file tests; no Node dependency.

This is a development build, not an installer. Drawing must remain inside the
calibration rectangle, with separate XY and pen-up/down transitions. Arcs,
relative/inch moves, grids, subdivision, outside-area policies, saved settings,
feed overrides, and clearance checks remain unimplemented. USAGE.md defines
the exact supported profile and resource limits.

## Verification completed

| Check | Result |
| --- | --- |
| Debug build + CTest | Passed: 2/2 CTest checks, including all 17 correction groups |
| Release build + CTest | Passed: 2/2 CTest checks, including all 17 correction groups |
| RelWithDebInfo + AddressSanitizer | Passed: 2/2 CTest checks and all 17 groups; no sanitizer errors reported |
| ASan without developer PATH | Passed with PATH restricted to Windows directories |
| Reference calculation | 76 existing Z words written, 842 added, 0 clamped; drawing Z -13.6116 to -11.7125 mm |
| JSON report | Parsed independently with ConvertFrom-Json; 918 change records and escaped/Unicode source names checked |
| Fixtures and Desktop originals | SHA-256 hashes unchanged; hashes recorded in tests/fixtures/README.md |
| Debug GUI | Owner screenshot confirmed the reference result and visible controls |
| Release GUI export | Owner explicitly confirmed both G-code and .report.json exported successfully |

The Release export confirmation arrived after the original developer notes were
written; it is now recorded there too. Do not ask the owner to repeat that same
check merely to recover context. ASan GUI interaction and IDE breakpoint stepping
remain unverified; prebuilt wxWidgets DLLs are not instrumented.

## Resolved issues and remaining observations

- **ASan DLL lookup fixed:** CTest initially timed out, then showed error
  `0xc0000135`. The owner's screenshot named missing
  `clang_rt.asan_dynamic-x86_64.dll` for `gc_lean_tests.exe`. CMake now copies the
  matching compiler runtime beside all instrumented executables. Subsequent
  normal and restricted-PATH runs passed. This was startup failure, not an ASan
  memory-error report. No reinstall is needed.
- **Temporary GUI pause, cause unconfirmed:** the owner saw "Not Responding"
  after a successful calculation and confirmed recovery. Do not claim a build
  caused it. The later error screenshot belonged to the test executable's missing
  DLL; no separate application crash was confirmed.
- **GUI automation limitations:** screenshot capture repeatedly failed with
  `FrameArrived timed out`; coordinate clicks were unavailable. Manual evidence
  was used. Avoid repeatedly disturbing the owner with the same failing helper.
- **Build environment:** duplicate PATH/Path entries caused an MSBuild failure.
  The documented `cmake -E env --unset=PATH --unset=Path` wrapper with an absolute
  inner CMake path worked. No system environment changes were needed. An earlier
  Ninja stall was not diagnosed; the working presets use MSBuild and NMake.
- Opening/exporting files still runs on the UI thread; large files or slow disks
  can pause those operations. Calculation itself runs on a cancellable worker.

## Paths and build entry points

- Repository: `C:\Users\Pereira\Desktop\GC-Lean-Correction`
- Run: `out/build/windows-wx/Release/gc_lean_desktop.exe`
- Visual Studio: `out/build/windows-wx/GCLeanCorrection.slnx`
- Startup project: `gc_lean_desktop`; Debug | x64 for debugging.
- wxWidgets: `C:\Users\Pereira\AppData\Local\wx\3.3.3`
- Stack: C++20, wxWidgets 3.3.3, VS Community 2026 18.10.3, MSVC 14.51.36231,
  SDK 10.0.26100.0, bundled CMake 4.3.1-msvc1.
- Configure `windows-wx`; build/test `windows-wx-debug` and `windows-wx-release`.
  ASan configure/build/test uses `windows-wx-asan` from an x64 developer terminal.
- Active `CMakeUserPresets.json` and `out/` are ignored. The versioned
  `CMakeUserPresets.json.example` records local setup. Preserve existing local settings.

## Proposed continuation order

1. Saved plane-calibration profiles for pens/workpieces: heights, limits,
   rectangle, offsets, and correction mode. Prepare the proposal first.
2. Editable calibration grid: point coordinates/offsets, boundary pinning,
   corner confirmation, neighbor averaging, undo, and resize preservation.
3. Uneven-surface interpolation and drawing subdivision.
4. Outside-area handling: inside-only, boundary-value, and slope extension.
5. Pen-up clearance with line-specific reporting of Z-limit conflicts.
6. Smooth surfaces, nearby/all-point influence, and exact/smoothed fitting.
7. Feed overrides, multiple files, and saved jobs.
8. Windows packaging and testing without development tools.

See PRODUCT-SPEC.md, DECISIONS.md, and ROADMAP.md for the broader requirements.
This is a proposed sequence, not approval to implement all stages.

## Follow-up: brush plot and future optimization, 10 October 2026

The owner added the cube-shade source, corrected G-code, and JSON report under
tests/fixtures, then completed a brush unipen plot. They report roughly 97% of
the picture plotted, with one line missing contact height. Tested X maximum
offset was -4 mm; -4.25 to -4.5 mm is a candidate next adjustment, not verified.
See tests/fixtures/README.md for the complete tested settings and independent
file checks. These new fixtures are not yet included in the C++ test suite.

The owner requested a future toggle to skip redundant pen-up/pen-down cycles
between strokes at the same XY. ROADMAP.md records the intended behavior and
proposed implementation checks. Only notes were requested; no optimization or
calibration change has been implemented. This does not replace the proposed
saved-profile next slice or approve feature implementation.

## Authorized layout follow-up, 10 October 2026

The owner subsequently prioritized and authorized these layout changes:
Messages only at bottom left, retain Changes/Input/Output, add a Diff tab
with Input/Output/Diff columns, and number every code pane. Implemented;
Debug build and all 3 CTest checks passed, including new bounded preview/diff
tests using cube-shade. The stc DLL is copied automatically.

The owner reports manual launch works; the assistant launch did not display
a window. This is not a confirmed application startup defect. The owner's
subsequent screenshot confirms the three columns, numbered gutters, diff
coloring, retained tabs, and bottom-left Messages. The owner then requested
1080x720 as the default outer size, falling back to 85% of the display work
area when either dimension does not fit. Implemented; startup sizing on small
displays remains visually unverified. Release/ASan have not been rerun for this
patch. See TODO.md.

The owner also requested combined scrolling to wrap up the layout slice.
A default-on Sync scrolling toggle now links the three Diff panes vertically
by file line and horizontally by scroll position. Re-enabling anchors to Input;
the standalone Input/Output tabs remain independent. Programmatic target
scrolling suppresses immediate and deferred feedback. Mapping tests cover
empty previews, gaps, paired rows, and preview ends. The Debug rebuild and all
3 CTest checks passed after this change; interactive verification of
mouse-wheel/scrollbar behavior remains pending.

## Grid work in progress — 10 October 2026
Owner authorized TODO 4 (grid editor) then TODO 5 (surface following), with no
computer use and all owner checks bundled at the end. Earlier manual checks
are postponed. Questions, if needed, must be bundled and work stopped for answers.
Grid model/editor and version-2 profiles are implemented. Geometry, helpers,
resize/archive recovery, and profile tests passed (5/5 Debug CTest checks).
Version-1 plane profiles remain readable. Surface following and explicit
source/output mapping are the next implementation step; do not treat this
intermediate editor checkpoint as the finished continuous-grid build.
