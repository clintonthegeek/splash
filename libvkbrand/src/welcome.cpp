// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/welcome.h"

#include "vkbrand/dither.h"
#include "vkbrand/logo.h"
#include "vkbrand/splash.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPaintEvent>
#include <QPixmap>

namespace VkBrand
{

namespace
{

/// The logo template is 183.3599 x 38.3377, i.e. this much wider than tall.
/// The same constant the splash uses, because it is the same lockup.
constexpr qreal kLockupAspect = 183.3599 / 38.3377;

/// The 11% wash the splash uses, for the same reason: at 11% over `paper`,
/// `ink` still measures about 12:1, so the band is warm without ever putting
/// text on a field the text cannot be read from.
constexpr qreal kWashAlpha = 0.11;

/// The dithered rule along the bottom edge, as a fraction of the band height.
/// The splash's top edge hairline uses the same expression; the family's
/// dithered rules should not change weight from surface to surface.
constexpr qreal kRuleFraction = 0.016;

QColor over(const QColor &base, const QColor &tint, qreal alpha)
{
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * alpha,
                            base.greenF() + (tint.greenF() - base.greenF()) * alpha,
                            base.blueF() + (tint.blueF() - base.blueF()) * alpha);
}

QFont resolveBaseFont(const QWidget *widget)
{
    QFont font = widget->font();
    if (QFontDatabase::families().contains(QStringLiteral("Cantarell"), Qt::CaseInsensitive)) {
        font.setFamilies({QStringLiteral("Cantarell")});
    }
    return font;
}

QFont uiFont(const QFont &base, qreal pixelSize, QFont::Weight weight = QFont::Normal)
{
    QFont font = base;
    font.setPixelSize(qMax(1, qRound(pixelSize)));
    font.setWeight(weight);
    font.setHintingPreference(QFont::PreferFullHinting);
    return font;
}

QString elide(const QFont &font, qreal maxWidth, const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    return QFontMetricsF(font).elidedText(text, Qt::ElideRight, maxWidth);
}

} // namespace

VkWelcomeHeader::VkWelcomeHeader(const AppInfo &info, QWidget *parent)
    : QWidget(parent)
    , m_info(info)
    , m_scheme(Scheme::at(0.0, m_dark))
{
    // The band is `paper`-coloured, so children the application puts underneath
    // it (none today, but the welcome page composes) inherit the right base.
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    // An application's own icon may be null; prefer it when it is not, at the
    // same box the family lockup would have taken.
    m_useIcon = !m_info.icon.isNull();

    rebuild();
}

void VkWelcomeHeader::setScheme(const Scheme &scheme)
{
    if (scheme.theta == m_scheme.theta && scheme.a == m_scheme.a) {
        return;
    }
    m_scheme = scheme;
    rebuild();
}

void VkWelcomeHeader::setDark(bool dark)
{
    if (m_dark == dark) {
        return;
    }
    m_dark = dark;
    // Scheme::at() has already folded dark into the six colours, so unlike the
    // splash the header does not carry a scheme key: the caller hands the stop
    // and the polarity, and both are needed to re-derive the scheme.
    m_scheme = Scheme::at(m_scheme.theta, m_dark);
    rebuild();
}

Scheme VkWelcomeHeader::scheme() const
{
    return m_scheme;
}

void VkWelcomeHeader::setLeftStrip(bool on)
{
    if (m_strip == on) {
        return;
    }
    m_strip = on;
    update();
}

bool VkWelcomeHeader::hasLeftStrip() const
{
    return m_strip;
}

int VkWelcomeHeader::recommendedHeightForWidth(int width)
{
    // The band is a strip, not a canvas: it grows with the width it is given,
    // but only gently, and it never collapses below the height its smallest
    // type needs.  14% of width at typical welcome-page widths lands between
    // 60 and 90 logical pixels, which fits a 20%-of-H lockup, a 5.5% name and
    // a 3% tagline with the 4% margins the spec asks for, with room to spare.
    return qRound(qBound(56.0, width * 0.14, 120.0));
}

