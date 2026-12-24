// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

class QApplication;

// --- Version ------------------------------------------------------------
// qt_setup.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

namespace qt_setup {

// What Qt gets as its command line: the program name and -nograb, so an open menu or drop-down never takes the
// keyboard and mouse of the whole desktop (L-9). The program's own options are read from the original arguments. The
// result lives until the program ends, as Qt needs.
struct Arguments {
    int count;
    char **values;
};
Arguments &arguments(const char *program);

// Noto Sans from the fonts folder becomes the font of the whole program, at the system's size. Without the files the
// system font stays.
void useNotoSans(QApplication &application);

} // namespace qt_setup
