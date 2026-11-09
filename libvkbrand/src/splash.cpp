// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/splash.h"

#include "vkbrand/logo.h"
#include "vkbrand/oklch.h"
#include "vkbrand/dither.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QHideEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QScreen>
#include <QTimer>

namespace VkBrand
{

namespace
{

/// The designed size of each layout, per docs/LAYOUTS.md §1.  Kept here with
/// the dither and wash constants because a splash is a designed object: the
/// widget resizes itself to one of these boxes and never lets an application
/// invent another one.  Named differently from the member of the same duty so
/// a static member calling it does not resolve to itself.
QSize designedBox(VkSplashScreen::Layout layout)
{
    switch (layout) {
    case VkSplashScreen::Layout::Banner:  return QSize(760, 200);
    case VkSplashScreen::Layout::Stack:   return QSize(320, 480);
    case VkSplashScreen::Layout::Hero:    return QSize(640, 300);
    case VkSplashScreen::Layout::Compact: return QSize(360, 200);
    case VkSplashScreen::Layout::Standard:
        break;
    }
    return QSize(480, 300);
}

/**
 * How much accent colour is laid over `paper` to warm the background.
 *
 * The accent colours are graphics, never text: white on `b` is 1.84-2.11:1 at
 * every point on the hue wheel, and dark ink on raw `a` is barely 3.5:1. So
 * the background is `paper` and the mark carries the colour, and the accent is
 * only ever present at low alpha or as a hairline.  At 11% over `paper`,
 * `ink` still measures about 12:1 - comfortably AAA - so this is a taste
 * decision with a contrast floor underneath it, not a way to sneak legibility
 * in through the back door.
 */
constexpr qreal kWashAlpha = 0.11;

/// The solid accent bars along the top and bottom edges.  A frame that is
/// heavier at one end is an imbalance nobody can name but everybody can see,
/// so both edges use this one number.
constexpr qreal kFrameFraction = 0.018;

/// The logo template is 183.3599 x 38.3377, i.e. this much wider than tall.
constexpr qreal kLockupAspect = 183.3599 / 38.3377;

/// The mark template is 51.8159 x 38.3377.  The Hero layout and the Ghost
/// ornament draw the symbol alone, so their boxes are aspect-checked against
/// this rather than against the lockup's.
constexpr qreal kMarkAspect = 51.8159 / 38.3377;

/// Ornaments are 1.6 times as strong in the dark scheme.  On near-black a 6%
/// wash of a mid-tone accent is invisible, and the ornament's whole job is to
/// be noticed without being read; 9.6% is what light does about that.
constexpr qreal kDarkOrnamentBoost = 1.6;

constexpr int kFadeMs = 220;

QColor over(const QColor &base, const QColor &tint, qreal alpha)
{
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * alpha,
                            base.greenF() + (tint.greenF() - base.greenF()) * alpha,
                            base.blueF() + (tint.blueF() - base.blueF()) * alpha);
}

/// Cantarell is the family default on Fedora and openSUSE, but it is not
/// installed everywhere.  Asking Qt for a family it has never heard of returns
/// the platform default with no diagnostic at all, which is exactly the
/// fallback wanted, so all this has to answer is "is the name we are about to
/// ask for really there", not "is this the prettiest family available".
QFont resolveBaseFont(const QWidget *parent)
{
    QFont font = parent ? parent->font() : QFont();
    if (QFontDatabase::families().contains(QStringLiteral("Cantarell"), Qt::CaseInsensitive)) {
        font.setFamilies({QStringLiteral("Cantarell")});
    }
    return font;
}

QString elide(const QFont &font, const QRectF &where, const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    return QFontMetricsF(font).elidedText(text, Qt::ElideRight, where.width());
}

} // namespace

VkSplashScreen::VkSplashScreen(const AppInfo &info, QWidget *parent)
    : QSplashScreen()
    , m_info(info)
    , m_baseFont(resolveBaseFont(parent))
{
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    m_opacity = new QPropertyAnimation(this, "windowOpacity", this);
    m_opacity->setDuration(kFadeMs);
    m_opacity->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_opacity, &QPropertyAnimation::finished, this, &VkSplashScreen::onFadeFinished);

    // One shot, not a loop: a second pass would draw the eye a second time,
    // and the screen is only up for two seconds.  The easing is smoothstep,
    // t^2(3 - 2t); as a cubic Bezier that is the segment with control points
    // (1/3, 0) and (2/3, 1), so the animation drives the property directly and
    // the paint code reads the eased value without easing it a second time.
    QEasingCurve scrollEasing(QEasingCurve::BezierSpline);
    scrollEasing.addCubicBezierSegment(QPointF(1.0 / 3.0, 0.0),
                                       QPointF(2.0 / 3.0, 1.0),
                                       QPointF(1.0, 1.0));
    m_scroll = new QPropertyAnimation(this, "scrollProgress", this);
    m_scroll->setStartValue(0.0);
    m_scroll->setEndValue(1.0);
    m_scroll->setEasingCurve(scrollEasing);

    // A single shot that honours a deferred exit.  It is started only when
    // something asks to close before the minimum duration has elapsed.
    m_minimumTimer = new QTimer(this);
    m_minimumTimer->setSingleShot(true);
    connect(m_minimumTimer, &QTimer::timeout, this, &VkSplashScreen::onMinimumElapsed);

    // The base constructor calls setPixmap() with a null pixmap, which resizes
    // the window to 0x0 and parks its top-left corner on the centre of the
    // screen.  Put it back to the designed size, centred.
    resize(designedBox(m_layoutKind));
    // A splash screen is a fixed-size popup: showMessage() must never be able
    // to move a single pixel of it.
    setFixedSize(size());
    centreOnScreen();
    rebuild();
}

