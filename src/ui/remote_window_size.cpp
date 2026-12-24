// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "ui/flyouts.h"
#include "ui/position_saver.h"
#include "ui/theme.h"
#include "ui/volume_slider.h"

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>

// --- Version ------------------------------------------------------------
// remote_window_size.cpp 2.0.53

// --- Version history ----------------------------------------------------
// v2.0.53: Initial release: the interface size, never larger than what fits on the screen

using namespace Qt::StringLiterals;

namespace {
constexpr int desktopBar = 48;  // higher than the bar of GNOME
} // namespace

std::optional<QSize> RemoteWindow::roomForTests;

void RemoteWindow::setSaver(PositionSaver *saver)
{
    m_saver = saver;
    connect(saver, &PositionSaver::roomKnown, this, &RemoteWindow::onRoom);
}

QSize RemoteWindow::room() const
{
    if (roomForTests)
        return *roomForTests;
    if (m_room.isValid())
        return m_room;
    // Where the program places the window itself, a hidden window's position tells the screen it will show on.
    const QScreen *on = m_saver && m_saver->placesItself ? QGuiApplication::screenAt(pos()) : nullptr;
    const QSize place = (on ? on : screen())->availableSize() - (frameGeometry().size() - size());
    // Qt counts the desktop's own bar as free on Wayland, where only KWin tells better, and on X11 with several screens.
    const QString platform = QGuiApplication::platformName();
    const bool barUnknown =
        platform.startsWith("wayland"_L1) || (platform == "xcb"_L1 && QGuiApplication::screens().size() > 1);
    return barUnknown ? place - QSize(0, desktopBar) : place;
}

int RemoteWindow::largestFit() const
{
    const QSize place = room();
    int percent = theme::largestSize;
    while (percent > theme::smallestSize
           && (designWidth * percent > place.width() * 100 || designHeight * percent > place.height() * 100))
        percent -= theme::sizeStep;
    return percent;
}

void RemoteWindow::fitSize()
{
    const int percent = std::min(m_chosenSize, largestFit());
    if (percent == theme::size())
        return;
    theme::setSize(percent);
    buildAgain();
}

// Only now the title bar is known, and on KDE Wayland the screen and its panels.
void RemoteWindow::afterShow()
{
    const auto fit = [this] {
        if (!isVisible())
            return;
        fitSize();
        limitSizeSlider();
    };
    if (isVisible() && m_saver && m_saver->asksKWin)
        m_saver->capture(pos(), fit);  // also when KWin is not there to answer, as on GNOME
    else
        fit();
}

void RemoteWindow::onRoom(const QSize &room)
{
    m_room = room;
    if (m.sizeFlyout->isVisible())
        limitSizeSlider();
}

// A window moved to a smaller screen while it was open first gets the size that fits there; the choice stays remembered.
void RemoteWindow::limitSizeSlider()
{
    const int largest = largestFit();
    if (theme::size() > largest) {
        theme::setSize(largest);
        buildAgain();
    }
    m.sizeFlyout->slider->setMaximum(largest / theme::sizeStep);
}

void RemoteWindow::applySize()
{
    const int percent = m.sizeFlyout->percent();
    if (percent == theme::size())
        return;
    m_chosenSize = percent;
    theme::setSize(percent);
    buildAgain();
    emit sizeChanged(percent);
}
