// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QPalette>
#include <QString>

// --- Version ------------------------------------------------------------
// dialog_look.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class QBoxLayout;
class QSpacerItem;
class QWidget;

// The look of the dialogs: Qt's Fusion style with the colours of the program's theme, never those of the desktop. The
// remote window keeps its own style.
namespace dialog_look {

QPalette palette(bool dark);
void apply(QWidget *window);  // style, colours and font, at the interface size
// Our colours on the window and each of its parts by name: a part never takes Qt's colours, which follow the desktop.
void setColours(QWidget *window, const QPalette &palette);
QString link(const QString &address, const QString &text);  // a link in the link colour of the theme
// 12 pixels around and 24 above the buttons; room is the spacer before them.
void setSpacing(QBoxLayout *layout, QSpacerItem *room);

} // namespace dialog_look
