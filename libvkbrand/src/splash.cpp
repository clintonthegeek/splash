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

/// Hairline of full-strength accent along the top edge.
constexpr qreal kTopRuleFraction = 0.016;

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

void VkSplashScreen::setShowProgress(bool on)
{
    if (m_showProgress == on) {
        return;
    }
    m_showProgress = on;
    rebuild();
}

bool VkSplashScreen::showsProgress() const
{
    return m_showProgress;
}

void VkSplashScreen::setProgress(int percent)
{
    const int clamped = qBound(0, percent, 100);
    if (clamped == m_progress) {
        return;
    }
    m_progress = clamped;
    update();
}

int VkSplashScreen::progress() const
{
    return m_progress;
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

void VkSplashScreen::drawDitherBar(QPainter *painter, const QRectF &where) const
{
    if (where.isEmpty()) {
        return;
    }

    // The bar is computed at device resolution and drawn at its layout
    // rectangle with the device pixel ratio set on the pixmap, so a HiDPI
    // screen gets single-device-pixel dots.  A dither made of 2x2
    // logical-pixel blocks is not a dither.
    const qreal dpr = qreal(qApp->devicePixelRatio());
    const int x = qRound(where.left() * dpr);
    const int y = qRound(where.top() * dpr);
    const int w = qRound(where.width() * dpr);
    const int h = qRound(where.height() * dpr);
    if (w <= 0 || h <= 0) {
        return;
    }

    const QPixmap bar = ditherBar(m_scheme, w, h, s_ditherPaletteSize, dpr);
    // The source rectangle is in the pixmap's logical coordinates, which is
    // what the device pixel ratio has already divided out: the bar's logical
    // size is the layout rectangle's size, not its device size.
    painter->drawPixmap(QRectF(x / dpr, y / dpr, w / dpr, h / dpr), bar,
                        QRectF(0, 0, w / dpr, h / dpr));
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
    out.barHeight = m_showProgress ? qMax(3.0, H * 0.012) : 0.0;

    const QFontMetricsF fmName(out.nameFont);
    const QFontMetricsF fmTagline(out.taglineFont);
    const QFontMetricsF fmMeta(out.metaFont);

    const qreal hName = m_info.name.isEmpty() ? 0.0 : fmName.height();
    const qreal hTagline = m_info.tagline.isEmpty() ? 0.0 : fmTagline.height();
    const qreal hMeta = fmMeta.height();

    const qreal ruleH = qMax(2.0, H * 0.0085);

    out.topRule = QRectF(0, 0, W, qMax(3.0, H * kTopRuleFraction));
    // The content area sits under the hairline and stops above the progress
    // bar, so every layout composes inside the same band between them.
    const qreal y0 = out.topRule.height() + H * 0.01;
    const qreal y1 = H - out.barHeight - H * 0.01;

    // The status line is anchored to the bottom in every layout, so messages
    // of different heights never move the composition above them.
    out.message = QRectF(W * 0.085, y1 - fmMeta.height(), W * 0.83, fmMeta.height());

    switch (m_layoutKind) {
    case Layout::Standard: {
        const qreal padX = W * 0.085;
        const qreal lockupW = qMin(W - 2 * padX, W * 0.66);
        const qreal lockupH = lockupW / kLockupAspect;

        // Gaps are §3's fractions of H: 4.2% above and below the rule, 2.6%
        // between name and tagline, 2.0% between tagline and version.
        const qreal gapLockup = H * 0.042;
        const qreal gapRule = H * 0.042;
        const qreal gapName = H * 0.026;
        const qreal gapMeta = H * 0.020;

        const qreal contentH = lockupH + ruleH + hName + hTagline + hMeta
            + gapLockup + gapRule + gapName + gapMeta;
        // Optical centring: a lockup balanced on the mathematical centre sits
        // low, because the two small lines of type beneath it carry more
        // weight than the mark above it.  A small upward bias is the usual
        // correction.
        const qreal top = y0 + (y1 - y0 - contentH) / 2.0 - H * 0.025;

        qreal y = top;
        out.lockup = QRectF((W - lockupW) / 2.0, y, lockupW, lockupH);
        y += lockupH + gapLockup;
        const qreal ruleW = W * 0.24;
        out.rule = QRectF((W - ruleW) / 2.0, y, ruleW, ruleH);
        y += ruleH + gapRule;
        out.name = QRectF(padX, y, W - 2 * padX, hName);
        y += hName + gapName;
        out.tagline = QRectF(padX, y, W - 2 * padX, hTagline);
        y += hTagline + gapMeta;
        out.meta = QRectF(padX, y, W - 2 * padX, hMeta);
        break;
    }

    case Layout::Banner: {
        // Left column holds the mark, right column the type; the vertical
        // rule is the same dithered bar turned on its side, standing in the
        // gap between the 34% and 40% marks where no column lays claim.
        out.typeAlign = Qt::AlignLeft;
        const qreal lockupW = W * 0.34 * 0.78;
        const qreal lockupH = lockupW / kLockupAspect;
        out.lockup = QRectF((W * 0.34 - lockupW) / 2.0,
                            (y0 + y1 - lockupH) / 2.0, lockupW, lockupH);
        const qreal ruleW = W * 0.014;
        out.rule = QRectF(W * 0.37 - ruleW / 2.0, y0, ruleW, y1 - y0);

        const qreal gapName = H * 0.026;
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
        const qreal stack = nH + gapName + tH + gapMeta + hM;
        qreal y = y0 + ((y1 - y0) - stack) / 2.0;
        out.name = QRectF(textX, y, textW, nH);
        y += nH + gapName;
        out.tagline = QRectF(textX, y, textW, tH);
        y += tH + gapMeta;
        out.meta = QRectF(textX, y, textW, hM);
        break;
    }

    case Layout::Stack: {
        // The strip runs down the left edge, dithered top to bottom, so the
        // tall shape carries a vertical accent the horizontal layouts get
        // from the rule under the lockup.
        const qreal stripW = W * 0.014;
        out.strip = QRectF(0, y0, stripW, y1 - y0);

        const qreal padX = W * 0.06;
        const qreal lockupW = qMin(W - 2 * padX - stripW, W * 0.62);
        const qreal lockupH = lockupW / kLockupAspect;

        const qreal gapLockup = H * 0.042;
        const qreal gapRule = H * 0.042;
        const qreal gapName = H * 0.026;
        const qreal gapMeta = H * 0.020;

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
        // the version line itself is anchored to the bottom.  A tall splash
        // that is merely top-anchored leaves a third of itself empty, and
        // empty reads as unfinished rather than as calm.
        const qreal lockupTop = H * 0.16;
        const qreal metaBottom = y1 - H * 0.06;
        const qreal blockTop = lockupTop + lockupH + gapLockup;
        const qreal blockBottom = metaBottom - hM - gapMeta;
        const qreal blockH = gapRule + ruleH + gapName + nH + tH;
        const qreal blockY = qMax(blockTop,
                                  blockTop + (blockBottom - blockTop - blockH) / 2.0);

        out.lockup = QRectF(stripW + (W - stripW - lockupW) / 2.0, lockupTop, lockupW, lockupH);
        qreal y = blockY;
        const qreal ruleW = W * 0.40;
        out.rule = QRectF((W - ruleW) / 2.0, y, ruleW, ruleH);
        y += ruleH + gapRule;
        out.name = QRectF(padX, y, W - 2 * padX - stripW, nH);
        y += nH + gapName;
        out.tagline = QRectF(padX, y, W - 2 * padX - stripW, tH);
        out.meta = QRectF(padX, metaBottom - hM, W - 2 * padX - stripW, hM);
        break;
    }

    case Layout::Hero: {
        // The symbol alone, and no wordmark anywhere: the whole point of the
        // layout is that the application introduces itself by name.
        out.lockupIsMark = true;
        const qreal markW = W * 0.15;
        const qreal markH = markW / kMarkAspect;

        const qreal gapMark = H * 0.042;
        const qreal gapRule = H * 0.042;
        const qreal gapName = H * 0.026;
        const qreal gapRule2 = H * 0.042;

        out.nameFont = uiFont(H * 0.13, QFont::DemiBold);
        out.taglineFont = uiFont(H * 0.046);
        out.metaFont = uiFont(H * 0.037);
        const QFontMetricsF fmN(out.nameFont);
        const QFontMetricsF fmT(out.taglineFont);
        const QFontMetricsF fmM(out.metaFont);
        const qreal nH = m_info.name.isEmpty() ? 0.0 : fmN.height();
        const qreal tH = m_info.tagline.isEmpty() ? 0.0 : fmT.height();
        const qreal hM = fmM.height();
        const qreal ruleW = W * 0.16;

        const qreal padX = W * 0.085;
        const qreal content = markH + gapMark + nH + gapName + tH
            + gapRule2 + ruleH + gapMark + hM;
        const qreal top = y0 + (y1 - y0 - content) / 2.0;
        qreal y = top;
        out.lockup = QRectF((W - markW) / 2.0, y, markW, markH);
        y += markH + gapMark;
        out.name = QRectF(padX, y, W - 2 * padX, nH);
        y += nH + gapName;
        out.tagline = QRectF(padX, y, W - 2 * padX, tH);
        y += tH + gapRule2;
        out.rule = QRectF((W - ruleW) / 2.0, y, ruleW, ruleH);
        y += ruleH + gapMark;
        out.meta = QRectF(padX, y, W - 2 * padX, hM);
        break;
    }

    case Layout::Compact: {
        // One line, one gap, no rule: the version stands after the name under
        // a middle dot, so the whole splash is a lockup and a single sentence.
        const qreal lockupW = W * 0.58;
        const qreal lockupH = lockupW / kLockupAspect;
        const qreal gap = H * 0.042;
        out.nameFont = uiFont(H * 0.085, QFont::DemiBold);
        const QFontMetricsF fmN(out.nameFont);
        const qreal lineH = fmN.height();
        const qreal content = lockupH + gap + lineH;
        const qreal top = y0 + (y1 - y0 - content) / 2.0;
        out.lockup = QRectF((W - lockupW) / 2.0, top, lockupW, lockupH);
        out.name = QRectF(W * 0.06, top + lockupH + gap, W * 0.88, lineH);
        // No rule and no separate version line: the message font stays the
        // only extra thing on screen, at the bottom, when there is a message.
        out.taglineFont = out.nameFont;
        out.metaFont = out.nameFont;
        out.messageFont = uiFont(H * 0.055);
        break;
    }
    }

    out.progress = QRectF(0, H - out.barHeight, W, out.barHeight);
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
    // on every paint; the bleed also keeps it off the repaint fast path in
    // show/progress updates, which are frequent.  It is a single colour: it
    // is a wash of the accent, not a mark.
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

    // finish(QWidget *) is close() and a mouse click is hide(); neither can be
    // intercepted, so this is where every exit path lands.  Ignoring the event
    // would leave the widget stuck, because QWidget::setVisible() then decides
    // it is already in the state it was asked to change to.  Instead the hide
    // is allowed to happen and the window is put back for the length of the
    // fade, which is invisible because nothing has been repainted since.
    if (qApp->closingDown() || m_completed || m_fadingOut || !m_everShown) {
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
    beginFadeOut();
}

void VkSplashScreen::drawContents(QPainter *painter)
{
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

    // Full-strength accent, where it is a line rather than a field: a dithered
    // hairline along the top edge, and the layout's rule — horizontal in
    // Standard/Hero, vertical in Banner/Stack — wherever the arrangement
    // puts it.  These carry the brand at full saturation without putting any
    // text on top of it, and they are made of the scheme's own colours rather
    // than a third colour a smooth ramp would have invented.
    drawDitherBar(painter, m_geometry.topRule);
    drawDitherBar(painter, m_geometry.strip);
    drawDitherBar(painter, m_geometry.rule);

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

    if (m_showProgress) {
        // Track in `plate`, fill in `a`: on a `paper` background these are the
        // two colours that are actually meant to be looked at rather than read.
        painter->fillRect(m_geometry.progress, QColor(m_scheme.plate));
        const qreal done = m_geometry.progress.width() * m_progress / 100.0;
        if (done > 0.0) {
            painter->fillRect(QRectF(m_geometry.progress.topLeft(),
                                     QSizeF(done, m_geometry.progress.height())),
                              QColor(m_scheme.a));
        }
    }
}

void VkSplashScreen::drawOrnament(QPainter *painter) const
{
    if (m_ornament == Ornament::None) {
        return;
    }

    // The base opacities, light scheme, per §4.  Dark gets kDarkOrnamentBoost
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