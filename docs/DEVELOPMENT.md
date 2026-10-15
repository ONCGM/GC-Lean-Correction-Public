## Workflow additions — 14 October 2026

Drawing preparation lives in desktop/drawing.* (wx-independent), with painting in
drawing_view.*. InputEditor edits full source; io/input_edit.* preserves encodings,
checks external changes and stages backups/replacements. io/sessions.* stores bounded
versioned jobs with exact source snapshots; desktop/job.* runs their I/O off-thread.
MainFrame retains each selected file's settings/result/draft independently.
See WORKFLOW.md for behavior and GUI checks. workflow_contract covers new data paths.
Release, Debug and ASan desktop builds succeeded; all 11 CTest groups passed in
each configuration on 14 October 2026, with no sanitizer errors. Test durations:
Release 1.71 s, Debug 9.51 s, ASan 21.11 s (single local runs). GUI/IDE checks
remain manual. The latest UI-only close/save fix was rebuilt in all configurations.

Build environment note: in this session the normalized child environment must use
`Path=...` (capital P), after unsetting PATH and Path. Uppercase PATH alone lost
the developer compiler/SDK paths for NMake. No system environment was changed.

## Responsiveness / inspection — 14 October 2026

`desktop/job.*` provides wx-independent operations with captured input/settings,
per-result snapshots, error containment and timings. MainFrame owns worker lifetime
and displays completion/area dialogs on the UI thread. One prepared diagnostic model
feeds Messages and Changes. `core/inspection.*` supplies counts and CSV; `io/files.*`
adds cancellation and a publication commit point. See INSPECTION.md and the latest
HANDOFF.md. Older entries below describe historical behavior.

## Messages/navigation update - 12 October 2026

Messages now uses the existing wxStyledTextCtrl dependency for wrapped text,
source-line hotspots, keyboard navigation and severity styling. A shared pure
presentation model associates critical diagnostics with Changes and groups clamps
by source line. Error-only rows never expose failed/stale output. Report severity
is additive; warning/error decisions remain explicit in the calculation model.

The owner's clearance export is preserved as a regression fixture. Tests cover
unchanged output, source associations, generated-row clamp grouping, critical
ordering, failed calculations, and job-level errors. Debug, Release, and ASan
all pass 6/6 checks. GUI checks remain for the owner; see latest HANDOFF.md.

## Surface/travel slice - 12 October 2026

New core modules: surface (prepared interpolation and conservative path bounds),
planner (area transitions, adaptive smooth moves, pre-lifts, output replay).
New UI dialog: Surface / travel options. New CTest group: surface_contract.

Debug, Release, and AddressSanitizer each pass all six groups. Final results
are recorded in the latest HANDOFF.md section. GUI testing is left to the owner;
see SURFACE-CHECKLIST.md. Surface implementation and primary references are in
SURFACE-IMPLEMENTATION.md. No numerical library was added.

# Development walkthrough: plane compensation

This is a C++20 project described by CMake. The desktop app now opens G-code,
calculates plane correction on a background thread, and exports new files.
The console setup check and correction tests are separate executables.
No executable connects to a plotter. See [USAGE.md](USAGE.md) for the supported
file profile and the reference workflow.

## Grid editor and surface-following slice — 10 October 2026

Final verification: Debug, Release, and AddressSanitizer each built successfully
and passed all 5/5 CTest checks. Exported demo JSON was also parsed independently
with PowerShell. No sanitizer errors were reported. Owner GUI checks are pending.

- `src/core/grid.*`: bounded 2..16-row/column grids, topology validation,
  deterministic triangulation, derived helper cells, resize archives and averaging.
- `src/desktop/grid_dialog.*`: XY diagram and point inspector, corner confirmation,
  bounds, pinning, resize, reset, and 32-step dialog-local undo. No computer-use
  tools or screenshots were used; owner interaction checks remain pending.
