// The dithered accent bars — C++ port of web/dither.js.
//
// docs/DITHER.md is the normative description; web/dither.js is the reference
// implementation.  tools/check-parity.sh diffs a 24x4 patch of this engine's
// pixels against the JavaScript's, so the two ports must agree byte for byte.
// In particular the error is accumulated in double, never rounded, and the
// palette choice is made per pixel, not per channel.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/dither.h"

#include <QDebug>

#include <algorithm>
#include <array>
#include <limits>
#include <vector>

namespace VkBrand
{

namespace
{

/// The published 8-bit value of a palette channel: clamped, rounded half up —
/// what the reference implementation's Uint8ClampedArray does when it writes
/// a palette entry out.
int chosenToByte(double v)
{
    if (v < 0.0) {
        return 0;
    }
    if (v > 255.0) {
        return 255;
    }
    return int(v + 0.5);
}

} // namespace

QImage ditherRamp(int widthPx, int heightPx, const DitherPalette &palette,
                  const QColor &from, const QColor &to)
{
    return ditherStops(widthPx, heightPx, palette,
                       {{0.0, DitherColor(from)}, {1.0, DitherColor(to)}});
}

QImage ditherStops(int widthPx, int heightPx, const DitherPalette &palette,
                   const QList<DitherStop> &stops)
{
    if (widthPx <= 0 || heightPx <= 0) {
        return QImage();
    }
    QImage out(widthPx, heightPx, QImage::Format_ARGB32);
    if (palette.isEmpty() || stops.isEmpty()) {
        out.fill(0);
        return out;
    }

    // The palette, in the gamma-encoded channels the error diffusion runs in.
    // An entry may be a half value (the 3-colour palette's midpoint); the
    // choice is per pixel, so the channels travel together.
    std::vector<std::array<double, 3>> pal;
    pal.reserve(palette.size());
    for (const DitherColor &c : palette) {
        pal.push_back({c.r, c.g, c.b});
    }

    // Per-column target, so the path is walked once rather than per row.  t
    // increases with x, so the segment index only ever advances and this stays
    // linear in the width.
    std::vector<double> target(size_t(widthPx) * 3);
    {
        int index = 0;
        for (int x = 0; x < widthPx; ++x) {
            const double t = widthPx > 1 ? x / double(widthPx - 1) : 0.0;
            while (index + 2 < stops.size() && t > stops.at(index + 1).t) {
                ++index;
            }
            const DitherStop &s0 = stops.at(index);
            const DitherStop &s1 = stops.at(qMin(index + 1, stops.size() - 1));
            const double span = s1.t - s0.t;
            const double u = span > 0.0 ? qBound(0.0, (t - s0.t) / span, 1.0) : 0.0;
            target[size_t(x) * 3 + 0] = s0.rgb.r + (s1.rgb.r - s0.rgb.r) * u;
            target[size_t(x) * 3 + 1] = s0.rgb.g + (s1.rgb.g - s0.rgb.g) * u;
            target[size_t(x) * 3 + 2] = s0.rgb.b + (s1.rgb.b - s0.rgb.b) * u;
        }
    }

    // Two rows of accumulated error.  The current row receives the 7/16 pushed
    // sideways; the next row receives the rest.
    std::vector<double> errCur(size_t(widthPx) * 3, 0.0);
    std::vector<double> errNext(size_t(widthPx) * 3, 0.0);

    for (int y = 0; y < heightPx; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < widthPx; ++x) {
            const size_t i = size_t(x) * 3;
            const double t0 = target[i] + errCur[i];
            const double t1 = target[i + 1] + errCur[i + 1];
            const double t2 = target[i + 2] + errCur[i + 2];
            // The accumulated error for this column has been consumed.
            // Leaving it in place double-counts it and the pattern acquires a
            // diagonal bias.
            errCur[i] = 0.0;
            errCur[i + 1] = 0.0;
            errCur[i + 2] = 0.0;

            // Nearest palette entry, squared Euclidean distance in
            // gamma-encoded sRGB, chosen for the pixel as a whole.
            size_t best = 0;
            double bestDist = std::numeric_limits<double>::infinity();
            for (size_t p = 0; p < pal.size(); ++p) {
                const double dr = t0 - pal[p][0];
                const double dg = t1 - pal[p][1];
                const double db = t2 - pal[p][2];
                const double d = dr * dr + dg * dg + db * db;
                if (d < bestDist) {
                    bestDist = d;
                    best = p;
                }
            }
            const std::array<double, 3> &chosen = pal[best];
            line[x] = qRgb(chosenToByte(chosen[0]), chosenToByte(chosen[1]), chosenToByte(chosen[2]));

            // The residual, diffused.  7/16 to the right, 3/16 down-left,
            // 5/16 straight down, 1/16 down-right.  Contributions that would
            // fall outside the bar are discarded.
            const double er = t0 - chosen[0];
            const double eg = t1 - chosen[1];
            const double eb = t2 - chosen[2];
            if (x + 1 < widthPx) {
                errCur[i + 3] += er * (7.0 / 16.0);
                errCur[i + 4] += eg * (7.0 / 16.0);
                errCur[i + 5] += eb * (7.0 / 16.0);
                errNext[i + 3] += er * (1.0 / 16.0);
                errNext[i + 4] += eg * (1.0 / 16.0);
                errNext[i + 5] += eb * (1.0 / 16.0);
            }
            if (x > 0) {
                errNext[i - 3] += er * (3.0 / 16.0);
                errNext[i - 2] += eg * (3.0 / 16.0);
                errNext[i - 1] += eb * (3.0 / 16.0);
            }
            errNext[i] += er * (5.0 / 16.0);
            errNext[i + 1] += eg * (5.0 / 16.0);
            errNext[i + 2] += eb * (5.0 / 16.0);
        }
        errCur.swap(errNext);
        std::fill(errNext.begin(), errNext.end(), 0.0);
    }

