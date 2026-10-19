// The VibeKoder splash screen.
//
// One widget for the whole family: everything on screen — the wash, the
// lockup, the type, the progress bar and the widget palette — is derived from
// a single VkBrand::Scheme, so an application picks its stop out of
// VkBrand::schemes() and changes nothing else.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QColor>
#include <QFont>
#include <QPalette>
#include <QPixmap>
#include <QSplashScreen>

class QEvent;
class QHideEvent;
class QPainter;
class QPropertyAnimation;
class QResizeEvent;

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

    /// Convenience: the current application name and version, "canonical" scheme.
    static VkSplashScreen *forCurrentApp(QWidget *parent = nullptr);

    /// 480x300, the size the layout is drawn for and the size it keeps.
    static QSize designedSize();

    void setDark(bool dark);
    bool isDark() const;

    /// Determinate progress bar along the bottom; off by default.
    void setShowProgress(bool on);
    bool showsProgress() const;

    /// 0..100, clamped.  Only visible when setShowProgress(true).
    void setProgress(int percent);
    int progress() const;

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
    /// Everything derived from the current pixel size, so the composition
    /// scales with the widget instead of being pinned to magic numbers.
    struct Layout
    {
        QRectF topRule;  ///< hairline of full-strength accent along the top edge
        QRectF lockup;
        QRectF rule;     ///< the dithered a → b rule under the lockup
        QRectF name;
        QRectF tagline;
        QRectF meta;
        QRectF message;
        QRectF progress;
        QFont nameFont;
        QFont taglineFont;
        QFont metaFont;
        QFont messageFont;
        qreal barHeight = 0.0;
    };

    void rebuild();
    void centreOnScreen();
    Layout computeLayout() const;
    QFont uiFont(qreal pixelSize, QFont::Weight weight = QFont::Normal) const;
    void drawDitherBar(QPainter *painter, const QRectF &where) const;
    void beginFadeIn();
    void beginFadeOut();
    void onFadeFinished();

    AppInfo m_info;
    Scheme m_scheme;
    bool m_dark = false;
    bool m_showProgress = false;
    int m_progress = 0;

    QFont m_baseFont;    ///< Cantarell when installed, else whatever Qt picked
    QPixmap m_lockup;    ///< the lockup in the scheme's own colours, at device pixel ratio
    QSize m_lockupDevice;///< m_lockup in device pixels, i.e. the source rect
    Layout m_layout;

    QPropertyAnimation *m_opacity = nullptr;
    bool m_everShown = false;
    bool m_fadingOut = false;
    bool m_completed = false;
    bool m_restorePending = false;
};

} // namespace VkBrand