VkSplashScreen *VkSplashScreen::forCurrentApp(QWidget *parent)
{
    AppInfo info;
    info.name = QCoreApplication::applicationName();
    if (info.name.isEmpty()) {
        info.name = QStringLiteral("VibeKoder");
    }
    info.version = QCoreApplication::applicationVersion();
    if (info.version.isEmpty()) {
        info.version = QStringLiteral(VKBRAND_VERSION);
    }
    return new VkSplashScreen(info, parent);
}

QSize VkSplashScreen::designedSize() const
{
    return designedBox(m_layoutKind);
}

QSize VkSplashScreen::designedSizeOf(Layout layout)
{
    return designedBox(layout);
}

void VkSplashScreen::setLayout(Layout layout)
{
    if (layout == m_layoutKind) {
        return;
    }
    m_layoutKind = layout;
    // The layout is the size.  resize() alone cannot get there: the
    // constructor's setFixedSize() clamped min and max to the old box, and
    // every resize to another size silently lands back in it.  The size is
    // the design's; this is the only place a splash ever changes size, and
    // the fixed size is re-armed for showMessage() after it.
    const QSize box = designedBox(layout);
    setFixedSize(box);
    resize(box);
    centreOnScreen();
    rebuild();
}

VkSplashScreen::Layout VkSplashScreen::layout() const
{
    return m_layoutKind;
}

void VkSplashScreen::setOrnament(Ornament ornament)
{
    if (ornament == m_ornament) {
        return;
    }
    m_ornament = ornament;
    // The Ghost is pre-rendered in rebuild(); regenerating it here keeps the
    // two accessors symmetric, so neither setter has special-case call order.
    rebuild();
}

VkSplashScreen::Ornament VkSplashScreen::ornament() const
{
    return m_ornament;
}

void VkSplashScreen::centreOnScreen()
{
    if (QScreen *target = screen()) {
        move(target->availableGeometry().center() - rect().center());
    }
}

void VkSplashScreen::setDark(bool dark)
{
    if (m_dark == dark) {
        return;
    }
    m_dark = dark;
    rebuild();
}

bool VkSplashScreen::isDark() const
{
    return m_dark;
}

void VkSplashScreen::setMinimumDuration(int ms)
{
    const int clamped = qMax(0, ms);
    if (clamped == m_minimumDurationMs) {
        return;
    }
    m_minimumDurationMs = clamped;
    // Before the first show the duration is just a number the constructor's
    // animation will pick up; afterwards the animation owns its own clock and
    // is not restarted, because a splash that has already begun its one shot
    // should not stutter because a caller changed its mind about the length.
    if (!m_everShown && m_scroll) {
        m_scroll->setDuration(m_minimumDurationMs);
    }
}

int VkSplashScreen::minimumDuration() const
{
    return m_minimumDurationMs;
}

qreal VkSplashScreen::scrollProgress() const
{
    return m_scrollProgress;
}

void VkSplashScreen::setScrollProgress(qreal progress)
{
    const qreal clamped = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(clamped, m_scrollProgress)) {
        return;
    }
    m_scrollProgress = clamped;
    update();
}

Scheme VkSplashScreen::scheme() const
{
    return m_scheme;
}

QPalette VkSplashScreen::windowPalette(const Scheme &scheme, bool)
{
    // The boolean is redundant — Scheme::at() has already folded dark into the
    // six colours — but it stays in the signature so a caller can pass the
    // same flag it passed to the splash and never get them out of step.
    const QColor paper(scheme.paper);
    const QColor ink(scheme.ink);
    const QColor plate(scheme.plate);
    const QColor accent(scheme.a);

    QPalette palette;
    palette.setColor(QPalette::Window, paper);
    palette.setColor(QPalette::WindowText, ink);
    palette.setColor(QPalette::Base, plate);
    palette.setColor(QPalette::AlternateBase, paper);
    palette.setColor(QPalette::ToolTipBase, ink);
    palette.setColor(QPalette::ToolTipText, paper);
    palette.setColor(QPalette::Text, ink);
    palette.setColor(QPalette::BrightText, ink);
    palette.setColor(QPalette::Button, plate);
    palette.setColor(QPalette::ButtonText, ink);
    palette.setColor(QPalette::Light, paper.lighter(102));
    palette.setColor(QPalette::Midlight, plate.lighter(104));
    palette.setColor(QPalette::Mid, plate);
    palette.setColor(QPalette::Dark, plate.darker(112));
    palette.setColor(QPalette::Shadow, ink);
    palette.setColor(QPalette::Link, accent);
    palette.setColor(QPalette::LinkVisited, accent.darker(115));
    palette.setColor(QPalette::Highlight, accent);
    palette.setColor(QPalette::HighlightedText, scheme.onAccent);

    const QPalette::ColorGroup disabled = QPalette::Disabled;
    palette.setColor(disabled, QPalette::Window, paper);
    palette.setColor(disabled, QPalette::WindowText, ink.lighter(140));
    palette.setColor(disabled, QPalette::Base, plate);
    palette.setColor(disabled, QPalette::Text, ink.lighter(140));
    palette.setColor(disabled, QPalette::Button, plate);
    palette.setColor(disabled, QPalette::ButtonText, ink.lighter(140));
    return palette;
}

