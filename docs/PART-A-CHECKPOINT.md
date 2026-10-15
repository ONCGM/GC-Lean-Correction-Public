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

# Part A checkpoint — 14 October 2026

Scope: verify/fix the current application, add the requested calibration coverage
sample and filename counters, then save for Part B in a separate session.
No packaging, push, controller connection or deferred feature expansion here.

## Implemented

- New-session maximum segment length is 3 mm. Allowed range and 0.01 mm Z-error
  default are unchanged. Explicit saved profile/job values still take precedence.
- Job > Create 3x3 calibration sample saves an uncorrected source and opens it as
  an independent file. It requires a regular 3x3 grid, at least 20 mm wide/high,
  and Z-axis pen mode. Existing calibration measurements are not moved/rescaled.
- Each of the nine fixed positions gets a radius-5 mm circle (128 G1 chords,
  radial chord error below 0.0016 mm). Two continuous serpentine strokes follow:
  first across rows, then along columns. Each center is crossed twice, in
  perpendicular directions, with 5 mm lead-in/out at the ends. The final move
  lifts the pen. Numbering is bottom row 1–3, middle 4–6, top 7–9 (increasing Y).
- The creation dialog shows XY extents, source Z values and feeds. Boundary
  circles extend 5 mm outside the grid. No machine-origin changes are generated.
  Preview the source, then Calculate and Export to apply current calibration,
  height overrides, Z limits, feed controls and the selected outside-area policy.
  The raw template is labelled as source; it is not automatically corrected.
- Defaults for unspecified sample feeds: drawing/travel 2000, lowering 400,
  lifting 900 mm/min; explicitly configured feeds take precedence.
- Corrected G-code/report, CSV, sample source and saved-job collisions increment
  a trailing .N before the extension (name.gcode -> name.1.gcode -> name.2.gcode).
  For G-code both output and report names must be free. The actual saved path is
  reported. Existing files remain intact. A concurrent creation after name
  selection is still refused at publication, not overwritten.

## Bounded tiles investigation

Evidence in Downloads: Alternating-tiles.gcode,
Alternating-tiles.corredted.2.gcode and .report.json,
tiles-calibration.gc-profile.json, tiles.gcjob. Originals were not modified.

The source has 1,631 drawing moves at F2000; the corrected output has 24,174
drawing moves, also at F2000. Median XY drawing segments fall from 12.08 to
0.76 mm. Travel changes F6000 -> F2000 (about 55 extra ideal seconds).
Longer Z excursions, including the lowering-feed change, add about 49 ideal
seconds. Acceleration/controller/streaming time is not included.

Recalculation at 1 mm reproduces 22,543 generated moves and 1,470,748 bytes.
At 3 mm: 8,928 generated moves and 634,784 bytes. Both have drawing Z range
-8.9914 to -6.5114 and pass output validation. Physical speed/wobble after the
3 mm change remains untested. No broad performance or mechanical investigation.
The smooth profile uses smoothing=0 (exact fitting).

The saved job contains the same input but different calibration values and no
feed overrides; use the supplied profile to reproduce the exported test.

## Verification completed

Release, Debug and AddressSanitizer desktop builds succeeded. All 12 CTest groups
passed in each configuration (Release 1.63 s, Debug 10.16 s, ASan 25.19 s).
No sanitizer errors were reported by automated tests. The updated inspection
contract checks numbered copies and unchanged originals instead of collision
rejection. git diff --check passed. No GUI/physical or IDE stepping claim is made.

Release executable: out/build/windows-wx/Release/gc_lean_desktop.exe.
ASan executable: out/build/windows-wx-asan/gc_lean_desktop.exe.
Visual Studio solution: out/build/windows-wx/GCLeanCorrection.slnx (Debug x64).
All changes are saved locally; existing unrelated/uncommitted work is preserved.
No commit or push was performed. Part B packaging has not started.

## Owner checklist — results still pending

Report pass/fail by number; screenshots help only for visible problems.
Use copies for input-edit/source-change checks. Synthetic fixtures are GUI-only.

1. **New sample:** load the tiles profile; optionally change its explicit 1 mm
   length to 3 mm. Job > Create 3x3 calibration sample. Confirm circles and both
   sewing passes in Drawing preview. For the 0..190 grid, extents are -5..195 mm.
   Calculate with an explicit outside-area policy and inspect the corrected Z
   graph before any physical plot. Physical coverage/wobble check is owner-only.
2. **Naming:** export twice to the same requested path; verify a numbered output
   and matching report appear, and originals remain unchanged. Repeat saved job.
3. **Persistence/files/editing:** save/load profile, choose startup default and
   restart. Open two files with different settings and switch between them.
   Repair a duplicate-coordinate error via its source link; save, verify backup
   and cleared old output. Cancel a second edit. Save/reopen a job; change one
   source copy and confirm SOURCE CHANGED; missing source must not break others.
4. **Grid/surfaces:** resize, Cancel/Undo, shared bounds and profile round trip.
   Check outside-area modes and clearance/clamp warnings using SURFACE-CHECKLIST.md.
   Compare exact/smoothed fits without changing stored point heights.
5. **Layout/cancellation:** drag Messages divider, follow diagnostic links,
   inspect error-only rows, shrink window, cancel open/calculate/export, switch
   files and close during work. No stale result should become exportable.
6. **Compatibility/feeds:** native arcs strict/Continue behavior, servo-only
   input with no invented Z, feed restoration and optional redundant-lift
   optimization. See NATIVE-ARCS.md, COMPATIBILITY.md and FEED-CONTROLS.md.
7. **ASan GUI/IDE:** run the ASan desktop through open/calculate/sample/export/
   close; check for sanitizer reports. In Visual Studio Debug x64, break/step
   through a calculation and resume. These are not established by CTest alone.

## Separate Part B session

First collect any outstanding owner results above and fix confirmed blockers.
Then add repeatable Windows packaging, runtime/license bundle, clean-machine
installation/launch checks, quick-start/release notes and package checksum.
Do not treat a restricted-PATH launch as proof of a clean Windows installation.
Keep local work and earlier uncommitted changes; no push. Deferred features
remain excluded. Do not repeat automated checks absent changes or new failures.
