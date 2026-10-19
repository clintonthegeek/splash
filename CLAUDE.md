# splash — VibeKoder brand laboratory

Design and packaging work for the vibekoder.ca application family. Started
2026-10-18.

**Read `docs/DESIGN.md` before changing anything visual.** The rules there are
enforced by `libvkbrand/` and `web/palette.js`; if a rule is not in one of
those it is a suggestion, not a rule.

## The invariant that matters

The colour engine exists twice: `libvkbrand/src/oklch.cpp` +
`libvkbrand/src/palette.cpp`, and `web/palette.js`. They are held together by
`tools/check-parity.sh`, which fails on any difference across 121 lines of
output. **Run it before committing any change to either side.** If a parity
failure appears, fix the engine — never the test, never the tolerance.

## Layout

```
libvkbrand/          static library, namespace VkBrand, Qt6 Core/Gui/Svg/Widgets
  include/vkbrand/   oklch.h palette.h logo.h splash.h   (public API)
  src/               one .cpp per header
  tools/vkdump.cpp   prints the scheme table for the parity check
  resources/         compiles the logo template into the library
web/                 palette.js (engine) + index.html/lab.js/style.css (the lab)
assets/logo/         generated: template, lockup, mono, mark, appicon
tools/               make_assets.py  check-parity.sh  vkdump.mjs
docs/                DESIGN.md PALETTE.md ICONS.md open-questions.md
```

## Things that are decided and should not be relitigated

- **Font: Cantarell**, SIL OFL 1.1. It is what the logo was drawn with; OFL
  permits bundling and embedding with no conditions.
- **Colour: OKLCh, hue only.** Lightness and chroma fixed, 226.836° separation
  preserved. Rationale and the exactness rules are in `docs/PALETTE.md` §7.
- **Accent colours are for graphics, never for text.** White on `b` is 1.84–2.11
  contrast at every point on the wheel, because `b`'s lightness is fixed by
  design. The splash background is `paper`; the mark carries the colour.
- **Splash screens use a fixed stop, never an animated one.** A 120-second
  rotation cannot complete inside a three-second splash.
- **Icons: bundle Breeze on Windows/macOS, defer to the platform on Linux.**
  Licence reasoning and the redistribution obligations are in `docs/ICONS.md`.

## Regenerating

```sh
python3 tools/make_assets.py    # logo assets, after editing the Inkscape source
tools/check-parity.sh           # the cross-language proof
cmake --build build             # after touching the library
```

## Current status

- Colour engine, both ports, parity proof: **done and passing** (124 lines).
- Logo asset pipeline: **done**.
- `VkSplashScreen` and the `splashlab` demo: **done**.
- Dithered accent bars, both ports: **done and passing**.
- Web brand lab: **done**.
- Which dither palette the family uses (2, 3 or 4 colours): **not decided** —
  see `docs/DITHER.md` §3 and `docs/open-questions.md` §8.
- Per-application scheme assignments, per-application icons, which applications
  get a splash at all: **not decided** — see `docs/open-questions.md`.