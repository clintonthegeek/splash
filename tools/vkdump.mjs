// The JavaScript half of the parity proof.
//
// Prints exactly what libvkbrand's vkbrand-dump prints, in the same order and
// format.  tools/check-parity.sh diffs the two; if this ever differs from the
// C++ output, one of the two engines has drifted from the algorithm in
// docs/PALETTE.md and the brand stops being the same brand on the web and in
// the apps.  Fix the engine, never the test.

import { schemeAt, hexToOklch, oklchToHex, contrastRatio, thetaAt, SCHEMES }
  from "../web/palette.js";
import { ditherBar } from "../web/dither.js";

const lines = [];

const fixed = (v, n) => v.toFixed(n);

for (const hex of ["#d35f8d", "#00ccff", "#000000", "#ffffff", "#808080", "#123456"]) {
  const c = hexToOklch(hex);
  lines.push(`roundtrip ${hex} ${oklchToHex(c.L, c.C, c.H)} ${fixed(c.L, 6)} ${fixed(c.H, 6)}`);
}

for (let i = 0; i < 48; i++) {
  const theta = i * 7.5;
  for (const dark of [false, true]) {
    const s = schemeAt(theta, dark);
    lines.push(`scheme ${fixed(theta, 4)} ${dark ? "dark" : "light"} ${s.a} ${s.b} ${s.ink} `
      + `${s.paper} ${s.plate} ${s.onAccent} ${fixed(contrastRatio(s.ink, s.paper), 6)} `
      + `${fixed(contrastRatio(s.onAccent, s.a), 6)}`);
  }
}

for (const s of SCHEMES) {
  lines.push(`named ${s.key} ${s.label} ${fixed(s.theta, 4)}`);
}

for (const ms of [0, 1, 15000, 59999, 60000, 119999, 120000,
                  -1, -60000, -120001, 86400000 * 3 + 4321]) {
  lines.push(`thetaat ${ms} ${fixed(thetaAt(ms), 6)}`);
}

// The dithered accent bars: the same pixels in C++ and in JavaScript, as raw
// RGB.  A 24x4 patch is small enough to read and large enough to catch a
// difference in the error diffusion.
for (const size of [2, 3, 4]) {
  const rgba = ditherBar(24, 4, schemeAt(0, false), size);
  let hex = "";
  for (let i = 0; i < 24 * 4; i++) {
    hex += rgba[i * 4].toString(16).padStart(2, "0")
        + rgba[i * 4 + 1].toString(16).padStart(2, "0")
        + rgba[i * 4 + 2].toString(16).padStart(2, "0");
  }
  lines.push(`dither ${size} 24 4 ${hex}`);
}

process.stdout.write(lines.join("\n") + "\n");