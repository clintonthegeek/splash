# splash — the VibeKoder brand laboratory

The place where the vibekoder.ca brand is designed, proved and packaged, before
it is copied into twenty separate applications.

It is not an application. It is a library, a demo, and a web page:

| | |
|---|---|
| `libvkbrand/` | the C++ library. Colour engine, logo renderer, splash screen. Qt 6, no KDE dependency, GPL-3.0-or-later. |
| `web/` | the same colour engine in JavaScript, and a brand lab page that runs from `file://` with no build step. |
| `assets/logo/` | every SVG the family uses, generated from one Inkscape file. |
| `tools/` | the asset generator and the cross-language parity proof. |
| `docs/` | the design decisions and why they are what they are. |

Start with **[docs/DESIGN.md](docs/DESIGN.md)**.

## Build and run

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/apps/splashlab/splashlab            # the Qt brand lab
```

Splash screens for every scheme, rendered headless, with no display needed:

```sh
QT_QPA_PLATFORM=offscreen ./build/apps/splashlab/splashlab --shot /tmp/shots
```

The web lab needs nothing at all:

```sh
xdg-open web/index.html
```

## The one thing worth knowing before you change anything

There are two implementations of the colour engine, one in C++ and one in
JavaScript, and they are held together by a test rather than by discipline:

```sh
tools/check-parity.sh          # builds what it needs, then diffs both ports
```

124 lines of output — the whole hue circle at two theme polarities, the eight
family stops, hex round trips, wrapped clocks, and the pixels of the dithered
accent bars — must be identical. If they are not, the brand is one colour on
the website and another inside the application. Run it before committing any
change to `oklch.cpp`, `palette.cpp`, `dither.cpp` or `palette.js`.

The same script also refuses to let `web/engine.js` go stale. That file is a
generated classic-script bundle of the two ES modules, because Chromium will
not load a module from a `file://` page and this lab has to open by
double-click. After editing a module:

```sh
node tools/bundle-web.mjs
```

## Regenerating the logo

`VibeKoder_vec.svg` is the Inkscape source, with the wordmark converted to
outlines. Everything in `assets/logo/` and `web/logo-template.js` is derived
from it:

```sh
python3 tools/make_assets.py
```

Edit the logo in Inkscape, run the script, and the logo template compiled into
`libvkbrand`, the SVG on the website and the application icon all move together.

## Status

Working: the colour engine, both ports and their parity proof, the logo asset
pipeline, the splash screen library with its five layouts and four ornaments,
the dithered accent bars in both ports, the welcome header, the about dialog,
and both labs.

Not decided: which application gets which colour, which applications get a
splash screen at all, the per-application icons, and which dither palette the
family uses — 2, 3 or 4 colours, all three of which work. See
[docs/open-questions.md](docs/open-questions.md) and
[docs/DITHER.md](docs/DITHER.md).

Outstanding: the web lab's splash preview still shows the `Standard` layout
only. It does not yet mirror `Banner`, `Stack`, `Hero`, `Compact` or the
ornaments. The layouts are specified in [docs/LAYOUTS.md](docs/LAYOUTS.md), so
the web side is a matter of transcription rather than of decisions.