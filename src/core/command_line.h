// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// command_line.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The program's own options.
struct Options {
    QString host;       // empty: find the receiver automatically
    int port = 23;
    bool show = false;  // open the remote at startup
    bool help = false;
    QString error;      // what is wrong with the command line; empty when it is right
};

Options parseCommandLine(const QStringList &arguments);  // the first one is the program itself
QString commandLineHelp();
