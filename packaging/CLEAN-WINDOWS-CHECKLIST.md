# Clean Windows and release acceptance

Record date, Windows version/build, display scale, package filename/hash and
pass/fail details. Use a Windows x64 machine or VM without Visual Studio,
wxWidgets or development-tool PATH entries. A restricted PATH on the development
machine is a useful diagnostic but is not a clean-machine pass.

- [ ] Extract the full ZIP to a user-writable folder. Run GCLean.exe as a normal
      user. Confirm the app opens without installing development tools or runtimes.
- [ ] Check About credits, FAQ, Settings and toolbar fit. Load and Calculate;
      ensure the summary does not overlap tabs/table without resizing. Repeat at
      the machine's normal display scale and a narrower window.
- [ ] Create a calibration source in a separate test folder. Verify inward circles,
      both sewing directions and four diagonal Xs. Reject inset below 5 and
      undersized dimensions. Cancel writes nothing. Calculate/Export and inspect
      the corrected preview and paired report. No physical plotting is needed here.
- [ ] Export twice; confirm counters and unchanged earlier files. Save/reopen a
      profile and a two-file job; check independent settings and missing/changed
      source handling. Use copies to test editing, backup creation and Cancel.
- [ ] Exercise cancellation during loading/calculation/export. Confirm stale
      results cannot be exported. Confirm ordinary shutdown and restart.
- [ ] In a disposable COPY of the package, move one required DLL out of that copy.
      Launch GCLean.exe; confirm the missing-component message identifies it.
      Restore the file before continuing. Do not damage the original package.
- [ ] Retain previous surface/grid/arc/feed/physical checklist results separately;
      a successful launch does not establish those behaviors.
- [ ] Run the ASan desktop interaction checklist on the development machine and
      the IDE breakpoint/step/resume check. Neither is established by CTest alone.

Outcome: PENDING — fill in observations; do not infer success from packaging.
