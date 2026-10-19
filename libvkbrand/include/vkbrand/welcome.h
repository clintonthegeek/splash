// The branded band at the top of an application's welcome page.
//
// docs/SURFACES.md §1.1.  Like the splash, everything on it — the wash, the
// lockup, the type, the dithered rule — is derived from one VkBrand::Scheme,
// so an application picks its stop and changes nothing else.  Unlike the
// splash it is a widget that lives inside a layout for a long time, so it
// sizes itself from its own width rather than from a designed rectangle: the
// height is a function of the width the layout gives it.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QIcon>
#include <QWidget>

class QPaintEvent;
class QResizeEvent;

namespace VkBrand
{

class VkWelcomeHeader : public QWidget
{
    Q_OBJECT

public:
    struct AppInfo
    {
        QString name;     ///< "DirectDAV"
        QString tagline;  ///< optional, one line
        QIcon icon;       ///< the application's own icon; may be null
    };

    explicit VkWelcomeHeader(const AppInfo &info, QWidget *parent = nullptr);

    void setScheme(const Scheme &scheme);
    void setDark(bool dark);
    Scheme scheme() const;

    /// The recommended height for the current width.
    int recommendedHeight() const;

    /// The recommended height for a header `width` logical pixels wide.
    static int recommendedHeightForWidth(int width);

    /// The vertical dithered strip down the left edge, as in the Stack splash
    /// layout.  Optional; on by default.
    void setLeftStrip(bool on);
    bool hasLeftStrip() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    // The lockup is rasterised for the box the current height implies, so a
    // resize must re-derive it rather than stretch the old one.
    void resizeEvent(QResizeEvent *event) override;

private:
    void rebuild();

    AppInfo m_info;
    Scheme m_scheme;
    bool m_dark = false;
    bool m_strip = true;
    QPixmap m_lockup;      ///< the family lockup, in the scheme's colours, DPR-scaled
    QSize m_lockupDevice;  ///< m_lockup in device pixels
    QSize m_lockupLogical; ///< m_lockup in logical pixels: the source rect
                            /// drawPixmap wants, the device pixel ratio
                            /// having already been divided out of it
    bool m_useIcon = false;
};

} // namespace VkBrand