    return out;
}

DitherPalette schemePalette(const Scheme &scheme, int size)
{
    const DitherColor a(QColor(scheme.a));
    const DitherColor b(QColor(scheme.b));
    if (size < 2 || size > 4) {
        qWarning() << "schemePalette: unsupported palette size" << size
                   << "- using 2";
        return {a, b};
    }
    // The palette is `size` evenly spaced levels of the a -> b ramp, in
    // gamma-encoded space - the same ramp the smooth gradient had, quantised.
    //
    // The levels are kept at full precision: see DitherColor.  For three
    // colours the middle entry is exactly the colour the smooth gradient had
    // at its midpoint, and rounding it to eight bits changes the squared
    // distances and so changes which entry the diffusion picks.
    DitherPalette palette;
    palette.reserve(size);
    for (int i = 0; i < size; ++i) {
        const double t = double(i) / double(size - 1);
        palette.append(DitherColor(a.r + (b.r - a.r) * t,
                                   a.g + (b.g - a.g) * t,
                                   a.b + (b.b - a.b) * t));
    }
    return palette;
}

QPixmap ditherBar(const Scheme &scheme, int widthPx, int heightPx, int size,
                  qreal devicePixelRatio)
{
    const QImage img = ditherRamp(widthPx, heightPx, schemePalette(scheme, size),
                                  QColor(scheme.a), QColor(scheme.b));
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(devicePixelRatio);
    return pm;
}

// --- the scroll bar ---------------------------------------------------------

namespace
{
/// `tint` laid over `base` at `alpha`, per channel, gamma-encoded.
DitherColor over(const DitherColor &base, const DitherColor &tint, qreal alpha)
{
    return DitherColor(base.r + (tint.r - base.r) * alpha,
                       base.g + (tint.g - base.g) * alpha,
                       base.b + (tint.b - base.b) * alpha);
}

DitherColor mix(const DitherColor &a, const DitherColor &b, qreal t)
{
    return DitherColor(a.r + (b.r - a.r) * t,
                       a.g + (b.g - a.g) * t,
                       a.b + (b.b - a.b) * t);
}
} // namespace

DitherColor backgroundWash(const Scheme &scheme)
{
    const DitherColor a(QColor(scheme.a));
    const DitherColor b(QColor(scheme.b));
    const DitherColor paper(QColor(scheme.paper));
    return over(paper, mix(a, b, 0.5), kWashAlpha);
}

QList<DitherStop> scrollBandStops(const Scheme &scheme)
{
    const DitherColor wash = backgroundWash(scheme);
    const DitherColor a(QColor(scheme.a));
    const DitherColor b(QColor(scheme.b));
    // One swell, not two cycles: see the header for why.
    return {
        {0.0, wash},
        {0.25, a},
        {0.5, b},
        {0.75, a},
        {1.0, wash},
    };
}

DitherPalette scrollBandPalette(const Scheme &scheme, int size)
{
    DitherPalette palette;
    // The background first, and not optional: a palette without it could only
    // render the band's ends as a speckle of the two accents, which is the
    // opposite of fading into the page.
    palette.append(backgroundWash(scheme));
    palette.append(schemePalette(scheme, size));
    return palette;
}

QPixmap ditherBand(const Scheme &scheme, int widthPx, int heightPx, int size,
                   qreal devicePixelRatio)
{
    const QImage img = ditherStops(widthPx, heightPx,
                                   scrollBandPalette(scheme, size),
                                   scrollBandStops(scheme));
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(devicePixelRatio);
    return pm;
}

} // namespace VkBrand