QFont VkSplashScreen::uiFont(qreal pixelSize, QFont::Weight weight) const
{
    QFont font = m_baseFont;
    font.setPixelSize(qMax(1, qRound(pixelSize)));
    font.setWeight(weight);
    font.setHintingPreference(QFont::PreferFullHinting);
    return font;
}

namespace
{

/// The number of colours the dithered bars are mixed from: 2, 3 or 4.  One
/// number for the whole family; see docs/DITHER.md §3.  The default is 2
/// until the family says otherwise.
int s_ditherPaletteSize = 2;

} // namespace

void VkSplashScreen::setDitherPaletteSize(int size)
{
    // Rejected, not clamped: a caller asking for 7 has read §3 and is
    // surprised; silently handing it 4 would hide the mistake.  The previous
    // value stays.
    if (size != 2 && size != 3 && size != 4) {
        qWarning() << "VkSplashScreen::setDitherPaletteSize: size must be 2, 3 or 4,"
                   << "got" << size << "- keeping"
                   << s_ditherPaletteSize;
        return;
    }
    s_ditherPaletteSize = size;
}

int VkSplashScreen::ditherPaletteSize()
{
    return s_ditherPaletteSize;
}

void VkSplashScreen::buildScrollBand()
{
    m_scrollBand = QPixmap();
    m_scrollBandLogical = QSizeF();
    m_scrollBandPalette = s_ditherPaletteSize;

    const QSizeF window = m_geometry.scroll.size();
    if (window.isEmpty()) {
        return;
    }

    const qreal dpr = qreal(qApp->devicePixelRatio());
    const int wDev = qRound(window.width() * dpr);
    const int hDev = qRound(window.height() * dpr);
    if (wDev <= 0 || hDev <= 0) {
        return;
    }

    // The band's composition, in one place.  False is the family's choice:
    // the `a`->`b` ramp twice, one window-width each.  The join is a hard seam
    // where the first ends on `b` and the second begins on `a`, and that is
    // intended — it is what makes the sweep read as the gradient coming
    // through twice rather than sloshing back and forth.  True is the
    // seamless alternative, `a`->`b` then `b`->`a`; flipping this one constant
    // is the whole change if the seam ever reads badly.
    constexpr bool kBandIsRoundTrip = false;

    const DitherPalette palette = schemePalette(m_scheme, s_ditherPaletteSize);
    const QImage first = ditherRamp(wDev, hDev, palette,
                                    QColor(m_scheme.a), QColor(m_scheme.b));
    const QImage second = kBandIsRoundTrip
        ? ditherRamp(wDev, hDev, palette, QColor(m_scheme.b), QColor(m_scheme.a))
        : first;

    QImage composed(wDev * 2, hDev, QImage::Format_ARGB32);
    {
        QPainter bandPainter(&composed);
        bandPainter.drawImage(0, 0, first);
        bandPainter.drawImage(wDev, 0, second);
    }
    QPixmap band = QPixmap::fromImage(composed);
    band.setDevicePixelRatio(dpr);
    m_scrollBand = band;
    m_scrollBandLogical = QSizeF(2.0 * window.width(), window.height());
}

void VkSplashScreen::drawScrollBar(QPainter *painter)
{
    const QRectF &window = m_geometry.scroll;
    if (window.isEmpty()) {
        return;
    }
    // The palette size is process-wide and can be changed after a splash
    // exists; regenerating here keeps that one static honest rather than
    // making every already-constructed splash stale.  The normal path is the
    // cache: rebuild() fills it, and only the clip and the offset change per
    // frame.
    if (m_scrollBand.isNull() || m_scrollBandPalette != s_ditherPaletteSize) {
        buildScrollBand();
    }
    if (m_scrollBand.isNull()) {
        return;
    }

    // The band is two window-widths wide and starts at x = w - 3ws relative to
    // the window.  At s = 0 its right edge is on the window's right edge and
    // at s = 1 its left edge is on the window's left edge, so both ends show
    // nothing but paper.  Clipping is what keeps it off the type: the band is
    // deliberately wider than the window it is seen through.
    const qreal x = window.width() - 3.0 * window.width() * m_scrollProgress;
    const QRectF band(window.left() + x, window.top(),
                      2.0 * window.width(), window.height());

    painter->save();
    painter->setClipRect(window, Qt::IntersectClip);
    painter->drawPixmap(band, m_scrollBand, QRectF(QPointF(), m_scrollBandLogical));
    painter->restore();
}

