// SPDX-License-Identifier: GPL-3.0-or-later

// The family's about dialog, per docs/SURFACES.md §2.
//
// The dialog is painted in three deliberately different bands — a header that
// carries the brand, a body that carries reading matter, a footer that says
// who made it — because an about box where every part looks the same is an
// about box nobody reads.  Every colour comes from one Scheme: the accents
// appear only as graphics (the icon plate, the dithered rule, the focused
// button), never as text, and the type is always ink blended over paper.

#include "vkbrand/about.h"

#include "vkbrand/dither.h"
#include "vkbrand/logo.h"
#include "vkbrand/splash.h"

#include <QApplication>
#include <QColor>
#include <QFile>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include <QtGlobal>
#include <QtMath>

namespace VkBrand
{

namespace
{

/**
 * How much accent colour is laid over `paper` to warm the background — the
 * same 11% wash the splash and the welcome header use, so all three surfaces
 * read as one family.  In dark mode the ornaments get 1.6 times the opacity
 * (docs/LAYOUTS.md §4): on near-black an 11% wash of a mid-tone accent is
 * barely there, and the point of an ornament is to be noticed.
 */
constexpr qreal kWashAlpha = 0.11;
constexpr qreal kDarkOrnamentBoost = 1.6;

/// The dialog's designed height.  Every type size in the specification is a
/// percentage of this; fixing it once here keeps those percentages honest.
constexpr qreal kDesignedHeight = 360.0;
constexpr qreal kDesignedWidth = 480.0;

/// The icon plate is specified as a literal 32x32, not a fraction: it is the
/// one part of the dialog that should read the same at every density.
constexpr qreal kPlateSize = 32.0;

/// The logo template is 183.3599 x 38.3377, i.e. this much wider than tall.
constexpr qreal kLockupAspect = 183.3599 / 38.3377;

/// Alpha blend of any tint over any base, in float sRGB, as the splash does.
QColor over(const QColor &base, const QColor &tint, qreal alpha)
{
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * alpha,
                            base.greenF() + (tint.greenF() - base.greenF()) * alpha,
                            base.blueF() + (tint.blueF() - base.blueF()) * alpha);
}

/// Alpha blends of `ink` over `paper` for the type hierarchy.  The accents
/// are graphics, never text, so every tint of text is a tint of `ink`; the
/// blends are computed against the background the text actually sits on,
/// because a stylesheet alpha over the wash would compositing-order into a
/// slightly different colour per band and the family wants one paper.
QColor textTint(const Scheme &scheme, qreal alpha)
{
    return over(QColor(scheme.paper), QColor(scheme.ink), alpha);
}

/// Cantarell is the family face, but it is not installed everywhere; asking
/// Qt for a family it has never heard of returns the platform default with no
/// diagnostic at all, which is exactly the fallback wanted.  Same rule as the
/// splash screen: inherit the parent's font when there is one, else the
/// platform default, and ask only for Cantarell when it is really there.
QFont resolveBaseFont(const QWidget *parent)
{
    QFont font = parent ? parent->font() : QFont();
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

QString elide(const QFont &font, const QRectF &where, const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    return QFontMetricsF(font).elidedText(text, Qt::ElideRight, where.width());
}

/// The family mark, reversed out of the accent plate: a knockout, not a
/// second colour.  Both of the mark template's colour slots are filled with
/// the background colour, so the symbol renders as if the plate had been
/// punched through — it keeps its shape without competing with the gradient
/// for colour.
QPixmap reversedMark(const Scheme &scheme, const QSizeF &box)
{
    // Logo::markSvg() knows what the template's slots are called, so the
    // substitution lives in one place rather than in every caller.
    QSvgRenderer renderer(Logo::markSvg(scheme.paper, scheme.paper).toUtf8());
    if (!renderer.isValid() || renderer.defaultSize().isEmpty()) {
        return QPixmap();
    }

    const qreal dpr = qreal(qApp->devicePixelRatio());
    const QSizeF native = renderer.defaultSize();
    // The pixmap is exactly the fitted mark, not a box around it, so the
    // caller can place it without having to account for transparent padding.
    const qreal scale = qMin(box.width() / native.width(),
                             box.height() / native.height());
    const QSizeF fitted(native.width() * scale, native.height() * scale);
    const QSize device(qCeil(fitted.width() * dpr), qCeil(fitted.height() * dpr));

    QPixmap target(device);
    target.setDevicePixelRatio(dpr);
    target.fill(Qt::transparent);

    QPainter painter(&target);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&painter, QRectF(QPointF(0, 0), fitted));
    return target;
}

/// "Jane Doe — dither algorithm" and "Jane Doe: dither algorithm" are the two
/// conventions a QStringList of plain strings can carry; the name is set at
/// full ink and the rest of the line at 85%, per SURFACES §2.2.
struct CreditLine
{
    QString name;
    QString rest;
};

CreditLine splitCredit(const QString &credit)
{
    CreditLine out;
    const qsizetype dash = credit.indexOf(QStringLiteral(" — "));
    const qsizetype colon = credit.indexOf(QStringLiteral(": "));
    const qsizetype split = (colon >= 0 && (dash < 0 || colon < dash)) ? colon : dash;
    if (split < 0) {
        out.name = credit;
        return out;
    }
    out.name = credit.left(split);
    out.rest = credit.mid(split); // the separator stays with the tail
    return out;
}

QString span(const QString &text, const QColor &colour)
{
    return QStringLiteral("<span style=\"color:%1\">%2</span>")
        .arg(colour.name(QColor::HexRgb), text.toHtmlEscaped());
}

} // namespace

