# Splash layouts and ornaments

One splash screen, several shapes. An application picks the layout that suits
what it is; everything else about the screen — the colours, the type, the
dithered rules, the progress bar — is the same in all of them.

This is the normative description. `libvkbrand/src/splash.cpp` implements it;
the web lab's splash preview follows the same numbers.

---

## 1. Why more than one

A splash screen is the first thing anyone sees of an application, and it is
the only part of it that cannot be resized by the user. One shape for twenty
applications would be twenty identical first impressions, and it would be the
wrong shape for most of them.

The family stays recognisable through what does not change: the same mark in
the same two colours, the same type, the same dithered rules, the same
progress bar, the same light and dark schemes. The layout changes the
arrangement and the proportions, never the parts.

| Layout | Size | Name prominence | Shape |
|---|---|---|---|
| `Standard` | 480 × 300 | logo leads | the familiar vertical stack |
| `Banner` | 760 × 200 | name leads | wide; mark left, type right |
| `Stack` | 320 × 480 | name leads | tall; mark above, type below |
| `Hero` | 640 × 300 | **name is the subject** | big name, small mark above it |
| `Compact` | 360 × 200 | name leads | small; one line of type |

`Standard` is the default. The others exist because "wide" and "tall" are real
categories of application — a file browser wants a wide screen, a phone-shaped
panel wants a tall one — and because some applications are better introduced
by their own name than by the family mark.

## 2. The common parts

Every layout has, in some arrangement:

- **The mark.** Either the full lockup (`VibeKoder.ca` wordmark and symbol) or
  the symbol alone. It is always drawn in `a`, `b` and `ink` — never reversed
  out of a coloured field, because that would make it monochrome and a
  monochrome VibeKoder is not a VibeKoder.
- **The application name**, in Cantarell DemiBold, `ink`.
- **The tagline**, optional, in Cantarell Regular, `ink` at 88%.
- **The version line**, optional, `version · build`, `ink` at 78%.
- **A status message**, optional, anchored to the bottom so that messages of
  different heights do not move the rest of the screen.
- **A dithered rule**, in the arrangement's place. Always at full accent
  strength. See [DITHER.md](DITHER.md).
- **A progress bar**, optional, along the bottom edge: track `plate`, fill `a`.
- **A hairline** of dithered accent along the top edge, full bleed.
- **The background**: `paper`, with a 45° wash of `a` into `b` at 11% over it.

The background wash stays smooth. Only the rules are dithered.

## 3. The layouts

All measures are fractions of the widget's own width `W` and height `H`, so a
layout scales with whatever box it is given. The numbers below are the
designed size's.

### `Standard` — 480 × 300

The vertical stack. The mark leads, the type follows, everything is centred on
one optical axis.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃                                         ┃
┃           ██ ViB  KODER.ca                ┃   lockup, 66% of W
┃                                         ┃
┃             ─────────                    ┃   rule, 24% of W
┃                                         ┃
┃             DirectDAV                    ┃   name, 9.3% of H
┃             Tagline, one line            ┃   tagline, 4.3% of H
┃                                         ┃
┃             1.4.2 · built 2026-10-19     ┃   version, 3.7% of H
┃                                         ┃
┃  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃   progress
└─────────────────────────────────────────┘
```

Gaps: 4.2% of H above and below the rule, 2.6% of H between name and tagline,
2.0% of H between tagline and version.

### `Banner` — 760 × 200

Wide. The mark sits in a left column, the type in a right column, left
aligned. A **vertical** dithered rule separates them — the same bar, turned.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃ ██ ViB KODER.ca ┃  DirectDAV              ┃
┃                ┃  Tagline, one line      ┃
┃                ┃  1.4.2 · build          ┃
┃  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃
└─────────────────────────────────────────┘
```

- Left column: 34% of W, the lockup at 78% of the column's width, vertically
  centred.
- The vertical rule is 1.4% of W wide, full height of the content area.
- Right column: starts at 40% of W, 6% of W of padding.
- Name 12% of H, tagline 5% of H, version 4% of H.

### `Stack` — 320 × 480