VkSplashScreen::Geometry VkSplashScreen::computeGeometry() const
{
    const qreal W = width();
    const qreal H = height();

    Geometry out;
    out.nameFont = uiFont(H * 0.093, QFont::DemiBold);
    out.taglineFont = uiFont(H * 0.043);
    out.metaFont = uiFont(H * 0.037);
    out.messageFont = uiFont(H * 0.040);

    const QFontMetricsF fmName(out.nameFont);
    const QFontMetricsF fmTagline(out.taglineFont);
    const QFontMetricsF fmMeta(out.metaFont);

    const qreal hName = m_info.name.isEmpty() ? 0.0 : fmName.height();
    const qreal hTagline = m_info.tagline.isEmpty() ? 0.0 : fmTagline.height();
    const qreal hMeta = fmMeta.height();

    // The frame is the same weight at both edges.  A frame that is heavier at
    // one end is an imbalance nobody can name but everybody can see, and the
    // composition lives inside the two bars rather than between one bar and
    // the edge of the screen.
    const qreal frameH = qMax(4.0, H * kFrameFraction);
    out.topFrame = QRectF(0, 0, W, frameH);
    out.bottomFrame = QRectF(0, H - frameH, W, frameH);
    const qreal y0 = frameH + H * 0.01;
    const qreal y1 = H - frameH - H * 0.01;

    // The status line is anchored to the bottom in every layout, so messages
    // of different heights never move the composition above them.
    out.message = QRectF(W * 0.085, y1 - fmMeta.height(), W * 0.83, fmMeta.height());

    // The scroll window's gaps, one pair of numbers for the whole family: it
    // sits 1.8% of H beneath the name, and the tagline follows 2.6% of H
    // below it.  §4.4 is the arithmetic the window itself obeys.
    const qreal gapScroll = H * 0.018;
    const qreal gapTagline = H * 0.026;

    switch (m_layoutKind) {
    case Layout::Standard: {
        const qreal padX = W * 0.085;
        const qreal lockupW = qMin(W - 2 * padX, W * 0.66);
        const qreal lockupH = lockupW / kLockupAspect;

        // The static rule that used to sit above the name is gone; the scroll
        // bar takes the type column.  4.2% of H separates the mark from the
        // name, and 2.0% of H the version from the tagline.
        const qreal gapLockup = H * 0.042;
        const qreal gapMeta = H * 0.020;
        const qreal scrollW = W * 0.38;
        const qreal scrollH = qMax(4.0, H * 0.014);

        const qreal contentH = lockupH + gapLockup + hName + gapScroll + scrollH
            + (hTagline > 0.0 ? gapTagline + hTagline : 0.0) + gapMeta + hMeta;
        // Optical centring: a lockup balanced on the mathematical centre sits
        // low, because the two small lines of type beneath it carry more
        // weight than the mark above it.  A small upward bias is the usual
        // correction.
        const qreal top = y0 + (y1 - y0 - contentH) / 2.0 - H * 0.025;

        qreal y = top;
        out.lockup = QRectF((W - lockupW) / 2.0, y, lockupW, lockupH);
        y += lockupH + gapLockup;
        out.name = QRectF(padX, y, W - 2 * padX, hName);
        y += hName + gapScroll;
        out.scroll = QRectF((W - scrollW) / 2.0, y, scrollW, scrollH);
        y += scrollH;
        if (hTagline > 0.0) {
            y += gapTagline;
            out.tagline = QRectF(padX, y, W - 2 * padX, hTagline);
            y += hTagline;
        }
        y += gapMeta;
        out.meta = QRectF(padX, y, W - 2 * padX, hMeta);
        break;
    }

    case Layout::Banner: {
        // Left column holds the mark, right column the type.  With the
        // vertical rule gone, the whitespace between the columns does the
        // separating; the scroll window lives under the name on the type
        // column's left edge.  The window is 26% of that column, not of the
        // screen.
        out.typeAlign = Qt::AlignLeft;
        const qreal lockupW = W * 0.34 * 0.78;
        const qreal lockupH = lockupW / kLockupAspect;
        out.lockup = QRectF((W * 0.34 - lockupW) / 2.0,
                            (y0 + y1 - lockupH) / 2.0, lockupW, lockupH);

        const qreal gapMeta = H * 0.020;
        const qreal textX = W * 0.46;
        const qreal textW = W - textX - W * 0.06;
        out.nameFont = uiFont(H * 0.12, QFont::DemiBold);
        out.taglineFont = uiFont(H * 0.05);
        out.metaFont = uiFont(H * 0.04);
        const QFontMetricsF fmN(out.nameFont);
        const QFontMetricsF fmT(out.taglineFont);
        const QFontMetricsF fmM(out.metaFont);
        const qreal nH = m_info.name.isEmpty() ? 0.0 : fmN.height();
        const qreal tH = m_info.tagline.isEmpty() ? 0.0 : fmT.height();
        const qreal hM = fmM.height();
        const qreal scrollW = textW * 0.26;
        const qreal scrollH = qMax(3.0, H * 0.014);
        const qreal stack = nH + gapScroll + scrollH
            + (tH > 0.0 ? gapTagline + tH : 0.0) + gapMeta + hM;
        qreal y = y0 + ((y1 - y0) - stack) / 2.0;
        out.name = QRectF(textX, y, textW, nH);
        y += nH + gapScroll;
        out.scroll = QRectF(textX, y, scrollW, scrollH);
        y += scrollH;
        if (tH > 0.0) {
            y += gapTagline;
            out.tagline = QRectF(textX, y, textW, tH);
            y += tH;
        }
        y += gapMeta;
        out.meta = QRectF(textX, y, textW, hM);
        break;
    }

    case Layout::Stack: {
        // The vertical dithered strip is gone: the scroll bar is the only
        // dithered thing on the screen, and a second one on the left edge
        // would compete with it rather than frame the shape.
        const qreal padX = W * 0.06;
        const qreal lockupW = qMin(W - 2 * padX, W * 0.62);
        const qreal lockupH = lockupW / kLockupAspect;

        const qreal gapLockup = H * 0.042;
        const qreal gapMeta = H * 0.020;
        const qreal scrollW = W * 0.52;
        const qreal scrollH = qMax(4.0, H * 0.014);

        // The tall shape is distributed rather than stacked: the mark and the
        // type sit in the upper two thirds, and the version line anchors to
        // the bottom.  A tall splash that is top-anchored leaves a third of
        // itself empty, and empty reads as unfinished rather than as calm.
        out.nameFont = uiFont(H * 0.08, QFont::DemiBold);
        out.taglineFont = uiFont(H * 0.034);
        out.metaFont = uiFont(H * 0.034);
        const QFontMetricsF fmN(out.nameFont);
        const QFontMetricsF fmT(out.taglineFont);
        const QFontMetricsF fmM(out.metaFont);
        const qreal nH = m_info.name.isEmpty() ? 0.0 : fmN.height();
        const qreal tH = m_info.tagline.isEmpty() ? 0.0 : fmT.height();
        const qreal hM = fmM.height();

        // The mark starts at 16% of H; the type block that follows it is
        // centred in the space between the mark and the version line, and
        // the version line itself is anchored to the bottom.
        const qreal lockupTop = H * 0.16;
        const qreal metaBottom = y1 - H * 0.06;
        const qreal blockTop = lockupTop + lockupH + gapLockup;
        const qreal blockBottom = metaBottom - hM - gapMeta;
        const qreal blockH = nH + gapScroll + scrollH
            + (tH > 0.0 ? gapTagline + tH : 0.0);
        const qreal blockY = qMax(blockTop,
                                  blockTop + (blockBottom - blockTop - blockH) / 2.0);

        out.lockup = QRectF((W - lockupW) / 2.0, lockupTop, lockupW, lockupH);
        qreal y = blockY;
        out.name = QRectF(padX, y, W - 2 * padX, nH);
        y += nH + gapScroll;
        out.scroll = QRectF((W - scrollW) / 2.0, y, scrollW, scrollH);
        y += scrollH;
        if (tH > 0.0) {
            y += gapTagline;
            out.tagline = QRectF(padX, y, W - 2 * padX, tH);
        }
        out.meta = QRectF(padX, metaBottom - hM, W - 2 * padX, hM);
        break;
    }

    case Layout::Hero: {
        // The symbol alone, and no wordmark anywhere: the whole point of the
        // layout is that the application introduces itself by name.
        out.lockupIsMark = true;
        const qreal markW = W * 0.15;
        const qreal markH = markW / kMarkAspect;

        const qreal gapMark = H * 0.042;
        const qreal gapMeta = H * 0.042;

        out.nameFont = uiFont(H * 0.13, QFont::DemiBold);
        out.taglineFont = uiFont(H * 0.046);
        out.metaFont = uiFont(H * 0.037);
        const QFontMetricsF fmN(out.nameFont);
        const QFontMetricsF fmT(out.taglineFont);
        const QFontMetricsF fmM(out.metaFont);
        const qreal nH = m_info.name.isEmpty() ? 0.0 : fmN.height();
        const qreal tH = m_info.tagline.isEmpty() ? 0.0 : fmT.height();
        const qreal hM = fmM.height();
        const qreal scrollW = W * 0.22;
        const qreal scrollH = qMax(4.0, H * 0.014);

        const qreal padX = W * 0.085;
        const qreal content = markH + gapMark + nH + gapScroll + scrollH
            + (tH > 0.0 ? gapTagline + tH : 0.0) + gapMeta + hM;
        const qreal top = y0 + (y1 - y0 - content) / 2.0;
        qreal y = top;
        out.lockup = QRectF((W - markW) / 2.0, y, markW, markH);
        y += markH + gapMark;
        out.name = QRectF(padX, y, W - 2 * padX, nH);
        y += nH + gapScroll;
        out.scroll = QRectF((W - scrollW) / 2.0, y, scrollW, scrollH);
        y += scrollH;
        if (tH > 0.0) {
            y += gapTagline;
            out.tagline = QRectF(padX, y, W - 2 * padX, tH);
            y += tH;
        }
        y += gapMeta;
        out.meta = QRectF(padX, y, W - 2 * padX, hM);
        break;
    }

    case Layout::Compact: {
        // One line, one gap: the version stands after the name under a middle
        // dot, so the whole splash is a lockup, a sentence and the scroll
        // window beneath it.
        const qreal lockupW = W * 0.58;
        const qreal lockupH = lockupW / kLockupAspect;
        const qreal gap = H * 0.042;
        out.nameFont = uiFont(H * 0.085, QFont::DemiBold);
        const QFontMetricsF fmN(out.nameFont);
        const qreal lineH = fmN.height();
        const qreal scrollW = W * 0.40;
        const qreal scrollH = qMax(3.0, H * 0.013);
        const qreal content = lockupH + gap + lineH + gapScroll + scrollH;
        const qreal top = y0 + (y1 - y0 - content) / 2.0;
        out.lockup = QRectF((W - lockupW) / 2.0, top, lockupW, lockupH);
        out.name = QRectF(W * 0.06, top + lockupH + gap, W * 0.88, lineH);
        out.scroll = QRectF((W - scrollW) / 2.0,
                            top + lockupH + gap + lineH + gapScroll,
                            scrollW, scrollH);
        // No separate version line: the message font stays the only extra
        // thing on screen, at the bottom, when there is a message.
        out.taglineFont = out.nameFont;
        out.metaFont = out.nameFont;
        out.messageFont = uiFont(H * 0.055);
        break;
    }
    }

    return out;
}

