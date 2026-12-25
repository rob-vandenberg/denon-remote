// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// app_info.h 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: The page and the name of the program that takes this one's place
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The names, addresses and folders of the program itself.
namespace app {

#ifdef Q_OS_WIN
inline constexpr bool windows = true;
#else
inline constexpr bool windows = false;
#endif
#ifdef Q_OS_LINUX
inline constexpr bool onLinux = true;
#else
inline constexpr bool onLinux = false;
#endif

inline constexpr char name[] = "DenonRemote";
// The name of the menu entry (denon-remote.desktop), the icon and the window class.
inline constexpr char id[] = "denon-remote";
inline constexpr char repositoryPage[] = "https://github.com/rob-vandenberg/denon-remote";
// The program that takes the place of this one: offered when there is no newer Denon Remote.
inline constexpr char successorName[] = "Chrono Remote for Denon";
inline constexpr char successorPage[] = "https://github.com/rob-vandenberg/chrono-remote-for-denon";

QString version();  // x.y.z, from CMakeLists.txt
QString title();    // "Denon Remote x.y.z", the title bar of the remote window

// The folder with art/, fonts/ and LICENSE: beside the program.
QString programFolder();
QString artFile(const QString &fileName);     // a file in art/
QString modelsFolder();                   // art/models: a front photo per receiver model
QString logoFile();                       // shown when the receiver's model has no photo
QString licenceText();                    // LICENSE exactly as the file holds it

// The user's configuration folder. The tests point it at a temporary folder through the environment.
QString configHome();

void warn(const QString &text);           // a line on the error output

} // namespace app