// ---------------------------------------------------------------- header --

/**
 * The icon plate, the name and the version · build line, with a dithered
 * rule along the bottom edge, full bleed.  Painted rather than composed from
 * widgets because it is one composition: the plate, the type and the rule
 * have to move together when the dialog's height changes, and a dithered rule
 * is not something a layout engine can hold.
 */
class VkAboutDialog::Header : public QWidget
{
public:
    Header(const AppInfo &info, const Scheme &scheme, const QFont &baseFont,
           QWidget *parent)
        : QWidget(parent), m_info(info), m_scheme(scheme), m_base(baseFont)
    {
        // The version · build line never changes while the dialog is open, so
        // it is composed once, in the order the specification draws it.
        m_meta = m_info.version;
        if (!m_info.build.isEmpty()) {
            // Joined raw, the same way the splash joins it: the widget says
            // what the application gave it and does not editorialise.  An
            // application that wants the word "build" passes it.
            m_meta = m_meta.isEmpty() ? m_info.build
                                      : m_meta + QStringLiteral(" · ") + m_info.build;
        }
    }

    /// Sizes the type from the dialog's height and fixes the header's own
    /// height to fit: the fractions in SURFACES §2.1 are of the dialog, not
    /// of the header, so the dialog passes its height in.
    void prepare(qreal dialogHeight)
    {
        m_nameFont = uiFont(m_base, dialogHeight * 0.07, QFont::DemiBold);
        m_metaFont = uiFont(m_base, dialogHeight * 0.032);

        const qreal nameH = QFontMetricsF(m_nameFont).height();
        const qreal metaH = m_meta.isEmpty() ? 0.0 : QFontMetricsF(m_metaFont).height();
        m_ruleH = qMax(2.0, dialogHeight * 0.0085);

        const qreal topPad = dialogHeight * 0.05;
        const qreal gapText = dialogHeight * 0.014;
        const qreal botPad = dialogHeight * 0.032;

        const qreal textH = nameH + (metaH > 0.0 ? gapText + metaH : 0.0);
        const qreal contentH = qMax(kPlateSize, textH);
        setFixedHeight(qCeil(topPad + contentH + botPad + m_ruleH));

        // Remember the geometry fractions for paintEvent, which only knows
        // the header's own pixel size.
        m_topPad = topPad;
        m_gapText = gapText;
        m_nameH = nameH;
        m_metaH = metaH;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        const qreal W = width();
        const qreal H = height();
        const qreal left = W * 0.055;
        const qreal textX = left + kPlateSize + W * 0.028;

        // The plate is vertically centred on the two lines of type beside it,
        // not on the header: with the rule below, centring on the header made
        // the plate sit visibly low.
        const qreal textH = m_nameH + (m_metaH > 0.0 ? m_gapText + m_metaH : 0.0);
        const qreal textTop = m_topPad;
        const QRectF plate(left, textTop + (textH - kPlateSize) / 2.0,
                           kPlateSize, kPlateSize);

        // A rounded square of the a → b gradient is the one place the two
        // mark colours are allowed to be a field rather than a line: nothing
        // but a reversed symbol is ever set on it, so contrast never has to
        // be measured against the middle of the ramp.
        const QColor a(m_scheme.a);
        const QColor b(m_scheme.b);
        QLinearGradient gradient(plate.topLeft(), plate.bottomRight());
        gradient.setColorAt(0.0, a);
        gradient.setColorAt(1.0, b);

        QPainterPath rounded;
        rounded.addRoundedRect(plate, kPlateSize * 0.24, kPlateSize * 0.24);
        painter.fillPath(rounded, gradient);

        if (!m_info.icon.isNull()) {
            // The application's own symbol, on the plate; a transparent icon
            // lets the gradient through, an opaque one covers it, and both
            // are the application's choice to make.
            m_info.icon.paint(&painter, plate.toRect(), Qt::AlignCenter);
        } else {
            // The mark at 55% of the plate: big enough to read, small
            // enough that the gradient still reads as a field around it.
            const QPixmap mark = reversedMark(m_scheme, plate.size() * 0.55);
            if (!mark.isNull()) {
                const qreal markW = plate.width() * 0.55;
                const qreal markH = markW / kMarkAspect;
                const QRectF target(plate.x() + (plate.width() - markW) / 2.0,
                                    plate.y() + (plate.height() - markH) / 2.0,
                                    markW, markH);
                // Target and source are both in logical pixels: the device
                // pixel ratio has already been divided out of the pixmap.
                const qreal dpr = qreal(qApp->devicePixelRatio());
                painter.drawPixmap(target, mark,
                                   QRectF(0, 0, mark.width() / dpr, mark.height() / dpr));
            }
        }

        painter.setPen(QColor(m_scheme.ink));
        painter.setFont(m_nameFont);
        const QRectF nameRect(textX, textTop, W - textX - left, m_nameH);
        painter.drawText(nameRect, Qt::AlignLeft | Qt::AlignBottom,
                         elide(m_nameFont, nameRect, m_info.name));

        if (m_metaH > 0.0) {
            // Text is always a tint of ink over paper; 70% is the version
            // line's place in the hierarchy, matching the splash's meta line.
            painter.setPen(textTint(m_scheme, 0.70));
            painter.setFont(m_metaFont);
            const QRectF metaRect(textX, textTop + m_nameH + m_gapText,
                                  W - textX - left, m_metaH);
            painter.drawText(metaRect, Qt::AlignLeft | Qt::AlignTop,
                             elide(m_metaFont, metaRect, m_meta));
        }

        // The rule runs the full width of the dialog, edge to edge, at full
        // accent strength: it is a line, not a field, so it is allowed the
        // saturation that text may never sit on.
        drawRule(&painter, QRectF(0, H - m_ruleH, W, m_ruleH));
    }

private:
    void drawRule(QPainter *painter, const QRectF &where)
    {
        const qreal dpr = qreal(qApp->devicePixelRatio());
        const int w = qRound(where.width() * dpr);
        const int h = qRound(where.height() * dpr);
        if (w <= 0 || h <= 0) {
            return;
        }
        // Cached because the header is fixed-size: the diffusion runs once,
        // not on every repaint.  The palette size comes from the splash's
        // static so the whole family dithers from the same number of colours.
        if (m_rule.isNull() || m_rule.size() != QSize(w, h)) {
            m_rule = ditherBar(m_scheme, w, h, VkSplashScreen::ditherPaletteSize(), dpr);
        }
        // The source rectangle is in the pixmap's logical coordinates: the
        // device pixel ratio has already been divided out of it.
        painter->drawPixmap(where.topLeft(), m_rule,
                            QRectF(0, 0, where.width(), where.height()));
    }