void VkSplashScreen::rebuild()
{
    const SchemeInfo stop = schemeByKey(m_info.schemeKey);
    m_scheme = Scheme::at(stop.theta, m_dark);
    m_geometry = computeGeometry();

    // The mark is drawn in the scheme's own two colours, on paper.  That is
    // the whole point of it: reversing the lockup out of a wash built from
    // `a` and `b` would make it monochrome, and a monochrome VibeKoder is
    // not a VibeKoder.  Because the background is `paper`, the two colours
    // have nowhere to disappear into.
    const qreal dpr = qreal(qApp->devicePixelRatio());
    const QSize box(qRound(m_geometry.lockup.width()),
                    qRound(m_geometry.lockup.height()));
    m_lockupLogical = box;
    m_lockupDevice = box * dpr;
    if (m_geometry.lockupIsMark) {
        // Hero shows the symbol alone, but in the brand's two colours: the
        // overlap between the "V" and the "B" is what makes the shape
        // legible, and a single flat colour turns it into a blob.
        m_lockup = Logo::markPixmap(QColor(m_scheme.a), QColor(m_scheme.b),
                                     box, Qt::AlignCenter);
    } else {
        // The logical box, not the device size: Logo::pixmap() applies the
        // device pixel ratio itself, and passing a size that already has it
        // in it makes a pixmap that is dpr times too large.
        m_lockup = Logo::pixmap(m_scheme, box, Qt::AlignCenter);
    }
    m_lockup.setDevicePixelRatio(dpr);

    // The Ghost is rendered once, at its huge final size, rather than scaled
    // on every paint; the bleed also keeps it off the repaint fast path.  It
    // is a single colour: it is a wash of the accent, not a mark.
    if (m_ornament == Ornament::Ghost) {
        const qreal h = 2.2 * height();
        const QSize ghostBox(qRound(h * kMarkAspect), qRound(h));
        m_ghostLogical = ghostBox;
        m_ghostDevice = ghostBox * dpr;
        m_ghost = Logo::markPixmap(QColor(m_scheme.a), QColor(m_scheme.a),
                                    ghostBox, Qt::AlignCenter);
        m_ghost.setDevicePixelRatio(dpr);
    } else {
        m_ghost = QPixmap();
        m_ghostDevice = QSize();
        m_ghostLogical = QSize();
    }

    // The scroll band is a picture, not a gradient: the same two ramps every
    // frame, slid under a clip.  Building it here means the animation costs
    // one blit per frame instead of a Floyd-Steinberg diffusion.
    buildScrollBand();

    // The widget palette is the scheme too, so anything a style draws and the
    // window that opens behind it agree with the splash.
    setPalette(windowPalette(m_scheme, m_dark));
    update();
}

