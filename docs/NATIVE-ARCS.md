# Native G2/G3 arcs — 14 October 2026

In **G-code compatibility**, enable **Keep G2/G3 circles; change Z only**.
This is mutually exclusive with the existing relative/arc-to-lines conversion.
Set **Maximum arc Z mismatch** (default 0.01 mm). Keep **Continue when arc Z cannot
match calibration** off for strict checking; turn it on to keep an unmatched
circle with endpoint-only Z correction and a source-line warning.

## Geometry and compensation

Supported: G17 XY arcs, absolute millimeter endpoints (G90/G21 or the existing
explicit import assumption), incremental I/J centers (including G91.1), signed R,
full I/J circles, modal arcs, omitted endpoints/axes, comments and helical source Z.
G2/G3, X/Y/I/J/R spelling and omissions remain exactly as in the source. Native arcs
are not split, linearized, rescaled or repaired. Z is replaced/inserted before
trailing comments. Existing opt-in feed controls may also adjust F; they use arc
length, including full circles, for the Z component-speed limit.

A single arc has a linearly interpolated Z helix; it cannot exactly follow every
plane/grid/smooth calibration around a circle. The checker compares that helix,
including actual serialized start/end Z and source-depth changes, with the requested
surface along the entire arc. Arc Z fitting applies even in Simple frequency mode.
It uses conservative surface-gradient bounds and adaptive error bounds, not just
endpoint tests or a fixed sample set. The certificate includes serialization and
coordinate/radius uncertainty. Refinement is bounded (32,768 intervals per arc).
A limit or an unbounded/discontinuous region is reported as uncertified, never as
an accurate match. Inside-only boundary crossings and grid slope extensions can
therefore require explicit continuation even if sampled points look close.

Strict mode blocks mismatches with the source line and reason. Continue retains
one original arc and corrects its endpoint Z, marking **ARC Z MISMATCH ACCEPTED**
in Messages, Changes and exported diagnostics. This explicitly accepts a possible
calibration error between endpoints; it does not silently change the circle.
Z limits remain enforced. Invalid coordinates, unsupported planes/modes, missing
centers, servo-state conflicts and combined lift/draw transitions remain errors.
I/J source rounding is accepted up to 0.005 mm radius disagreement, without any
coordinate rewrite; larger disagreement is rejected even with Continue enabled.
Actual machine interpretation still depends on its native arc/helical support.

Travel arcs retain native geometry too. If travel protection is enabled, clearance
must be certified for the full arc from the already-emitted starting Z. Lift higher
before a travel arc if necessary; Continue does not waive a clearance failure.
Servo-only arcs remain native and gain no invented Z or surface correction.

The underlying G17/G2/G3/helix and I/J/R conventions follow the
[LinuxCNC G-code reference](https://linuxcnc.org/docs/stable/html/gcode/g-code.html#gcode:G2-G3).
The implemented subset and stricter limits above are GC-Lean's contract, not a
claim that every controller accepts the same dialect.

## Persistence, validation and owner check

Schema-6 profiles save native mode, Continue and Z tolerance. Versions 1–5 remain
readable and retain their prior arc behavior; native mode is opt-in. JSON reports
capture these options. Export replays the captured original/settings to reject
tampered arc commands, geometry, Z or diagnostics. Arc bounds include interior
extrema, so an outside-area prompt can occur even when both endpoints are inside.

Automated coverage includes CW/CCW and signed R, full/modal circles, exact source
word preservation, helical Z, tilted/grid/smooth mismatch handling, outside-area
bulges, malformed-arc rejection, clearance, feed caps, servo arcs, profile migration,
export tampering and cancellation. The Windows wx Release build and all 10 CTest
groups passed on 14 October 2026, including native_arc_contract. Debug/ASan were
not rerun. Implementation and automated verification are complete; local changes
remain uncommitted. See HANDOFF.md for the checkpoint.

Owner checks: load a native-arc file and use a flat calibration first. Inspect
Output/Diff and export: each source arc should remain one G2/G3 arc. Then use a
sloped calibration with a full circle: strict mode should block a Z mismatch;
Continue should keep the circle with a visible warning. Save/reload a profile and
confirm all three native settings. GUI/physical plotting remain owner checks.