Tall. The mark at the top, the type in the middle, the version line at the
bottom, with a vertical dithered strip down the left edge for shape.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃▓█ ViB  KODER.ca                            ┃
┃▓                                       ▓▓▓░ ┃
┃▓                                       ▓▓▓░ ┃
┃▓             ─────────                 ▓▓▓░ ┃
┃▓                                       ▓▓▓░ ┃
┃▓             DirectDAV                 ▓▓▓░ ┃
┃▓             Tagline, one line         ▓▓▓░ ┃
┃▓                                       ▓▓▓░ ┃
┃▓  1.4.2 · build                        ▓▓▓░ ┃
┃▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃
└─────────────────────────────────────────┘
```

- The vertical strip is 1.4% of W wide, full height, dithered top to bottom.
- Lockup 62% of W, 16% of H from the top.
- Rule 40% of W.
- Name 8% of H, tagline 3.4% of H, version 3.4% of H.
- The type block is **centred** in the space between the mark and the version
  line, and the version line is anchored to the bottom. A tall splash that is
  merely top-anchored leaves a third of itself empty, and empty reads as
  unfinished rather than as calm.
- Side padding is 6% of W, not 8.5%: a 320-pixel-wide box cannot carry a
  full-width tagline at the larger padding without eliding it.

### `Hero` — 640 × 300

The name is the subject. The symbol alone sits above it, small; the
`VibeKoder.ca` wordmark is not shown at all, because the point of this layout
is that the application introduces itself.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃                                         ┃
┃                  ██                      ┃   symbol only, 15% of W
┃                                         ┃
┃               DirectDAV                  ┃   name, 13% of H
┃             Tagline, one line            ┃   tagline, 4.6% of H
┃                                         ┃
┃                 ─────                    ┃   rule, 16% of W
┃                                         ┃
┃             1.4.2 · build                ┃   version, 3.7% of H
┃                                         ┃
┃  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃
└─────────────────────────────────────────┘
```

The symbol is drawn in the brand's **two** colours, as the logo draws it, even
though the wordmark is not shown. A one-colour symbol loses the overlap
between the "V" and the "B", and what is left is a pink blob that does not
read as a mark at all.

### `Compact` — 360 × 200

Small. The lockup and a single line of type.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃                                         ┃
┃        ██ ViB  KODER.ca                  ┃   lockup, 58% of W
┃                                         ┃
┃        DirectDAV · 1.4.2                 ┃   name and version, 8.5% of H
┃                                         ┃
└─────────────────────────────────────────┘
```

No tagline, no rule, no version on its own line. The version sits after the
name, separated by a middle dot.

## 4. Ornaments

An ornament is a shape drawn **behind** the content, in the accent colour at
low opacity, or in the accent gradient. It is never in the way of the type and
never carries meaning. At most one ornament is used at a time.

| Ornament | What it is |
|---|---|
| `None` | nothing |
| `Ghost` | the symbol alone, scaled to 2.2 times the height of the screen, bleeding off the right edge, in `a` at 6% |
| `Grid` | a grid of 3-device-pixel accent squares every 24 device pixels, at 10% |
| `Wedge` | a diagonal wedge filling the bottom-right corner, in the `a`→`b` gradient at 14% |

The `Ghost` is the one that carries the identity: a huge, faint, half-cut
symbol behind the type. It is the same mark, and it is the only ornament that
uses the mark's own geometry, so it is the only one that could be mistaken for
a mistake. It is a **single** colour — it is a wash of the accent, not a mark.

The `Grid` needed measuring, not guessing. A single device pixel of a
mid-tone accent at 5% is not an ornament; it is a rounding error, and in the
first render it was invisible. At three device pixels and 10% it reads as a
plotted grid without competing with the type.

The `Ghost` needs the symbol on its own, so the asset pipeline produces
`assets/logo/mark-template.svg` — the mark's four paths with the logo's two
colour slots — and the library compiles it into its resource system alongside
the full template. The Hero layout uses it with both colours; the Ghost uses
it with the same colour twice.

In dark mode the ornaments are drawn at 1.6 times the opacity: on near-black
a 6% wash of a mid-tone accent is barely there, and the point of an ornament
is to be noticed without being read.

## 5. Dark mode

Every layout and every ornament has to work in both polarities, and the
switch is the scheme, not a second set of rules.

- `paper` is near-white in the light scheme and a tinted near-black in the
  dark one. `ink` is the mirror of it. `a` and `b` do not change.
- The mark is drawn in `a`, `b` and `ink` in both. In the dark scheme the
  wordmark is near-white, and the vivid mark on near-black is the best-looking
  thing in the system.
- The 11% wash is over `paper`, so it is a warm tint in the light scheme and
  a faint colour cast in the dark one.
- Ornaments get 1.6 times the opacity in the dark scheme.

There is no third case. If a layout needs one, the layout is wrong.

## 6. Choosing a layout in an application

```cpp
auto *splash = new VkBrand::VkSplashScreen(info);
splash->setLayout(VkBrand::VkSplashScreen::Layout::Banner);
splash->setOrnament(VkBrand::VkSplashScreen::Ornament::Ghost);
splash->show();
```

The layout decides the size, so the application does not set one. An
application that wants a different size for its own reasons can, and the
layout scales to it, but it should not: these sizes are the ones the family
uses, and a splash that is 480 × 300 on one machine and 517 × 311 on another
is a splash that has been designed twice.

## 7. What this is not

- The splash is not a place for a picture, a quote, a tip, or a feature list.
  It is on screen for a second and a half.
- The layout is not a per-application decision made in each application. It is
  a decision made once, in this document, and applied.
- The ornaments are not an identity. The mark is the identity; an ornament is
  a piece of styling that a layout can wear.
