// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"

#include "vkbrand/logo.h"
#include "vkbrand/oklch.h"
#include "vkbrand/splash.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFontMetricsF>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

namespace
{

/// The logo template is 183.3599 x 38.3377.
constexpr qreal kLockupAspect = 183.3599 / 38.3377;

/// Roughly 30 frames a second; the rotation is slow enough that a frame of
/// timer jitter is invisible, and a render loop at full rate is not worth it.
constexpr int kTickMs = 33;

QString ratio(double value)
{
    return QStringLiteral("%1 : 1").arg(value, 0, 'f', 2);
}

/// Names for the splash layouts and ornaments, in enum order.  The combos
/// carry the enum value as user data, so the widget can never be told to
/// draw a layout by a magic index that could drift out of order.
struct ChoiceEntry
{
    QString label;
    int value;
};

const QList<ChoiceEntry> kLayoutChoices{
    { QStringLiteral("Standard"), int(VkBrand::VkSplashScreen::Layout::Standard) },
    { QStringLiteral("Banner"),   int(VkBrand::VkSplashScreen::Layout::Banner) },
    { QStringLiteral("Stack"),    int(VkBrand::VkSplashScreen::Layout::Stack) },
    { QStringLiteral("Hero"),     int(VkBrand::VkSplashScreen::Layout::Hero) },
    { QStringLiteral("Compact"),  int(VkBrand::VkSplashScreen::Layout::Compact) },
};

const QList<ChoiceEntry> kOrnamentChoices{
    { QStringLiteral("None"),  int(VkBrand::VkSplashScreen::Ornament::None) },
    { QStringLiteral("Ghost"), int(VkBrand::VkSplashScreen::Ornament::Ghost) },
    { QStringLiteral("Grid"),  int(VkBrand::VkSplashScreen::Ornament::Grid) },
    { QStringLiteral("Wedge"), int(VkBrand::VkSplashScreen::Ornament::Wedge) },
};

QString fileTag(int value, const QList<ChoiceEntry> &choices)
{
    for (const ChoiceEntry &entry : choices) {
        if (entry.value == value) {
            return entry.label.toLower();
        }
    }
    return QStringLiteral("unknown");
}

QLabel *caption(QWidget *parent, const QString &text, int pixelSize,
                QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(text, parent);
    QFont font = label->font();
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    label->setFont(font);
    return label;
}

} // namespace

// --- LogoPreview -----------------------------------------------------------

LogoPreview::LogoPreview(QWidget *parent)
    : QWidget(parent)
    , m_scheme(VkBrand::Scheme::at(0.0, false))
{
}

void LogoPreview::setScheme(const VkBrand::Scheme &scheme)
{
    m_scheme = scheme;
    update();
}

VkBrand::Scheme LogoPreview::scheme() const
{
    return m_scheme;
}

QSize LogoPreview::sizeHint() const
{
    return QSize(560, 440);
}

QSize LogoPreview::minimumSizeHint() const
{
    return QSize(280, 220);
}

void LogoPreview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.fillRect(rect(), QColor(m_scheme.paper));

    const QRectF panel = QRectF(rect()).adjusted(16, 16, -16, -16);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(m_scheme.plate));
    p.drawRoundedRect(panel, 14, 14);

    // The lockup sits centred, with the mark pair repeated underneath as a
    // gradient bar, so the hue is legible both as an image and as two numbers.
    const qreal barH = 26;
    const QRectF inner = panel.adjusted(32, 32, -32, -32 - barH - 18);
    const qreal w = qMin(inner.width() * 0.94, inner.height() * kLockupAspect);
    const QRectF where(inner.center().x() - w / 2,
                       inner.center().y() - w / kLockupAspect / 2,
                       w,
                       w / kLockupAspect);
    p.drawPixmap(where.topLeft(), VkBrand::Logo::pixmap(m_scheme, where.size().toSize(), Qt::AlignCenter));

    const QRectF bar(panel.left() + 28, panel.bottom() - 28 - barH, panel.width() - 56, barH);
    QLinearGradient g(bar.topLeft(), bar.topRight());
    g.setColorAt(0.0, QColor(m_scheme.a));
    g.setColorAt(1.0, QColor(m_scheme.b));
    p.setBrush(g);
    p.drawRoundedRect(bar, 8, 8);
}

