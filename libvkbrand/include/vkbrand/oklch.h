// VibeKoder colour primitives — C++ port of web/palette.js.
//
// The two files are one algorithm.  tools/check-parity.sh runs both over the
// same inputs and fails on any difference, so this side must use the exact
// operations the JS side uses: std::cbrt for the cube root (not pow), a fixed
// 24-step bisection for gamut mapping (not a convergence test), and std::round
// on values already clamped to [0, 1] so that half-up and half-away-from-zero
// cannot disagree.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QString>
#include <QStringView>

namespace VkBrand
{

/** A colour in OKLCh: perceptual lightness, chroma, hue in degrees [0, 360). */
struct Oklch
{
    double L = 0.0;
    double C = 0.0;
    double H = 0.0;
};

namespace Ok
{

/** IEC 61966-2-1 transfer function, both directions. */
double srgbToLinear(double c);
double linearToSrgb(double c);

/** Björn Ottosson's OKLab matrices. r/g/b are linear, not gamma-encoded. */
void linearToOklab(double r, double g, double b, Oklch *out);
void oklabToLinear(double L, double a, double b, double *red, double *green, double *blue);

/** Largest chroma <= c that still fits inside sRGB at this lightness and hue. */
double gamutMapChroma(double L, double c, double H);

/** "#rrggbb", lower case, gamut mapped. */
QString toHex(double L, double C, double H);

Oklch fromHex(QStringView hex);

/** WCAG 2.x contrast ratio between two "#rrggbb" colours. */
double contrastRatio(QStringView a, QStringView b);

} // namespace Ok

} // namespace VkBrand