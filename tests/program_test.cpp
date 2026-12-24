// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "program_test.h"

#include "ui/theme.h"

#include <QButtonGroup>
#include <QDir>
#include <QMenu>

// --- Version ------------------------------------------------------------
// program_test.cpp 2.0.53

// --- Version history ----------------------------------------------------
// v2.0.53: A large screen for every test
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

TestEnvironment::TestEnvironment()
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("XDG_CONFIG_HOME", m_settings.path().toLocal8Bit());
    qputenv("APPDATA", m_settings.path().toLocal8Bit());
    Receiver::reconnectMs = 200;
}

void StateProbe::setModes(State &state, const QStringList &options, const QString &active)
{
    state.m_modeTarget.reset();
    state.m_modeTimer.stop();
    state.m_modeOptions = options;
    state.m_modeLabel = active;
    emit state.changed();
}

bool StateProbe::asksListSoon(const State &state)
{
    return state.m_listQuery.isActive() || !state.m_listAsked.isEmpty();
}

void ProgramTest::startProgram()
{
    QTest::failOnWarning(QRegularExpression(u"Icon missing"_s));
    QFile::remove(Config::filePath());
    theme::desktopDarkForTests = true;
    RemoteWindow::roomForTests = QSize(4000, 4000);  // the test platform's own screen is small
    fake = std::make_unique<FakeReceiver>();
    deviceInfoPort = fake->infoPort();
    program = std::make_unique<Application>(Config::load(), u"127.0.0.1"_s, fake->port(), true, InstallKind::None);
    QTRY_COMPARE(state().model(), u"AVC-X3900H"_s);
    QTRY_VERIFY(!state().modeOptions().isEmpty() && !parts().inputGroup->buttons().isEmpty());
    QTRY_VERIFY(isSettled());
}

void ProgramTest::stopProgram()
{
    program.reset();
    fake.reset();
    theme::desktopDarkForTests.reset();
}

bool ProgramTest::isSettled() const
{
    return program->receiver.waitingCommands().isEmpty() && fake->received.contains(u"OPSML ?"_s)
           && !StateProbe::asksListSoon(program->state);
}

QAction *ProgramTest::action(const QMenu *menu, const QString &text)
{
    const QList<QAction *> actions = menu->actions();
    for (QAction *action : actions) {
        if (action->text() == text)
            return action;
    }
    return nullptr;
}