    static constexpr qreal kMarkAspect = 51.8159 / 38.3377;

    AppInfo m_info;
    Scheme m_scheme;
    QFont m_base;
    QString m_meta;

    QFont m_nameFont;
    QFont m_metaFont;
    qreal m_topPad = 0.0;
    qreal m_gapText = 0.0;
    qreal m_nameH = 0.0;
    qreal m_metaH = 0.0;
    qreal m_ruleH = 0.0;

    QPixmap m_rule;
};

// ---------------------------------------------------------------- footer --

/**
 * The small mark, the "A vibekoder.ca application" line, the website link and
 * the Close button.  Widget-based rather than painted because the link and
 * the button are interactive and the rest is a label each.
 */
class VkAboutDialog::Footer : public QWidget
{
public:
    Footer(const AppInfo &info, const Scheme &scheme, const QFont &baseFont,
           qreal dialogHeight, QWidget *parent)
        : QWidget(parent)
    {
        const QColor paper(scheme.paper);
        const QColor ink(scheme.ink);

        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(qRound(kDesignedWidth * 0.055),
                                   qRound(dialogHeight * 0.028),
                                   qRound(kDesignedWidth * 0.055),
                                   qRound(dialogHeight * 0.035));
        layout->setSpacing(qRound(dialogHeight * 0.018));

        // The mark is rendered small from the same template the splash uses,
        // so the footer signature is the lockup at stamp size, in the
        // scheme's own colours.  It is bigger than the caption because the
        // lockup's own type is already tiny: any smaller and it stops reading
        // as the family mark and starts reading as noise.
        const int markH = qMax(14, qRound(dialogHeight * 0.042));
        auto *mark = new QLabel(this);
        mark->setPixmap(Logo::pixmap(scheme, QSize(qRound(markH * kLockupAspect), markH)));
        mark->setFixedSize(qRound(markH * kLockupAspect), markH);

        auto *caption = new QLabel(QStringLiteral("A vibekoder.ca application"), this);
        caption->setFont(uiFont(baseFont, dialogHeight * 0.03));
        caption->setStyleSheet(QStringLiteral("color: %1;")
                                   .arg(textTint(scheme, 0.60).name(QColor::HexRgb)));

        auto *left = new QVBoxLayout;
        left->setContentsMargins(0, 0, 0, 0);
        left->setSpacing(qRound(dialogHeight * 0.008));
        left->addWidget(mark);
        left->addWidget(caption);
        layout->addLayout(left);

        layout->addStretch(1);

        if (!info.website.isEmpty()) {
            auto *link = new QLabel(this);
            link->setTextFormat(Qt::RichText);
            link->setTextInteractionFlags(Qt::TextBrowserInteraction);
            link->setOpenExternalLinks(true);
            // The link is the one piece of accent-coloured text in the
            // dialog, and it is a link: a hyperlink is a graphic affordance
            // as much as a word, which is why it may wear `a` where body copy
            // may not.
            link->setText(QStringLiteral("<a href=\"%1\" style=\"color:%2; "
                                         "text-decoration:none;\">%3</a>")
                              .arg(info.website.toHtmlEscaped(),
                                   QColor(scheme.a).name(QColor::HexRgb),
                                   info.website.toHtmlEscaped()));
            layout->addWidget(link, 0, Qt::AlignVCenter);
        }

        auto *close = new QPushButton(tr("&Close"), this);
        // Default, so Enter closes it from anywhere; the initial look stays
        // the plate, and the accent fill is what focus looks like.
        close->setDefault(true);
        // The platform's own button behaviour with the scheme's colours: a
        // stylesheet on this one widget, not on the application.
        close->setStyleSheet(QStringLiteral(
                                 "QPushButton { background: %1; color: %2; border: none;"
                                 "  border-radius: %6px; padding: %4px %5px; }"
                                 "QPushButton:focus, QPushButton:pressed {"
                                 "  background: %3; color: %7; }")
                                 .arg(QColor(scheme.plate).name(QColor::HexRgb),
                                      QColor(ink).name(QColor::HexRgb),
                                      QColor(scheme.a).name(QColor::HexRgb))
                                 .arg(qRound(dialogHeight * 0.016))
                                 .arg(qRound(dialogHeight * 0.06))
                                 .arg(qRound(dialogHeight * 0.017))
                                 .arg(QColor(scheme.onAccent).name(QColor::HexRgb)));
        connect(close, &QPushButton::clicked, this, &QWidget::close);
        layout->addWidget(close, 0, Qt::AlignVCenter);
    }

private:
    static constexpr qreal kLockupAspect = 183.3599 / 38.3377;
};