bool VkSplashScreen::event(QEvent *e)
{
    if (e->type() == QEvent::Show) {
        centreOnScreen();
        // QSplashScreen consumes QEvent::Show, so showEvent() never runs.
        if (m_restorePending) {
            // Somebody put it back on screen behind our back; that is a show,
            // not the tail of the hide that is still waiting to be honoured.
            m_restorePending = false;
            m_fadingOut = false;
            m_completed = true;
        } else if (!m_everShown) {
            m_everShown = true;
            m_completed = false;
            m_fadingOut = false;
            m_finishRequested = false;
            // Zero the opacity before the base class spins the event loop
            // waiting for the window to map, so nothing ever paints at full
            // strength first.
            setWindowOpacity(0.0);
            beginFadeIn();
        }
    }
    return QSplashScreen::event(e);
}

void VkSplashScreen::resizeEvent(QResizeEvent *resize)
{
    QWidget::resizeEvent(resize);
    centreOnScreen();
    rebuild();
}

void VkSplashScreen::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);

    // Every exit path lands here: finish(), QSplashScreen::finish(widget),
    // which is close(), and a click, which is hide().  Ignoring the event
    // would leave the widget stuck, because QWidget::setVisible() then decides
    // it is already in the state it was asked to change to.  Instead the hide
    // is allowed and the window is put back: for the length of the fade once
    // the minimum duration has elapsed, or for the rest of the minimum when it
    // has not.  Nothing has been repainted in between, so neither is seen.
    if (qApp->closingDown() || m_completed || m_fadingOut || !m_everShown) {
        return;
    }

    m_finishRequested = true;

    if (!minimumElapsed()) {
        // Asked to leave too early.  Put it back and let the minimum timer
        // start the fade when the two seconds are up; the animation is still
        // running and must be seen to finish.
        m_restorePending = true;
        QMetaObject::invokeMethod(this, [this] {
            m_restorePending = false;
            show();
            scheduleMinimum();
        }, Qt::QueuedConnection);
        return;
    }

    if (windowOpacity() <= 0.0) {
        m_completed = true;
        return;
    }
    m_fadingOut = true;
    m_restorePending = true;
    QMetaObject::invokeMethod(this, [this] {
        m_restorePending = false;
        show();
        beginFadeOut();
    }, Qt::QueuedConnection);
}

void VkSplashScreen::beginFadeIn()
{
    m_opacity->stop();
    m_opacity->setStartValue(0.0);
    m_opacity->setEndValue(1.0);
    m_opacity->start();
}