int VkWelcomeHeader::recommendedHeight() const
{
    return recommendedHeightForWidth(width());
}

void VkWelcomeHeader::rebuild()
{
    // The lockup is drawn at the box the current height implies, so a resize
    // re-derives it.  The header lays out from its own current size, not from
    // a designed rectangle, because it lives in a layout for a long time and
    // the window it belongs to will be resized under it.
    const qreal H = height();
    const qreal dpr = qreal(devicePixelRatioF());

    // 20% of H for the mark, plus the 4% margins either side, is 28% of H; the
    // width only enters through the aspect ratio, exactly as the spec reads.
    const qreal markH = H * 0.20;
    const QSize box(qRound(markH * kLockupAspect), qRound(markH));
    m_lockupLogical = box;
    m_lockupDevice = box * dpr;
    if (!m_useIcon) {
        // The logical box, not the device size: Logo::pixmap() applies the
        // device pixel ratio itself.
        m_lockup = Logo::pixmap(m_scheme, box, Qt::AlignCenter);
        m_lockup.setDevicePixelRatio(dpr);
    } else {
        m_lockup = QPixmap();
    }

    // The window palette follows the scheme so anything the style draws inside
    // or below the band agrees with it, as the splash's does.
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(m_scheme.paper));
    pal.setColor(QPalette::WindowText, QColor(m_scheme.ink));
    setPalette(pal);
    update();
}

void VkWelcomeHeader::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    rebuild();
}