// --- Swatch ----------------------------------------------------------------

Swatch::Swatch(const QString &role, QWidget *parent)
    : QWidget(parent)
    , m_role(role)
    , m_hex(QStringLiteral("#000000"))
{
}

void Swatch::setColor(const QString &hex)
{
    if (hex == m_hex) {
        return;
    }
    m_hex = hex;
    update();
}

QSize Swatch::sizeHint() const
{
    return QSize(160, 62);
}

void Swatch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QFont roleFont = font();
    roleFont.setPixelSize(12);
    QFont hexFont = font();
    hexFont.setPixelSize(11);

    const QRectF chip(0, 0, width() - 8, 22);
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(QColor(m_hex));
    p.drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);

    p.setPen(palette().color(QPalette::WindowText));
    p.setFont(roleFont);
    p.drawText(QRectF(0, 24, width() - 8, 16), Qt::AlignLeft | Qt::AlignVCenter, m_role);
    p.setFont(hexFont);
    p.drawText(QRectF(0, 38, width() - 8, 16), Qt::AlignLeft | Qt::AlignVCenter, m_hex);
}

// --- MainWindow ------------------------------------------------------------

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Splash Lab — VibeKoder"));
    m_schemeKey = QStringLiteral("canonical");

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(18, 16, 18, 12);
    root->setSpacing(10);

    root->addWidget(caption(central, QStringLiteral("Splash Lab"), 21, QFont::DemiBold));
    root->addWidget(caption(central,
                            QStringLiteral("libvkbrand — one splash screen, eight stops"),
                            12));

    auto *body = new QHBoxLayout;
    body->setSpacing(18);

    m_preview = new LogoPreview(central);
    body->addWidget(m_preview, 1);

    auto *panel = new QWidget(central);
    panel->setFixedWidth(384);
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->setSpacing(12);
    body->addWidget(panel);

    // --- the eight stops
    auto *schemeBox = new QGroupBox(QStringLiteral("Scheme"), panel);
    auto *schemeGrid = new QGridLayout(schemeBox);
    schemeGrid->setContentsMargins(10, 8, 10, 10);
    const QList<VkBrand::SchemeInfo> stops = VkBrand::schemes();
    for (int i = 0; i < stops.size(); ++i) {
        const VkBrand::SchemeInfo &stop = stops.at(i);
        auto *button = new QRadioButton(
            QStringLiteral("%1  ·  %2°").arg(stop.label).arg(qRound(stop.theta)),
            schemeBox);
        button->setProperty("schemeKey", stop.key);
        button->setProperty("theta", stop.theta);
        connect(button, &QRadioButton::toggled, this, [this, button](bool on) {
            if (!on) {
                return;
            }
            m_schemeKey = button->property("schemeKey").toString();
            setTheta(button->property("theta").toDouble(), false);
            updateReadout();
        });
        m_schemeButtons.append(button);
        schemeGrid->addWidget(button, i / 2, i % 2);
    }
    m_schemeLabel = caption(schemeBox, QString(), 12);
    schemeGrid->addWidget(m_schemeLabel, stops.size() / 2, 0, 1, 2);
    panelLayout->addWidget(schemeBox);

    // --- turning the hue
    auto *hueBox = new QGroupBox(QStringLiteral("Hue rotation"), panel);
    auto *hueLayout = new QVBoxLayout(hueBox);
    hueLayout->setContentsMargins(10, 8, 10, 10);

    auto *hueRow = new QHBoxLayout;
    m_playButton = new QPushButton(QStringLiteral("Pause"), hueBox);
    m_playButton->setCheckable(true);
    m_playButton->setChecked(true);
    connect(m_playButton, &QPushButton::toggled, this, [this](bool playing) {
        m_playing = playing;
        m_statusLabel->setText(playing ? QStringLiteral("Rotating") : QStringLiteral("Paused"));
    });
    hueRow->addWidget(m_playButton);
    m_thetaLabel = caption(hueBox, QStringLiteral("θ 0°"), 13, QFont::DemiBold);
    m_thetaLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    hueRow->addWidget(m_thetaLabel, 1);
    hueLayout->addLayout(hueRow);

    m_scrubber = new QSlider(Qt::Horizontal, hueBox);
    m_scrubber->setRange(0, 359);
    m_scrubber->setTracking(false);
    connect(m_scrubber, &QSlider::sliderPressed, this, [this] { m_scrubbing = true; });
    connect(m_scrubber, &QSlider::sliderReleased, this, [this] {
        m_scrubbing = false;
        m_playMs = qint64(m_scrubber->value() / 360.0 * double(VkBrand::kRotationPeriodMs));
    });
    connect(m_scrubber, &QSlider::valueChanged, this, [this](int value) {
        setTheta(value, true);
        updateReadout();
    });
    hueLayout->addWidget(m_scrubber);
    panelLayout->addWidget(hueBox);

    // --- light or dark
    m_darkBox = new QCheckBox(QStringLiteral("Dark ground"), panel);
    connect(m_darkBox, &QCheckBox::toggled, this, [this](bool on) {
        m_dark = on;
        updateReadout();
    });
    panelLayout->addWidget(m_darkBox);

    // --- the splash shape: layout and ornament
    auto *shapeBox = new QGroupBox(QStringLiteral("Splash shape"), panel);
    auto *shapeLayout = new QVBoxLayout(shapeBox);
    shapeLayout->setContentsMargins(10, 8, 10, 10);

    m_layoutCombo = new QComboBox(shapeBox);
    for (const ChoiceEntry &entry : kLayoutChoices) {
        m_layoutCombo->addItem(entry.label, entry.value);
    }
    shapeLayout->addWidget(m_layoutCombo);

    m_ornamentCombo = new QComboBox(shapeBox);
    for (const ChoiceEntry &entry : kOrnamentChoices) {
        m_ornamentCombo->addItem(entry.label, entry.value);
    }
    shapeLayout->addWidget(m_ornamentCombo);

    // The screen's own contract, made editable: it stays up at least this
    // long and the scroll animation runs over the same time.  Changing it is
    // how the deferred exit and a short animation can be judged by hand.
    shapeLayout->addWidget(caption(shapeBox, QStringLiteral("Minimum on screen"), 11));
    m_minimumSpin = new QSpinBox(shapeBox);
    m_minimumSpin->setRange(0, 10000);
    m_minimumSpin->setSingleStep(250);
    m_minimumSpin->setValue(2000);
    m_minimumSpin->setSuffix(QStringLiteral(" ms"));
    shapeLayout->addWidget(m_minimumSpin);

    panelLayout->addWidget(shapeBox);

    // --- the real thing
    m_splashButton = new QPushButton(QStringLiteral("Show splash screen"), panel);
    QFont splashFont = m_splashButton->font();
    splashFont.setPixelSize(14);
    splashFont.setWeight(QFont::DemiBold);
    m_splashButton->setFont(splashFont);
    m_splashButton->setMinimumHeight(38);
    connect(m_splashButton, &QPushButton::clicked, this, &MainWindow::showSplash);
    panelLayout->addWidget(m_splashButton);

    // --- the numbers
    auto *colourBox = new QGroupBox(QStringLiteral("Colours"), panel);
    auto *colourGrid = new QGridLayout(colourBox);
    colourGrid->setContentsMargins(10, 8, 10, 10);
    const QStringList roles{QStringLiteral("a mark"), QStringLiteral("b mark"),
                            QStringLiteral("ink"), QStringLiteral("paper"),
                            QStringLiteral("plate"), QStringLiteral("onAccent")};
    for (int i = 0; i < roles.size(); ++i) {
        auto *swatch = new Swatch(roles.at(i), colourBox);
        m_swatches.append(swatch);
        colourGrid->addWidget(swatch, i / 2, i % 2);
    }
    m_contrastLabel = caption(colourBox, QString(), 12);
    m_contrastLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    colourGrid->addWidget(m_contrastLabel, roles.size() / 2, 0, 1, 2);
    panelLayout->addWidget(colourBox);

    root->addLayout(body, 1);

    m_statusLabel = caption(central, QStringLiteral("Rotating"), 11);
    root->addWidget(m_statusLabel);

    m_timer = new QTimer(this);
    m_timer->setInterval(kTickMs);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::tick);
    m_clock.start();

    m_schemeButtons.first()->setChecked(true);
    setTheta(0.0, false);
    updateReadout();
    resize(1060, 800);
}

