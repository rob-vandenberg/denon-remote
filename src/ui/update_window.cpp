// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/update_window.h"

#include "core/app_info.h"
#include "core/updater.h"
#include "ui/dialog_look.h"
#include "ui/theme.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// update_window.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: The link and the title name the offered program
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace {

constexpr int textWidth = 420;      // at 100%
constexpr int progressSteps = 1000;

QLabel *plainText()
{
    auto *label = new QLabel;
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}

QLabel *linkText()
{
    auto *label = new QLabel;
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    QObject::connect(label, &QLabel::linkActivated, label, [](const QString &address) {
        QDesktopServices::openUrl(address.startsWith("https://"_L1) ? QUrl(address) : QUrl::fromLocalFile(address));
    });
    return label;
}

} // namespace

UpdateWindow::UpdateWindow(Updater &updater, QWidget *parent)
    : QDialog(parent), message(plainText()), notes(linkText()), folder(linkText()), problem(plainText()),
      progress(new QProgressBar), m_updater(updater), m_buttons(new QDialogButtonBox),
      m_layout(new QVBoxLayout(this)), m_room(new QSpacerItem(0, 0))
{
    progress->setRange(0, progressSteps);
    skipButton = m_buttons->addButton(u"Skip this update"_s, QDialogButtonBox::ResetRole);
    downloadButton = m_buttons->addButton(u"Download"_s, QDialogButtonBox::AcceptRole);
    stopButton = m_buttons->addButton(u"Stop"_s, QDialogButtonBox::ActionRole);
    installButton = m_buttons->addButton(u"Install"_s, QDialogButtonBox::AcceptRole);
    restartButton = m_buttons->addButton(u"Restart"_s, QDialogButtonBox::AcceptRole);
    closeButton = m_buttons->addButton(u"Cancel"_s, QDialogButtonBox::RejectRole);
    connect(skipButton, &QPushButton::clicked, this, [this] {
        m_updater.skip();
        hide();
    });
    connect(downloadButton, &QPushButton::clicked, &updater, &Updater::download);
    connect(stopButton, &QPushButton::clicked, &updater, &Updater::stopDownload);
    connect(installButton, &QPushButton::clicked, &updater, &Updater::install);
    connect(restartButton, &QPushButton::clicked, &updater, &Updater::restart);
    connect(closeButton, &QPushButton::clicked, this, &UpdateWindow::reject);
    for (QWidget *part : std::initializer_list<QWidget *>{message, notes, folder, progress, problem})
        m_layout->addWidget(part);
    m_layout->addSpacerItem(m_room);
    m_layout->addWidget(m_buttons);
    connect(&updater, &Updater::stateChanged, this, &UpdateWindow::showState);
    connect(&updater, &Updater::progressChanged, this,
            [this] { progress->setValue(int(m_updater.progress() * progressSteps)); });
    restyle();
}

void UpdateWindow::restyle()
{
    dialog_look::apply(this);
    dialog_look::setSpacing(m_layout, m_room);
    message->setFixedWidth(theme::px(textWidth));
    problem->setFixedWidth(theme::px(textWidth));
    showState();
}

void UpdateWindow::showQuietly()
{
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    show();
    setAttribute(Qt::WA_ShowWithoutActivating, false);
}

void UpdateWindow::showState()
{
    if (!m_updater.isOffering()) {
        hide();
        return;
    }
    showTexts();
    showButtons();
    m_layout->activate();
    setFixedSize(sizeHint());
}

void UpdateWindow::showTexts()
{
    using State = Updater::State;
    const State state = m_updater.state();
    const bool beforeDownload = state == State::Available || state == State::Downloading;
    const bool afterDownload = state == State::Downloaded || state == State::Installing;
    const bool successor = m_updater.offer() && m_updater.offer()->successor;
    setWindowTitle(state == State::Installed ? (successor ? m_updater.newProgram() + u" is installed"_s
                                                          : u"Denon Remote was updated"_s)
                   : afterDownload           ? u"Update downloaded"_s
                                             : u"Update available"_s);
    message->setText(m_updater.message());
    const QString page = m_updater.offer() ? m_updater.offer()->page : QString();
    notes->setText(page.isEmpty() ? QString()
                                  : dialog_look::link(page, u"What is new in %1 %2 (on GitHub)"_s.arg(
                                                                m_updater.newProgram(), m_updater.newVersion())));
    notes->setVisible(!page.isEmpty() && beforeDownload);
    const QString place = m_updater.downloadFolder();
    folder->setText(place.isEmpty() ? QString() : dialog_look::link(place, u"Saved in "_s + place));
    folder->setVisible(!place.isEmpty() && afterDownload);
    progress->setVisible(state == State::Downloading);
    problem->setText(m_updater.problem());
    problem->setVisible(!m_updater.problem().isEmpty());
}

void UpdateWindow::showButtons()
{
    using State = Updater::State;
    const State state = m_updater.state();
    skipButton->setVisible(state == State::Available);
    downloadButton->setVisible(state == State::Available);
    stopButton->setVisible(state == State::Downloading);
    installButton->setVisible(state == State::Downloaded || state == State::Installing);
    installButton->setEnabled(state == State::Downloaded);
    restartButton->setVisible(state == State::Installed && !app::windows);
    // Cancel before the download is done, Close after; nothing to close while the system installs.
    const bool cancel = state == State::Available || state == State::Downloading;
    closeButton->setText(cancel ? u"Cancel"_s : u"Close"_s);
    closeButton->setIcon(
        style()->standardIcon(cancel ? QStyle::SP_DialogCancelButton : QStyle::SP_DialogCloseButton));
    closeButton->setEnabled(state != State::Installing);
    QPushButton *first = state == State::Available    ? downloadButton
                         : state == State::Downloaded ? installButton
                         : state == State::Installed  ? restartButton
                                                      : nullptr;
    for (QPushButton *button : {downloadButton, installButton, restartButton}) {
        button->setDefault(button == first);
        button->setAutoDefault(button == first);
    }
    if (first && isActiveWindow())
        first->setFocus();
}

void UpdateWindow::reject()
{
    if (m_updater.state() == Updater::State::Installing)
        return;  // the system's installer is at work
    if (m_updater.state() != Updater::State::Installed)  // after the install the new version runs at the next start
        m_updater.putAside();
    QDialog::reject();
}