- `src/core/subdivision.*`: continuous-grid triangle/clamp crossings, optional
  maximum XY segment length, original-depth interpolation, explicit source mapping,
  resource limits and independent generated-path replay validation.
- `profiles.cpp`: schema-2 flat JSON profiles (1 MiB), both surface definitions,
  archived points and segmentation controls; reads schema-1 plane profiles.
- `preview.*` / `code_view.cpp`: distinct display line numbers and source anchors
  keep Diff and scroll synchronization usable when output has additional lines.
- `tests/grid_tests.cpp`: geometry, corner gates, shifted/helper points, resize
  recovery, persistence, bump following, clamps, ramps, cancellation, output limits,
  tamper rejection, cube optimization compatibility, mapped previews and export.

The grid test also writes a small synthetic source/profile/output/report in the
build's `test-artifacts` directory for the owner's bundled GUI check. See
GRID-CHECKLIST.md. Existing plane fixture G-code remains unchanged. Continuous
linear-grid mode always splits at triangle boundaries; extra subdivisions limit
XY length, and Z-error checks account for serialization. No smooth fitting,
outside-area policy, clearance protection, or machine communication was added.

## Files to read in order

1. `src/setup/main.cpp`: a program with an ordinary `main()`.
2. `src/core/correction.h`: the Source, Settings, Result, and Change value types.
3. `src/core/correction.cpp`: the plane formula and transformation pipeline.
4. `src/core/text.cpp` and `parser.cpp`: text decoding and modal G-code replay.
5. `tests/core_tests.cpp`: small examples of the supported behavior, followed
   by the full reference fixture and file-export checks.
6. `src/desktop/main.cpp` and `main_frame.cpp`: startup, controls, event handlers,
   and the calculation worker.
7. `src/io/files.cpp` and `src/core/report.cpp`: new-file export and JSON reporting.
8. `CMakeLists.txt`: the recipe connecting libraries and executables.
9. `CMakePresets.json`: shared configurations for the setup/core/tests.
10. `CMakeUserPresets.json.example`: a reproducible example of the local
   wxWidgets settings; the active copy is `CMakeUserPresets.json`.

`gc_lean_core` is a library shared by the desktop and tests through
`gc_lean_files`, the file-handling library. Only the desktop links wxWidgets.
`gc_lean_setup` remains independent.

### Reading std::cout

`std` names the C++ standard-library namespace. `::` selects a name inside
it. `std::cout` is the standard output stream; `<<` sends a value to that
stream and returns the stream, allowing another `<<` to follow. It is an
overloaded operator, not function-call parentheses. Console output is usually
visible even outside a debugger; it is closer to C# `Console.WriteLine` than
`System.Diagnostics.Debug.WriteLine`.

### Where did main() go in the window program?

`LeanCorrectionApp` derives from `wxApp`. Its `OnInit()` override is called
during startup. `wxIMPLEMENT_APP(LeanCorrectionApp)` supplies the platform
entry point and starts the event loop, which handles mouse, keyboard, paint,
and close events. Returning `true` from `OnInit()` means startup succeeded.

`MainFrame` derives from `wxFrame`, the top-level window. Sizers arrange a
toolbar, scrollable settings, and result tabs. `FromDIP` expresses sizes in
units that account for display scaling. `Bind` connects events to functions:
for example, clicking Calculate calls `MainFrame::calculate()`.

## Build, link, and run

1. **Configure:** CMake finds the compiler and dependencies and generates
   instructions for a build tool.
2. **Compile:** MSVC turns each C++ source file into an object file.
3. **Link:** the linker combines object files and libraries into an executable.
4. **Run:** Windows loads that executable and its required DLLs.

The wxWidgets `.lib` files tell the linker how to use its DLLs. The matching
`.dll` files must also be available at runtime. Our build copies the three
required wxWidgets DLLs beside the desktop executable. Debug gets the Debug
DLLs; Release and the ASan configuration get the Release DLLs.