void MainWindow::setAnimationEnabled(bool on)
{
    m_playing = on;
    {
        const QSignalBlocker blocker(m_playButton);
        m_playButton->setChecked(on);
    }
    m_playButton->setText(on ? QStringLiteral("Pause") : QStringLiteral("Play"));
    if (on) {
        m_clock.restart();
        m_lastTick = 0;
        m_timer->start();
    } else {
        m_timer->stop();
        m_statusLabel->setText(QStringLiteral("Animation off"));
        setTheta(VkBrand::schemeByKey(m_schemeKey).theta, false);
        updateReadout();
    }
}

void MainWindow::selectScheme(const QString &key)
{
    const VkBrand::SchemeInfo stop = VkBrand::schemeByKey(key);
    m_schemeKey = stop.key;
    syncSchemeButtons();
    setTheta(stop.theta, false);
    updateReadout();
}

void MainWindow::setDarkMode(bool on)
{
    const QSignalBlocker blocker(m_darkBox);
    m_darkBox->setChecked(on);
    m_dark = on;
    updateReadout();
}

void MainWindow::syncSchemeButtons()
{
    const int wanted = qRound(VkBrand::schemeByKey(m_schemeKey).theta);
    for (QRadioButton *button : m_schemeButtons) {
        if (qRound(button->property("theta").toDouble()) == wanted) {
            if (!button->isChecked()) {
                button->setChecked(true);
            }
            return;
        }
    }
}

