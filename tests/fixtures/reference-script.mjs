/**
 * Adds independent X and Y Z-offsets to pen-down moves.
 * Accepts decoded text or a Buffer (UTF-8 / BOM-marked UTF-16 LE or BE).
 * Prefer readFileSync(path) without an encoding for automatic detection.
 * Uses absolute X/Y coordinates and the same units as the input G-code.
 * Remembers the original commanded Z across separate XY moves, inserting
 * a compensated Z on each pen-down XY move. Offsets never accumulate.
 * Intended for absolute G0/G1 plotter paths; unsupported G commands fail.
 * G54 may select the work coordinate system before the first move.
 * Existing lerpMin/lerpMax/xRange options control X.
 * Optional yLerpMin/yLerpMax/yRange options control Y (defaults: zero).
 * Use explicit calibrated ranges when available. Otherwise a varying
 * offset uses the corresponding coordinate bounds found in the input.
 * X and Y contributions are added, then bounded below by zFloor.
 * Pen-up Z values matching zUp are preserved.
 */
export function applyLeanCompensation(gcode, {
  zUp, lerpMin, lerpMax, zFloor, xRange,
  yLerpMin = 0, yLerpMax = 0, yRange
}) {
  if (Buffer.isBuffer(gcode)) {
    if (gcode[0] === 0xff && gcode[1] === 0xfe) {
      gcode = gcode.subarray(2).toString("utf16le");
    } else if (gcode[0] === 0xfe && gcode[1] === 0xff) {
      gcode = Buffer.from(gcode.subarray(2)).swap16().toString("utf16le");
    } else {
      gcode = gcode.toString("utf8");
    }
  }
  if (typeof gcode !== "string") {
    throw new TypeError("G-code must be a string or Buffer.");
  }
  if (gcode.includes("\0") || gcode.includes("\ufffd")) {
    throw new Error("G-code has an invalid text encoding. Pass readFileSync(path)"
      + " without 'utf8' so UTF-16 can be detected, or pass correctly decoded text.");
  }
  gcode = gcode.replace(/^\ufeff/, "");
  const lines = gcode.split("\n");

  // Mask comments so coordinate matches retain their original positions.
  const codes = lines.map(line =>
    line.replace(/\([^)]*\)|;[^\r\n]*/g, comment => " ".repeat(comment.length))
  );

  const coordinate = axis =>
    new RegExp(axis + "\\s*([+-]?(?:\\d+(?:\\.\\d*)?|\\.\\d+))", "i");

  function makeOffset(axis, from, to, range) {
    if (!Number.isFinite(from) || !Number.isFinite(to)) {
      throw new Error(axis + " offsets must be finite numbers.");
    }
    if (from === to) return () => from;

    let min = range?.min;
    let max = range?.max;
    const pattern = coordinate(axis);

    if (min === undefined || max === undefined) {
      min = Infinity;
      max = -Infinity;
      for (const code of codes) {
        const match = code.match(pattern);
        if (!match) continue;
        const value = Number(match[1]);
        min = Math.min(min, value);
        max = Math.max(max, value);
      }
    }

    if (!Number.isFinite(min) || !Number.isFinite(max) || max < min) {
      throw new Error("Cannot compute a valid " + axis + " compensation range.");
    }

    const span = max - min || 1;
    return position => {
      const t = Math.min(1, Math.max(0, (position - min) / span));
      return from + (to - from) * t;
    };
  }

  if (!Number.isFinite(zUp) || !Number.isFinite(zFloor)) {
    throw new Error("zUp and zFloor must be finite numbers.");
  }

  const offsetX = makeOffset("X", lerpMin, lerpMax, xRange);
  const offsetY = makeOffset("Y", yLerpMin, yLerpMax, yRange);
  const xPattern = coordinate("X");
  const yPattern = coordinate("Y");
  const zPattern = coordinate("Z");

  let x = 0;
  let y = 0;
  let sourceZ;
  let motion;
  let hasMoved = false;
  let clamped = 0;

  const out = lines.map((line, index) => {
    const code = codes[index];
    // Coordinates on non-motion commands must not be treated as moves.
    for (const match of code.matchAll(/G\s*(\d+(?:\.\d+)?)/gi)) {
      const command = Number(match[1]);
      if (command === 0 || command === 1) {
        motion = command;
      } else if (command !== 90 && !(command === 54 && !hasMoved)) {
        throw new Error("Unsupported G command G" + match[1]
          + " on line " + (index + 1)
          + ". Expected absolute G0/G1 plotter paths with initial G54 setup.");
      }
    }
    const xMatch = code.match(xPattern);
    const yMatch = code.match(yPattern);
    const zMatch = code.match(zPattern);
    if (!xMatch && !yMatch && !zMatch) return line;
    if (motion === undefined) {
      throw new Error("Coordinates before G0/G1 on line " + (index + 1) + ".");
    }
    hasMoved = true;
    if (xMatch) x = Number(xMatch[1]);
    if (yMatch) y = Number(yMatch[1]);
    if (zMatch) sourceZ = Number(zMatch[1]);
    if (sourceZ === undefined || Math.abs(sourceZ - zUp) < 0.001) return line;

    const rawZ = sourceZ + offsetX(x) + offsetY(y);
    const finalZ = Math.max(rawZ, zFloor);
    if (finalZ !== rawZ) clamped++;

    const zWord = "Z" + finalZ.toFixed(4);
    if (zMatch) {
      return line.slice(0, zMatch.index)
        + zWord
        + line.slice(zMatch.index + zMatch[0].length);
    }

    // Insert after the last executable word, before any trailing comments.
    // Keep every original character, including CRLF line endings.
    const end = code.trimEnd().length;
    return line.slice(0, end) + " " + zWord + line.slice(end);
  });

  console.log("Applied X/Y lean compensation.");
  if (clamped > 0) {
    console.warn(
      "WARNING: lean compensation clamped " + clamped
      + " command(s) at zFloor=" + zFloor + "."
    );
  }
  return out.join("\n");
}

