// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/qt_setup.h"

#include "core/app_info.h"

#include <QApplication>
#include <QFontDatabase>

// --- Version ------------------------------------------------------------
// qt_setup.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace qt_setup {

Arguments &arguments(const char *program)
{
    static QByteArray name(program);
    static QByteArray noGrab("-nograb");
    static char *values[]{name.data(), noGrab.data(), nullptr};
    static Arguments result{2, values};
    return result;
}

void useNotoSans(QApplication &application)
{
    QStringList families;
    for (const QString &file : {u"NotoSans-Regular.ttf"_s, u"NotoSans-Bold.ttf"_s}) {
        const int id = QFontDatabase::addApplicationFont(app::programFolder() + u"/fonts/"_s + file);
        if (id >= 0)
            families += QFontDatabase::applicationFontFamilies(id);
    }
    if (families.isEmpty())
        return;
    QFont font = application.font();
    font.setFamily(families.first());
    application.setFont(font);
}

} // namespace qt_setup
