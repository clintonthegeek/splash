// VibeKoder palette engine — reference implementation.
//
// This file and libvkbrand/src/vkoklch.cpp + vkpalette.cpp are two ports of
// one algorithm.  They must agree to the last hex digit; tools/check-parity.sh
// proves it on every change.  Read docs/PALETTE.md before editing either side.
//
// No dependencies, no build step, ES module.  Works in a browser, in Deno, in
// Bun and under `node --experimental-default-type=module` / plain `node` when
// the file is imported from a `.mjs` wrapper.

// --- sRGB transfer function -------------------------------------------------
// IEC 61966-2-1.  Written out longhand (rather than calling pow) because both
// ports must produce bit-identical doubles.

export function srgbToLinear(c) {
  return c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
}

export function linearToSrgb(c) {
  return c <= 0.0031308 ? 12.92 * c : 1.055 * Math.pow(c, 1 / 2.4) - 0.055;
}

// --- OKLab (Björn Ottosson, 2020) ------------------------------------------

export function linearToOklab(r, g, b) {
  const l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
  const m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
  const s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
  const l_ = Math.cbrt(l);
  const m_ = Math.cbrt(m);
  const s_ = Math.cbrt(s);
  return [
    0.2104542553 * l_ + 0.793617785 * m_ - 0.0040720468 * s_,
    1.9779984951 * l_ - 2.428592205 * m_ + 0.4505937099 * s_,
    0.0259040371 * l_ + 0.7827717662 * m_ - 0.808675766 * s_,
  ];
}

export function oklabToLinear(L, a, b) {
  const l_ = L + 0.3963377774 * a + 0.2158037573 * b;
  const m_ = L - 0.1055613458 * a - 0.0638541728 * b;
  const s_ = L - 0.0894841775 * a - 1.291485548 * b;
  const l = l_ * l_ * l_;
  const m = m_ * m_ * m_;
  const s = s_ * s_ * s_;
  return [
    4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
    -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
    -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s,
  ];
}

// --- gamut mapping ----------------------------------------------------------

const GAMUT_EPS = 1e-6;
// Fixed iteration count, not a convergence test: the two ports must agree
// exactly, and 24 halvings of [0, 0.4] is far below one 8-bit step.
const GAMUT_STEPS = 24;

function fits(L, C, H) {
  const rad = (H * Math.PI) / 180;
  const [r, g, b] = oklabToLinear(L, C * Math.cos(rad), C * Math.sin(rad));
  return r >= -GAMUT_EPS && r <= 1 + GAMUT_EPS
      && g >= -GAMUT_EPS && g <= 1 + GAMUT_EPS
      && b >= -GAMUT_EPS && b <= 1 + GAMUT_EPS;
}

/** Largest chroma <= C that still fits sRGB at this lightness and hue. */
export function gamutMapChroma(L, C, H) {
  if (C <= 0 || fits(L, C, H)) return C < 0 ? 0 : C;
  let lo = 0;
  let hi = C;
  for (let i = 0; i < GAMUT_STEPS; i++) {
    const mid = (lo + hi) / 2;
    if (fits(L, mid, H)) lo = mid; else hi = mid;
  }
  return lo;
}

// --- hex <-> oklch ----------------------------------------------------------

function clamp01(v) {
  return v < 0 ? 0 : v > 1 ? 1 : v;
}

function byte(v) {
  return Math.round(clamp01(v) * 255);
}

export function oklchToHex(L, C, H) {
  const c = gamutMapChroma(L, C, H);
  const rad = (H * Math.PI) / 180;
  const lin = oklabToLinear(L, c * Math.cos(rad), c * Math.sin(rad));
  const hex = (n) => byte(linearToSrgb(lin[n])).toString(16).padStart(2, "0");
  return `#${hex(0)}${hex(1)}${hex(2)}`;
}

export function hexToOklch(hex) {
  const s = hex.replace("#", "");
  const n = (i) => srgbToLinear(parseInt(s.slice(i, i + 2), 16) / 255);
  const [L, a, b] = linearToOklab(n(0), n(2), n(4));
  // sqrt, not hypot: hypot's last-ulp behaviour differs between V8 and libm,
  // and this file has to agree with oklch.cpp to the last hex digit.
  return { L, C: Math.sqrt(a * a + b * b), H: (((Math.atan2(b, a) * 180) / Math.PI) % 360 + 360) % 360 };
}

// --- contrast ---------------------------------------------------------------

