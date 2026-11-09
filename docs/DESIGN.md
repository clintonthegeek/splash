# The VibeKoder brand system

One logo, one typeface, one colour relation, one splash composition. Applied
to twenty applications, that is enough for someone to open any of them and know
what family it belongs to.

Everything below is enforced by code in `libvkbrand/` and `web/palette.js`, not
by good intentions. If a rule here is not in one of those, it is a suggestion.

The rest of the system:

| | |
|---|---|
| [PALETTE.md](PALETTE.md) | the colour algorithm, and the two ports of it |
| [DITHER.md](DITHER.md) | the dithered accent rules |
| [LAYOUTS.md](LAYOUTS.md) | the splash screen's five layouts and four ornaments |
| [SURFACES.md](SURFACES.md) | the welcome page, the about dialog, window chrome |
| [ICONS.md](ICONS.md) | which icon theme, and on which platforms |
| [open-questions.md](open-questions.md) | what has not been decided yet |

---

## 1. Type

**Cantarell. SIL Open Font License 1.1.**

The wordmark was already drawn in Cantarell — `KODER` at weight 236 (Light),
`.ca` at weight 511 (SemiBold) — so this is not a new decision so much as
recording one that has already been made and paid for.

The licence is the reason it is safe. OFL 1.1 permits bundling the font inside
an application, embedding it in a document, and serving it from a website,
with no reciprocal obligation and no per-sale royalty. It is the most
permissive licence a real typeface ships under, which matters for an installer
that ships to Windows where Cantarell will not already be installed. It is also
already present on essentially every Linux system, so the font in the splash
screen is the font on the machine.

Usage:

| Role | Weight | Where |
|---|---|---|
| Wordmark | 236 / 511 | the logo only — never set as live text |
| Application name | 300 (Light) | splash screen, large |
| Application name | 600 (SemiBold) | window titles, about dialogs |
| Body and UI | 400 (Regular) | everything else |
| Version, build id | 400 | smallest size, `ink` at reduced alpha |

Weight 236 is not a typo and should not be "corrected" to Light. It is what the
logo was drawn with, and at splash sizes the difference between 236 and 300 is
the difference between elegant and generic.

If Cantarell is absent at runtime, fall back to the platform UI font silently.
The splash screen must never be the reason an application fails to start.

## 2. Colour


Full specification in [PALETTE.md](PALETTE.md). In one paragraph:

The two colours of the mark are held at fixed perceptual lightness and chroma
and only their hue rotates, by a fixed 226.836 degree separation. The
background and text colours follow the same hue at near-zero chroma, so an
application's whole surface shifts with its logo. There are eight named stops,
45 degrees apart, and each application owns exactly one.

## 3. What the colours may and may not be used for

This is the rule that a splash screen gets wrong most often.

**The accent colours are for graphics. Never for text.**

Measured over the whole hue circle at 7.5° steps, in both theme polarities —
every sample, not just the eight named stops:

| Pair | Ratio | |
|---|---|---|
| `ink` on `paper` | 13.85 – 17.36 | AAA, everywhere |
| `onAccent` on `a` | 5.77 – 6.73 | AA body, everywhere |
| `black` on `b` | 9.96 – 11.39 | AAA, everywhere |
| white on `a` | 3.12 – 3.64 | AA large only |
| **white on `b`** | **1.84 – 2.11** | **unreadable** |

That last row is the whole reason the splash screen is not a big gradient with
the wordmark reversed out of it. `b` is a light, bright colour at every stop on
the wheel — there is no rotation that makes white text on it readable, because
`b`'s lightness is fixed at 0.786 by design. A designer trying to fix this by
darkening `b` breaks the mark's balance, because `b` is half of the logo.

So: **`paper` is the splash background. The mark carries the colour. Text is
always `ink` on `paper`.** The accent appears as a solid frame, and as a
dithered band that moves — and never underneath body text.

## 4. Splash composition

