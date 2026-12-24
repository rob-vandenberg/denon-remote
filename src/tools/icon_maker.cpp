// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

// The Windows icon, made from the application icon at every build: the SVG
// drawn at each size Windows asks for, each stored as a PNG in one .ico
// file. Qt draws it; the .ico is written here, so no image plugin is needed.
//   icon_maker <the svg> <the ico>

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

#include <cstdio>

// --- Version ------------------------------------------------------------
// icon_maker.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release

namespace {

void putShort(QByteArray &bytes, quint16 value)
{
    bytes.append(char(value & 0xff)).append(char(value >> 8));
}

void putLong(QByteArray &bytes, quint32 value)
{
    putShort(bytes, quint16(value & 0xffff));
    putShort(bytes, quint16(value >> 16));
}

} // namespace

int main(int argc, char **argv)
{
    // No application object: drawing on a picture needs none, and so the
    // tool needs no platform plugin while the program is being built.
    if (argc != 3) {
        std::fprintf(stderr, "icon_maker <the svg> <the ico>\n");
        return 2;
    }
    QSvgRenderer drawing(QString::fromLocal8Bit(argv[1]));
    if (!drawing.isValid()) {
        std::fprintf(stderr, "icon_maker: %s is not a drawing that can be read\n", argv[1]);
        return 1;
    }
    const int sizes[] = {16, 24, 32, 48, 64, 128, 256};
    QList<QByteArray> pictures;
    for (const int size : sizes) {
        QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        drawing.render(&painter, QRectF(0, 0, size, size));
        painter.end();
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        pictures.append(png);
    }

    // The .ico: a header, one entry per size, then the pictures.
    QByteArray ico;
    putShort(ico, 0);
    putShort(ico, 1);
    putShort(ico, quint16(pictures.size()));
    quint32 offset = 6 + 16 * quint32(pictures.size());
    for (qsizetype i = 0; i < pictures.size(); ++i) {
        const int size = sizes[i];
        ico.append(char(size >= 256 ? 0 : size)).append(char(size >= 256 ? 0 : size));
        ico.append(char(0)).append(char(0));
        putShort(ico, 1);
        putShort(ico, 32);
        putLong(ico, quint32(pictures[i].size()));
        putLong(ico, offset);
        offset += quint32(pictures[i].size());
    }
    for (const QByteArray &picture : pictures)
        ico.append(picture);

    QFile file(QString::fromLocal8Bit(argv[2]));
    if (!file.open(QIODevice::WriteOnly) || file.write(ico) != ico.size()) {
        std::fprintf(stderr, "icon_maker: %s could not be written\n", argv[2]);
        return 1;
    }
    return 0;
}
