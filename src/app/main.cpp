// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "core/autostart.h"
#include "core/command_line.h"
#include "core/install_kind.h"
#include "core/running_copy.h"
#include "ui/application.h"
#include "ui/qt_setup.h"

#include <QApplication>
#include <QLockFile>

#include <cstdio>

// --- Version ------------------------------------------------------------
// main.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QStringList words;
    for (int i = 0; i < argc; ++i)
        words.append(QString::fromLocal8Bit(argv[i]));
    const Options options = parseCommandLine(words);
    if (options.help) {
        std::printf("%s\n", qPrintable(commandLineHelp()));
        return 0;
    }
    if (!options.error.isEmpty()) {
        app::warn(options.error);
        return 2;
    }

    QApplication::setDesktopFileName(QLatin1StringView(app::id));
    qt_setup::Arguments &arguments = qt_setup::arguments(argc > 0 ? argv[0] : app::id);
    QApplication application(arguments.count, arguments.values);
    QApplication::setApplicationName(QLatin1StringView(app::id));
    QApplication::setQuitOnLastWindowClosed(false);
    qt_setup::useNotoSans(application);

    QLockFile lock(running_copy::lockFilePath());
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) {
        app::warn(QLatin1StringView(app::name) + u" is already running."_s);
        running_copy::ask(running_copy::serverName());
        return 0;
    }

    autostart::moveOldEntry();
    Application program(Config::load(), options.host, options.port, options.show, installKind());
    running_copy::listen(&program, running_copy::serverName(), [&program] { program.window.bringForward(); });
    return QApplication::exec();
}