Generated files live under ignored `out/build/`. Edit source files and
CMake recipes, not generated solutions, projects, or cache files.

## Open the window project in Visual Studio

On this machine, configuration and builds have already been completed:

1. Choose **File > Open > Project/Solution**.
2. Open `out/build/windows-wx/GCLeanCorrection.slnx` (Visual Studio's newer
   solution format, generated by the installed CMake version).
3. Choose **Debug | x64**.
4. Use `gc_lean_desktop` as the startup project. CMake sets this default;
   if needed, right-click that project and choose **Set as Startup Project**.
5. Set a breakpoint on the `new MainFrame` line in `OnInit()`, or inside
   `lean::calculate()` to follow an actual correction.
6. Press **F5**, then **F10** to step through initialization.

IDE breakpoint stepping is a walkthrough for the owner; it has not yet been
verified through the IDE. The executable itself has been built and launched.

You can also open the repository as a CMake folder. The shared `windows-debug`
preset builds the setup/core/tests using Ninja. The generated solution above is
the route used for this GUI slice, avoiding an earlier Ninja stall in the
assistant's execution environment.

## Reproduce the local wxWidgets setup

The installed package is rooted at
`C:/Users/Pereira/AppData/Local/wx/3.3.3`. It contains headers, Debug/Release
import libraries and DLLs, and the configuration-specific `wx/setup.h` files.

In an **x64 Native Tools Command Prompt for VS 2026**, change to the repository.
For a fresh checkout only, create the local settings:

```bat
copy CMakeUserPresets.json.example CMakeUserPresets.json
```

Do not overwrite an existing local file without checking its settings.
The example uses `LOCALAPPDATA/wx/3.3.3`; adjust `GC_LEAN_WX_DIR` in the
local copy if the installation is elsewhere. The `vc14x_x64_dll` directory
and DLL filenames match this specific package. Update them when changing kits.
The example is versioned; the active local copy is ignored.

Configure once, then build and test each configuration:

```bat
cmake --preset windows-wx
cmake --build --preset windows-wx-debug
ctest --preset windows-wx-debug
cmake --build --preset windows-wx-release
ctest --preset windows-wx-release
```

`windows-wx` uses the Visual Studio 2026 generator, which supports multiple
configurations in one build directory. The build/test presets select Debug
or Release. Their executables are in `out/build/windows-wx/Debug/` and
`out/build/windows-wx/Release/`.

