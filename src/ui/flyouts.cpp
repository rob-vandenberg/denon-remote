// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/flyouts.h"

#include "ui/theme.h"

// --- Version ------------------------------------------------------------
// flyouts.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;
using theme::px;

namespace {

void prepare(QWidget *flyout, int width)
{
    flyout->setObjectName(u"flyout"_s);
    flyout->setAttribute(Qt::WA_StyledBackground);
    flyout->setFixedSize(px(width), px(64));
}

QLabel *valueLabel(QWidget *flyout, const QString &text, int x, int width)
{
    auto *label = new QLabel(text, flyout);
    label->setGeometry(px(x), px(10), px(width), px(44));
    label->setStyleSheet(u"font-size: %1px;"_s.arg(px(20)));
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return label;
}

} // namespace

VolumeFlyout::VolumeFlyout(QWidget *parent) : QWidget(parent, Qt::ToolTip)
{
    prepare(this, 320);
    muteButton = new QToolButton(this);
    muteButton->setObjectName(u"plain"_s);
    muteButton->setCheckable(true);
    muteButton->setGeometry(px(10), px(10), px(44), px(44));
    muteButton->setIconSize(theme::square(26));
    muteButton->setToolTip(u"Mute"_s);
    slider = new VolumeSlider(this);
    slider->setGeometry(px(62), px(10), px(190), px(44));
    label = valueLabel(this, u"--"_s, 258, 50);
}

SizeFlyout::SizeFlyout(QWidget *parent) : QWidget(parent, Qt::ToolTip)
{
    prepare(this, 260);
    slider = new VolumeSlider(this);
    slider->setRange(theme::smallestSize / theme::sizeStep, theme::largestSize / theme::sizeStep);
    slider->setGeometry(px(14), px(10), px(166), px(44));
    label = valueLabel(this, {}, 186, 60);
}

int SizeFlyout::percent() const
{
    return slider->value() * theme::sizeStep;
}
