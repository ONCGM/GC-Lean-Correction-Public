# Drawing preview, input repair, and multiple files — 14 October 2026

Implemented and verified on 14 October 2026. Release, Debug and AddressSanitizer desktop builds succeeded; all 11 CTest groups passed in each configuration. No sanitizer errors were reported. GUI interaction and physical plotting remain owner checks.

## Drawing preview

The Drawing preview tab shows before/after XY paths on the same scale, with a
shared min/max Z graph underneath. Blue is input, green is output; gray is travel
or unclassified motion. This is a read-only sample, not an editor or simulator.
The horizontal Z axis is source progress, not elapsed machine time: rapid speeds,
acceleration and controller timing are unavailable. Generated output blocks share
their source block's interval. Native arcs use 64 display segments; large paths
retain at most 20,000 separate segments, never joining across omitted samples.
Bounds include the full parsed path. Invalid/unsupported input displays a reason
instead of a guessed path. Servo-only files do not invent Z.

## Repair input

Use File > Edit input G-code (Ctrl+E), or Edit input beside the file selector.
After following a diagnostic source link, the editor opens near that line.
The editor contains the entire source, including text beyond the read-only code
preview limit. Save back preserves the source encoding/BOM and existing line
endings, saves a uniquely named .before-edit.N.bak original, then stages and
replaces the input. It checks for external modifications before saving and again
before replacement. This is not a filesystem compare-and-swap against a writer
racing the final replacement; avoid editing the same file in another application.
Invalid G-code can be saved for incremental repair. Old calculated output is
invalidated. Cancel leaves the source untouched. Failed saves retain the draft
for reopening in Edit input; a successful save clears it. Discard retained draft abandons that draft without changing the source.

## Multiple files and saved jobs (TODO 11)

Open G-code accepts multiple selections and adds them to the file selector.
Each file keeps its own calibration, result, diagnostics, preview and retained
editor draft. Calculate and Export operate on the selected file. A failed file
does not invalidate another file's result. Remove selected file from job removes
only the in-memory entry. Physical calibration coordinates are never scaled to
fit a drawing. A newly opened group inherits the current calibration.

File > Save job as writes a new .gcjob file containing absolute source paths,
versioned calibration settings and exact source snapshots. Results are not saved;
reopen and recalculate. Reopening compares current source contents and encoding
against the snapshot. Changed files are labelled SOURCE CHANGED, and missing
files remain individually visible. The current disk version is loaded for review.
The job format is versioned, length-prefixed UTF-8/binary content, not JSON.
Limits: 16 files, 64 MiB combined source bytes, 84 MiB saved-job archive. Existing
job files are not overwritten; choose a new filename. Unsaved editor drafts must
be saved before saving a job. Jobs are not an automatic save on application exit.

## Owner GUI checks (not yet performed by the assistant)

1. Open two G-code files. Calculate each with different calibration offsets;
   switch back and forth and check that settings, messages and outputs follow.
2. Open Drawing preview: compare XY shapes and Z curves; check a native circle,
   a servo-only file and a large drawing. The preview cannot edit the drawing.
3. Trigger a duplicate-coordinate error, follow its line, open Edit input, repair
   and Save back. Verify the backup, changed input and cleared old output; then
   recalculate. Cancel a second edit and verify the input is unchanged.
4. Save a job, reopen it and compare calibrations. Change one source externally,
   reopen the job, and verify SOURCE CHANGED. Rename one source and verify the
   other file still calculates. Restore the filename afterward.
5. Cancel opening/calculation/export and switch files; check no stale result can
   be exported. Earlier physical plot and ASan GUI/IDE checks remain owner checks.

## Part A additions

See PART-A-CHECKPOINT.md for the 3x3 circle/sewing sample, 3 mm startup default, and automatic filename counters. Existing saved-job names now increment instead of requiring a manually selected new filename. Existing files are never overwritten.

## Reset controls and inline input editing

Visible Remove selected file, Clear job / start fresh, and Reset profile / calibration controls now clarify reset scope without deleting disk files. Input > Edit here edits the full source; Save back uses the same backups and source-change checks as the separate editor. Cancel leaves disk unchanged. Finish the inline edit before switching files/calculating/exporting. See PART-A-CHECKPOINT.md for exact behavior and manual checks.