// ---------------------------------------------------------------- dialog --

VkAboutDialog::VkAboutDialog(const AppInfo &info, const Scheme &scheme,
                             bool dark, QWidget *parent)
    : QDialog(parent)
    , m_info(info)
    , m_scheme(scheme)
    , m_dark(dark)
    , m_washAlpha(kWashAlpha * (dark ? kDarkOrnamentBoost : 1.0))
{
    setFixedSize(qRound(kDesignedWidth), qRound(kDesignedHeight));
    setWindowTitle(info.name.isEmpty() ? tr("About")
                                       : tr("About %1").arg(info.name));

    // The dialog's palette is the scheme, so the scrollbars and anything else
    // a style draws agree with the painted parts; and the base font is taken
    // from the parent, as on the splash, so the dialog matches the window
    // that opened it.
    setPalette(VkSplashScreen::windowPalette(scheme, dark));
    const QFont base = resolveBaseFont(parent);
    setFont(base);

    m_header = new Header(info, scheme, base, this);
    m_header->prepare(kDesignedHeight);

    // The body is a scroll area with a transparent viewport: the wash painted
    // by the dialog stays visible behind the text instead of stopping at the
    // edge of the scroll frame.
    m_body = new QScrollArea(this);
    m_body->setWidgetResizable(true);
    m_body->setFrameShape(QFrame::NoFrame);
    // Every line in the body wraps, so a horizontal scrollbar could only
    // mean something is wrong with the width; it is never wanted.
    m_body->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // A default scrollbar is a grey widget from a theme the dialog does not
    // belong to; the scheme's own ink at a whisper of alpha is quieter and
    // still tells the user there is more below.
    m_body->setStyleSheet(
        QStringLiteral("QScrollBar:vertical { background: transparent; width: 8px;"
                       "  margin: 2px 2px 2px 0; }"
                       "QScrollBar::handle:vertical { background: %1; border-radius: 4px;"
                       "  min-height: 24px; }"
                       "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,"
                       "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical"
                       "{ background: transparent; height: 0; }")
            .arg(textTint(scheme, 0.30).name(QColor::HexRgb)));
    m_body->viewport()->setAutoFillBackground(false);

    auto *bodyPanel = new QWidget;
    bodyPanel->setAutoFillBackground(false);
    auto *bodyLayout = new QVBoxLayout(bodyPanel);
    bodyLayout->setContentsMargins(qRound(kDesignedWidth * 0.055),
                                   qRound(kDesignedHeight * 0.030),
                                   qRound(kDesignedWidth * 0.060),
                                   qRound(kDesignedHeight * 0.040));
    bodyLayout->setSpacing(0);

    const QFont bodyFont = uiFont(base, kDesignedHeight * 0.037);
    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    // The licence text is read, not designed: the platform's fixed-width
    // font, at a size that makes no claims about the application.
    QFont licenceFont = fixedFont;
    licenceFont.setPixelSize(qMax(1, qRound(kDesignedHeight * 0.033)));
    licenceFont.setHintingPreference(QFont::PreferFullHinting);

    /// One gap between sections, but only where there is a section to gap
    /// away from — a missing description must not leave a hole.
    const qreal sectionGap = kDesignedHeight * 0.024;

    bool anything = false;
    auto gap = [&] {
        if (anything) {
            bodyLayout->addSpacing(qRound(sectionGap));
        }
    };

    if (!info.description.isEmpty()) {
        gap();
        auto *description = new QLabel(info.description, bodyPanel);
        description->setFont(bodyFont);
        description->setWordWrap(true);
        description->setStyleSheet(QStringLiteral("color: %1;")
                                       .arg(textTint(scheme, 0.85).name(QColor::HexRgb)));
        bodyLayout->addWidget(description);
        anything = true;
    }

    if (!info.credits.isEmpty()) {
        gap();
        // One rich-text label for the whole list: the names at full ink, the
        // rest of each line at 85%, with the list reading as a list rather
        // than as a stack of unrelated labels.
        QString html;
        for (const QString &credit : info.credits) {
            const CreditLine line = splitCredit(credit);
            html += QStringLiteral("<p style=\"margin: 0 0 %1px 0;\">%2%3</p>")
                        .arg(qRound(kDesignedHeight * 0.006))
                        .arg(span(line.name, QColor(scheme.ink)),
                             span(line.rest, textTint(scheme, 0.85)));
        }
        auto *credits = new QLabel(html, bodyPanel);
        credits->setTextFormat(Qt::RichText);
        credits->setFont(bodyFont);
        credits->setWordWrap(true);
        bodyLayout->addWidget(credits);
        anything = true;
    }

    if (!info.licenseText.isEmpty()) {
        gap();
        auto *licence = new QLabel(info.licenseText, bodyPanel);
        licence->setTextFormat(Qt::PlainText);
        licence->setFont(licenceFont);
        licence->setWordWrap(true);
        licence->setTextInteractionFlags(Qt::TextSelectableByMouse);
        licence->setStyleSheet(QStringLiteral("color: %1;")
                                   .arg(textTint(scheme, 0.80).name(QColor::HexRgb)));
        bodyLayout->addWidget(licence);
    }

    if (!anything) {
        // An empty body would leave a hole between the rule and the footer;
        // the dialog keeps its size and the scroll area simply holds nothing.
        bodyLayout->addStretch(1);
    } else {
        // The sections sit against the header, where the eye expects the
        // reading matter to begin, and the slack goes below them.
        bodyLayout->addStretch(1);
    }

    m_body->setWidget(bodyPanel);
    // setWidget() turns the body panel's own background fill back on, so it
    // is re-asserted here, after: the wash painted by the dialog must stay
    // visible behind the text, or the scroll area reads as a light panel
    // pasted onto the dark scheme.
    bodyPanel->setAutoFillBackground(false);
    m_body->viewport()->setAutoFillBackground(false);

    m_footer = new Footer(info, scheme, base, kDesignedHeight, this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_header);
    root->addWidget(m_body, 1);
    root->addWidget(m_footer);
}

void VkAboutDialog::paintEvent(QPaintEvent *)
{
    QPainter painter(this);

    // The background is `paper`, never the accent colours; the 11% wash is
    // the same 45-degree sweep the splash uses, so the dialog reads as the
    // same surface the splash handed over to.
    const QColor paper(m_scheme.paper);
    painter.fillRect(rect(), paper);

    // A 45-degree sweep with `a` at one end and `b` at the other, blended
    // over `paper` at the wash alpha, exactly as the splash draws it.
    const qreal span = width() + height();
    const QPointF centre = rect().center();
    QLinearGradient wash(centre.x() - span / 2, centre.y() - span / 2,
                         centre.x() + span / 2, centre.y() + span / 2);
    wash.setColorAt(0.0, over(paper, QColor(m_scheme.a), m_washAlpha));
    wash.setColorAt(1.0, over(paper, QColor(m_scheme.b), m_washAlpha));

    painter.fillRect(rect(), wash);
}

} // namespace VkBrand
