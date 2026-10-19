# Icons: which pack, and why

## The problem

Linux prescribes an icon scheme. `hicolor`, `Adwaita`, `breeze`, `Papirus` are
all installed, `Qt` follows `QIcon::setThemeSearchPaths`, and a KF6 or Qt6
application on Linux gets icons for free without shipping anything.

Windows does not. macOS barely does. A Windows installer therefore has to carry
an entire freedesktop icon theme — thousands of SVG files — or the application
shows generic glyphs for every toolbar button it has. That is the gap this
decision has to close.

## The candidates

| Theme | Licence | Verdict |
|---|---|---|
| **Breeze** (KDE) | `LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL` | **Bundle it** |
| Adwaita (GNOME) | `LGPL-3.0-or-later OR CC-BY-SA-4.0` | Fallback; do not bundle |
| Papirus | `GPL-3.0-or-later` | Do not bundle |
| hicolor | CC0 / PD | Floor only, contains nothing useful |

Sources: the KDE Community licensing policy states that icons in the
`breeze-icons` theme "must be licenced under the `LGPL-3.0-only OR
LicenseRef-KDE-Accepted-LGPL`"; the Papirus repository is GPL-3.0; the Adwaita
repository is LGPL-3.0-or-later with CC-BY-SA relicensing.

## The decision

**Bundle Breeze on platforms that prescribe nothing. Defer to the platform
everywhere else.**

```cpp
// Linux and any other freedesktop system: use whatever the user has chosen,
// and do not bundle anything at all.
#ifdef Q_OS_UNIX
    QIcon::setThemeName(qEnvironmentVariable("QT_ICON_THEME",
                                             QStringLiteral("breeze")));
// Windows and macOS: ship our own copy inside the application directory.
#else
    QIcon::setThemeName(QStringLiteral("vk-breeze"));
    QIcon::setThemeSearchPaths({appDir + QStringLiteral("/icons")});
#endif
```

Why Breeze and not the others:

- **It matches the family.** These are KF6 applications. Breeze is what KDE
  ships, so an icon in DirectDAV on Linux and the same icon in DirectDAV on
  Windows are the same drawing. Adwaita on Windows would make the Windows build
  look like a different application.
- **It is copyleft-permissive, not copyleft-strong.** LGPL lets us redistribute
  the theme inside an installer, including inside a GPL-3 application, without
  the theme's licence reaching the application source. Papirus's GPL-3.0 does
  not: shipping a GPL-3 icon theme in an installer for an LGPL-2.1 application
  is a licence problem with no upside, and every application in this family is
  not GPL-3.
- **It is already everywhere.** It is installed on this machine, on every KDE
  system, and in the KDE neon images. Adwaita is the better fallback on GNOME,
  which is where it already is — no reason to bundle what is already there.

## Obligations when bundling

These are real and cheap to satisfy:

1. Ship `COPYING.LIB` / the LGPL text and the KDE licensing-policy reference
   inside the installer's licence directory, alongside the application's own.
2. **Do not modify the icon files.** Unmodified LGPL redistribution of a data
   theme is straightforward; modified artwork invites the question of whether
   the result is a derived work. If an icon genuinely has to change, it belongs
   in the application's own theme, not in a patched copy of Breeze.
3. **Install it under its own theme name.** A copy called `vk-breeze` with
   `Name=Breeze` inside it is registered by the icon theme system, is
   discoverable, and can be overridden by the user. Do not install it as
   `hicolor` and do not silently make it the system default — a user who has
   chosen Papirus on Windows still gets Papirus.
4. Keep the `index.theme` inheritance chain intact; KDE applications read
   ` breeze-dark` for dark mode by convention.

## Application icons

Every application still needs its own icon, and every one of them should be
recognisably from the same family:

- Start from `assets/logo/appicon.svg` — the mark reversed out of the brand
  gradient on a rounded square.
- Keep the plate in the application's own scheme, so the taskbar shows the same
  colour as the splash screen and the tab bar.
- Ship `hicolor` PNG fallbacks at 16/24/32/48/64/128/256 and 512 so that
  anything which ignores SVG still shows a mark.
- Ship a `.ico` and an `.icns` for Windows and macOS respectively; both can be
  produced from the same SVG by `tools/make_assets.py` plus `rsvg-convert` and
  `icoutils`, once the per-application icons exist.

Nothing here has been generated for the individual applications yet — see
`docs/open-questions.md`.