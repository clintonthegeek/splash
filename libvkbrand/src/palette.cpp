// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/palette.h"

#include <QtGlobal>

namespace VkBrand
{

namespace
{
// Measured from assets/logo/vibekoder.svg.  Five decimals round-trip both
// anchors to their exact source hex.
constexpr Oklch kAnchorA{0.64109, 0.15356, 357.434}; // #d35f8d
constexpr Oklch kAnchorB{0.78556, 0.14788, 224.270}; // #00ccff

// Ink and paper carry a whisper of the scheme hue, so a splash screen never
// looks like a grey box with a coloured logo dropped into it.
constexpr Oklch kInkLight{0.28, 0.02, 0.0};
constexpr Oklch kInkDark{0.97, 0.01, 0.0};
constexpr Oklch kPaperLight{0.985, 0.006, 0.0};
constexpr Oklch kPaperDark{0.18, 0.02, 0.0};
constexpr Oklch kPlateLight{0.94, 0.022, 0.0};
constexpr Oklch kPlateDark{0.26, 0.03, 0.0};
} // namespace

Scheme Scheme::at(double theta, bool dark)
{
    const double h = kAnchorA.H + theta;
    const Oklch ink = dark ? kInkDark : kInkLight;
    const Oklch paper = dark ? kPaperDark : kPaperLight;
    const Oklch plate = dark ? kPlateDark : kPlateLight;

    Scheme s;
    s.theta = theta;
    s.hue = h;
    s.a = Ok::toHex(kAnchorA.L, kAnchorA.C, h);
    s.b = Ok::toHex(kAnchorB.L, kAnchorB.C, h + (kAnchorB.H - kAnchorA.H));
    s.ink = Ok::toHex(ink.L, ink.C, h);
    s.paper = Ok::toHex(paper.L, paper.C, h);
    s.plate = Ok::toHex(plate.L, plate.C, h);
    s.onAccent = Ok::contrastRatio(s.a, QStringLiteral("#ffffff"))
            >= Ok::contrastRatio(s.a, QStringLiteral("#000000"))
        ? QStringLiteral("#ffffff")
        : QStringLiteral("#000000");
    return s;
}

QList<SchemeInfo> schemes()
{
    return {
        {QStringLiteral("canonical"), QStringLiteral("Canonical"), 0.0},
        {QStringLiteral("ember"), QStringLiteral("Ember"), 45.0},
        {QStringLiteral("lime"), QStringLiteral("Lime"), 90.0},
        {QStringLiteral("jade"), QStringLiteral("Jade"), 135.0},
        {QStringLiteral("azure"), QStringLiteral("Azure"), 180.0},
        {QStringLiteral("violet"), QStringLiteral("Violet"), 225.0},
        {QStringLiteral("magenta"), QStringLiteral("Magenta"), 270.0},
        {QStringLiteral("coral"), QStringLiteral("Coral"), 315.0},
    };
}

SchemeInfo schemeByKey(const QString &key)
{
    const auto all = schemes();
    for (const SchemeInfo &s : all) {
        if (s.key == key) {
            return s;
        }
    }
    return all.first();
}

double thetaAt(qint64 ms)
{
    const qint64 t = ((ms % kRotationPeriodMs) + kRotationPeriodMs) % kRotationPeriodMs;
    return double(t) / double(kRotationPeriodMs) * 360.0;
}

QString renderLogo(const QString &templateSvg, const Scheme &scheme)
{
    QString out = templateSvg;
    out.replace(QStringLiteral("{{A}}"), scheme.a);
    out.replace(QStringLiteral("{{B}}"), scheme.b);
    out.replace(QStringLiteral("{{INK}}"), scheme.ink);
    return out;
}

} // namespace VkBrand