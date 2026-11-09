// splashlab — a bench for judging the splash screen.
//
//   splashlab [--scheme <key>] [--dark] [--no-anim] [--scroll-progress <0..1>]
//   splashlab --shot <directory>   every layout, both grounds, every ornament
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"

#include <vkbrand/splash.h>

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFontDatabase>
#include <QTextStream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("splashlab"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("VibeKoder"));

    // The family look.  Asking for a family Qt has never heard of falls back to
    // the platform default silently, so a machine without Cantarell simply
    // gets whatever it would have got anyway.
    QFont ui = QApplication::font();
    if (QFontDatabase::families().contains(QStringLiteral("Cantarell"), Qt::CaseInsensitive)) {
        ui.setFamilies({QStringLiteral("Cantarell")});
        QApplication::setFont(ui);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("VibeKoder splash screen lab"));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption schemeOption(
        {QStringLiteral("s"), QStringLiteral("scheme")},
        QStringLiteral("Start on this scheme key (canonical, ember, lime, jade, azure, violet, magenta, coral)."),
        QStringLiteral("key"));
    const QCommandLineOption darkOption(
        {QStringLiteral("d"), QStringLiteral("dark")}, QStringLiteral("Use the dark ground."));
    const QCommandLineOption noAnimOption(
        QStringLiteral("no-anim"), QStringLiteral("Do not turn the hue; pin it at the scheme stop."));
    const QCommandLineOption ditherOption(
        QStringLiteral("dither"),
        QStringLiteral("Number of colours the dithered bars are mixed from: 2, 3 or 4. Default 2."),
        QStringLiteral("size"));
    const QCommandLineOption shotOption(
        QStringLiteral("shot"),
        QStringLiteral("Write the window and a splash per layout per scheme to this directory, then exit."),
        QStringLiteral("directory"));
    const QCommandLineOption scrollOption(
        QStringLiteral("scroll-progress"),
        QStringLiteral("Pin the scroll band at this eased progress (0..1) in --shot stills. Default 0.5."),
        QStringLiteral("value"));
    parser.addOption(schemeOption);
    parser.addOption(darkOption);
    parser.addOption(noAnimOption);
    parser.addOption(ditherOption);
    parser.addOption(shotOption);
    parser.addOption(scrollOption);
    parser.process(app);

    // One number for the whole family, so the three palettes can be rendered
    // side by side and compared.  Set before any splash exists; garbage falls
    // back to the library default with a warning from the setter.
    if (parser.isSet(ditherOption)) {
        VkBrand::VkSplashScreen::setDitherPaletteSize(parser.value(ditherOption).toInt());
    }

    MainWindow window;
    const bool dark = parser.isSet(darkOption);
    const QString schemeKey = parser.isSet(schemeOption)
        ? parser.value(schemeOption)
        : QStringLiteral("canonical");
    window.setDarkMode(dark);
    window.selectScheme(schemeKey);
    window.setAnimationEnabled(!parser.isSet(noAnimOption));
    window.show();

    if (parser.isSet(shotOption)) {
        // --shot has to work with no display and no user, so nothing may wait
        // on the event loop: the window is grabbed and every splash is
        // rendered to a pixmap straight away.
        qreal scrollProgress = 0.5;
        if (parser.isSet(scrollOption)) {
            bool ok = false;
            const qreal value = parser.value(scrollOption).toDouble(&ok);
            if (ok) {
                scrollProgress = qBound(0.0, value, 1.0);
            }
        }
        QTextStream out(stdout);
        const QStringList files = window.renderShots(parser.value(shotOption), dark,
                                                     schemeKey, scrollProgress);
        for (const QString &file : files) {
            out << file << Qt::endl;
        }
        out.flush();
        return files.isEmpty() ? 1 : 0;
    }

    return app.exec();
}