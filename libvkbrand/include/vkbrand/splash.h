// The VibeKoder splash screen.
//
// One widget for the whole family: everything on screen — the wash, the
// frame, the lockup, the type, the scroll bar and the widget palette — is
// derived from a single VkBrand::Scheme, so an application picks its stop out
// of VkBrand::schemes() and changes nothing else.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QPalette>
#include <QPixmap>
#include <QSplashScreen>

class QEvent;
class QHideEvent;
class QPainter;
class QPropertyAnimation;
class QResizeEvent;
class QTimer;

namespace VkBrand
{

/**
 * A QSplashScreen themed from a Scheme.
 *
 * The whole QSplashScreen contract still holds: show() / showMessage() /
 * finish() / finish(QWidget *) all work as they always did, the widget never
 * resizes itself to fit a message, and both fades are non-blocking
 * QPropertyAnimation runs rather than a nested event loop.
 *
 * QSplashScreen eats QEvent::Show and QEvent::Paint itself and never reaches
 * QWidget::showEvent()/paintEvent(), so both are handled here by overriding
 * event() and drawContents() — the two extension points it actually leaves.
 */
class VkSplashScreen : public QSplashScreen
{
    Q_OBJECT

    /// Eased progress of the one-shot scroll animation: 0 at the start of the
    /// animation, 1 at the end.  A property so QPropertyAnimation, not a
    /// 60 Hz timer, drives the repaints.
    Q_PROPERTY(qreal scrollProgress READ scrollProgress WRITE setScrollProgress)

public:
    struct AppInfo
    {
        QString name;       ///< "DirectDAV"
        QString tagline;    ///< optional, one line
        QString version;    ///< "1.4.2"
        QString build;      ///< optional build id, shown small
        QString schemeKey;  ///< key into schemes(); "canonical" when empty
    };

    /// @param parent Optional font source.  QSplashScreen is always a
    /// top-level window, so the splash is never a child of it; when a parent
    /// is given its font family is inherited so the splash matches the window
    /// it is about to hand over to.
    explicit VkSplashScreen(const AppInfo &info, QWidget *parent = nullptr);

    /// The shape of the splash.  The sizes are designed per layout in
    /// docs/LAYOUTS.md §1; everything else about the composition — font
    /// sizes, frames, gaps — is a fraction of the widget's own box, so a
    /// layout scales if a caller forces another size on it.
    enum class Layout
    {
        Standard,  ///< 480x300, the vertical stack; the family default
        Banner,    ///< 760x200, wide: mark left, type right, left-aligned
        Stack,     ///< 320x480, tall: mark above, type below
        Hero,      ///< 640x300, the name is the subject, symbol alone above
        Compact    ///< 360x200, one line of type
    };

    /// An accent-coloured shape behind the content.  Never on top of the
    /// type, never carrying meaning, one at a time.  See docs/LAYOUTS.md §5.
    enum class Ornament
    {
        None,
        Ghost,  ///< the symbol alone, huge and faint, bleeding off the right edge
        Grid,   ///< 3-device-pixel accent squares every 24 device pixels
        Wedge   ///< a diagonal wedge in the a→b gradient, bottom-right corner
    };

    /// Convenience: the current application name and version, "canonical" scheme.
    static VkSplashScreen *forCurrentApp(QWidget *parent = nullptr);

    /// The size the current layout is drawn for.
    QSize designedSize() const;

    /// The size a given layout is designed at.  Asking does not change
    /// anything; use setLayout() for that.
    static QSize designedSizeOf(Layout layout);

    /// The arrangement of mark, type, frame and scroll bar.  Each layout has
    /// a designed size in docs/LAYOUTS.md §1; setLayout() resizes the splash
    /// to it, so an application never calls resize() on a splash itself.
    void setLayout(Layout layout);
    Layout layout() const;

    /// One shape drawn behind the content, per docs/LAYOUTS.md §5.  At most
    /// one is on at a time; setOrnament replaces the previous one.
    void setOrnament(Ornament ornament);
    Ornament ornament() const;

    void setDark(bool dark);
    bool isDark() const;

    /// The shortest time the splash stays on screen, in milliseconds; 2000 by
    /// default.  Every exit path — finish(), QSplashScreen::finish(widget),
    /// a click, close() — is deferred until it has elapsed, so the screen is
    /// never a flash.  The scroll animation runs over the same time.
    void setMinimumDuration(int ms);
    int minimumDuration() const;

