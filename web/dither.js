// Floyd-Steinberg dithering for the VibeKoder accent bars.
//
// The two accent rules on the splash screen - the hairline along the top edge
// and the short rule under the lockup - are not smooth gradients.  They are
// dithered: a small palette of the scheme's own colours, mixed by error
// diffusion, so the bar reads as pixels rather than as a wash of colour.
//
// This is the reference implementation.  libvkbrand/src/dither.cpp is a port of
// it, and tools/check-parity.sh diffs the two, so the bar in the application
// and the bar on the website are the same pixels.
//
// Deterministic by construction: no random numbers, no time dependence, and a
// fixed scan order.  The same inputs always produce the same image.
//
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @typedef {[number, number, number]} Rgb  8-bit sRGB, no alpha.
 */

/**
 * Floyd-Steinberg error diffusion of a left-to-right colour ramp.
 *
 * The target at each column is the linear sRGB interpolation between `from`
 * and `to`.  The error is carried in the same gamma-encoded space, because
 * that is the space the bar is being seen in and because it is what the
 * classic algorithm does; diffusing in linear light would make the bar
 * brighter than the smooth gradient it replaces.
 *
 * @param {number} width   in pixels
 * @param {number} height  in pixels
 * @param {Rgb[]} palette  the colours the dither may choose between
 * @param {Rgb} from       the colour at the left edge of the ramp
 * @param {Rgb} to         the colour at the right edge of the ramp
 * @returns {Uint8ClampedArray} RGBA, width * height * 4
 */
export function ditherRamp(width, height, palette, from, to) {
  // Whole pixels only.  A fractional width would make the buffer a length
  // that is not a multiple of four, and a half pixel is not a thing a dither
  // can be made of.
  width = Math.max(0, Math.round(width));
  height = Math.max(0, Math.round(height));
  const out = new Uint8ClampedArray(width * height * 4);
  if (width <= 0 || height <= 0 || palette.length === 0) {
    return out;
  }

  // Per-column target, so the ramp is computed once rather than per row.
  const target = new Float64Array(width * 3);
  for (let x = 0; x < width; x++) {
    const t = width > 1 ? x / (width - 1) : 0;
    target[x * 3 + 0] = from[0] + (to[0] - from[0]) * t;
    target[x * 3 + 1] = from[1] + (to[1] - from[1]) * t;
    target[x * 3 + 2] = from[2] + (to[2] - from[2]) * t;
  }

  // Two rows of accumulated error.  The current row receives the 7/16 pushed
  // sideways; the next row receives the rest.
  let errCur = new Float64Array(width * 3);
  let errNext = new Float64Array(width * 3);

  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const i = x * 3;
      const t0 = target[i] + errCur[i];
      const t1 = target[i + 1] + errCur[i + 1];
      const t2 = target[i + 2] + errCur[i + 2];
      // The accumulated error for this column has been consumed.
      errCur[i] = 0;
      errCur[i + 1] = 0;
      errCur[i + 2] = 0;

      // Nearest palette entry, squared distance in gamma-encoded sRGB.
      let best = 0;
      let bestDist = Infinity;
      for (let p = 0; p < palette.length; p++) {
        const c = palette[p];
        const dr = t0 - c[0];
        const dg = t1 - c[1];
        const db = t2 - c[2];
        const d = dr * dr + dg * dg + db * db;
        if (d < bestDist) {
          bestDist = d;
          best = p;
        }
      }
      const chosen = palette[best];
      const o = (y * width + x) * 4;
      out[o] = chosen[0];
      out[o + 1] = chosen[1];
      out[o + 2] = chosen[2];
      out[o + 3] = 255;

      // The residual, diffused.  7/16 to the right, 3/16 down-left,
      // 5/16 straight down, 1/16 down-right.
      const er = t0 - chosen[0];
      const eg = t1 - chosen[1];
      const eb = t2 - chosen[2];
      if (x + 1 < width) {
        errCur[i + 3] += er * (7 / 16);
        errCur[i + 4] += eg * (7 / 16);
        errCur[i + 5] += eb * (7 / 16);
        errNext[i + 3] += er * (1 / 16);
        errNext[i + 4] += eg * (1 / 16);
        errNext[i + 5] += eb * (1 / 16);
      }
      if (x > 0) {
        errNext[i - 3] += er * (3 / 16);
        errNext[i - 2] += eg * (3 / 16);
        errNext[i - 1] += eb * (3 / 16);
      }
      errNext[i] += er * (5 / 16);
      errNext[i + 1] += eg * (5 / 16);
      errNext[i + 2] += eb * (5 / 16);
    }
    const swap = errCur;
    errCur = errNext;
    errNext = swap;
    errNext.fill(0);
  }

  return out;
}

// --- the brand palettes -----------------------------------------------------

/** "#rrggbb" to [r, g, b]. */
export function hexToRgb(hex) {
  const s = hex.replace("#", "");
  return [
    parseInt(s.slice(0, 2), 16),
    parseInt(s.slice(2, 4), 16),
    parseInt(s.slice(4, 6), 16),
  ];
}

/** [r, g, b] to "#rrggbb". */
export function rgbToHex(rgb) {
  const part = (v) => Math.max(0, Math.min(255, Math.round(v))).toString(16).padStart(2, "0");
  return `#${part(rgb[0])}${part(rgb[1])}${part(rgb[2])}`;
}

/** Linear sRGB interpolation, in gamma-encoded space - the same ramp a
 *  QLinearGradient produces between two stops. */
export function mixRgb(a, b, t) {
  return [
    a[0] + (b[0] - a[0]) * t,
    a[1] + (b[1] - a[1]) * t,
    a[2] + (b[2] - a[2]) * t,
  ];
}

/**
 * The palette a bar is dithered from, for a given number of colours.
 *
 * The palette is `size` evenly spaced levels of the a → b ramp, in
 * gamma-encoded space — the same ramp the smooth gradient had, quantised.
 * With three colours the middle entry is exactly the colour the smooth
 * gradient had at its midpoint.
 *
 * An earlier version of this used the scheme's four colours — a, b, ink and
 * paper — for size 4.  Measured over the whole family, the neutrals were
 * never once the nearest entry: the error diffusion never pushes the target
 * far enough off the a → b ramp for them to win, so that palette was
 * indistinguishable from size 2.  See docs/DITHER.md §3.
 *
 * @param {object} scheme  a Scheme from palette.js
 * @param {number} size    2, 3 or 4
 * @returns {Rgb[]}
 */
export function schemePalette(scheme, size) {
  const a = hexToRgb(scheme.a);
  const b = hexToRgb(scheme.b);
  if (size < 2 || size > 4) {
    throw new Error(`unsupported palette size: ${size}`);
  }
  const palette = [];
  for (let i = 0; i < size; i++) {
    palette.push(mixRgb(a, b, i / (size - 1)));
  }
  return palette;
}

/**
 * The bar itself: the ramp from `a` to `b`, dithered through `palette`.
 */
export function ditherBar(width, height, scheme, size) {
  return ditherRamp(width, height, schemePalette(scheme, size),
                     hexToRgb(scheme.a), hexToRgb(scheme.b));
}

/**
 * The bar as a PNG data URL, for CSS background-image.  Browser only.
 */
export function ditherBarDataUrl(width, height, scheme, size) {
  const rgba = ditherBar(width, height, scheme, size);
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext("2d");
  ctx.putImageData(new ImageData(rgba, width, height), 0, 0);
  return canvas.toDataURL("image/png");
}
