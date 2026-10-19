// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/oklch.h"

#include <QtMath>
#include <algorithm>
#include <cmath>

namespace VkBrand::Ok
{

namespace
{
constexpr double kGammaEps = 1e-6;
// Fixed iteration count, not a convergence test: the JavaScript port must
// agree bit for bit, and 24 halvings of [0, c] is far below one 8-bit step.
constexpr int kGamutSteps = 24;

double clamp01(double v)
{
    return std::clamp(v, 0.0, 1.0);
}

bool fits(double L, double C, double H)
{
    const double rad = qDegreesToRadians(H);
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    oklabToLinear(L, C * std::cos(rad), C * std::sin(rad), &r, &g, &b);
    return r >= -kGammaEps && r <= 1.0 + kGammaEps
        && g >= -kGammaEps && g <= 1.0 + kGammaEps
        && b >= -kGammaEps && b <= 1.0 + kGammaEps;
}

int channel(double linear)
{
    return int(std::round(clamp01(linearToSrgb(linear)) * 255.0));
}
} // namespace

double srgbToLinear(double c)
{
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double linearToSrgb(double c)
{
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
}

void linearToOklab(double r, double g, double b, Oklch *out)
{
    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
    const double l_ = std::cbrt(l);
    const double m_ = std::cbrt(m);
    const double s_ = std::cbrt(s);
    out->L = 0.2104542553 * l_ + 0.793617785 * m_ - 0.0040720468 * s_;
    const double a = 1.9779984951 * l_ - 2.428592205 * m_ + 0.4505937099 * s_;
    const double bb = 0.0259040371 * l_ + 0.7827717662 * m_ - 0.808675766 * s_;
    out->C = std::sqrt(a * a + bb * bb);
    out->H = qRadiansToDegrees(std::atan2(bb, a));
    if (out->H < 0.0) {
        out->H += 360.0;
    }
}

void oklabToLinear(double L, double a, double b, double *red, double *green, double *blue)
{
    const double l_ = L + 0.3963377774 * a + 0.2158037573 * b;
    const double m_ = L - 0.1055613458 * a - 0.0638541728 * b;
    const double s_ = L - 0.0894841775 * a - 1.291485548 * b;
    const double l = l_ * l_ * l_;
    const double m = m_ * m_ * m_;
    const double s = s_ * s_ * s_;
    *red = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    *green = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    *blue = -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s;
}

double gamutMapChroma(double L, double C, double H)
{
    if (C <= 0.0 || fits(L, C, H)) {
        return std::max(0.0, C);
    }
    double lo = 0.0;
    double hi = C;
    for (int i = 0; i < kGamutSteps; ++i) {
        const double mid = (lo + hi) / 2.0;
        if (fits(L, mid, H)) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return lo;
}

QString toHex(double L, double C, double H)
{
    const double c = gamutMapChroma(L, C, H);
    const double rad = qDegreesToRadians(H);
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    oklabToLinear(L, c * std::cos(rad), c * std::sin(rad), &r, &g, &b);
    return QStringLiteral("#%1%2%3")
        .arg(channel(r), 2, 16, QLatin1Char('0'))
        .arg(channel(g), 2, 16, QLatin1Char('0'))
        .arg(channel(b), 2, 16, QLatin1Char('0'));
}

namespace
{
// Accepts "#rrggbb" or "rrggbb", in either case.  Qt's toInt defaults to
// base 10, which silently reads "d3" as zero - hence the explicit 16.
int channel8(QStringView hex, qsizetype offset)
{
    const QStringView pair = hex.mid(offset, 2);
    bool ok = false;
    const int value = pair.toInt(&ok, 16);
    return ok ? value : 0;
}
} // namespace

Oklch fromHex(QStringView hex)
{
    const qsizetype start = hex.startsWith(QLatin1Char('#')) ? 1 : 0;
    Oklch out;
    linearToOklab(srgbToLinear(channel8(hex, start) / 255.0),
                  srgbToLinear(channel8(hex, start + 2) / 255.0),
                  srgbToLinear(channel8(hex, start + 4) / 255.0),
                  &out);
    return out;
}

double contrastRatio(QStringView a, QStringView b)
{
    const auto lum = [](QStringView hex) {
        const qsizetype start = hex.startsWith(QLatin1Char('#')) ? 1 : 0;
        const double r = srgbToLinear(channel8(hex, start) / 255.0);
        const double g = srgbToLinear(channel8(hex, start + 2) / 255.0);
        const double bl = srgbToLinear(channel8(hex, start + 4) / 255.0);
        return 0.2126 * r + 0.7152 * g + 0.0722 * bl;
    };
    const double hi = std::max(lum(a), lum(b));
    const double lo = std::min(lum(a), lum(b));
    return (hi + 0.05) / (lo + 0.05);
}

} // namespace VkBrand::Ok