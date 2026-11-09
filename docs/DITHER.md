# The dithered accent bars

The two accent rules on the splash screen — the hairline along the top edge and
the short rule under the lockup — are not smooth gradients. They are dithered:
a small palette of the scheme's own colours, mixed by Floyd–Steinberg error
diffusion, so the bar reads as pixels rather than as a wash of colour.

This is the normative description. Two files implement it:

| Port | File | Used by |
|---|---|---|
| JavaScript | `web/dither.js` | the web brand lab |
| C++ | `libvkbrand/src/dither.cpp` | the splash screen in every application |

`tools/check-parity.sh` diffs a 24×4 patch of pixels produced by each port. The
bars in an application and the bars on the website are the same pixels.

---

## 1. Why dither at all

A smooth `a`→`b` ramp in a five-pixel-tall bar is, in practice, a bar that
looks like a smear of two colours with no structure in it. It also cannot be
the *logo's* colours in any meaningful sense — at any point along a smooth
ramp the colour is a third colour that is in neither the logo nor the scheme.

A dithered bar is made of exactly the palette's colours. Every pixel is one of
them. The gradient is an illusion produced by the density of the mix, which is
what a gradient always was. It also ties the bar to the mark: the bar and the
"ViB" are cut from the same cloth.

## 2. The algorithm

Floyd–Steinberg error diffusion, in gamma-encoded sRGB. Not linear light: the
bar is 5 logical pixels tall and the target is a ramp between two colours that
are already close in luminance, and diffusing in linear light makes the
dithered bar read darker than the smooth gradient it replaces. Diffusing in
the space the bar is seen in is also what the classic algorithm does.

Per column `x` of a bar `width` pixels wide:

```
t     = width > 1 ? x / (width - 1) : 0
target(x) = from + (to - from) * t          // per channel, gamma-encoded
```

The ramp runs **left to right** along the bar's long axis.

Two rows of accumulated error are kept: `errCur` for the row being painted and
`errNext` for the row below it. For each pixel:

```
t'    = target(x) + errCur[x]               // per channel
errCur[x] = 0                               // consumed

chosen = the palette entry nearest to t'      // squared Euclidean distance,
                                             // gamma-encoded, per pixel
output = chosen

e      = t' - chosen                         // the residual
errCur[x + 1]  += e * 7/16                   // to the right
errNext[x - 1] += e * 3/16                   // down and left
errNext[x]     += e * 5/16                   // straight down
errNext[x + 1] += e * 1/16                   // down and right
```

At the end of each row, `errCur` and `errNext` are swapped and the new
`errNext` is cleared. Contributions that would fall outside the bar are
discarded.

Two details that are easy to get wrong and are checked by the parity test:

- The error for a column is **zeroed when it is consumed**. Leaving it in place
  double-counts it and the pattern acquires a diagonal bias.
- The palette choice is made per **pixel**, not per channel. Choosing each
  channel independently would let a pixel be a colour that is not in the
  palette at all.
- When two palette entries are exactly equidistant, the **earlier** one wins.
  Both ports compare with a strict "less than", so they break the tie the same
  way; a "less than or equal" in one of them and a "less than" in the other
  would produce different pixels on the first tie and nothing else.

The result is deterministic: no random numbers, no time dependence, a fixed
scan order. The same inputs always produce the same pixels.

## 3. The palettes

For a bar that runs straight from `a` to `b`, the palette is **`size` evenly
spaced levels of that ramp**, in gamma-encoded space — the same ramp the smooth
gradient had, quantised.

| Size | Palette | Reading |
|---|---|---|
| 2 | `a`, `b` | the two brand colours, and nothing else |
| 3 | `a`, `mix(a, b, 0.5)`, `b` | the two brand colours and the colour between them |
| 4 | `a`, `mix(a, b, ⅓)`, `mix(a, b, ⅔)`, `b` | four levels of the same ramp |

`mix` is the linear sRGB interpolation, in gamma-encoded space — the same ramp
a `QLinearGradient` produces between two stops.

The scroll bar is not a straight ramp, so it uses a different palette: **the
background colour first, then the scheme's `size` ramp levels**. Its gradient
runs `background → A → B → A → background` (see [LAYOUTS.md](LAYOUTS.md) §4),
and a palette without the background entry could only render the band's ends as
a speckle of the two accents — the opposite of fading into the page. So the band
is always one colour larger than the knob says.

### A measurement, not an opinion

The first version of the 4-colour palette was the scheme's own four colours:
`a`, `b`, `ink`, `paper`. It does not work, and the pixel counts say so.

Over the canonical stop, 480 × 5 pixels:

| Palette | Pixels chosen |
|---|---|
| 2 — `a`, `b` | `a` 1200, `b` 1200 |
| 3 — `a`, mid, `b` | `a` 601, mid 1195, `b` 604 |
| 4 — `a`, `b`, `ink`, `paper` | `a` 1200, `b` 1200, **ink 0, paper 0** |

The neutrals are never once the nearest entry, at any of the eight stops in
either polarity. The reason is geometric: the ramp is the line segment from
`a` to `b`, and Floyd–Steinberg error never pushes the target far enough off
that segment for a colour sitting well away from it to become the nearest
choice. So that palette was indistinguishable from size 2 — dead weight.

The rule that works is the one above: every entry in the palette is on the
ramp, so every entry competes, and the bar is a quantisation of the gradient
it replaced rather than a different gradient.

Note what the 3-colour counts say, too: the middle colour takes **half** the
bar. That is not a dither, that is a third of the ramp painted in one flat
colour, with a seam at each end. It is the reason size 2 is the default.

## 4. Rasterisation

The bar is drawn at **device** resolution, not logical resolution. On a HiDPI
screen a logical pixel is two device pixels, and a dither has to be made of
single device pixels or it is not a dither at all.

So the bar is computed into an image `width × height` device pixels, with the
device pixel ratio set on it, and drawn at the layout rectangle.

## 5. What is *not* dithered

The 11% wash behind the whole splash stays a smooth gradient. It is a tint
across 480×300 pixels, the banding is invisible at that opacity, and dithering
it would put visible noise in the background of every application in the
family.

The frame — the solid `a` bars along the top and bottom edges — is flat by
definition. A dither in a bar that is solid is not a dither, it is a mistake.

The scroll bar is the only dithered thing on the screen, and it is the only
thing that moves. That is the rule that keeps the dither readable as an
intentional mark rather than as texture everywhere.

## 6. The knob

The palette size is a single number, and the family uses one value everywhere.
It is exposed so the brand lab can compare the three:

- `splashlab --dither 2|3|4` renders the splash with that palette.
- The web lab has the same three-way choice.

The default is 2 until the family says otherwise.
