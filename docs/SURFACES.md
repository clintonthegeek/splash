# The other branded surfaces

Three places where a vibekoder.ca application shows itself to the user, beyond
the splash screen: the **welcome page**, the **about dialog**, and the
**application window's own chrome**. The splash screen is documented in
[LAYOUTS.md](LAYOUTS.md); the colour system is in [PALETTE.md](PALETTE.md).

The rule for all of them is the same as for the splash: **the accent colours
are graphics, never text**, and the background is always `paper`.

---

## 1. The welcome page

Most of the family's applications open on a welcome page: the application's
name, and a list of the things the user was last doing. DirectDAV lists
calendars and address books, QtHugo lists sites, a document editor lists
files. It is a working surface, not a splash, and it is on screen for a long
time — so it carries more of the branding than the splash does, and it has to
be readable rather than merely branded.

It has two branded parts and one themed part.

### 1.1 `VkWelcomeHeader`

A band across the top of the page, `H` tall, filled with `paper` over the 11%
wash, exactly as the splash background is.

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃▓  ██ ViB  KODER.ca            DirectDAV    ┃
┃▓  Calendar and contacts, over WebDAV       ┃
┃▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃
└─────────────────────────────────────────┘
```

- The lockup at the left, 20% of the header's height, with a 4% of H margin.
- The application name at the right, 5.5% of H, Cantarell DemiBold, `ink`,
  right aligned. The tagline beneath it at 3% of H, `ink` at 70%, right
  aligned. If there is no tagline, the name sits on the header's centre line.
- A dithered rule along the bottom of the header, full bleed, at full accent
  strength — the same bar the splash uses.
- An optional vertical dithered strip down the left edge, 4 device pixels
  wide, as in the `Stack` layout.

```cpp
auto *header = new VkBrand::VkWelcomeHeader(info, parent);
header->setScheme(scheme);
header->setDark(dark);
```

### 1.2 The recent list

The list itself is not a branded widget — it is the application's own list
view, and it must keep whatever behaviour the application already has. What is
branded is its **appearance**, and the rule is the same one that governs the
tab bars in `DESIGN.md` §5:

| Element | Use |
|---|---|
| List background | `paper` |
| Header row text | `ink` at 55%, 0.5px letter spacing |
| Row text | `ink` |
| Secondary text (path, size, date) | `ink` at 60% |
| Row hover | `plate` |
| Row selected | `a`, with `onAccent` text |
| Selected row marker | a 3px `a` bar at the left edge, when the selection is not a full-row fill |
| Separator between rows | `ink` at 10% |

The selected row is a full accent fill, not a tinted one, because a tint of
`a` over `paper` is neither legible as `ink` nor as `onAccent` — it is a
third colour, and the eye cannot tell whether it is selected. This is the same
reason the splash text is never set on a wash.

### 1.3 The empty state

A welcome page with nothing in it yet is a page that has failed. It gets:

- The `Ghost` ornament from `LAYOUTS.md` §4, at the larger scale the welcome
  page allows.
- A single line of `ink` at 70%, centred, saying what to do: "No recent
  files" is a status, not an invitation.

## 2. The about dialog

KDE's `KAboutApplicationDialog` is a good dialog and nobody should reinvent
it. What should not survive is its appearance: the standard KDE about box is
generic, and the family wants twenty applications that look like they belong
together. So the dialog keeps KDE's structure and behaviour and takes the
family's skin.

`VkBrand::VkAboutDialog` is that skin. It is a `QDialog`, it is themed from
a `Scheme`, and it has three parts:

### 2.1 The header

```
┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓
┃  ██  DirectDAV                             ┃
┃     1.4.2 · build 7f3c1a9                  ┃
┃▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░  ┃
└─────────────────────────────────────────┘
```

- The application's own icon at 32×32, in a rounded square filled with the
  `a`→`b` gradient, with the symbol reversed out of it. Until per-application
  icons exist, the family mark is used.
- The application name at 7% of the dialog's height, Cantarell DemiBold.
- The version and build line beneath it at 3.2% of the height, `ink` at 70%.
- A dithered rule along the bottom of the header, full bleed.

### 2.2 The body

A short description of what the application is, in `ink` at 85%, and then
whatever sections the application has:

- **Credits** — a list of people and projects, `ink` at 85%, names in
  `ink` at 100%.
- **Licence** — the licence text in the platform's fixed-width font, `ink` at
  80%. Never the application's own font: licence text is read, not designed.

### 2.3 The footer

- The `VibeKoder.ca` mark, small, at the left, in `a` and `b`.
- "A vibekoder.ca application" beneath it, `ink` at 60%, 3% of the height.
- The website link on the right, in `a`, clickable.
- A Close button, in the platform's own style but with the scheme's colours:
  `plate` background, `ink` text, `a` when focused.

### 2.4 What it does not do

- It does not replace `KAboutApplicationDialog`. Where the family wants KDE's
  dialog — for its component list, its translation credits, its link handling —
  it should keep it and theme the parts that can be themed. `VkAboutDialog`
  is for applications that want the family look outright.
- It does not show a picture of the developers. This is a desktop application,
  not a mobile one.

## 3. Window chrome

The window that opens behind the splash carries the same scheme, through
`VkSplashScreen::windowPalette()`. The tab-bar rules are in `DESIGN.md` §5 and
apply unchanged.

The one thing that is different on a window, and it is the same reason the
splash text is never set on a wash: a window is a working surface. The accent
colour is for the selected tab, the focus ring, the progress bar and the
find-highlight. Everything else is `paper`, `plate` and `ink`.

## 4. Light and dark

Every surface here follows the application's own setting, which is either
independent of the desktop or tracks it. The setting has to be in one place
per application, and it has to be the same setting the splash screen and the
welcome page read, or the application will change theme in the middle of
showing itself.

The recommendation, and the one the family should use: **the setting lives in
the application, and the splash screen asks the application for it** rather
than reading `QGuiApplication::styleHints()->colorScheme()` itself. An
application that follows the desktop has already answered the question; an
application that does not has a setting the splash cannot see. Asking is
always right, and it costs one line.

The `QStyleHints::colorScheme()` fallback is available for applications that
have no setting of their own, and it is only a fallback.
