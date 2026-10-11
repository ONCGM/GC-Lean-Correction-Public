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
