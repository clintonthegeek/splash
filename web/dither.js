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
  return ditherStops(width, height, palette, [
    { t: 0, rgb: from },
    { t: 1, rgb: to },
  ]);
}

/**
 * @typedef {{t: number, rgb: Rgb}} DitherStop  a colour at a position 0..1
 *
 * Floyd-Steinberg error diffusion of a piecewise-linear colour path.
 *
 * The target at each column is read off the path: the stops are joined by
 * straight lines in gamma-encoded sRGB, so a path that returns to where it
 * started has no seam anywhere in it.  That is what the scroll bar needs — its
 * band leaves and re-enters the background colour, and a two-stop ramp could
 * only produce that as two ramps butted together with a hard edge in the
 * middle.
 *
 * @param {number} width   in pixels
 * @param {number} height  in pixels
 * @param {Rgb[]} palette  the colours the dither may choose between
 * @param {DitherStop[]} stops  ascending `t`, at least one, covering 0..1
 * @returns {Uint8ClampedArray} RGBA, width * height * 4
 */
export function ditherStops(width, height, palette, stops) {
  // Whole pixels only.  A fractional width would make the buffer a length
  // that is not a multiple of four, and a half pixel is not a thing a dither
  // can be made of.
  width = Math.max(0, Math.round(width));
  height = Math.max(0, Math.round(height));
  const out = new Uint8ClampedArray(width * height * 4);
  if (width <= 0 || height <= 0 || palette.length === 0 || stops.length === 0) {
    return out;
  }

  // Per-column target, so the path is walked once rather than per row.
  const target = new Float64Array(width * 3);
  {
    let index = 0;
    for (let x = 0; x < width; x++) {
      const t = width > 1 ? x / (width - 1) : 0;
      // Walk forward, never back: t increases with x, so the segment index
      // only ever advances and this stays linear in the width.
      while (index + 2 < stops.length && t > stops[index + 1].t) {
        index++;
      }
      const s0 = stops[index];
      const s1 = stops[Math.min(index + 1, stops.length - 1)];
      const span = s1.t - s0.t;
      const u = span > 0 ? Math.min(1, Math.max(0, (t - s0.t) / span)) : 0;
      target[x * 3 + 0] = s0.rgb[0] + (s1.rgb[0] - s0.rgb[0]) * u;
      target[x * 3 + 1] = s0.rgb[1] + (s1.rgb[1] - s0.rgb[1]) * u;
      target[x * 3 + 2] = s0.rgb[2] + (s1.rgb[2] - s0.rgb[2]) * u;
    }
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

// --- the scroll bar ---------------------------------------------------------

/** How much accent is laid over `paper` to warm the background.  Kept here
 *  rather than in the splash widget because the scroll band's ends have to be
 *  this exact colour, or the band pops into view instead of arriving. */
export const WASH_ALPHA = 0.11;

/** `tint` laid over `base` at `alpha`, per channel, gamma-encoded. */
export function over(base, tint, alpha) {
  return [
    base[0] + (tint[0] - base[0]) * alpha,
    base[1] + (tint[1] - base[1]) * alpha,
    base[2] + (tint[2] - base[2]) * alpha,
  ];
}

/**
 * The colour the splash's background is at the point the band sits on: the 45°
 * wash of the two accents over `paper`, sampled at its midpoint.
 *
 * It is the band's first and last colour, so that the band leaves and re-enters
 * the background without an edge.  Not `paper`: the background is washed, and a
 * band that started at bare paper would show a lighter patch at each end.
 */
export function backgroundWash(scheme) {
  const a = hexToRgb(scheme.a);
  const b = hexToRgb(scheme.b);
  return over(hexToRgb(scheme.paper), mixRgb(a, b, 0.5), WASH_ALPHA);
}

/**
 * The scroll band's gradient: background → A → B → A → background.
 *
 * One swell, not two cycles.  Two cycles put an abrupt `B`-against-`A` seam in
 * the middle of the band; a path that returns to where it started has no seam
 * anywhere, and its ends are already the background colour, so the band fades
 * in and out of the splash rather than sliding over it.
 */
export function scrollBandStops(scheme) {
  return [
    { t: 0.0, rgb: backgroundWash(scheme) },
    { t: 0.25, rgb: hexToRgb(scheme.a) },
    { t: 0.5, rgb: hexToRgb(scheme.b) },
    { t: 0.75, rgb: hexToRgb(scheme.a) },
    { t: 1.0, rgb: backgroundWash(scheme) },
  ];
}

/**
 * The palette the scroll band is dithered from.
 *
 * The background colour comes first and is not optional: the band's ends are
 * that colour, and a palette without it could only render them as a speckle of
 * the two accents, which is the opposite of fading into the page.
 *
 * After it come the scheme's `size` ramp levels, so the knob still changes how
 * finely the band is quantised.
 */
export function scrollBandPalette(scheme, size) {
  return [backgroundWash(scheme), ...schemePalette(scheme, size)];
}

/**
 * The bar itself: the ramp from `a` to `b`, dithered through `palette`.
 */
export function ditherBar(width, height, scheme, size) {
  return ditherRamp(width, height, schemePalette(scheme, size),
                     hexToRgb(scheme.a), hexToRgb(scheme.b));
}

/**
 * The scroll band: one background → A → B → A → background swell, dithered
 * through the band's palette.  Its width is the band's own, not the window's;
 * the window is what it is seen through.
 */
export function ditherBand(width, height, scheme, size) {
  return ditherStops(width, height, scrollBandPalette(scheme, size),
                      scrollBandStops(scheme));
}

/** The scroll band as a PNG data URL, for CSS background-image.  Browser only. */
export function ditherBandDataUrl(width, height, scheme, size) {
  return toDataUrl(ditherBand(width, height, scheme, size), width, height);
}

/**
 * The bar as a PNG data URL, for CSS background-image.  Browser only.
 */
export function ditherBarDataUrl(width, height, scheme, size) {
  return toDataUrl(ditherBar(width, height, scheme, size), width, height);
}

function toDataUrl(rgba, width, height) {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext("2d");
  ctx.putImageData(new ImageData(rgba, width, height), 0, 0);
  return canvas.toDataURL("image/png");
}
