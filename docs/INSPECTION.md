# Responsiveness and inspection — TODO 12

Prioritized ahead of TODO 11 by the owner on 14 October 2026.

## Operations

Opening G-code, outside-area preflight, calculation, diagnostic/diff preparation,
and G-code/JSON or CSV export run on a background worker. GUI updates remain on
the UI thread. Each operation captures its source/settings. Completed snapshots
can later be retained independently by a multi-file job list. This release runs
one operation at a time.

Failed/cancelled opening keeps the previous input and result. Settings edits
invalidate calculation output and cancel a running calculation. Export owns the
selected snapshot, so later edits cannot change the files being exported.
Normal close requests cancellation and waits through the event loop.

Reads and staged writes check cancellation between 64 KiB blocks. Validation and
report generation accept cancellation. After the final cancellation check,
publication finishes even if Cancel is clicked. Existing files are never replaced.
If the JSON publication fails after G-code publication, the error names the saved
G-code, which is left intact. OS filesystem calls themselves are not interruptible.
Small profile/preferences operations remain synchronous.

## Inspection and CSV

Changes labels omitted moves, generated XY segments and generated Z-only moves.
The summary adds omitted moves and warning counts. Source-linked clearance warnings
and requested/written Z remain available. JSON adds generated XY/Z-only change-row
and warning counts; report-record counts need not equal all converted arc segments.

Use **File > Export affected lines as CSV...** after a successful calculation.
CSV includes every change, feed edit and diagnostic, including diagnostics without
a numerical change. `row_type` distinguishes them; source line 0 means a job message.
Columns include source/output lines, generated/omitted flags, move fractions,
requested/written Z, feed changes and full diagnostic text. UTF-8, comma separators,
CRLF records and doubled quotes are used. Potential spreadsheet formulas in text
are prefixed with an apostrophe; numeric negative coordinates remain numbers.
CSV validates the captured result before publication and never overwrites files.
Existing Input/Output/Diff supplies before/after code inspection; the optional
rendered drawing overlay remains deferred.

## Pause investigation

The old temporary Not Responding report has no reproducible sequence yet.
Inspection found synchronous file I/O, outside-area parsing and repeated full
report preparation on the UI thread. These now run in the worker and share one
diagnostic model. Previews remain bounded at 200,000 bytes / 10,000 rows and the
Changes list remains virtual. UI rendering is still synchronous but bounded.
Messages displays calculation/preflight and preparation times; the status bar
shows display time to help distinguish any remaining pause.

The new inspection_contract covers snapshots, errors, fixture geometry, area
choices, cancellation, large-file bounds, clearance/omission reports, CSV escaping,
export collisions and tamper rejection. Release build and all nine CTest groups
passed on 14 October 2026; CSV/JSON were also independently parsed. The 100,000-move
Release run measured 545 ms calculation/preflight and 22 ms inspection preparation.
These are one local run, not GUI responsiveness measurements. Debug/ASan were not
rerun. See HANDOFF.md for the checkpoint.

## Owner GUI check

1. Open a large file; resize/scroll and try Cancel. Failed/cancelled open must keep
   the previous file/result.
2. Calculate; edit settings or Cancel during work. Stale results must not become
   exportable. Select an outside-area policy when prompted.
3. Export G-code/JSON and CSV to new names. Existing destinations must remain
   unchanged. Cancellation before publication must leave no final files.
4. Inspect generated/omitted/clearance rows, source links and CSV line mappings.
   Input/Output/Diff behavior should remain unchanged.
5. Close during work. The frame should stop work and exit without blocking its
   close handler. If a pause recurs, record action, file and displayed timings.

GUI interaction and physical plotting are not verified by automated tests.
