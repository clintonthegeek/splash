// SPDX-License-Identifier: GPL-3.0-or-later

#include "vkbrand/logo.h"

#include <QGuiApplication>
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

// The resource object generated from resources/vkbrand.qrc is compiled into
// this static library, so the linker is free to leave it out of the image
// entirely: nothing references it until something asks for it by name, and a
// Q_INIT_RESOURCE inside a namespace would land in that namespace instead of
// finding this one.
extern int qInitResources_vkbrand();

namespace VkBrand::Logo
{

namespace
{

// Loaded once.  The file is a build artefact of tools/make_assets.py and is
// compiled into the library, so an application that links libvkbrand does not
// have to install the asset tree to draw its own splash.
QString cachedTemplate()
{
    static const QString svg = [] {
        // Ask for the compiled-in template by name; see above.
        qInitResources_vkbrand();
        QFile f(QStringLiteral(":/vibekoder/logo-template.svg"));
        if (!f.open(QIODevice::ReadOnly)) {
            qWarning("libvkbrand: logo template missing from the resource system");
            return QString();
        }
        return QString::fromUtf8(f.readAll());
    }();
    return svg;
}

} // namespace

QString templateSvg()
{
    return cachedTemplate();
}

QString svgFor(const Scheme &scheme)
{
    return renderLogo(cachedTemplate(), scheme);
}

QPixmap pixmap(const Scheme &scheme, const QSize &box, Qt::Alignment alignment)
{
    if (box.isEmpty() || !box.isValid()) {
        return QPixmap();
    }
    QSvgRenderer renderer(svgFor(scheme).toUtf8());
    if (!renderer.isValid()) {
        qWarning("libvkbrand: the recoloured logo did not parse as SVG");
        return QPixmap();
    }
    // Render at the device pixel ratio the target will be shown at; a splash
    // on a HiDPI screen drawn at 1x looks soft in a way that is obvious next
    // to the crisp text underneath it.
    const qreal dpr = qreal(qApp->devicePixelRatio());
    QPixmap target(box * dpr);
    target.setDevicePixelRatio(dpr);
    target.fill(Qt::transparent);

    QSizeF native = renderer.defaultSize();
    if (native.isEmpty()) {
        return target;
    }
    const qreal scale = qMin(qreal(box.width()) / native.width(),
                             qreal(box.height()) / native.height());
    const QSizeF fitted(native.width() * scale, native.height() * scale);

    QPainter painter(&target);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QRectF where(QPointF(0, 0), fitted);
    if (alignment & Qt::AlignTop) {
        where.moveTop(0);
    } else if (alignment & Qt::AlignBottom) {
        where.moveBottom(box.height());
    } else {
        where.moveTop((box.height() - fitted.height()) / 2.0);
    }
    if (alignment & Qt::AlignLeft) {
        where.moveLeft(0);
    } else if (alignment & Qt::AlignRight) {
        where.moveRight(box.width());
    } else {
        where.moveLeft((box.width() - fitted.width()) / 2.0);
    }
    renderer.render(&painter, where);
    return target;
}

QIcon icon(const Scheme &scheme, const QSize &box)
{
    QIcon out;
    // A handful of standard sizes beats one huge one: Qt picks by device
    // pixel ratio and will happily scale, but crisp beats scaled on a menu.
    for (int s : {16, 24, 32, 48, 64, 128, 256}) {
        if (s > box.width() && s > box.height()) {
            break;
        }
        out.addPixmap(pixmap(scheme, QSize(s, s)));
    }
    return out;
}

} // namespace VkBrand::Logo