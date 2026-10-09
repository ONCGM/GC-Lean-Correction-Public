# First development step: understand the build

This is a Visual Studio **CMake project**. Open its folder; a hand-maintained
`.sln` or `.vcxproj` is not required. CMake describes the targets independently
of an IDE so the same source can later build on other operating systems.

The first executable is deliberately a console program. Qt is not installed
on the current machine, so the small desktop window is an optional target.
Neither program reads G-code, changes files, or communicates with a plotter.

## Files to read in order

1. `src/setup/main.cpp`: the first program, starting at `main()`.
2. `CMakeLists.txt`: the build recipe. `add_executable` names a program and its
   source files; `target_link_libraries` attaches a dependency to a target.
3. `CMakePresets.json`: named Debug, Release, and memory-check configurations.
4. `src/desktop/main.cpp`: the optional window and Qt's event loop.

The two source files define separate executables, each with its own `main()`.
They are not compiled together into one program. The correction library and
its numerical tests will be added when we implement actual correction logic.

## What a build does

1. **Configure:** CMake locates the compiler and dependencies and writes a
   build plan for Ninja. It also checks that the compiler can build a program.
2. **Compile:** the compiler turns each `.cpp` source file into an object file.
3. **Link:** the linker combines object files and required libraries into an
   executable. A compiler installation alone is not enough for this step.
4. **Run:** Windows loads the executable and its runtime dependencies.

Generated files go in `out/build/<preset-name>` and are ignored by Git.
Edit the source/build recipes, not generated Ninja or CMake cache files.

## Local inventory, 9 October 2026

| Component | Observed state |
| --- | --- |
| Host | Windows 10 Pro 22H2, x64 |
| IDE | Visual Studio Community 2026, 18.10.3 |
| Compiler | MSVC tools 14.51.36231 (v145) |
| CMake | 4.3.1-msvc1, bundled with Visual Studio |
| Ninja | 1.13.2, bundled with Visual Studio |
| AddressSanitizer | x64 runtime present in the MSVC toolchain |
| Windows SDK | Required headers, libraries, `rc.exe`, and `mt.exe` not detected |
| Qt | Not installed/detected; desktop target disabled by default |

This records what is present, not a claim that all combinations have passed
validation. The installer configuration requests the current MSVC tools;
it does not pin an exact patch. Record version changes here when updating.
Qt 6.12.0 with the MSVC 2022 x64 kit remains the proposed Qt baseline. Its
compatibility with the installed v145 compiler must be checked when Qt is
added; the earlier proposed v143 compiler was not installed by the user.

Microsoft's current Visual Studio host support documentation has OS lifecycle
conditions. Successful local testing is distinct from vendor support. See
[Visual Studio requirements](https://learn.microsoft.com/en-us/visualstudio/releases/2026/vs-system-requirements).

### Verification at initialization

- CMake accepted and listed the shared configure/build/test presets.
- `.vsconfig` parsed as JSON; Git exclusion and whitespace checks passed.
- CMake identified MSVC 19.51.36260.0. Its compiler probe did not complete and
  was stopped; configuration/build success has not been established.
- A direct MSVC syntax check of `src/setup/main.cpp` failed with
  `fatal error C1083: Cannot open include file: 'float.h'`. This is a missing
  Universal CRT header supplied by the Windows SDK.
- Executable startup, CTest, ASan execution, Qt, and interactive debugging
  remain unverified until their prerequisites are available.

## Complete the missing Windows SDK

In Visual Studio Installer, choose **Modify** for Community, then
**Individual components** and select **Windows 11 SDK (10.0.26100.x)**.
The SDK name describes its API release; it can also build applications for
Windows 10. The `.vsconfig` file records this component alongside the C++
workload, compiler, CMake tools, and AddressSanitizer.

Finish installation and reopen Visual Studio or the developer terminal.
Until the SDK is complete, CMake's compiler check may fail with missing
`rc.exe`, `mt.exe`, UCRT headers, or Windows import libraries. These are
toolchain setup failures, not errors in `main.cpp`.

After installing the SDK, refresh the incomplete configuration from the
developer terminal with `cmake --preset windows-debug --fresh`, or use
Visual Studio's **Delete Cache and Reconfigure** command.

## Open and build in Visual Studio

1. Choose **File > Open > Folder** and select the repository directory.
2. Select the `windows-debug` configure preset.
3. Let CMake finish configuring, then choose **Build > Build All**.
4. Select `gc_lean_setup.exe` as the startup target.
5. Place a breakpoint on the first `std::cout` line in `src/setup/main.cpp`.
6. Press **F5**, then use **F10** to step over each output statement.

The breakpoint walkthrough is for the user to perform; it has not been
verified through the Visual Studio UI by the assistant.

## The same build from a terminal

Use Visual Studio's **x64 Native Tools Command Prompt**. An ordinary terminal
does not automatically know the MSVC include/library paths. Change directory
to the repository, then run these commands one at a time:

```bat
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
out\build\windows-debug\gc_lean_setup.exe
```

`setup_starts` only verifies that the executable starts, prints its status,
and exits successfully. It does not validate G-code or geometry.

## Memory checking

The default Debug configuration gives straightforward source-level stepping.
The separate `windows-asan` configuration uses AddressSanitizer:

```bat
cmake --preset windows-asan
cmake --build --preset windows-asan
ctest --preset windows-asan
```

It uses `RelWithDebInfo` to avoid MSVC Debug flags that conflict with ASan,
and disables incremental linking. ASan detects many invalid memory accesses
in instrumented code; a successful run is not a proof that all bugs are absent.
The SDK is needed for this build too. Other-platform sanitizer builds have
not been configured or verified yet.

Use automatic object lifetimes, standard containers, and explicit ownership.
In the window example, `window` is destroyed before `application` because local
objects are destroyed in reverse construction order. Neither needs `delete`.
The C++ core will remain independent of Qt and its widget ownership rules.

## Enable the window after installing Qt

Install the Qt 6.12.0 MSVC 2022 64-bit desktop kit, including Widgets.
Use a compatible MSVC toolchain, then create an untracked
`CMakeUserPresets.json` similar to this example, adjusting the Qt directory:

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "windows-qt-debug",
      "inherits": "windows-debug",
      "cacheVariables": {
        "GC_LEAN_BUILD_DESKTOP": "ON",
        "CMAKE_PREFIX_PATH": "C:/Qt/6.12.0/msvc2022_64"
      },
      "environment": {
        "PATH": "C:/Qt/6.12.0/msvc2022_64/bin;$penv{PATH}"
      }
    }
  ],
  "buildPresets": [
    { "name": "windows-qt-debug", "configurePreset": "windows-qt-debug" }
  ]
}
```

Choose that preset and the `gc_lean_desktop.exe` startup target. This is a
development setup, not a deployable package; packaging the Qt DLLs/plugins is
a later step. Qt integration must be built and run before being marked ready.

## Git and the next slice

Git tracks source, shared settings, and documentation. It does not back up
installed compilers, the Windows SDK, or Qt. `CMakeUserPresets.json`, `.vs/`,
and build outputs stay local. No Git remote or push is needed for this step.

The next development slice will be proposed for approval before work starts.
The staged feature plan remains in `ROADMAP.md`.

References: [Visual Studio CMake presets](https://learn.microsoft.com/en-us/cpp/build/cmake-presets-vs),
[MSVC AddressSanitizer](https://learn.microsoft.com/en-us/cpp/sanitizers/asan),
[Qt Windows configurations](https://doc.qt.io/qt-6.12/windows.html).