void MainWindow::tick()
{
    const qint64 now = m_clock.elapsed();
    const qint64 delta = now - m_lastTick;
    m_lastTick = now;
    if (!m_playing || m_scrubbing) {
        return;
    }
    m_playMs = (m_playMs + delta) % VkBrand::kRotationPeriodMs;
    setTheta(VkBrand::thetaAt(m_playMs), false);
    updateReadout();
}

void MainWindow::setTheta(double theta, bool fromScrub)
{
    m_theta = theta;
    m_preview->setScheme(VkBrand::Scheme::at(theta, m_dark));
    if (fromScrub) {
        m_playMs = qint64(theta / 360.0 * double(VkBrand::kRotationPeriodMs));
    }
    const int shown = qRound(theta) % 360;
    if (m_scrubber->value() != shown) {
        const QSignalBlocker blocker(m_scrubber);
        m_scrubber->setValue(shown);
    }
}

void MainWindow::updateReadout()
{
    const VkBrand::Scheme scheme = m_preview->scheme();
    // The whole lab is on the scheme's palette, which is the same palette the
    // splash hands to the window that opens behind it.
    setPalette(VkBrand::VkSplashScreen::windowPalette(scheme, m_dark));

    // Name the stop the hue is nearest, so the readout says something concrete.
    VkBrand::SchemeInfo nearest = VkBrand::schemes().first();
    for (const VkBrand::SchemeInfo &stop : VkBrand::schemes()) {
        if (std::abs(qRound(stop.theta) - qRound(m_theta))
            < std::abs(qRound(nearest.theta) - qRound(m_theta))) {
            nearest = stop;
        }
    }
    m_schemeLabel->setText(QStringLiteral("%1 · θ %2° · hue %3°")
                               .arg(nearest.label)
                               .arg(m_theta, 0, 'f', 1)
                               .arg(scheme.hue, 0, 'f', 1));
    m_thetaLabel->setText(QStringLiteral("θ %1°").arg(m_theta, 0, 'f', 0));

    const QStringList hexes{scheme.a, scheme.b, scheme.ink,
                            scheme.paper, scheme.plate, scheme.onAccent};
    for (int i = 0; i < m_swatches.size(); ++i) {
        m_swatches.at(i)->setColor(hexes.at(i));
    }

    const double onPaper = VkBrand::Ok::contrastRatio(scheme.ink, scheme.paper);
    const double onA = VkBrand::Ok::contrastRatio(scheme.ink, scheme.a);
    const double onB = VkBrand::Ok::contrastRatio(scheme.ink, scheme.b);
    // The point of showing all three: ink on paper is what the splash screen
    // actually uses, and the two on the accents are the measurements that rule
    // out ever putting text on a wash built from a and b.
    m_contrastLabel->setText(
        QStringLiteral("ink on paper  %1\nink on a  %2      ink on b  %3\n"
                       "text is only ever set on paper — see docs/DESIGN.md §3")
            .arg(ratio(onPaper), ratio(onA), ratio(onB)));
}