void VkWelcomeHeader::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const qreal W = width();
    const qreal H = height();
    const QColor paper(m_scheme.paper);
    const QColor ink(m_scheme.ink);

    painter.fillRect(rect(), paper);

    // The same 45-degree wash of `a` into `b` at 11% the splash background
    // uses, so the header and the splash it may follow read as one surface.
    const qreal span = W + H;
    const QPointF centre = rect().center();
    QLinearGradient wash(centre.x() - span / 2, centre.y() - span / 2,
                         centre.x() + span / 2, centre.y() + span / 2);
    wash.setColorAt(0.0, over(paper, QColor(m_scheme.a), kWashAlpha));
    wash.setColorAt(1.0, over(paper, QColor(m_scheme.b), kWashAlpha));
    painter.fillRect(rect(), wash);

    // The lockup column: 20% of H, with a 4%-of-H margin on each side.  The
    // application's own icon takes the same box when it has one, and the
    // family lockup is not shown beside it — two marks would be a committee.
    const qreal margin = H * 0.04;
    const qreal markH = H * 0.20;
    const qreal markW = markH * kLockupAspect;
    const QRectF markBox(margin, margin, markW, markH);

    if (m_useIcon) {
        // Icons are square; the lockup box is wider than tall, so the icon is
        // drawn in the square of the box's height, left aligned, and the rest
        // of the box stays empty rather than stretching the artwork.
        const qreal side = qMin(markBox.width(), markBox.height());
        const QRectF iconBox(markBox.left(), markBox.top(), side, side);
        QPixmap pm = m_info.icon.pixmap(QSize(qRound(iconBox.width() * devicePixelRatioF()),
                                              qRound(iconBox.height() * devicePixelRatioF())));
        if (!pm.isNull()) {
            pm.setDevicePixelRatio(devicePixelRatioF());
            painter.drawPixmap(iconBox.topLeft(), pm);
        } else {
            // A missing asset degrades to the family mark, never to a hole.
            const QPixmap fallback = Logo::pixmap(m_scheme, m_lockupLogical, Qt::AlignCenter);
            painter.drawPixmap(markBox, fallback, QRectF(QPointF(), QSizeF(m_lockupLogical)));
        }
    } else if (!m_lockup.isNull()) {
        // The source rectangle is in the pixmap's logical coordinates; the
        // device pixel ratio has already been divided out of it.  Passing the
        // device size draws a fraction of the lockup and stretches it.
        painter.drawPixmap(markBox, m_lockup, QRectF(QPointF(), QSizeF(m_lockupLogical)));
    }

    // The type column, right aligned against the same 4% margin.  Without a
    // tagline the name sits on the centre line; with one, the two-line block
    // is centred as a unit so the band never develops a heavy half.
    const qreal textRight = W - margin;
    const qreal textWidth = W - 2 * margin;
    QFont nameFont = uiFont(resolveBaseFont(this), H * 0.055, QFont::DemiBold);
    QFont taglineFont = uiFont(resolveBaseFont(this), H * 0.03);
    const QFontMetricsF fmName(nameFont);
    const QFontMetricsF fmTagline(taglineFont);

    const qreal hName = fmName.height();
    const bool hasTagline = !m_info.tagline.isEmpty();
    const qreal hTagline = hasTagline ? fmTagline.height() : 0.0;
    const qreal blockH = hName + hTagline;

    const qreal nameTop = hasTagline ? (H - blockH) / 2.0 : (H - hName) / 2.0;

    painter.setPen(ink);
    painter.setFont(nameFont);
    painter.drawText(QRectF(margin, nameTop, textWidth, hName),
                     Qt::AlignRight | Qt::AlignVCenter,
                     elide(nameFont, textWidth, m_info.name));
    if (hasTagline) {
        // Ink at 70% over paper: the tagline is a secondary line, and alpha on
        // the ink itself keeps it on `paper`, never on an accent field.
        QColor taglineColor = ink;
        taglineColor.setAlphaF(0.70);
        painter.setPen(taglineColor);
        painter.setFont(taglineFont);
        painter.drawText(QRectF(margin, nameTop + hName, textWidth, hTagline),
                         Qt::AlignRight | Qt::AlignVCenter,
                         elide(taglineFont, textWidth, m_info.tagline));
    }

    // Full-strength accent where it is a line rather than a field.  The rule
    // is full bleed along the bottom edge, rasterised at device resolution so
    // a HiDPI screen gets single-device-pixel dots — a dither made of 2x2
    // logical blocks is not a dither.
    const qreal dpr = devicePixelRatioF();
    const int ruleH = qMax(3, qRound(H * kRuleFraction));
    const int ruleW = qRound(W * dpr);
    if (ruleW > 0 && ruleH > 0) {
        const QPixmap bar = ditherBar(m_scheme, ruleW, ruleH,
                                      VkSplashScreen::ditherPaletteSize(), dpr);
        // The source rectangle is in the pixmap's logical coordinates: the
        // device pixel ratio has already been divided out of it.
        painter.drawPixmap(QRectF(0, H - ruleH, W, ruleH), bar,
                           QRectF(0, 0, ruleW / dpr, ruleH / dpr));
    }

    // The optional vertical strip: the dithered bar turned on its side.  The
    // ramp runs left to right in ditherRamp, so the strip is computed wide and
    // short and rotated — the ramp then runs top to bottom, as the Stack
    // layout's strip does.  Four device pixels wide, full height, full bleed.
    if (m_strip) {
        const int stripPx = qRound(4 * dpr);
        const int runPx = qRound(H * dpr);
        if (runPx > 0 && stripPx > 0) {
            const DitherPalette palette = schemePalette(m_scheme, VkSplashScreen::ditherPaletteSize());
            QImage ramp = ditherRamp(runPx, stripPx, palette, QColor(m_scheme.a), QColor(m_scheme.b));
            ramp.setDevicePixelRatio(dpr);
            // rotate(90) is clockwise: the left edge of the ramp becomes the
            // top edge of the strip, so the a-colour starts at the top, the
            // same end the bar starts its ramp from.
            QImage strip = ramp.transformed(QTransform().rotate(90), Qt::SmoothTransformation);
            strip.setDevicePixelRatio(dpr);
            painter.drawImage(QPointF(0, 0), strip);
        }
    }
}

} // namespace VkBrand
