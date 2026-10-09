# GC Lean Correction

Planning package · 8 October 2026; development starter · 9 October 2026

Project root: C:\Users\Pereira\Desktop\GC-Lean-Correction

GC Lean Correction is a C++ desktop app for correcting pen-plotter G-code over a tilted or uneven surface. Windows is the first delivery target, with a shared multi-platform codebase and build workflow preferred. A Windows-only first release is acceptable. Pick files, set drawing heights and limits, describe the surface with a plane or editable grid, calculate the correction, and export. The grid is the main workspace; a drawing preview is a useful addition.

The first user is the project owner, using a generic GRBL controller and different pens. The project should also be approachable to someone returning to writing code by hand. Favor understandable modules, visible settings, and a useful end-to-end build early.

## Read the plan

- [Product specification](docs/PRODUCT-SPEC.md): workflow, grid behavior, correction controls, and export reporting.
- [Technical plan](docs/TECHNICAL-PLAN.md): C++ desktop stack, multi-platform workflow, architecture, G-code handling, interpolation, and precision.
- [Build roadmap](docs/ROADMAP.md): small implementation stages with acceptance checks.
- [Decisions and defaults](docs/DECISIONS.md): confirmed choices, proposed defaults, and details settled through implementation experiments.

The three interview rounds are complete. The documents distinguish requirements from planning assumptions. No further interview is required to finish this plan. Development setup has started; correction features have not been implemented.

## Open the development starter

In Visual Studio, use **File > Open > Folder**, select this repository, and
choose the `windows-debug` CMake preset. The first target is `gc_lean_setup`,
a small console program. The optional `gc_lean_desktop` target contains a Qt
starter window and remains disabled until Qt is installed.

Read [the development walkthrough](docs/DEVELOPMENT.md) for file explanations,
build/debug steps, memory checking, and the recorded toolchain state.
The current setup still needs the Windows SDK headers/libraries to build;
Qt is also pending. The feature roadmap below is unchanged.

## Implementation direction

C++ is the confirmed implementation language for both the correction engine and desktop UI. The proposed stack is C++20, Qt 6 Widgets, and CMake, with layouts and behavior written directly in C++. Qt Widgets supplies the desktop controls and interactive 2D graphics needed for the grid ([Qt Widgets documentation](https://doc.qt.io/qt-6/qtwidgets-index.html)).

Keep the calculation engine independent of the UI and platform APIs. Build the same source with native toolchains on each target OS. Qt supports Windows, Linux, and macOS configurations; the selected Qt release determines the exact compiler/OS combinations ([supported platforms](https://doc.qt.io/qt-6/supported-platforms.html)). Validate Windows first and expand platform verification as build environments become available.

Line & Form is considered a low compatibility concern: the owner reports flexible, configurable export options that can be aligned with the supported G-code profile. Keep one representative exported fixture alongside the other sources.

## Release sequence

| Stage | Usable result |
| --- | --- |
| 1 | Open a real file, apply the original X/Y plane correction, export, and inspect affected lines. |
| 2 | Edit a correction grid, move permitted points, average neighbors, resize, and save settings. |
| 3 | Follow uneven surfaces along drawing moves, handle area crossings, and protect pen-up clearance. |
| 4 | Select local/global influence and exact/smoothed surface behavior. |
| 5 | Use feed overrides, multiple files, complete reports, and an installed app. |

These stages are increments toward the agreed first release. Advanced surface controls remain part of that release; early increments are useful personal builds. Optional drawing preview can follow the working grid and export flow.

## Existing reference

The current Desktop script and G-code establish a regression case:

- lean-compensation-xy.mjs: independent X/Y offset calculation and corrected encoding/comment handling.
- output.gcode: a BOM-marked UTF-16 LE source from GRBL-Plotter with separate pen-down Z commands.
- With the supplied settings, continuous endpoint correction modifies 76 pen-down commands and adds Z to 842 drawing moves.
- The corrected drawing Z values range from -13.6116 to -11.7125 mm for that specific file and profile.

Those observations were verified during the script repair. They are a baseline for that input, not a claim of compatibility with every exporter. The app needs a proper modal parser beyond the script's deliberately narrow absolute G0/G1 support.

