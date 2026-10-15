# GC Lean Correction 0.2.0 — Windows x64 candidate

This package includes the correction application, a startup checker, wxWidgets
3.3.3 and the required Microsoft C++ runtime DLLs. Extract the whole folder and
run **GCLean.exe**. Nothing is installed system-wide.

Current features include plane/grid/smooth correction, calibration profiles,
independent files and saved jobs, before/after drawing and Z previews, input
editing with backups, native arc options, servo compatibility, feed controls,
and corrected exports with reports and filename counters.

Recent changes:

- Result summaries rewrap and lay out their parent after changes.
- Toolbar actions wrap without stretching Settings across the row.
- About and FAQ/Explainer are available from the toolbar and Help menu.
- About credits ONCGM and Codex at the bottom of its text.
- One calibration routine dialog contains options, preview and destination.
- Radius-5 mm circles extend inward; all strokes stay inside the selected bounds.
- Row/column sewing is joined by an X across each of the four cells.
- Routine geometry remains separate from stored measured calibration.
- The static launcher reports missing files and DLL loading failures before
  launching the main app. It makes no automatic downloads or system changes.

## Verification status

The packaging script rebuilds Release, requires every CTest group to pass,
audits x64 executable/DLL imports and probes the actual bundled runtimes.
The exact build inputs are recorded in build-info.json; the package records
whether the working tree differed from the recorded Git commit.

Clean Windows installation/extraction and GUI launch have **not** been established
by those checks. Interactive display-scaling, ASan GUI and IDE stepping checks,
and physical plotting checks remain pending where not reported by the owner.
Use CLEAN-WINDOWS-CHECKLIST.md to record actual results. This is a local candidate;
no release has been published and no application distribution license was added.