    /// 0..1, clamped.  Normally written by the scroll animation; setting it
    /// by hand pins the band, which is how --shot captures a still frame.
    qreal scrollProgress() const;
    void setScrollProgress(qreal progress);

    /// The number of colours the dithered bars are mixed from: 2, 3 or 4.
    /// See docs/DITHER.md §3.  The family uses one value everywhere; the
    /// default is 2.  Anything else is rejected with a warning and the
    /// previous value is kept.
    static void setDitherPaletteSize(int size);
    static int ditherPaletteSize();

    /// The colours this splash is using, so the main window can match them.
    Scheme scheme() const;

    /// A QPalette carrying the same scheme, for a window that opens behind it.
    static QPalette windowPalette(const Scheme &scheme, bool dark);

    /// Animated, non-blocking exit.  QSplashScreen only has finish(QWidget *),
    /// which reaches close(); both paths end up fading out here.
    void finish();
    using QSplashScreen::finish;

protected:
    bool event(QEvent *e) override;
    void drawContents(QPainter *painter) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    /// Everything derived from the current pixel size, plus the slots each
    /// layout fills.  Some rectangles stay empty in some layouts — the tagline
    /// wherever a tagline is absent, the lockup in Hero — because a slot
    /// nobody draws costs nothing.  The frame and the scroll window are in
    /// every layout: they are the parts that do not move.
    struct Geometry
    {
        QRectF topFrame;   ///< solid `a`, full bleed
        QRectF bottomFrame;///< solid `a`, full bleed, identical weight
        QRectF lockup;     ///< full lockup; empty in Hero, which has no wordmark
        QRectF scroll;     ///< the window the dithered band slides through
        QRectF name;
        QRectF tagline;
        QRectF meta;
        QRectF message;
        QFont nameFont;
        QFont taglineFont;
        QFont metaFont;
        QFont messageFont;
        Qt::Alignment typeAlign = Qt::AlignHCenter; ///< centred layouts vs Banner's left column
        bool lockupIsMark = false; ///< Hero draws the symbol alone in the lockup slot
    };

    void rebuild();
    void centreOnScreen();
    Geometry computeGeometry() const;
    QFont uiFont(qreal pixelSize, QFont::Weight weight = QFont::Normal) const;
    void drawOrnament(QPainter *painter) const;
    void drawScrollBar(QPainter *painter);
    void buildScrollBand();
    void beginFadeIn();
    void beginFadeOut();
    void beginScroll();
    void requestExit();
    void scheduleMinimum();
    bool minimumElapsed() const;
    void onMinimumElapsed();
    void onFadeFinished();

    AppInfo m_info;
    Scheme m_scheme;
    Layout m_layoutKind = Layout::Standard;
    Ornament m_ornament = Ornament::None;
    bool m_dark = false;
    int m_minimumDurationMs = 2000;
    qreal m_scrollProgress = 0.0;

    QFont m_baseFont;    ///< Cantarell when installed, else whatever Qt picked
    QPixmap m_lockup;    ///< the lockup or the mark alone, in the scheme's own colours
    QSize m_lockupDevice;///< m_lockup in device pixels
    QSize m_lockupLogical;///< m_lockup in logical pixels: the source rect
                             /// drawPixmap wants, because the device pixel
                             /// ratio has already been divided out of it
    QPixmap m_ghost;     ///< the Ghost ornament's mark, at its own size
    QSize m_ghostDevice; ///< m_ghost in device pixels
    QSize m_ghostLogical;///< m_ghost in logical pixels
    QPixmap m_scrollBand;///< the two ramps, 2w x h, at device resolution
    QSizeF m_scrollBandLogical;///< the band in logical pixels, for drawPixmap
    int m_scrollBandPalette = 0;///< palette size the band was dithered with
    Geometry m_geometry;

    QPropertyAnimation *m_opacity = nullptr;
    QPropertyAnimation *m_scroll = nullptr;
    QTimer *m_minimumTimer = nullptr;
    QElapsedTimer m_shownClock; ///< started on the first painted frame; drives the minimum
    bool m_everShown = false;
    bool m_scrollStarted = false;
    bool m_fadingOut = false;
    bool m_completed = false;
    bool m_restorePending = false;
    bool m_finishRequested = false;
};

} // namespace VkBrand