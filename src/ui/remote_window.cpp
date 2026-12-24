// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "core/app_info.h"
#include "core/receiver.h"
#include "core/state.h"
#include "ui/flyouts.h"
#include "ui/icons.h"
#include "ui/position_saver.h"
#include "ui/theme.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyleHints>

// --- Version ------------------------------------------------------------
// remote_window.cpp 2.0.55

// --- Version history ----------------------------------------------------
// v2.0.55: Ctrl and +, - or 0 change the interface size
// v2.0.54: A window that opens is moved onto the screen
// v2.0.53: The interface size moved to remote_window_size.cpp; it is fitted to the screen before the window shows
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The window itself: showing, hiding, its theme and size.

using namespace Qt::StringLiterals;

namespace {
constexpr int volumeSendMs = 120;  // slider drags are throttled to this interval
// On Windows the click on the tray icon itself takes the focus from the window; a click takes less than this.
constexpr int trayClickMs = 500;
} // namespace

RemoteWindow::RemoteWindow(State &state, const QString &theme, QWidget *parent)
    : QWidget(parent), m_state(state), m_themeChoice(theme), m_chosenSize(theme::size())
{
    theme::setDark(theme.isEmpty() ? theme::isDesktopDark() : theme == "dark"_L1);
    setObjectName(u"remote"_s);
    setAttribute(Qt::WA_StyledBackground);
    setWindowTitle(app::title());
    updateIcon();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &RemoteWindow::onDesktopTheme);

    m_volumeTimer.setSingleShot(true);
    m_volumeTimer.setInterval(volumeSendMs);
    connect(&m_volumeTimer, &QTimer::timeout, this, &RemoteWindow::flushVolume);
    m_volumeHold.setSingleShot(true);
    m_volumeHold.setInterval(volumeHoldMs);
    connect(&m_volumeHold, &QTimer::timeout, this, &RemoteWindow::refresh);  // catch up with anything held back
    // A new size is applied after the event that chose it, never inside the slider's own event.
    m_sizeTimer.setSingleShot(true);
    m_sizeTimer.setInterval(0);
    connect(&m_sizeTimer, &QTimer::timeout, this, &RemoteWindow::applySize);
    m_wholeTimer.setSingleShot(true);
    m_wholeTimer.setInterval(resizedMs);
    connect(&m_wholeTimer, &QTimer::timeout, this, [this] { m_saver->askToShowWhole(); });
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow *window) {
        if (window)
            return;
        // The focus left the program (another program was clicked): close like a popup would.
        if (m.volumeFlyout->isVisible())
            closeVolume();
        if (m.sizeFlyout->isVisible())
            closeSize();
    });
    connect(new QShortcut(QKeySequence(Qt::Key_F1), this), &QShortcut::activated, this,
            &RemoteWindow::aboutRequested);
    buildSizeKeys();

    build();
    connect(&state, &State::changed, this, &RemoteWindow::refresh);
    // The Windows setup asks an open program to quit; Qt then closes every window, and when one refuses it leaves the
    // others open and gives up.
    connect(qApp, &QApplication::aboutToQuit, this, [this] {
        m_ending = true;
        if (m_saver && m_saver->placesItself && isVisible() && !isMinimized())
            m_saver->capture(wholeFrame().topLeft());
    });
    connect(&state, &State::infoChanged, this, &RemoteWindow::rebuild);
    rebuild();
}

RemoteWindow::~RemoteWindow()
{
    qGuiApp->disconnect(this);  // closing the window moves the focus, which would call back into parts that are gone
}

void RemoteWindow::send(const QString &message)
{
    m_state.receiver().send(message);
}

void RemoteWindow::updateIcon()
{
    setWindowIcon(icons::fromFile(icons::applicationIconFile()));
}

void RemoteWindow::toggleTheme()
{
    chooseTheme(theme::isDark() ? u"light"_s : u"dark"_s);
    emit themeChanged(m_themeChoice);
}

void RemoteWindow::chooseTheme(const QString &theme)
{
    m_themeChoice = theme;
    useTheme(theme.isEmpty() ? theme::isDesktopDark() : theme == "dark"_L1);
}

void RemoteWindow::onDesktopTheme()
{
    if (m_themeChoice.isEmpty() && theme::isDesktopDark() != theme::isDark())
        useTheme(!theme::isDark());
}

void RemoteWindow::useTheme(bool dark)
{
    theme::setDark(dark);
    updateIcon();
    buildAgain();
}

// Builds every part of the window again; it keeps its place, page, zone and open size flyout.
void RemoteWindow::buildAgain()
{
    const int page = m.pages->currentIndex();
    const bool reopen = m.sizeFlyout->isVisible();
    closeVolume();
    closeSize();
    m.inputGroup->deleteLater();
    removeLater(findChildren<QWidget *>(Qt::FindDirectChildrenOnly));
    build();
    const QList<QWidget *> parts = findChildren<QWidget *>(Qt::FindDirectChildrenOnly);
    for (QWidget *part : parts) {
        if (!part->isWindow())  // made in a window already shown: Qt keeps it hidden until told (not the flyouts)
            part->show();
    }
    rebuild();
    showPage(page);
    if (reopen)
        openSize();
    emit restyled();
}

void RemoteWindow::removeLater(const QList<QWidget *> &widgets)
{
    for (QWidget *widget : widgets) {
        widget->setParent(nullptr);
        widget->deleteLater();
    }
}

void RemoteWindow::setVisible(bool visible)
{
    const bool appears = visible && !isVisible();
    if (appears) {
        const bool placed = m_saver && m_saver->place(this);
        fitSize();
        if (placed)
            showWhole();
    }
    QWidget::setVisible(visible);
    if (appears)
        QTimer::singleShot(afterShowMs, this, &RemoteWindow::afterShow);
}

void RemoteWindow::leave(const Action &then)
{
    if (m_saver && isVisible())
        m_saver->capture(wholeFrame().topLeft(), then);
    else
        then();
}

void RemoteWindow::quit()
{
    // exit(), not quit(): quit() first asks every window to close and gives up when one refuses, and this window always
    // refuses (closing hides it to the tray).
    leave([] { QApplication::exit(0); });
}

void RemoteWindow::bringForward()
{
    if (isMinimized())
        showNormal();
    show();
    raise();
    activateWindow();
}

void RemoteWindow::toggle()
{
    const bool wasActive = isActiveWindow() || (m_inactiveSince.isValid() && !m_inactiveSince.hasExpired(trayClickMs));
    if (isVisible() && !isMinimized() && wasActive) {
        leave([this] { hide(); });
        return;
    }
    bringForward();
}

void RemoteWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange) {
        if (isActiveWindow()) {
            m_inactiveSince.invalidate();
        } else {
            m_inactiveSince.start();
            // Now, and not only when it hides: the computer may be shut down with the window open.
            if (m_saver && isVisible() && !isMinimized())
                m_saver->capture(wholeFrame().topLeft());
        }
    }
    QWidget::changeEvent(event);
}

void RemoteWindow::hideEvent(QHideEvent *event)
{
    closeVolume();
    QWidget::hideEvent(event);
}

void RemoteWindow::closeEvent(QCloseEvent *event)
{
    if (m_ending) {
        event->accept();
        return;
    }
    event->ignore();
    leave([this] { hide(); });
}
