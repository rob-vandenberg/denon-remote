// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "ui/flyouts.h"
#include "ui/free_place.h"
#include "ui/position_saver.h"
#include "ui/theme.h"
#include "ui/volume_slider.h"

#include <QGuiApplication>
#include <QRegion>
#include <QScreen>
#include <QShortcut>
#include <QWindow>

#include <algorithm>

// --- Version ------------------------------------------------------------
// remote_window_size.cpp 2.0.55

// --- Version history ----------------------------------------------------
// v2.0.55: Ctrl and +, - or 0 change the interface size
// v2.0.54: The window is moved onto the screen after a change of its size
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
    const QSize place = freePlace(ownScreen()).size() - (seenFrame().size() - size());
    // Only KWin tells where the desktop's own bar is on Wayland.
    return QGuiApplication::platformName().startsWith("wayland"_L1) ? place - QSize(0, desktopBar) : place;
}

// Where the program places the window itself, a hidden window's position tells the screen it will show on.
QScreen *RemoteWindow::ownScreen() const
{
    QScreen *own = screen();
    if (!m_saver || !m_saver->placesItself)
        return own;
    int most = 0;
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (QScreen *each : screens) {
        const QRect part = each->geometry() & wholeFrame();
        if (const int size = part.width() * part.height(); size > most) {
            most = size;
            own = each;
        }
    }
    return own;
}

// Right after the window opens, frameGeometry() and pos() can still be without the title bar on X11.
QRect RemoteWindow::wholeFrame() const
{
    return isVisible() && windowHandle() ? geometry().marginsAdded(windowHandle()->frameMargins()) : frameGeometry();
}

// Windows puts an invisible border left, right and below the window, and counts it as part of the frame.
QRect RemoteWindow::seenFrame() const
{
    QRect frame = wholeFrame();
#ifdef Q_OS_WIN
    frame.setLeft(geometry().left());
    frame.setRight(geometry().right());
    frame.setBottom(geometry().bottom());
#endif
    return frame;
}

void RemoteWindow::showWhole()
{
    if (!m_saver)
        return;
    if (!m_saver->placesItself) {
        m_wholeTimer.start();  // only KWin can move it
        return;
    }
    const QRect frame = seenFrame();
    QRegion hidden(frame);
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (const QScreen *each : screens)
        hidden -= freePlace(each);
    if (hidden.isEmpty())
        return;
    const QRect place = freePlace(ownScreen());
    const QPoint corner(std::max(place.left(), std::min(frame.left(), place.right() + 1 - frame.width())),
                        std::max(place.top(), std::min(frame.top(), place.bottom() + 1 - frame.height())));
    move(pos() + corner - frame.topLeft());
    if (m.sizeFlyout->isVisible())
        placeSizeFlyout();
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
        showWhole();
    };
    if (isVisible() && m_saver && m_saver->asksKWin)
        m_saver->capture(wholeFrame().topLeft(), fit);  // also when KWin is not there to answer, as on GNOME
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
        showWhole();
    }
    m.sizeFlyout->slider->setMaximum(largest / theme::sizeStep);
}

void RemoteWindow::applySize()
{
    const int percent = m.sizeFlyout->percent();
    if (percent == theme::size())
        return;
    chooseSize(percent);
}

void RemoteWindow::chooseSize(int percent)
{
    m_chosenSize = percent;
    fitSize();
    showWhole();
    emit sizeChanged(percent);
}

// Ctrl and +, - or 0; Qt counts those of the number pad too.
void RemoteWindow::buildSizeKeys()
{
    const auto onKeys = [this](const QList<QKeySequence> &keys, const Action &change) {
        auto *shortcut = new QShortcut(this);
        shortcut->setKeys(keys);
        connect(shortcut, &QShortcut::activated, this, [this, change] {
            if (m.sizeFlyout->slider->isSliderDown())
                return;
            if (m_saver && m_saver->asksKWin)
                m_saver->capture(wholeFrame().topLeft(), change);  // KWin tells the room on this screen first
            else
                change();
        });
    };
    onKeys({Qt::CTRL | Qt::Key_Plus, Qt::CTRL | Qt::Key_Equal}, [this] {
        if (const int largest = largestFit(); theme::size() < largest)
            chooseSize(std::min(theme::size() + theme::sizeStep, largest));
    });
    onKeys({Qt::CTRL | Qt::Key_Minus}, [this] {
        if (theme::size() > theme::smallestSize)
            chooseSize(std::min(theme::size() - theme::sizeStep, largestFit()));
    });
    onKeys({Qt::CTRL | Qt::Key_0}, [this] { chooseSize(theme::standardSize); });
}