function channelLuminance(v) {
  return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
}

/** WCAG 2.x contrast ratio between two #rrggbb strings. */
export function contrastRatio(a, b) {
  const lum = (hex) => {
    const s = hex.replace("#", "");
    const [r, g, bl] = [0, 2, 4].map((i) => channelLuminance(parseInt(s.slice(i, i + 2), 16) / 255));
    return 0.2126 * r + 0.7152 * g + 0.0722 * bl;
  };
  const [x, y] = [lum(a), lum(b)].sort((p, q) => q - p);
  return (x + 0.05) / (y + 0.05);
}

// --- the brand scheme -------------------------------------------------------

// Canonical colours, measured from assets/logo/vibekoder.svg.  Five decimals
// round-trip both of them to the exact source hex; see docs/PALETTE.md.
export const ANCHOR_A = { L: 0.64109, C: 0.15356, H: 357.434 }; // #d35f8d
export const ANCHOR_B = { L: 0.78556, C: 0.14788, H: 224.270 }; // #00ccff

// How long one full turn of the hue takes, in milliseconds.  Deliberately slow:
// the eye should register it as "alive", never as "spinning".
export const ROTATION_PERIOD_MS = 120000;

// Theme constants.  Ink and paper carry a whisper of the scheme hue so that a
// splash screen never looks like a grey box with a coloured logo dropped in.
const INK_LIGHT = { L: 0.28, C: 0.02 };
const INK_DARK = { L: 0.97, C: 0.01 };
const PAPER_LIGHT = { L: 0.985, C: 0.006 };
const PAPER_DARK = { L: 0.18, C: 0.02 };
const PLATE_LIGHT = { L: 0.94, C: 0.022 };
const PLATE_DARK = { L: 0.26, C: 0.03 };

/**
 * Build the full colour set for a hue rotation, in degrees.
 * theta === 0 reproduces the canonical logo exactly.
 */
export function schemeAt(theta, dark = false) {
  const h = ANCHOR_A.H + theta;
  const a = oklchToHex(ANCHOR_A.L, ANCHOR_A.C, h);
  const b = oklchToHex(ANCHOR_B.L, ANCHOR_B.C, h + (ANCHOR_B.H - ANCHOR_A.H));
  const inkSrc = dark ? INK_DARK : INK_LIGHT;
  const paperSrc = dark ? PAPER_DARK : PAPER_LIGHT;
  const plateSrc = dark ? PLATE_DARK : PLATE_LIGHT;
  return {
    theta,
    hue: h,
    a,
    b,
    ink: oklchToHex(inkSrc.L, inkSrc.C, h),
    paper: oklchToHex(paperSrc.L, paperSrc.C, h),
    plate: oklchToHex(plateSrc.L, plateSrc.C, h),
    onAccent: contrastRatio(a, "#ffffff") >= contrastRatio(a, "#000000")
      ? "#ffffff" : "#000000",
  };
}

/** Hue rotation for a wall-clock time, wrapped to [0, 360). */
export function thetaAt(ms) {
  const t = ((ms % ROTATION_PERIOD_MS) + ROTATION_PERIOD_MS) % ROTATION_PERIOD_MS;
  return (t / ROTATION_PERIOD_MS) * 360;
}

// The family: one fixed stop per application.  Same relation, evenly spaced, so
// every app is unmistakably a VibeKoder app and unmistakably not the same one.
export const SCHEMES = [
  { key: "canonical", label: "Canonical", theta: 0 },
  { key: "ember", label: "Ember", theta: 45 },
  { key: "lime", label: "Lime", theta: 90 },
  { key: "jade", label: "Jade", theta: 135 },
  { key: "azure", label: "Azure", theta: 180 },
  { key: "violet", label: "Violet", theta: 225 },
  { key: "magenta", label: "Magenta", theta: 270 },
  { key: "coral", label: "Coral", theta: 315 },
];

export function schemeByKey(key) {
  return SCHEMES.find((s) => s.key === key) ?? SCHEMES[0];
}

// --- logo rendering ---------------------------------------------------------

/**
 * Fill the {{A}} / {{B}} / {{INK}} slots of the generated logo template.
 * `logo-template.js` exports the string; this returns a standalone SVG.
 */
export function renderLogo(template, scheme) {
  return template
    .replace(/\{\{A\}\}/g, scheme.a)
    .replace(/\{\{B\}\}/g, scheme.b)
    .replace(/\{\{INK\}\}/g, scheme.ink);
}