Five layouts, one composition. `Standard` is the vertical one, top to bottom:

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  ← solid a, full bleed
┃                                         ┃
┃                                         ┃  paper, plus a 45° wash of
┃         ██ ViB  KODER.ca                ┃  a → b at 11% opacity
┃                                         ┃
┃           DirectDAV                     ┃  DemiBold, ink
┃                                         ┃
┃           ░▓▒░▓▒░▓▒░▓▒░▓▒░              ┃  the dithered scroll bar
┃                                         ┃
┃           Tagline, one line             ┃  Regular, ink at 88%
┃           1.4.2 · built 2026-10-19      ┃  Regular, ink at 78%
┃                                         ┃
┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  ← solid a, full bleed
```

- 480 × 300 for `Standard`; the other four are in [LAYOUTS.md](LAYOUTS.md).
- Fades in and out over 220 ms. Non-blocking throughout.
- **No progress bar.** The splash cannot know how long the application will
  take, so it does not claim to. It is up for two seconds, or until the
  application is ready, whichever is later.
- The scroll bar is the one moving element: a dithered band swells from the
  page's own background out through `a` to `b` and back again, sliding through a
  window beneath the name. It has no seam and no ends to explain. See
  [LAYOUTS.md](LAYOUTS.md) §4.
- The frame is the only place `a` appears at full strength as a field.
- The lockup is drawn in `a`, `b` and `ink` — never reversed out of a coloured
  field. Reversing it would make the mark monochrome, and a monochrome
  VibeKoder is not a VibeKoder.
- A **fixed** scheme stop, never an animated one. See PALETTE.md §6.
- Dark mode is not an afterthought: `paper` becomes a tinted near-black and the
  mark's `INK` slot becomes near-white, while `a` and `b` stay exactly as they
  are. A vivid mark on near-black is the best-looking thing in the system.

## 5. Carrying the colour into the application

A splash screen that does not match the window behind it is worse than no
splash screen. `VkSplashScreen::windowPalette()` returns a `QPalette` built from
the same `Scheme`:

```cpp
// One line per application, and the only place the colour is decided.
static const char *const kSchemeKey = "azure";

const VkBrand::SchemeInfo info = VkBrand::schemeByKey(
    QString::fromLatin1(kSchemeKey));
auto *splash = new VkBrand::VkSplashScreen(
    {QStringLiteral("DirectDAV"),
     QStringLiteral("Calendar and contacts, over WebDAV"),
     QStringLiteral("1.4.2"),
     QString(),
     info.key});
splash->show();

mainWindow->setPalette(VkBrand::VkSplashScreen::windowPalette(
    splash->scheme(), dark));
mainWindow->show();
splash->finish(&mainWindow);
```

For the applications with a mode tab bar down the side — AkwaintNext, DirectDAV,
and any that grow one — the rule is the same and is the only rule:

| Element | Use |
|---|---|
| Tab bar background | `paper` |
| Selected tab background | `plate` |
| Selected tab indicator | `a`, 3 px |
| Unselected tab label | `ink` at 60% |
| Selected tab label | `ink` at 100% |
| Hover | `plate` at 60% |

No hard-coded colour anywhere in the widget. If an application needs a colour
that is not in the scheme, the scheme is wrong, not the widget.

## 6. Adoption

Per application, in order:

1. `git submodule add` or vendor `libvkbrand`, link it, add `Qt6::Svg`.
2. Assign the application a `schemeKey` from the eight in PALETTE.md §5, in
   one constant in `main.cpp`.
3. Construct `VkSplashScreen`, `show()`, and `finish()` on the main window.
4. Apply `windowPalette()` to the main window.
5. Apply the §5 table to the tab bar, if it has one.
6. Generate the application icon from `assets/logo/appicon.svg` in its own
   scheme — see [ICONS.md](ICONS.md).

Nothing else is required. An application that does steps 1–3 is recognisably a
VibeKoder application; an application that does all six is recognisably itself.

## 7. Open

- The per-application `schemeKey` assignments are not made yet.
  `docs/open-questions.md` has the list and the reasoning needed.
- Whether the mark's `INK` slot should ever pick up the accent hue for the
  `.ca` superscript. Currently always ink.
- Whether applications that ship their own palette should be restyled at all —
  some may have colour identities worth keeping, in which case they take a stop
  and keep it.