void MainWindow::showSplash()
{
    VkBrand::VkSplashScreen::AppInfo info;
    info.name = QStringLiteral("DirectDAV");
    info.tagline = QStringLiteral("Calendar and contacts, over WebDAV");
    info.version = QStringLiteral("1.4.2");
    info.build = QStringLiteral("build 7f3c1a9");
    info.schemeKey = m_schemeKey;

    auto *splash = new VkBrand::VkSplashScreen(info, this);
    splash->setDark(m_dark);
    splash->setLayout(VkBrand::VkSplashScreen::Layout(
                          m_layoutCombo->currentData().toInt()));
    splash->setOrnament(VkBrand::VkSplashScreen::Ornament(
                            m_ornamentCombo->currentData().toInt()));
    splash->setMinimumDuration(m_minimumSpin->value());

    // There is no progress to report and nothing is invented for it.  The
    // screen keeps itself up for its minimum duration on its own; we ask it to
    // leave at that point, and give the fade time to finish before deleting
    // the widget, because finish() is non-blocking.
    //
    // Scheduled before show(): showing a top-level widget can block while the
    // platform maps it, and a timer started afterwards would measure from the
    // end of that block rather than from the moment the splash appeared.  A
    // zero duration is the one exception: the timer would fire before there is
    // anything to finish, so it is armed after show() instead.
    const int minimum = splash->minimumDuration();
    auto leave = [splash] {
        splash->finish();
        QTimer::singleShot(400, splash, &QObject::deleteLater);
    };
    if (minimum > 0) {
        QTimer::singleShot(minimum, splash, leave);
    }

    splash->show();
    if (minimum <= 0) {
        QTimer::singleShot(0, splash, leave);
    }
    m_statusLabel->setText(QStringLiteral("Splash running — click it to dismiss it early"));
}

