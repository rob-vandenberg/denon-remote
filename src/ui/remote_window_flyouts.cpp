// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "core/state.h"
#include "ui/flyouts.h"
#include "ui/position_saver.h"
#include "ui/theme.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMenu>

// --- Version ------------------------------------------------------------
// remote_window_flyouts.cpp 2.0.54

// --- Version history ----------------------------------------------------
// v2.0.54: The size slider goes along when the window is moved
// v2.0.53: The size slider stops at what fits on the screen
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The volume and size flyouts and the menus of the remote window.

using namespace Qt::StringLiterals;

void RemoteWindow::buildVolumeFlyout()
{
    m.volumeFlyout = new VolumeFlyout(this);
    connect(m.volumeFlyout->muteButton, &QToolButton::clicked, this, [this] { m_state.toggleMute(m_zoneId); });
    connect(m.volumeFlyout->slider, &QSlider::valueChanged, this, &RemoteWindow::onVolumeSlider);
}

void RemoteWindow::buildSizeFlyout()
{
    m.sizeFlyout = new SizeFlyout(this);
    VolumeSlider *slider = m.sizeFlyout->slider;
    slider->setValue(theme::size() / theme::sizeStep);
    showSizeValue(slider->value());
    connect(slider, &QSlider::valueChanged, this, &RemoteWindow::onSizeSlider);
    connect(slider, &QSlider::sliderReleased, this, [this] { m_sizeTimer.start(); });
}

void RemoteWindow::showSizeValue(int value)
{
    m.sizeFlyout->label->setText(u"%1%"_s.arg(value * theme::sizeStep));
}

void RemoteWindow::onSizeSlider(int value)
{
    showSizeValue(value);
    if (!m.sizeFlyout->slider->isSliderDown())  // a drag takes effect on release
        m_sizeTimer.start();
}

void RemoteWindow::openSize()
{
    if (m.sizeFlyout->isVisible()) {
        closeSize();
        return;
    }
    closeVolume();
    limitSizeSlider();
    if (m_saver && m_saver->asksKWin)
        m_saver->capture(wholeFrame().topLeft());  // KWin tells the room on this screen
    placeSizeFlyout();
    m.sizeFlyout->show();
    qApp->installEventFilter(this);
}

void RemoteWindow::placeSizeFlyout()
{
    const QToolButton *button = m.sizeButton;
    m.sizeFlyout->move(button->mapToGlobal(button->rect().topLeft()) - QPoint(0, m.sizeFlyout->height()));
}

void RemoteWindow::closeSize()
{
    m.sizeFlyout->hide();
    if (!m.volumeFlyout->isVisible())
        qApp->removeEventFilter(this);
}

void RemoteWindow::openVolume()
{
    if (m.volumeFlyout->isVisible()) {
        closeVolume();
        return;
    }
    closeSize();
    refresh();
    const QToolButton *button = m.speakerButton;
    m.volumeFlyout->move(button->mapToGlobal(button->rect().bottomLeft()));
    m.volumeFlyout->show();
    qApp->installEventFilter(this);
}

void RemoteWindow::closeVolume()
{
    m.volumeFlyout->hide();
    if (!m.sizeFlyout->isVisible())
        qApp->removeEventFilter(this);
}

// While a flyout is open: clicks elsewhere close it; Esc and the arrows act on it.
bool RemoteWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched->isWidgetType()) {
        if (m.sizeFlyout->isVisible()) {
            if (filterSizeFlyout(watched, event))
                return true;
        } else if (m.volumeFlyout->isVisible() && filterVolumeFlyout(watched, event)) {
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

bool RemoteWindow::filterSizeFlyout(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *widget = static_cast<const QWidget *>(watched);
        if (widget->window() != m.sizeFlyout && widget != m.sizeButton)
            closeSize();
        return false;
    }
    if (event->type() != QEvent::KeyPress)
        return false;
    VolumeSlider *slider = m.sizeFlyout->slider;
    switch (static_cast<const QKeyEvent *>(event)->key()) {
    case Qt::Key_Escape:
        closeSize();
        return true;
    case Qt::Key_Right:
        slider->setValue(slider->value() + 1);
        return true;
    case Qt::Key_Left:
        slider->setValue(slider->value() - 1);
        return true;
    default:
        return false;
    }
}

bool RemoteWindow::filterVolumeFlyout(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *widget = static_cast<const QWidget *>(watched);
        if (widget->window() != m.volumeFlyout && widget != m.speakerButton)
            closeVolume();
        return false;
    }
    if (event->type() != QEvent::KeyPress)
        return false;
    const int key = static_cast<const QKeyEvent *>(event)->key();
    if (key == Qt::Key_Escape) {
        closeVolume();
        return true;
    }
    const int step = key == Qt::Key_Right || key == Qt::Key_Up ? 1 : key == Qt::Key_Left || key == Qt::Key_Down ? -1 : 0;
    VolumeSlider *slider = m.volumeFlyout->slider;
    if (step == 0 || !slider->isEnabled())
        return false;
    slider->setValue(slider->value() + step);
    return true;
}

void RemoteWindow::popupMore(QToolButton *anchor)
{
    if (m_moreMenu)
        m_moreMenu->popup(anchor->mapToGlobal(anchor->rect().bottomLeft()));
}

void RemoteWindow::popupZones()
{
    auto *menu = new QMenu(this);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    for (const Zone &zone : m_state.zones()) {
        QAction *action = menu->addAction(zone.name, this, [this, id = zone.id] { setZone(id); });
        action->setCheckable(true);
        action->setChecked(zone.id == m_zoneId);
    }
    const QToolButton *button = m.zoneMenuButton;
    menu->popup(button->mapToGlobal(button->rect().topLeft()));
}

void RemoteWindow::onVolumeSlider(int value)
{
    const int raw = value * 2;  // one slider step is always 1.0
    m_pendingVolume = raw;
    m_volumeHold.start();
    m.volumeFlyout->label->setText(m_state.formatVolume(raw));
    if (!m_volumeTimer.isActive())
        m_volumeTimer.start();
}

void RemoteWindow::flushVolume()
{
    if (m_pendingVolume)
        m_state.setVolume(m_zoneId, *m_pendingVolume);
    m_pendingVolume.reset();
}
