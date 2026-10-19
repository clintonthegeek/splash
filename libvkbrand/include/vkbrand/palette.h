// The VibeKoder scheme system — C++ port of web/palette.js.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/oklch.h"

#include <QList>
#include <QString>

namespace VkBrand
{

/**
 * Every colour one application needs, derived from a single hue rotation.
 *
 * `a` and `b` are the two mark colours and are the only part of the scheme
 * that ever changes hue; ink, paper and plate follow along at fixed lightness
 * so the whole splash screen shifts together instead of the logo floating on
 * a neutral box.
 */
struct Scheme
{
    double theta = 0.0; ///< hue rotation in degrees; 0 is the canonical logo
    double hue = 0.0;   ///< the resulting primary hue, for CSS var() use
    QString a;          ///< mark primary
    QString b;          ///< mark secondary
    QString ink;        ///< wordmark, and any text on paper
    QString paper;      ///< splash background
    QString plate;      ///< accent wash behind panels
    QString onAccent;   ///< readable text on top of `a`

    static Scheme at(double theta, bool dark = false);
};

/** One fixed stop in the family rotation, assigned to one application. */
struct SchemeInfo
{
    QString key;
    QString label;
    double theta = 0.0;
};

/** The eight family stops, canonical first, then every 45 degrees of hue. */
QList<SchemeInfo> schemes();

SchemeInfo schemeByKey(const QString &key);

/** How long one full turn of the hue takes. */
constexpr qint64 kRotationPeriodMs = 120000;

/** Hue rotation for a wall-clock time in ms, wrapped to [0, 360). */
double thetaAt(qint64 ms);

/** Substitute {{A}}, {{B}} and {{INK}} in a generated logo template. */
QString renderLogo(const QString &templateSvg, const Scheme &scheme);

} // namespace VkBrand