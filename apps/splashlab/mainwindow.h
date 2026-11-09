// splashlab — a bench for judging the splash screen, not just launching it.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <vkbrand/palette.h>

#include <QElapsedTimer>
#include <QList>
#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSlider;
class QSpinBox;
class QTimer;

/** The lockup on its own, on the scheme's own ground, at whatever hue. */
class LogoPreview : public QWidget
{
    Q_OBJECT

public:
    explicit LogoPreview(QWidget *parent = nullptr);

    void setScheme(const VkBrand::Scheme &scheme);
    VkBrand::Scheme scheme() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    VkBrand::Scheme m_scheme;
};

/** One role: a chip of the colour, its name and its hex. */
class Swatch : public QWidget
{
    Q_OBJECT

public:
    explicit Swatch(const QString &role, QWidget *parent = nullptr);

    void setColor(const QString &hex);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_role;
    QString m_hex;
};

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    /// --no-anim pins the hue at the selected stop instead of turning it.
    void setAnimationEnabled(bool on);
    /// --scheme / the radio buttons.
    void selectScheme(const QString &key);
    /// --dark.
    void setDarkMode(bool on);

    /// Write the window and a splash gallery — every layout, both grounds,
    /// every ornament — into `dir`.  Returns the files written.  Needs no
    /// display and no user input.  `scrollProgress` pins the band for the
    /// stills; 0.5 shows it spanning the window.
    QStringList renderShots(const QString &dir, bool dark, const QString &schemeKey,
                            qreal scrollProgress = 0.5);

private:
    void tick();
    void setTheta(double theta, bool fromScrub);
    void showSplash();
    void updateReadout();
    void syncSchemeButtons();

    LogoPreview *m_preview = nullptr;
    QList<QRadioButton *> m_schemeButtons;
    QLabel *m_schemeLabel = nullptr;
    QLabel *m_thetaLabel = nullptr;
    QPushButton *m_playButton = nullptr;
    QSlider *m_scrubber = nullptr;
    QCheckBox *m_darkBox = nullptr;
    QComboBox *m_layoutCombo = nullptr;
    QComboBox *m_ornamentCombo = nullptr;
    QPushButton *m_splashButton = nullptr;
    QSpinBox *m_minimumSpin = nullptr;
    QList<Swatch *> m_swatches;
    QLabel *m_contrastLabel = nullptr;
    QLabel *m_statusLabel = nullptr;

    QString m_schemeKey;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    qint64 m_lastTick = 0;
    qint64 m_playMs = 0;
    double m_theta = 0.0;
    bool m_playing = true;
    bool m_scrubbing = false;
    bool m_dark = false;
};