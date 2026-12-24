// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QHash>
#include <QJsonValue>
#include <QSize>
#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// theme.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The interface size and the two themes of the windows.
namespace theme {

// Interface size: every design pixel goes through px(). 100% is the size of the design.
inline constexpr int smallestSize = 50;
inline constexpr int largestSize = 200;
inline constexpr int sizeStep = 5;
inline constexpr int standardSize = 100;

int size();                                // in percent
double scale();
void setSize(int percent);
int validSize(const QJsonValue &saved);    // a missing or out-of-range value is 100
int px(double designPixels);               // a positive size never drops to 0
QSize square(double designPixels);

using Colours = QHash<QString, QString>;
const Colours &dark();
const Colours &light();
const Colours &colours();                  // of the current theme
QString colour(const QString &name);       // of the current theme

bool isDark();
void setDark(bool on);                     // every colour and icon drawn after this call follows
QString validTheme(const QJsonValue &saved);  // "dark" or "light"; empty: no choice, the window follows the desktop

// Whether the desktop is dark. On Windows the taskbar, and the tray on it, has a theme of its own.
bool isDesktopDark(bool taskbar = false);
extern std::optional<bool> desktopDarkForTests;

// Fills in a style sheet: $name is a colour, $18 is 18 design pixels.
QString fillStyleSheet(const QString &sheet, const Colours &colours);
QString remoteWindowStyleSheet();

} // namespace theme
