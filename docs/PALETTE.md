# The VibeKoder palette algorithm

This is the normative description. Two files implement it:

| Port | File | Used by |
|---|---|---|
| C++ | `libvkbrand/src/oklch.cpp`, `libvkbrand/src/palette.cpp` | Qt/KF6 applications |
| JavaScript | `web/palette.js` | vibekoder.ca, any static page |

They are not "kept in sync". They are checked: `tools/check-parity.sh` runs
both over 121 lines of output — the whole hue circle at two theme polarities,
the eight family stops, hex round trips and wrapped clocks — and fails on the
first difference. Run it before committing any change to either side.

---

## 1. Why OKLCh

The mark is two flat colours. Rotating their hue is the whole animation, and
in HSL a hue rotation at fixed saturation and lightness produces something that
looks like a different set of colours at every stop: yellow "lightens" and blue
"darkens" as the wheel turns, because HSL lightness is not perceptual.

OKLCh (Björn Ottosson, 2020) fixes that. `L` is perceptual lightness, `C` is
perceptual chroma, `H` is hue. Rotating `H` alone, at fixed `L` and `C`, keeps
a colour exactly as vivid and exactly as light as it was — it just moves round
the wheel. A slow hue rotation in OKLCh reads as *the same colour changing*; in
HSL it reads as *a slideshow*.

WCAG's contrast ratio is still defined in sRGB, so contrast is computed there,
on the rendered hex. Nothing is hand-tuned.

## 2. The anchors

Measured from `assets/logo/vibekoder.svg`:

```
A  = #d35f8d   OKLCh(0.64109, 0.15356, 357.434)    primary   — the "B"
B  = #00ccff   OKLCh(0.78556, 0.14788, 224.270)    secondary — the "Vi"
```

Both are stored to five decimal places, which round-trips each one back to its
exact source hex. That is checked, not assumed (`roundtrip` lines in
`tools/vkdump.mjs`).

The hue separation between them is **226.836 degrees**, and it never changes.
That separation is the recognisable thing about the mark; it is what makes a
rotated VibeKoder a VibeKoder and not a logo that merely happens to be moving.

## 3. Generating a scheme

A scheme is one hue rotation `theta`, in degrees:

```
hue  = A.H + theta
a    = oklchToHex(A.L, A.C, hue)
b    = oklchToHex(B.L, B.C, hue + (B.H - A.H))
```

Everything else in the scheme follows the same hue at fixed lightness, so the
whole screen shifts together instead of the logo floating on a neutral box:

| Slot | Light | Dark | Purpose |
|---|---|---|---|
| `ink` | `oklch(0.28, 0.02, h)` | `oklch(0.97, 0.01, h)` | wordmark, all text |
| `paper` | `oklch(0.985, 0.006, h)` | `oklch(0.18, 0.02, h)` | background |
| `plate` | `oklch(0.94, 0.022, h)` | `oklch(0.26, 0.03, h)` | panel wash |
| `onAccent` | black or white, whichever contrasts more with `a` | same | text on a solid accent block |

The chroma on ink and paper is deliberately tiny — a whisper, not a tint. At
`C = 0.02` the background reads as off-white in daylight and as tinted-black at
night, without ever competing with the mark.

## 4. Gamut mapping

sRGB cannot hold every OKLCh colour. When `oklabToLinear` puts a channel outside
`[0, 1]`, chroma is reduced by bisection: 24 fixed halvings of `[0, C]`,
epsilon `1e-6` on the channel bounds.

Two deliberate choices:

- **A fixed iteration count, not a convergence test.** Both ports must produce
  the same double. "Stop when it is close enough" is how two implementations
  quietly diverge at the eighth decimal and then disagree at a different bit on
  a different compiler.
- **Chroma is reduced, never lightness.** Clamping lightness instead would
  change the perceived weight of the mark as it turns, which is exactly the
  artefact OKLCh was chosen to avoid.

The consequence is visible and intended: at `theta = 0` nothing clamps — the two
anchors are inside sRGB — so the canonical colours are exactly the source logo.
Elsewhere on the wheel, chroma dips where sRGB runs out of room. Measured worst
case is 27% below target, at hue 265. The rotation stays smooth; it never
becomes a different brightness.

## 5. The family

Eight fixed stops, canonical first, then every 45 degrees. Same relation, same
lightness, evenly spaced — so any two applications are unmistakably related and
unmistakably different. Rotating by a whole number of steps maps the family
onto itself.

| Stop | `theta` | `a` | `b` | `onAccent` on `a` |
|---|---|---|---|---|
| Canonical | 0 | `#d35f8d` | `#00ccff` | 5.79 |
| Ember | 45 | `#d76737` | `#9db6ff` | 5.88 |
| Lime | 90 | `#ae8600` | `#dc9bfb` | 6.21 |
| Jade | 135 | `#679f30` | `#ff92b7` | 6.58 |
| Azure | 180 | `#00a38c` | `#ff9c70` | 6.62 |
| Violet | 225 | `#009cc0` | `#dfb32e` | 6.52 |
| Magenta | 270 | `#6386e9` | `#90ce68` | 6.12 |
| Coral | 315 | `#ac6dcf` | `#00d6bb` | 5.84 |

Contrast column is `onAccent` against `a`: every stop passes WCAG AA for body
text on a solid accent block. Application names are assigned to stops here, in
one place, and nowhere else.

## 6. Animation

```
thetaAt(ms) = ((ms mod 120000) / 120000) * 360      // 120 s per full turn
```

`ms` is elapsed monotonic time, not wall clock. The period is long on purpose:
120 seconds is slow enough to read as alive and slow enough that nobody
notices it stopping. Negative and oversized values wrap; `vkbrand-dump` tests
both.

Two rules the family must not break:

1. **Respect `prefers-reduced-motion`.** Render the canonical scheme, do not
   animate. This is an accessibility requirement, not a preference.
2. **Do not animate a splash screen.** A splash lives for one to three seconds.
   A 120-second rotation would show a random, unrepeatable colour every launch,
   and nobody could screenshot it. Splash screens take a **fixed** stop. The
   rotation belongs to the website, to the about dialog, and to the brand lab.

## 7. Exactness

Ports that must agree use the same primitives for the same reason:

| Step | Both ports use | Never |
|---|---|---|
| cube root | `cbrt` | `pow(x, 1/3)` |
| chroma from `a`,`b` | `sqrt(a*a + b*b)` | `hypot` |
| hex rounding | `round(clamp(v,0,1) * 255)` | truncation, or rounding the linear value |
| gamut search | 24 fixed bisections | convergence tests |
| hue wrap | `[0, 360)` | `-180, 180]` |

`atan2` is the one place the two may still differ, in the last unit in the last
place, on a near-grey colour where hue is meaningless anyway. The parity dump
prints hue to six decimals for that reason. If you need more than that, the fix
belongs in the algorithm, not in the tolerance.