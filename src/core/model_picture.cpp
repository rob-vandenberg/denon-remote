// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/model_picture.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// model_picture.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

std::optional<ModelKey> modelKey(const QString &name)
{
    static const QRegularExpression punctuation(u"[^A-Z0-9]"_s);
    static const QRegularExpression model(u"\\A(?:([A-Z]{3})(?=[A-Z]?[0-9]))?([A-Z]?[0-9]+)[A-Z]*\\z"_s);
    const QRegularExpressionMatch match = model.match(name.toUpper().remove(punctuation));
    if (!match.hasMatch())
        return std::nullopt;
    return ModelKey{match.captured(1), match.captured(2)};
}

QString modelPicture(const QString &model, const QString &folder)
{
    const std::optional<ModelKey> wanted = modelKey(model);
    if (!wanted)
        return {};
    QString first;
    const QFileInfoList photos = QDir(folder).entryInfoList({u"*.png"_s}, QDir::Files, QDir::Name);
    for (const QFileInfo &photo : photos) {
        const std::optional<ModelKey> key = modelKey(photo.completeBaseName());
        if (!key || key->number != wanted->number)
            continue;
        if (key->prefix == wanted->prefix)
            return photo.filePath();
        if (first.isEmpty())
            first = photo.filePath();
    }
    return first;
}
