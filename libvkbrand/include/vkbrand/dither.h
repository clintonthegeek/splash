// The dithered accent bars — C++ port of web/dither.js.
//
// The two accent rules on the splash screen are not smooth gradients.  They
// are dithered: a small palette of the scheme's own colours, mixed by
// Floyd-Steinberg error diffusion, so the bar reads as pixels rather than as
// a wash of colour.  docs/DITHER.md is the normative description; this port
// and the JavaScript one are diffed by tools/check-parity.sh, so the bar in
// the application and the bar on the website are the same pixels.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QColor>
#include <QImage>
#include <QPixmap>

namespace VkBrand
{

/**
 * One colour a dithered bar may choose between, at the precision the error
 * diffusion runs at: gamma-encoded sRGB channels.  An entry may be a half
 * value on a channel — the 3-colour palette's middle entry is the exact
 * midpoint of `a` and `b`, and `mix` of two 8-bit values does not have to
 * land on a whole number.  Rounding it to QColor's 8-bit precision changes
 * the squared distances and so changes which entry the diffusion picks, so
 * the half value is kept here and only rounded when the bar is written out
 * (half up, which is what the JavaScript's Uint8ClampedArray does).
 */
struct DitherColor
{
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;

    DitherColor() = default;
    DitherColor(double red, double green, double blue) : r(red), g(green), b(blue) {}
    /// From a QColor, whose 8-bit channels are already whole numbers.
    explicit DitherColor(const QColor &c)
        : r(c.red()), g(c.green()), b(c.blue()) {}
};

/// The colours a dithered bar may choose between.
using DitherPalette = QList<DitherColor>;

/**
 * Floyd-Steinberg error diffusion of a left-to-right ramp, at device
 * resolution.  See docs/DITHER.md.
 *
 * The target at each column is the linear sRGB interpolation between `from`
 * and `to`, in gamma-encoded space; the error is carried in the same space.
 * Every output pixel is one of the palette entries, exactly as stored.
 * Deterministic: no random numbers, no time dependence, a fixed scan order.
 *
 * @param widthPx   bar width in device pixels
 * @param heightPx  bar height in device pixels
 * @param palette   the colours the dither may choose between
 * @param from      the colour at the left edge of the ramp
 * @param to        the colour at the right edge of the ramp
 */
QImage ditherRamp(int widthPx, int heightPx, const DitherPalette &palette,
                  const QColor &from, const QColor &to);

/** One colour on a piecewise-linear path.  `t` is 0..1 along the bar. */
struct DitherStop
{
    qreal t = 0.0;
    DitherColor rgb;
};

/**
 * Floyd-Steinberg error diffusion of a piecewise-linear colour path.
 *
 * The stops are joined by straight lines in gamma-encoded sRGB, so a path that
 * returns to where it started has no seam anywhere in it.  That is what the
 * scroll band needs: a two-stop ramp could only produce
 * background -> A -> B -> A -> background as two ramps butted together, with a
 * hard edge in the middle.
 *
 * The stops must be in ascending `t`; the first should start at 0 and the last
 * should end at 1.
 */
QImage ditherStops(int widthPx, int heightPx, const DitherPalette &palette,
                   const QList<DitherStop> &stops);

/**
 * The palette a bar is dithered from, for a given number of colours.
 *
 * The palette is `size` evenly spaced levels of the a -> b ramp, in
 * gamma-encoded space - the same ramp the smooth gradient had, quantised.
 *
 *   2  a, b
 *   3  a, mix(a, b, 0.5), b
 *   4  a, mix(a, b, 1/3), mix(a, b, 2/3), b
 *
 * Any other size is warned about and read as 2.
 */
DitherPalette schemePalette(const Scheme &scheme, int size);

/**
 * The bar for a scheme, rasterised at device resolution.  `widthPx` and
 * `heightPx` are device pixels; the returned pixmap carries
 * `devicePixelRatio`, so drawing it at the layout rectangle gives
 * single-device-pixel dots on a HiDPI screen.
 */
QPixmap ditherBar(const Scheme &scheme, int widthPx, int heightPx, int size,
                  qreal devicePixelRatio);

// --- the scroll bar ---------------------------------------------------------

/// How much accent is laid over `paper` to warm the background.  Here rather
/// than in the splash widget because the scroll band's ends have to be this
/// exact colour, or the band pops into view instead of arriving.
constexpr qreal kWashAlpha = 0.11;

/**
 * The colour the splash's background is at the point the band sits on: the 45°
 * wash of the two accents over `paper`, sampled at its midpoint.  The band
 * starts and ends in it, so it leaves and re-enters the page without an edge.
 */
DitherColor backgroundWash(const Scheme &scheme);

/**
 * The scroll band's gradient: background -> A -> B -> A -> background.
 *
 * One swell, not two cycles.  Two cycles put an abrupt B-against-A seam in the
 * middle of the band; a path that returns to where it started has no seam
 * anywhere, and its ends are already the background colour, so the band fades
 * in and out of the splash rather than sliding over it.
 */
QList<DitherStop> scrollBandStops(const Scheme &scheme);

/**
 * The palette the scroll band is dithered from: the background colour, then
 * the scheme's `size` ramp levels.  The background entry is not optional - a
 * palette without it could only render the band's ends as a speckle of the two
 * accents, which is the opposite of fading into the page.
 */
DitherPalette scrollBandPalette(const Scheme &scheme, int size);

/** The band, rasterised at device resolution. */
QPixmap ditherBand(const Scheme &scheme, int widthPx, int heightPx, int size,
                   qreal devicePixelRatio);

} // namespace VkBrand
