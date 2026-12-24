// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/application.h"

#include "core/app_info.h"
#include "ui/about_box.h"
#include "ui/dialog_look.h"
#include "ui/icons.h"
#include "ui/kwin_rule.h"
#include "ui/update_window.h"

#include <QApplication>
#include <QInputDialog>
#include <QScreen>

// --- Version ------------------------------------------------------------
// application_dialogs.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The About box, the update window and the question for the receiver's address.

using namespace Qt::StringLiterals;

namespace {

constexpr int lookAgainMs = 1000;  // how often a found update looks whether the remote window is on screen

void bringForward(QWidget *window)
{
    window->show();
    window->raise();
    window->activateWindow();
}

} // namespace

QRect Application::frameToCentreOn() const
{
    return window.isVisible() ? window.frameGeometry() : QGuiApplication::primaryScreen()->availableGeometry();
}

void Application::centre(QWidget *dialog)
{
    const QSize size = dialog->sizeHint();
    dialog->move(frameToCentreOn().center() - QPoint(size.width() / 2, size.height() / 2));
}

void Application::restyle()
{
    if (m_about)
        m_about->restyle();
    if (m_updateWindow)
        m_updateWindow->restyle();
}

void Application::showAbout()
{
    if (!m_about) {
        m_about = std::make_unique<AboutBox>(updater, config);
        if (!m_about->isPlaced())  // the first time
            m_about->move(frameToCentreOn().center() - m_about->rect().center());
    }
    bringForward(m_about.get());
}

void Application::offerUpdate(bool byHand)
{
    if (!m_updateWindow)
        m_updateWindow = std::make_unique<UpdateWindow>(updater);
    if (byHand) {  // asked for in the About box: the About box closes and the update comes forward
        if (m_about)
            m_about->close();
        m_updateWaiting = false;
        centre(m_updateWindow.get());
        bringForward(m_updateWindow.get());
        return;
    }
    if (!m_updateWindow->isVisible()) {
        m_updateWaiting = true;
        offerWaitingUpdate();
    }
}

// A found update waits until the remote window is on screen, and never takes the keyboard.
void Application::offerWaitingUpdate()
{
    if (!m_updateWaiting || updater.state() != Updater::State::Available) {
        m_updateWaiting = false;
        return;
    }
    if (!window.isVisible() || window.isMinimized() || QApplication::activeModalWidget()) {
        QTimer::singleShot(lookAgainMs, this, &Application::offerWaitingUpdate);
        return;
    }
    m_updateWaiting = false;
    centre(m_updateWindow.get());
    m_updateWindow->showQuietly();
}

// The dialog has no parent: as a child of the remote window it would take that window's colours.
std::unique_ptr<QInputDialog> Application::addressDialog()
{
    auto dialog = std::make_unique<QInputDialog>();
    dialog->setWindowTitle(app::onLinux ? app::title() + kwin_rule::otherWindow : app::title());
    dialog->setWindowIcon(icons::fromFile(icons::applicationIconFile()));  // without a parent it has none of its own
    dialog->setLabelText(u"Receiver IP address or hostname:"_s);
    dialog->setTextValue(receiver.host());
    dialog->setWindowModality(Qt::ApplicationModal);
    dialog_look::apply(dialog.get());
    centre(dialog.get());
    return dialog;
}

void Application::askAddress()
{
    const std::unique_ptr<QInputDialog> dialog = addressDialog();
    const bool accepted = dialog->exec() == QDialog::Accepted;
    const QString host = dialog->textValue().trimmed();
    if (accepted && !host.isEmpty())
        useAddress(host);
}
