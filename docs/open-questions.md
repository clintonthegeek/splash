# Open questions

Decisions this laboratory has not yet made, and what each one needs. Nothing
here blocks using the system as it stands — these are the choices that make it
*yours* rather than generic.

## 1. Which application gets which stop

Eight stops, more than eight applications. The assignment has to be made by
someone who knows what the applications are for — a synchronisation client and a
calculator should not share a colour — and it has to be recorded in exactly one
place so it cannot drift.

What is needed: the list of applications that will carry a splash screen, and
for each, one word on what it is. A plausible starting point, to be argued with
rather than adopted:

| Application | Stop | Reasoning to check |
|---|---|---|
| DirectDAV | Azure | the reference application; the calm default |
| AkwaintNext | Jade | |
| Corbomite | Ember | |
| Penelope | Magenta | |
| QtHugo | Violet | |
| Kiln | Lime | |
| Markoff | Coral | |
| WildPalms | Canonical | the fallback, for anything unassigned |

Where the assignment lives: a single table in this file, mirrored into
`libvkbrand/src/palette.cpp` only if it grows past what `SCHEMES` already
provides. Per application, the key is one constant in `main.cpp`.

## 2. Does every application get a splash screen

A splash screen is a claim that an application is worth waiting for. DirectDAV
starting in 400 ms does not want one. Markoff might.

This needs a policy, not a preference. The obvious one: show a splash if and
only if startup takes long enough for its absence to be noticed — which is a
measurement, and the honest way to make it is to instrument startup and find the
number rather than guess it.

## 3. Application icons

`assets/logo/appicon.svg` is the family plate. Every application needs its own:
mark plus something that says what the application is. Whether that something is
a second letterform in the mark's negative space, a distinct glyph in the
`plate` colour, or a per-application silhouette on the gradient is a drawing
problem, not a code problem, and it needs someone who draws.

## 4. Dark mode

The palette has both polarities and the splash screen uses them, but no
application in the family has a dark theme yet. When one does, `paper` and
`plate` are already right; what is undecided is whether to follow the system
(`Qt::ColorScheme`) or to follow the application's own setting.

## 5. The mark at small sizes

At 16 px the two mark colours overlap and the "ViB" reads as a single glyph.
The app icon works at 64 px and above. Below that the mark needs a simplified
cut, and that cut has to be drawn.

## 6. Website integration

`web/` is standalone by design. The live site is a Hugo project at
`~/Sync/VKWebsite/` with its own CSS and no JavaScript, so bringing the rotating
logo there means deciding whether that rule still holds — a reduced-motion
respecting CSS-only hue rotation is possible (`@property` plus
`prefers-reduced-motion`), but it is a different implementation from
`web/palette.js` and therefore a third thing to keep in sync.

## 7. Where the family stops

Eight is a guess. It divides the hue circle evenly, which is tidy and means any
two applications are a whole number of steps apart. It is also more colours
than any one person will remember, which defeats the point of a family. If in
practice nobody can tell Jade from Jade-adjacent, the answer is four stops.

## 8. Which dither palette the family uses

The accent bars are dithered, and the palette can be 2, 3 or 4 colours of the
`a`→`b` ramp. All three work; see [DITHER.md](DITHER.md) §3 for the pixel
counts.

The evidence points at 2: it is the only palette whose bar is made purely of
the mark's own two colours, and its transition is a continuous density rather
than the banded zones that 3 and 4 produce. The 3-colour middle entry takes
half the bar, which is a third of the ramp painted flat with a seam at each
end.

What is needed: a decision, and one number changed in one place — the family
default in `libvkbrand` and in the web lab. The lab has a three-way control
and `splashlab --dither 2|3|4` so the choice can be made by looking.