void VkSplashScreen::beginScroll()
{
    m_shownClock.start();
    m_scroll->stop();
    m_scrollProgress = 0.0;
    m_scroll->setDuration(m_minimumDurationMs);
    if (m_minimumDurationMs > 0) {
        // The eased property is the whole animation; a repaint per frame is
        // QPropertyAnimation's default cadence, not a hand-rolled 60 Hz timer.
        m_scroll->start();
    } else {
        // No duration, no animation: sit at the resting state.
        setScrollProgress(1.0);
    }

    // An exit asked for before the first frame could not be timed then, because
    // there was no clock yet.  Now there is one: honour it from this moment.
    if (m_finishRequested) {
        scheduleMinimum();
    }
}

bool VkSplashScreen::minimumElapsed() const
{
    // No painted frame yet means no screen time has passed, whatever the
    // platform was doing while it mapped the window.
    return m_shownClock.isValid()
        && m_shownClock.elapsed() >= m_minimumDurationMs;
}

void VkSplashScreen::scheduleMinimum()
{
    if (!m_shownClock.isValid() || m_minimumTimer->isActive()) {
        return;
    }
    const qint64 remaining = qint64(m_minimumDurationMs) - m_shownClock.elapsed();
    m_minimumTimer->start(int(qMax<qint64>(0, remaining)));
}

void VkSplashScreen::onMinimumElapsed()
{
    if (!m_finishRequested || m_completed || m_fadingOut) {
        return;
    }
    // The hide that was deferred may have completed before the timer fired;
    // the fade needs a visible window to fade.
    if (!isVisible()) {
        show();
    }
    beginFadeOut();
}

void VkSplashScreen::requestExit()
{
    m_finishRequested = true;
    if (minimumElapsed()) {
        beginFadeOut();
    } else {
        // The application is ready before the splash has had its moment.  The
        // exit is deferred rather than cancelled: the screen stays up, the
        // animation finishes, and the fade starts on time.
        scheduleMinimum();
    }
}

void VkSplashScreen::beginFadeOut()
{
    if (m_completed || !isVisible()) {
        return;
    }
    const qreal from = windowOpacity();
    if (from <= 0.0) {
        m_completed = true;
        m_fadingOut = false;
        close();
        return;
    }
    m_fadingOut = true;
    m_opacity->stop();
    m_opacity->setStartValue(from);
    m_opacity->setEndValue(0.0);
    m_opacity->start();
}

void VkSplashScreen::onFadeFinished()
{
    if (m_fadingOut) {
        m_fadingOut = false;
        m_completed = true;
        close();
    }
}

void VkSplashScreen::finish()
{
    if (m_completed || !m_everShown) {
        close();
        return;
    }
    requestExit();
}

void VkSplashScreen::drawContents(QPainter *painter)
{
    // The minimum duration and the scroll animation are measured from the
    // first painted frame, not from QEvent::Show.  Showing a top-level window
    // can spend a moment waiting for the compositor to map it; a clock started
    // at Show would count that wait as screen time, and the splash could leave
    // before it had been visible for the two seconds it promises.
    if (!m_scrollStarted) {
        m_scrollStarted = true;
        beginScroll();
    }

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF area = rect();
    const QColor paper(m_scheme.paper);
    const QColor ink(m_scheme.ink);

    // The background is `paper`, never the accent colours.  See the note on
    // kWashAlpha: text on a wash built from `a` and `b` is either unreadable or
    // barely legal at every point on the hue wheel, and the mark already
    // carries the full-strength colour anyway.
    painter->fillRect(area, paper);

    // A 45-degree wash of `a` into `b` at kWashAlpha, so the surface is the
    // scheme's own hue rather than a neutral that every application shares.
    const qreal span = area.width() + area.height();
    const QPointF centre = area.center();
    QLinearGradient wash(centre.x() - span / 2, centre.y() - span / 2,
                         centre.x() + span / 2, centre.y() + span / 2);
    wash.setColorAt(0.0, over(paper, QColor(m_scheme.a), kWashAlpha));
    wash.setColorAt(1.0, over(paper, QColor(m_scheme.b), kWashAlpha));
    painter->fillRect(area, wash);

    // First thing drawn after the ground, so every accent-on-paper element
    // after this sits in front of the ornament, and the type never has to
    // argue with it for the reader's eye.
    drawOrnament(painter);

    // Full-strength accent, where it is a field rather than text: the two
    // solid bars that frame the composition.  Solid, not dithered — the dither
    // belongs to the one element that moves, and a dither in a solid bar is a
    // mistake rather than a texture.  They are identical in weight; a frame
    // heavier at one end is an imbalance nobody can name but everybody sees.
    const QColor accent(m_scheme.a);
    painter->fillRect(m_geometry.topFrame, accent);
    painter->fillRect(m_geometry.bottomFrame, accent);

    if (!m_lockup.isNull()) {
        // The source rectangle is in the pixmap's *logical* coordinates, which
        // is what the device pixel ratio has already divided out.  Passing the
        // device size here draws only the top-left fraction of the mark and
        // stretches it, on any screen that is not 1x.
        painter->drawPixmap(m_geometry.lockup.topLeft(), m_lockup,
                            QRectF(QPointF(), QSizeF(m_lockupLogical)));
    }

    const Qt::Alignment align = m_geometry.typeAlign | Qt::AlignBottom;
    painter->setPen(ink);
    if (!m_info.name.isEmpty()) {
        painter->setFont(m_geometry.nameFont);
        QString name = elide(m_geometry.nameFont, m_geometry.name, m_info.name);
        if (m_layoutKind == Layout::Compact) {
            // Compact is one sentence: the version rides under a middle dot
            // after the name, and there is no second line to spell it out.
            QString meta = m_info.version;
            if (!m_info.build.isEmpty()) {
                meta = meta.isEmpty()
                    ? m_info.build : meta + QStringLiteral(" · ") + m_info.build;
            }
            if (!meta.isEmpty()) {
                const QString combined = name + QStringLiteral(" · ") + meta;
                name = elide(m_geometry.nameFont, m_geometry.name, combined);
            }
        }
        painter->drawText(m_geometry.name, align, name);
    }
    if (!m_info.tagline.isEmpty()) {
        painter->setOpacity(0.88);
        painter->setFont(m_geometry.taglineFont);
        painter->drawText(m_geometry.tagline, align,
                          elide(m_geometry.taglineFont, m_geometry.tagline, m_info.tagline));
        painter->setOpacity(1.0);
    }

    QString meta = m_info.version;
    if (!m_info.build.isEmpty()) {
        meta = meta.isEmpty() ? m_info.build : meta + QStringLiteral(" · ") + m_info.build;
    }
    if (!meta.isEmpty() && m_layoutKind != Layout::Compact) {
        painter->setOpacity(0.78);
        painter->setFont(m_geometry.metaFont);
        painter->drawText(m_geometry.meta, align,
                          elide(m_geometry.metaFont, m_geometry.meta, meta));
        painter->setOpacity(1.0);
    }

    const QString status = message();
    if (!status.isEmpty()) {
        painter->setOpacity(0.9);
        painter->setFont(m_geometry.messageFont);
        painter->drawText(m_geometry.message, align,
                          elide(m_geometry.messageFont, m_geometry.message, status));
        painter->setOpacity(1.0);
    }

    // Last, so the type is already on the page it may sit near: the band is
    // clipped to the window and cannot touch it, but painting it last keeps
    // that true by construction rather than by arithmetic.
    drawScrollBar(painter);
}

