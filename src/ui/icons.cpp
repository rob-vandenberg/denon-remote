// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/icons.h"

#include "core/app_info.h"
#include "ui/theme.h"

#include <QBitmap>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QRegion>
#include <QSvgRenderer>

// --- Version ------------------------------------------------------------
// icons.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace icons {

namespace {

constexpr int sharpness = 3;  // drawn larger, so an icon stays sharp on HiDPI screens and at every interface size

// Used only when the icons in art/ are missing: a receiver front panel.
const QByteArray frontPanel =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 64 64\">"
    "<rect x=\"2\" y=\"15\" width=\"60\" height=\"34\" rx=\"4\" fill=\"#2b2f33\" stroke=\"#aab2b7\" stroke-width=\"2\"/>"
    "<circle cx=\"11\" cy=\"32\" r=\"6\" fill=\"#d5dade\"/><circle cx=\"53\" cy=\"32\" r=\"6\" fill=\"#d5dade\"/>"
    "<rect x=\"20\" y=\"25\" width=\"24\" height=\"14\" rx=\"1.5\" fill=\"#4fc3f7\"/></svg>";

QPixmap emptyPixmap(int side)
{
    QPixmap pixmap(side, side);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

} // namespace

QString applicationIconFile()
{
    return app::artFile(u"denon-remote.svg"_s);
}

QString trayIconFile(bool dark)
{
    const QString path = app::artFile(dark ? u"denon-remote-tray-dark.svg"_s : u"denon-remote-tray-light.svg"_s);
    return QFileInfo::exists(path) ? path : applicationIconFile();
}

QIcon fromFile(const QString &path)
{
    QSvgRenderer renderer;
    if (!QFileInfo::exists(path) || !renderer.load(path))
        renderer.load(frontPanel);
    QIcon icon;
    for (const int size : {16, 22, 24, 32, 48, 64, 128, 256}) {
        QPixmap pixmap = emptyPixmap(size);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

QString file(const QString &name)
{
    return app::artFile((theme::isDark() ? u"icons-dark/"_s : u"icons-light/"_s) + name + u".svg"_s);
}

QPixmap pixmap(const QString &name, const QString &colour, int size)
{
    QPixmap result = emptyPixmap(size * sharpness);
    QFile drawing(file(name));
    if (!drawing.open(QIODevice::ReadOnly)) {
        qWarning("Icon missing: %s", qPrintable(drawing.fileName()));
        return result;
    }
    QString svg = QString::fromUtf8(drawing.readAll());
    svg.replace(theme::colour(u"icon"_s), colour, Qt::CaseInsensitive);
    QPainter painter(&result);
    QSvgRenderer(svg.toUtf8()).render(&painter);
    return result;
}

QIcon icon(const QString &name, const QString &colour, const QString &checkedColour, int size)
{
    const int side = size > 0 ? size : theme::px(24);
    QIcon result(pixmap(name, colour.isEmpty() ? theme::colour(u"icon"_s) : colour, side));
    if (!checkedColour.isEmpty())
        result.addPixmap(pixmap(name, checkedColour, side), QIcon::Normal, QIcon::On);
    return result;
}

QPixmap logo(const QSize &size, const QString &colour, double ratio)
{
    QSvgRenderer renderer(app::logoFile());
    if (!renderer.isValid())
        return {};
    QPixmap canvas = emptyPixmap(1024);  // large, so the drawing stays sharp after the crop
    QPainter canvasPainter(&canvas);
    renderer.render(&canvasPainter);
    canvasPainter.end();
    const QRect drawn = QRegion(canvas.mask()).boundingRect();
    if (drawn.isEmpty())
        return {};
    QPixmap result = canvas.copy(drawn).scaled(size * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&result);  // every drawn pixel takes the colour, its transparency stays
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(result.rect(), QColor(colour));
    painter.end();
    result.setDevicePixelRatio(ratio);
    return result;
}

QIcon modeDot(bool on)
{
    QPixmap pixmap = emptyPixmap(theme::px(10) * sharpness);
    if (on) {
        const double side = pixmap.width();
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(theme::colour(u"mode_active"_s)));
        painter.drawEllipse(QRectF(side * 0.2, side * 0.2, side * 0.6, side * 0.6));
    }
    return QIcon(pixmap);
}

} // namespace icons
