// Prints every scheme the engine can produce, in a fixed order and format.
//
// The JavaScript port prints the same lines; tools/check-parity.sh diffs them.
// Any drift between the two implementations shows up as a diff, not as a
// colour that is subtly wrong on one platform.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/dither.h"
#include "vkbrand/oklch.h"
#include "vkbrand/palette.h"

#include <QImage>
#include <QTextStream>

using namespace VkBrand;

namespace
{
void dumpScheme(QTextStream &out, double theta, bool dark)
{
    const Scheme s = Scheme::at(theta, dark);
    out << QStringLiteral("scheme %1 %2 %3 %4 %5 %6 %7 %8 %9 %10\n")
               .arg(theta, 0, 'f', 4)
               .arg(dark ? QStringLiteral("dark") : QStringLiteral("light"))
               .arg(s.a, s.b, s.ink, s.paper, s.plate, s.onAccent)
               .arg(Ok::contrastRatio(s.ink, s.paper), 0, 'f', 6)
               .arg(Ok::contrastRatio(s.onAccent, s.a), 0, 'f', 6);
}
} // namespace

int main()
{
    QTextStream out(stdout);

    // Round trip: parsing a hex and rendering it back must be the identity.
    for (const QString &hex : {QStringLiteral("#d35f8d"), QStringLiteral("#00ccff"),
                               QStringLiteral("#000000"), QStringLiteral("#ffffff"),
                               QStringLiteral("#808080"), QStringLiteral("#123456")}) {
        const Oklch c = Ok::fromHex(hex);
        out << QStringLiteral("roundtrip %1 %2 %3 %4\n")
                   .arg(hex, Ok::toHex(c.L, c.C, c.H))
                   .arg(c.L, 0, 'f', 6)
                   .arg(c.H, 0, 'f', 6);
    }

    // The whole hue circle at a resolution fine enough to catch a bisection
    // that differs by one step, at both theme polarities.
    for (int i = 0; i < 48; ++i) {
        const double theta = i * 7.5;
        dumpScheme(out, theta, false);
        dumpScheme(out, theta, true);
    }

    // The eight family stops, in the order the API returns them.
    const auto all = schemes();
    for (const SchemeInfo &info : all) {
        out << QStringLiteral("named %1 %2 %3\n")
                   .arg(info.key, info.label)
                   .arg(info.theta, 0, 'f', 4);
    }

    // Negative and oversized clocks, because thetaAt is called with whatever
    // the caller's monotonic clock happens to be on the day.
    for (qint64 ms : {qint64(0), qint64(1), qint64(15000), qint64(59999),
                      qint64(60000), qint64(119999), qint64(120000),
                      qint64(-1), qint64(-60000), qint64(-120001),
                      qint64(86400000LL * 3 + 4321)}) {
        out << QStringLiteral("thetaat %1 %2\n").arg(ms).arg(thetaAt(ms), 0, 'f', 6);
    }

    // The dithered accent bars: the same raw pixels the JavaScript port
    // prints, as RGB, so the error diffusion itself is diffed and not just
    // the palette.  One line per palette size; see docs/DITHER.md.
    {
        const Scheme canonical = Scheme::at(0.0, false);
        for (const int size : {2, 3, 4}) {
            const QImage img = ditherRamp(24, 4, schemePalette(canonical, size),
                                          QColor(canonical.a), QColor(canonical.b));
            QString hex;
            hex.reserve(24 * 4 * 6);
            for (int y = 0; y < img.height(); ++y) {
                const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    for (int c = 0; c < 3; ++c) {
                        const int v = (line[x] >> (16 - 8 * c)) & 0xff;
                        hex += QString::number(v, 16).rightJustified(2, QChar('0'));
                    }
                }
            }
            out << QStringLiteral("dither %1 24 4 %2\n").arg(size).arg(hex);
        }

        // The scroll band: its background colour, its gradient stops, its
        // palette, and the pixels of a 32x4 patch.  This is what the splash
        // animates, so it has to be the same on both sides to the last byte.
        const auto hexOf = [](const DitherColor &c) {
            const auto part = [](double v) {
                return QString::number(qRound(v), 16).rightJustified(2, QChar('0'));
            };
            return part(c.r) + part(c.g) + part(c.b);
        };
        out << QStringLiteral("wash %1\n").arg(hexOf(backgroundWash(canonical)));

        QString stopsText;
        for (const DitherStop &s : scrollBandStops(canonical)) {
            if (!stopsText.isEmpty()) {
                stopsText += QLatin1Char(' ');
            }
            stopsText += QStringLiteral("%1:%2")
                             .arg(s.t, 0, 'f', 3)
                             .arg(hexOf(s.rgb));
        }
        out << QStringLiteral("bandstops %1\n").arg(stopsText);

        for (const int size : {2, 3, 4}) {
            QString paletteText;
            for (const DitherColor &c : scrollBandPalette(canonical, size)) {
                if (!paletteText.isEmpty()) {
                    paletteText += QLatin1Char(' ');
                }
                paletteText += hexOf(c);
            }
            out << QStringLiteral("bandpalette %1 %2\n").arg(size).arg(paletteText);

            // ditherStops, not ditherBand: this program has no
            // QGuiApplication, so it cannot construct a QPixmap.
            const QImage img = ditherStops(32, 4, scrollBandPalette(canonical, size),
                                           scrollBandStops(canonical));
            QString hex;
            hex.reserve(32 * 4 * 6);
            for (int y = 0; y < img.height(); ++y) {
                const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    for (int c = 0; c < 3; ++c) {
                        const int v = (line[x] >> (16 - 8 * c)) & 0xff;
                        hex += QString::number(v, 16).rightJustified(2, QChar('0'));
                    }
                }
            }
            out << QStringLiteral("band %1 32 4 %2\n").arg(size).arg(hex);
        }
    }

    out.flush();
    return 0;
}