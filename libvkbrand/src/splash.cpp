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

/// The designed size.  A splash screen is a fixed-size popup; QSplashScreen
/// never grows to fit a message, and neither does this.
QSize designSize()
{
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
    resize(designSize());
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

QSize VkSplashScreen::designedSize()
{
    return designSize();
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
    painter->drawPixmap(QRectF(x / dpr, y / dpr, w / dpr, h / dpr), bar,
                        QRectF(0, 0, w, h));
}

VkSplashScreen::Layout VkSplashScreen::computeLayout() const
{
    const qreal W = width();
    const qreal H = height();

    Layout out;
    out.nameFont = uiFont(H * 0.093, QFont::DemiBold);
    out.taglineFont = uiFont(H * 0.043);
    out.metaFont = uiFont(H * 0.037);
    out.messageFont = uiFont(H * 0.040);
    out.barHeight = m_showProgress ? qMax(3.0, H * 0.012) : 0.0;

    const qreal padX = W * 0.085;
    const qreal lockupW = qMin(W - 2 * padX, W * 0.66);
    const qreal lockupH = lockupW / kLockupAspect;

    const QFontMetricsF fmName(out.nameFont);
    const QFontMetricsF fmTagline(out.taglineFont);
    const QFontMetricsF fmMeta(out.metaFont);

    const qreal hName = m_info.name.isEmpty() ? 0.0 : fmName.height();
    const qreal hTagline = m_info.tagline.isEmpty() ? 0.0 : fmTagline.height();
    const qreal hMeta = fmMeta.height();

    const qreal ruleH = qMax(2.0, H * 0.0085);
    const qreal gapLockup = H * 0.042;
    const qreal gapRule = H * 0.042;
    const qreal gapName = H * 0.026;
    const qreal gapMeta = H * 0.020;

    out.topRule = QRectF(0, 0, W, qMax(3.0, H * kTopRuleFraction));

    const qreal contentH = lockupH + ruleH + hName + hTagline + hMeta
        + gapLockup + gapRule + gapName + gapMeta;
    // Optical centring: a lockup balanced on the mathematical centre sits low,
    // because the two small lines of type beneath it carry more weight than
    // the mark above it.  A small upward bias is the usual correction.
    const qreal top = (H - contentH) / 2.0 - H * 0.025;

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

    // The status line is anchored to the bottom, so it does not jump about as
    // messages of different heights come and go and it always clears the bar.
    out.message = QRectF(padX,
                         H - out.barHeight - H * 0.05 - fmMeta.height(),
                         W - 2 * padX,
                         fmMeta.height());
    out.progress = QRectF(0, H - out.barHeight, W, out.barHeight);
    return out;
}

void VkSplashScreen::rebuild()
{
    const SchemeInfo stop = schemeByKey(m_info.schemeKey);
    m_scheme = Scheme::at(stop.theta, m_dark);
    m_layout = computeLayout();

    // The mark is drawn in the scheme's own two colours, on paper.  That is the
    // whole point of it: reversing the lockup out of a wash built from `a` and
    // `b` would make it monochrome, and a monochrome VibeKoder is not a
    // VibeKoder.  Because the background is `paper`, the two colours have
    // nowhere to disappear into.
    const qreal dpr = qreal(qApp->devicePixelRatio());
    const QSize box(qRound(m_layout.lockup.width()), qRound(m_layout.lockup.height()));
    m_lockupDevice = box * dpr;
    m_lockup = Logo::pixmap(m_scheme, m_lockupDevice, Qt::AlignCenter);
    m_lockup.setDevicePixelRatio(dpr);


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

    // Full-strength accent, where it is a line rather than a field: a dithered
    // hairline along the top edge, and a short dithered rule under the lockup.
    // These carry the brand at full saturation without putting any text on top
    // of it, and they are made of the scheme's own colours rather than a third
    // colour a smooth ramp would have invented.
    drawDitherBar(painter, m_layout.topRule);

    if (!m_lockup.isNull()) {
        painter->drawPixmap(m_layout.lockup, m_lockup, QRectF(QPointF(), QSizeF(m_lockupDevice)));
    }

    drawDitherBar(painter, m_layout.rule);

    painter->setPen(ink);
    if (!m_info.name.isEmpty()) {
        painter->setFont(m_layout.nameFont);
        painter->drawText(m_layout.name, Qt::AlignHCenter | Qt::AlignBottom,
                          elide(m_layout.nameFont, m_layout.name, m_info.name));
    }
    if (!m_info.tagline.isEmpty()) {
        painter->setOpacity(0.88);
        painter->setFont(m_layout.taglineFont);
        painter->drawText(m_layout.tagline, Qt::AlignHCenter | Qt::AlignBottom,
                          elide(m_layout.taglineFont, m_layout.tagline, m_info.tagline));
        painter->setOpacity(1.0);
    }

    QString meta = m_info.version;
    if (!m_info.build.isEmpty()) {
        meta = meta.isEmpty() ? m_info.build : meta + QStringLiteral(" · ") + m_info.build;
    }
    if (!meta.isEmpty()) {
        painter->setOpacity(0.78);
        painter->setFont(m_layout.metaFont);
        painter->drawText(m_layout.meta, Qt::AlignHCenter | Qt::AlignBottom,
                          elide(m_layout.metaFont, m_layout.meta, meta));
        painter->setOpacity(1.0);
    }

    const QString status = message();
    if (!status.isEmpty()) {
        painter->setOpacity(0.9);
        painter->setFont(m_layout.messageFont);
        painter->drawText(m_layout.message, Qt::AlignHCenter | Qt::AlignBottom,
                          elide(m_layout.messageFont, m_layout.message, status));
        painter->setOpacity(1.0);
    }

    if (m_showProgress) {
        // Track in `plate`, fill in `a`: on a `paper` background these are the
        // two colours that are actually meant to be looked at rather than read.
        painter->fillRect(m_layout.progress, QColor(m_scheme.plate));
        const qreal done = m_layout.progress.width() * m_progress / 100.0;
        if (done > 0.0) {
            painter->fillRect(QRectF(m_layout.progress.topLeft(),
                                     QSizeF(done, m_layout.progress.height())),
                              QColor(m_scheme.a));
        }
    }
}

} // namespace VkBrand