QStringList MainWindow::renderShots(const QString &dir, bool dark, const QString &schemeKey,
                                    qreal scrollProgress)
{
    QDir().mkpath(dir);
    QStringList written;

    setAnimationEnabled(false);
    setDarkMode(dark);
    selectScheme(schemeKey);
    resize(1060, 800);
    for (int i = 0; i < 8; ++i) {
        QCoreApplication::processEvents();
    }

    const QString mainPath = QDir(dir).filePath(QStringLiteral("splashlab-main.png"));
    if (grab().save(mainPath)) {
        written.append(mainPath);
    }

    // The layout gallery is the review surface: every scheme in the light
    // ground gets every layout, the requested scheme gets a dark ground copy
    // per layout, and every ornament gets a copy per layout so it can be
    // judged against the shape it sits behind.
    auto shoot = [&](VkBrand::VkSplashScreen::Layout layout,
                     VkBrand::VkSplashScreen::Ornament ornament,
                     bool shootDark,
                     const QString &name) -> QString {
        VkBrand::VkSplashScreen::AppInfo info;
        info.name = QStringLiteral("DirectDAV");
        info.tagline = QStringLiteral("Calendar and contacts, over WebDAV");
        info.version = QStringLiteral("1.4.2");
        info.build = QStringLiteral("build 7f3c1a9");
        info.schemeKey = m_schemeKey;

        const QString path = QDir(dir).filePath(name);
        auto *splash = new VkBrand::VkSplashScreen(info);
        // Explicit, not m_dark: the -dark files in the gallery must be dark
        // regardless of how the lab itself was launched.
        splash->setDark(shootDark);
        splash->setLayout(layout);
        splash->setOrnament(ornament);
        splash->show();
        for (int i = 0; i < 8; ++i) {
            QCoreApplication::processEvents();
        }
        // A still of an animation is a frame.  The window is empty at both
        // ends of the sweep by design, so the gallery pins the band at the
        // midpoint — where it spans the window — rather than showing the
        // resting state and looking as if the bar had been forgotten.  This
        // is written after the event pump and grabbed without another one, so
        // the animation cannot advance between the pin and the grab.
        splash->setScrollProgress(scrollProgress);
        const bool ok = splash->grab().save(path);
        splash->finish();
        splash->deleteLater();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return ok ? path : QString();
    };

    auto layoutAt = [&](int i) {
        return VkBrand::VkSplashScreen::Layout(kLayoutChoices.at(i).value);
    };

    for (int li = 0; li < kLayoutChoices.size(); ++li) {
        const QString ltag = fileTag(kLayoutChoices.at(li).value, kLayoutChoices);
        // Every scheme gets every layout in the light ground; the dark ground
        // is one scheme's opinion, so it is only rendered for the requested
        // scheme, which keeps the gallery at a reviewable size.
        for (const VkBrand::SchemeInfo &stop : VkBrand::schemes()) {
            const QString name = QStringLiteral("splash-%1-%2.png").arg(ltag, stop.key);
            if (const QString p = shoot(layoutAt(li),
                                        VkBrand::VkSplashScreen::Ornament::None,
                                        false, name);
                !p.isEmpty()) {
                written.append(p);
            }
        }
        if (const QString p = shoot(layoutAt(li),
                                    VkBrand::VkSplashScreen::Ornament::None,
                                    true,
                                    QStringLiteral("splash-%1-%2-dark.png").arg(ltag, m_schemeKey));
            !p.isEmpty()) {
            written.append(p);
        }
    }

    for (int oi = 1; oi < kOrnamentChoices.size(); ++oi) {
        const VkBrand::VkSplashScreen::Ornament orn =
            VkBrand::VkSplashScreen::Ornament(kOrnamentChoices.at(oi).value);
        const QString otag = fileTag(kOrnamentChoices.at(oi).value, kOrnamentChoices);
        for (int li = 0; li < kLayoutChoices.size(); ++li) {
            const QString ltag = fileTag(kLayoutChoices.at(li).value, kLayoutChoices);
            const QString name = QStringLiteral("splash-%1-%2-%3.png").arg(ltag, m_schemeKey, otag);
            if (const QString p = shoot(layoutAt(li), orn, false, name); !p.isEmpty()) {
                written.append(p);
            }
        }
    }
    return written;
}