The shared project needs CMake 3.27 or newer for the
[`wxWidgets::wxWidgets` target](https://cmake.org/cmake/help/latest/module/FindwxWidgets.html).
This local example also needs a CMake version supporting the Visual Studio
2026 generator; the installed CMake 4.3.1-msvc1 was verified.

### Environment issue observed in the assistant session

MSBuild initially rejected duplicate `PATH` and `Path` environment entries.
Normalizing the child process environment resolved it; no system setting was
changed. In a developer CMD session opened with `cmd /d /v:on`, the successful
workaround was:

```bat
cmake -E env --unset=PATH --unset=Path "PATH=!PATH!" "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --preset windows-wx --fresh
```

For the build, replace `--preset windows-wx --fresh` with
`--build --preset windows-wx-debug` or `--build --preset windows-wx-release`.
The full executable path was required in this session after normalization.
Use this workaround only if the same duplicate-variable error occurs.

An earlier Ninja compiler probe stalled in this execution environment. Its
cause remains unconfirmed; it is not evidence that Ninja fails in the owner's
normal terminal. The shared Ninja presets remain available.

## Memory ownership and checking

wxWidgets controls created with `new` are owned by their parent windows:

- Closing the frame normally destroys it and its child controls.
- The frame owns its panels, and panels/static boxes own their controls.
- `panel->SetSizer(layout)` transfers ownership of the sizer to the panel.

Do not manually delete these objects or wrap them in a second independent
owner such as `std::unique_ptr`. The core uses value types, standard containers,
and automatic lifetimes. It does not depend on wxWidgets ownership rules.

The parser's `string_view` values refer to the immutable Source text, which
outlives parsing and transformation. GUI controls are never accessed from the
calculation thread. A `std::jthread` owns the worker; closing the frame requests
cancellation and joins it before the frame can be destroyed. A queued wx event
transfers completion to the main thread. Shared pointers keep that completion,
the original input, and the virtual result table alive for exactly as long as
their consumers need them. A revision number rejects stale results after edits.

Input and parser limits bound accepted work. The result table uses virtual
rows, and text previews are capped independently of export. Opening and
exporting files currently run on the UI thread, so large/slow-disk operations
can still pause the UI. The calculation itself is cancellable.

Export uses a scoped staging-directory owner. It removes only its known
temporary files and the empty staging directory; it never recursively deletes
user paths. Completed destinations are never overwritten.

The separate ASan build uses NMake in the developer terminal:

```bat
cmake --preset windows-wx-asan
cmake --build --preset windows-wx-asan
ctest --preset windows-wx-asan
```

It uses `RelWithDebInfo`, `/fsanitize=address`, and non-incremental linking
to avoid conflicting Debug flags. Its executable is
`out/build/windows-wx-asan/gc_lean_desktop.exe`. CMake copies the compiler's
ASan runtime DLL beside all instrumented executables, so launching them does
not depend on the compiler directory being in PATH. Keep that DLL beside them.

ASan instruments our code. It does not instrument the prebuilt wxWidgets DLLs.
CTest executes the setup check and the actual correction/file-handling suite.
GUI interaction under ASan has not yet been verified; passing these tests is
evidence for the exercised code paths, not a proof of memory safety.

## Verified local state, 10 October 2026

| Component | Observed version |
| --- | --- |
| Host | Windows 10 Pro 22H2, x64 |
| IDE | Visual Studio Community 2026, 18.10.3 |
| Compiler | MSVC tools 14.51.36231, compiler 19.51.36260.0, v145 |
| Windows SDK | 10.0.26100.0 |
| CMake | 4.3.1-msvc1, bundled with Visual Studio |
| wxWidgets | 3.3.3, MSVC vc14x x64 DLL development package |

| Configuration | Build tool | Result |
| --- | --- | --- |
| Debug | MSBuild | Desktop/setup/tests built; 2/2 CTest checks passed, including 17 correction groups; owner screenshot shows the expected reference result |
| Release | MSBuild | Desktop/setup/tests built; 2/2 CTest checks passed, including 17 correction groups; owner confirmed successful GUI export of both G-code and JSON report |
| RelWithDebInfo + ASan | NMake | Desktop/setup/tests built; 2/2 CTest checks passed, including 17 correction groups, with no sanitizer errors reported |

No compiler warnings were reported by these builds. The assistant's desktop
capture tool timed out, so visual checks use the owner's evidence. The owner
observed a temporary "Not Responding" state after calculation and confirmed
that it recovered; its cause is unconfirmed. The owner subsequently confirmed
successful export of both files from the Release GUI. Other operating systems,
ASan GUI interaction, and IDE breakpoint stepping remain unverified.

An initial ASan CTest run stalled, and the next attempt showed Windows error
0xc0000135. The owner's dialog identified the missing
`clang_rt.asan_dynamic-x86_64.dll`; this was test-executable startup failure,
not an ASan memory-error report. Copying the runtime beside the executables
fixed CTest startup; the full run then passed in 0.57 seconds. A separate run
with PATH restricted to Windows directories also passed (0.46 seconds),
confirming that the compiler directory is no longer needed at test startup. See Microsoft's
[ASan runtime documentation](https://learn.microsoft.com/en-us/cpp/sanitizers/asan-runtime?view=msvc-170).
The generated JSON reports also parse independently with PowerShell
`ConvertFrom-Json`, including Unicode and escaped source-name characters.

The correction suite covers UTF decoding, plane math, simple/continuous modes,
modal coordinates/comments, source-height preservation, overrides, clamping
at output precision, unsupported/unknown-state rejection, bounds, repeatability,
cancellation, locale-independent output, reference XY/Z, Unicode file paths,
existing-file collisions, and rejection of tampered output. Fixture hashes and
the original script settings are in `tests/fixtures/README.md`. The test emits
`fixture.report.json` and `fixture.corrected.gcode` under each build's ignored
`test-artifacts/` directory for independent inspection.

Before this slice, the console-only starter at commit `cf0acfc` also passed
Debug, Release, and ASan builds/tests using NMake under
`out/build/verify-nmake-*`. The original missing-SDK issue is resolved.
The `.vsconfig` file records the C++ workload, compiler, SDK, CMake tools,
and AddressSanitizer for reproducing the tool installation.

## Layout follow-up, 10 October 2026

Changes/Input/Output tabs remain, with a new Diff tab containing three code
columns and Messages at bottom left. Numbered read-only code panes use
wxStyledTextCtrl, requiring the stc component/DLL in addition to core/base.
CMake derives the stc DLL path from the configured core DLL, preserving local
presets. `gc_lean_preview` builds bounded previews without a wxWidgets dependency.

Debug build and all 3 CTest checks passed. The new `preview_contract` verifies
line mapping, newlines, Unicode, bounds, and all 197 cube-shade diff pairs
against saved output. Release/ASan have not been rerun for this UI patch;
earlier milestone results above are historical. The owner reports manual launch
works; the assistant launch did not display a window. Visual verification of
the new Debug layout was subsequently confirmed by the owner's screenshot:
all three code columns, line numbers, diff coloring, retained tabs, and
bottom-left Messages are visible. The requested 1080x720 outer-window default
and 85%-of-work-area fallback are implemented; smaller-display behavior still
needs visual verification.

## Git and the next slice

### Profiles and optimization follow-up

The owner accepted the layout/fixture slice and authorized profiles/settings,
followed by the optional pen-lift optimization. `io/profiles.cpp` reads bounded
flat versioned JSON, validates complete profiles before application, and uses
shortest round-trip numeric formatting. `files::save_document` stages complete
writes and replaces only when explicitly requested. G-code export retains its
separate never-overwrite behavior. `settings_dialog.cpp` edits app preferences;
calibration remains an explicitly saved profile rather than an automatic snapshot.

`core/optimization.cpp` scans already validated source motion, rejects any
XY excursion or non-motion operation in a join, and removes only redundant
axis words. It preserves text-line slots, G/F/N words, and comments, retaining
lowering when the corrected depth differs. `validate_output` checks every
omission against its eligible cycle and held Z before export. Reports include
cycle ranges and an omitted flag/count, separate from written Z counts.

GRBL's [motion-mode validation](https://github.com/gnea/grbl/blob/master/grbl/gcode.c#L605-L620)
accepts G0/G1 without axis words and disables their motion execution; this
supports retaining modal/feed words on omitted-motion lines.

Debug and Release builds passed all 4 CTest checks (20 core groups plus preview
and profile contracts). The cube test skips 5 lift cycles / 15 motion commands
without changing drawing extrema or XY. Generated optimized JSON was also
parsed independently in PowerShell. ASan is pending for this follow-up; new
GUI interactions and physical optimized plotting remain owner checks.

Git tracks code, example settings, and documentation. It does not track the
installed toolchain, wxWidgets, active local presets, or build outputs.
The repository remains local; there is no push step.

This is a development build, not an installer. Release packaging must include
appropriate wxWidgets/compiler runtimes and license notices, then be checked
on a machine without development tools.

The approved plane milestone is implemented. See ROADMAP.md for future stages;
the grid and other new features still follow the owner's prepare/review/approve
workflow. Windows is the only delivery target; portability of the tools and
separation of the core help future projects without promising an app port.
