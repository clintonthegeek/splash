// The family's about dialog.
//
// The structure and the behaviour are the standard ones — an icon, a version,
// a description, credits, a licence, a link and a Close button — and the skin
// is the family's: one Scheme decides every colour, the way it does on the
// splash screen and the welcome header, so twenty applications can look like
// they belong together without anyone maintaining a style sheet per app.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "vkbrand/palette.h"

#include <QDialog>
#include <QIcon>
#include <QStringList>

class QScrollArea;

namespace VkBrand
{

/**
 * The replacement for KAboutApplicationDialog, for applications that want the
 * family look outright rather than a themed KDE box.
 *
 * The dialog is a fixed 480x360 composition, sized the way the splash screen
 * is: every type size is a fraction of the dialog's height, so the parts keep
 * their relationship to each other no matter what font stack the platform
 * hands back.  The body scrolls, so a long licence text degrades into a
 * scrollbar instead of into a clipped paragraph.
 */
class VkAboutDialog : public QDialog
{
    Q_OBJECT

public:
    struct AppInfo
    {
        QString name;        ///< "DirectDAV"
        QString version;     ///< "1.4.2"
        QString build;       ///< optional build id
        QString description; ///< one or two sentences about the application
        QString website;     ///< "https://vibekoder.ca"
        QString licenseName; ///< "GPL-3.0-or-later"
        QString licenseText; ///< the licence text, may be empty
        QStringList credits; ///< people and projects
        QIcon icon;          ///< the application's own icon; may be null
    };

    /// @param parent Optional font source: when it is given, its font family
    /// is inherited so the dialog matches the window that opened it, exactly
    /// as the splash screen does.
    explicit VkAboutDialog(const AppInfo &info, const Scheme &scheme,
                           bool dark = false, QWidget *parent = nullptr);

private:
    class Header;
    class Footer;

    /// The widget painting the icon plate, the name and the dithered rule.
    Header *m_header = nullptr;
    /// The description, credits and licence; a scroll area because licence
    /// text is not the dialog's to size.
    QScrollArea *m_body = nullptr;
    /// The mark, the "A vibekoder.ca application" line, the link, the button.
    Footer *m_footer = nullptr;

    AppInfo m_info;
    Scheme m_scheme;
    bool m_dark = false;
    /// The background wash: the splash's 11% accent wash, boosted for dark
    /// mode by the family's ornament multiplier.
    qreal m_washAlpha = 0.0;

protected:
    void paintEvent(QPaintEvent *event) override;
};

} // namespace VkBrand
