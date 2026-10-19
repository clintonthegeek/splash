// Rendering the VibeKoder mark.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QSize>
#include <QString>

namespace VkBrand
{

/**
 * The logo, recoloured at request time.
 *
 * Every colour in the mark comes from a Scheme, so there is exactly one place
 * in the whole family where a hue is decided: VkBrand::Scheme::at().
 */
namespace Logo
{

/** The generated template, with {{A}}, {{B}} and {{INK}} still in place. */
QString templateSvg();

/** A complete, standalone SVG document in the given scheme. */
QString svgFor(const Scheme &scheme);

/** The logo fitted inside `box`, preserving its aspect ratio. */
QPixmap pixmap(const Scheme &scheme, const QSize &box, Qt::Alignment alignment = Qt::AlignCenter);

/** The lockup as an icon, for window and taskbar use. */
QIcon icon(const Scheme &scheme, const QSize &box = QSize(512, 512));

/**
 * The symbol alone, for the Hero layout and the Ghost ornament.  Additive:
 * every existing Logo:: keeps working exactly as it does.
 *
 * The two colours are the mark's own: the symbol is drawn the way the logo
 * draws it, because a one-colour symbol loses the overlap that makes "ViB"
 * legible.  The Ghost ornament passes the same colour twice, which is what
 * makes it a single wash.
 */
QPixmap markPixmap(const QColor &primary, const QColor &secondary, const QSize &box,
                   Qt::Alignment alignment = Qt::AlignCenter);

/** The mark template with the two colour slots filled in. */
QString markSvg(const QColor &primary, const QColor &secondary);

} // namespace Logo

} // namespace VkBrand