void VkSplashScreen::drawOrnament(QPainter *painter) const
{
    if (m_ornament == Ornament::None) {
        return;
    }

    // The base opacities, light scheme, per §5.  Dark gets kDarkOrnamentBoost
    // on top: on near-black a 6% wash of a mid-tone accent is barely there,
    // and the ornament is meant to be noticed.
    qreal alpha = 0.0;
    switch (m_ornament) {
    case Ornament::Ghost: alpha = 0.06; break;
    case Ornament::Grid:  alpha = 0.10; break;
    case Ornament::Wedge: alpha = 0.14; break;
    case Ornament::None:
        return;
    }
    if (m_dark) {
        alpha *= kDarkOrnamentBoost;
    }

    const qreal W = width();
    const qreal H = height();

    switch (m_ornament) {
    case Ornament::Ghost: {
        // The symbol alone at 2.2× the screen height, bleeding off the right
        // edge: the same mark that sits in front of it, a size nobody could
        // mistake for real content, one notch above invisible.
        if (m_ghost.isNull()) {
            return;
        }
        const qreal markW = 2.2 * H * kMarkAspect;
        const qreal x = W - markW * 0.55;
        painter->save();
        painter->setOpacity(alpha);
        painter->drawPixmap(QRectF(x, (H - 2.2 * H) / 2.0, markW, 2.2 * H),
                            m_ghost, QRectF(QPointF(), QSizeF(m_ghostLogical)));
        painter->restore();
        break;
    }
    case Ornament::Grid: {
        // Squares in exact device-pixel positions, so the grid is one crisp
        // dot per square on a HiDPI screen too and never reads as a
        // checkerboard.  Antialiasing stays off in here: a 1px square with
        // antialiased corners is a grey smudge, not a square.
        //
        // The square is three device pixels, not one, and the opacity is
        // twice what the spec first asked for: a single device pixel of a
        // mid-tone accent at 5% is not an ornament, it is a rounding error.
        // At three pixels and 10% it reads as a plotted grid without
        // competing with the type.
        const qreal dpr = qreal(qApp->devicePixelRatio());
        painter->save();
        painter->setOpacity(alpha);
        painter->setRenderHint(QPainter::Antialiasing, false);
        for (int devX = 24; devX < qRound(W * dpr); devX += 24) {
            for (int devY = 24; devY < qRound(H * dpr); devY += 24) {
                // A brush fill keeps pen width out of the equation, so HiDPI
                // and 1x screens get the same dot.
                painter->fillRect(QRectF(devX / dpr, devY / dpr,
                                         3.0 / dpr, 3.0 / dpr),
                                  QColor(m_scheme.a));
            }
        }
        painter->restore();
        break;
    }
    case Ornament::Wedge: {
        // A diagonal wedge across the bottom-right corner: the legs run out
        // to 0.62 of each edge, so it reaches for the corner without sliding
        // under the centred text column.
        painter->save();
        painter->setOpacity(alpha);
        QLinearGradient g(W * 0.62, H, W, H * 0.62);
        g.setColorAt(0.0, QColor(m_scheme.a));
        g.setColorAt(1.0, QColor(m_scheme.b));
        painter->setPen(Qt::NoPen);
        painter->setBrush(g);
        painter->drawPolygon(QPolygonF()
                                 << QPointF(W * 0.62, H)
                                 << QPointF(W, H)
                                 << QPointF(W, H * 0.62));
        painter->restore();
        break;
    }
    case Ornament::None:
        break;
    }
}

} // namespace VkBrand