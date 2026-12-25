// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/updater.h"

#include "core/app_info.h"
#include "core/install_kind.h"

#include <QCoreApplication>
#include <QDir>
#include <QProcess>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shellapi.h>
#endif

// --- Version ------------------------------------------------------------
// updater_install.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: The texts name the offered program, and Restart starts it
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The install of a downloaded and checked update, and the restart after it.

using namespace Qt::StringLiterals;

namespace {

QString fingerprint(const QString &path)
{
    QFile file(path);
    QCryptographicHash hasher(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hasher.addData(&file))
        return {};
    return QString::fromLatin1(hasher.result().toHex());
}

// Starts a file as a double click does: Windows asks for an administrator where one is needed.
bool openOnWindows(const QString &path)
{
#ifdef Q_OS_WIN
    const std::wstring file = QDir::toNativeSeparators(path).toStdWString();
    return reinterpret_cast<INT_PTR>(
               ShellExecuteW(nullptr, nullptr, file.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#else
    Q_UNUSED(path);
    return false;
#endif
}

// Waits until this copy has ended (at most two minutes), then starts the new version; a copy started earlier would only
// bring this one forward.
const QString restartScript =
    u"i=0; while kill -0 \"$1\" 2>/dev/null; do i=$((i+1)); [ \"$i\" -gt 600 ] && exit 0; sleep 0.2; done; "
    "exec \"$2\""_s;

} // namespace

void Updater::install()
{
    if (m_state != State::Downloaded || !m_offer)
        return;
    if (fingerprint(m_downloadedPath) != m_offer->sha256) {  // still exactly the file that was checked
        set(State::Available, availableText(), u"The update has changed since it was checked, so it was not installed. "
                                               "Choose Download to download it again."_s);
        return;
    }
    if (app::windows)
        installOnWindows();
    else
        installOnLinux();
}

void Updater::installOnWindows()
{
    if (!openOnWindows(m_downloadedPath)) {
        set(State::Downloaded, m_message,
            u"The setup could not be started. It is still in its folder; choose Install to try again."_s);
        return;
    }
    set(State::Installing, u"Closing Denon Remote so the setup of %1 can install it…"_s.arg(newVersion()));
    emit quitRequested();  // the setup starts the new version
}

void Updater::installOnLinux()
{
    const QStringList command = installCommand(m_kind, m_downloadedPath);
    if (command.isEmpty()) {
        set(State::Downloaded, m_message, u"This system's software installer could not be found. The update is still "
                                          "in its folder; choose Install to try again."_s);
        return;
    }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        onInstalled(status == QProcess::NormalExit && code == 0, code, process->readAllStandardError());
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        onInstalled(false, -1, {});
    });
    set(State::Installing, u"Installing the update… your system may ask for its password."_s);
    process->start(command.first(), command.sliced(1));
}

void Updater::onInstalled(bool succeeded, int exitCode, const QByteArray &errors)
{
    if (m_state != State::Installing)
        return;
    if (succeeded) {
        set(State::Installed,
            m_offer && m_offer->successor
                ? u"%1 %2 is installed and takes the place of Denon Remote. Choose Restart to use it."_s.arg(
                      newProgram(), newVersion())
                : u"Denon Remote was updated to %1. Restart it to use the new version."_s.arg(newVersion()));
        return;
    }
    // 126: the password dialog was closed. A cancelled password is a normal event: Install can be tried again.
    QString details;
    if (exitCode != 126) {
        const QStringList lines = QString::fromUtf8(errors).split(u'\n');
        for (const QString &line : lines) {
            if (!line.trimmed().isEmpty())
                details = line.trimmed();
        }
    }
    const QString again = u"It is still in its folder; choose Install to try again."_s;
    set(State::Downloaded, downloadedText(),
        details.isEmpty() ? u"The update was not installed. "_s + again
                          : u"The update was not installed: %1. "_s.arg(details) + again);
}

void Updater::restart()
{
    m_restartAfterQuit = true;
    emit quitRequested();
}

void Updater::afterQuit()
{
    if (m_restartAfterQuit && !app::windows)
        QProcess::startDetached(u"/bin/sh"_s, {u"-c"_s, restartScript, u"denon-remote-restart"_s,
                                               QString::number(QCoreApplication::applicationPid()),
                                               QLatin1StringView(m_offer && m_offer->successor ? installedSuccessor
                                                                                         : installedProgram)});
}
