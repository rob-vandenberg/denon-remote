// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "ui/volume_slider.h"

#include <QLabel>
#include <QToolButton>
#include <QWidget>

// --- Version ------------------------------------------------------------
// flyouts.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The two small windows with a slider. A Qt popup would grab the mouse and keyboard while open, which blocks
// screenshot tools. These are plain floating windows instead, and the remote window closes them on a click elsewhere,
// on Esc, or when the program loses the focus.

// Hangs below the speaker icon.
class VolumeFlyout : public QWidget
{
    Q_OBJECT

public:
    explicit VolumeFlyout(QWidget *parent);

    QToolButton *muteButton;
    VolumeSlider *slider;
    QLabel *label;
};

// Stands above the size icon of the bottom bar: the interface size, 50% to 200% in steps of 5%.
class SizeFlyout : public QWidget
{
    Q_OBJECT

public:
    explicit SizeFlyout(QWidget *parent);

    int percent() const;

    VolumeSlider *slider;  // one slider step is 5%
    QLabel *label;
};
