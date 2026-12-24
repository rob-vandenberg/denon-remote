// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "program_test.h"
#include "ui/theme.h"

#include <QListWidget>
#include <QMenu>
#include <QPushButton>

// --- Version ------------------------------------------------------------
// test_sound_modes.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The sound modes: the mode buttons, the receiver's own list, direct commands and stepping.

using namespace Qt::StringLiterals;

class TestSoundModes : public ProgramTest
{
    Q_OBJECT

private slots:
    void init() { startProgram(); }
    void cleanup() { stopProgram(); }

    void modeButtons();
    void theList();
    void clickReachesADolbyVariantByStepping();
    void directCommandAndTheWayBack();
    void refusedDirectCommand();
    void dolbySurroundHasADirectCommand();
    void trayMenu();

private:
    void press(const QString &name);
    bool isReached(const QString &mode) { return window().activeMode() == mode && !state().isChangingMode(); }
};

void TestSoundModes::press(const QString &name)
{
    const QList<QPushButton *> buttons = parts().mainOnly->findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        if (button->text() == name)
            button->click();
    }
}

void TestSoundModes::modeButtons()
{
    press(u"Music"_s);
    QTRY_COMPARE(window().activeMode(), u"Stereo"_s);
    press(u"Pure"_s);
    QTRY_COMPARE(state().modeName(), u"Pure Direct"_s);  // the receiver sends no description of it
    press(u"Game"_s);
    QTRY_COMPARE(state().modeName(), u"Game Surround"_s);
    QTRY_COMPARE(state().modeOptions(), (QStringList{u"Stereo"_s, u"Game Surround"_s}));
    parts().modeTiles[6]->click();
    QTRY_COMPARE(window().activeMode(), u"Multi Ch Stereo"_s);
    QCOMPARE(fake->modeCommands().last(), u"MSMCH STEREO"_s);
}

void TestSoundModes::theList()
{
    QListWidget *list = parts().modeList;
    const QStringList names = FakeReceiver::modeNames();
    QCOMPARE(list->count(), names.size());
    for (int i = 0; i < names.size(); ++i) {
        const QListWidgetItem *item = list->item(i);
        QCOMPARE(item->text(), names[i]);
        const bool active = names[i] == "Dolby Atmos/DSurr"_L1;  // in its own colour, with a dot
        QCOMPARE(item->foreground().style() != Qt::NoBrush, active);
        QCOMPARE(item->icon().pixmap(10, 10).toImage().pixelColor(5, 5).alpha() != 0, active);
    }
    // The lit line is in view after a change, and after a new list that holds it elsewhere.
    list->setFixedHeight(66);
    StateProbe::setModes(state(), names, u"Mono Movie"_s);
    QVERIFY(list->viewport()->rect().contains(list->visualItemRect(list->item(6))));
    QStringList reversed(names.crbegin(), names.crend());
    StateProbe::setModes(state(), reversed, u"Stereo"_s);
    QVERIFY(list->viewport()->rect().contains(list->visualItemRect(list->item(6))));
    state().selectModeOption(u"Nonexistent mode"_s);
    QVERIFY(!state().isChangingMode());
}

void TestSoundModes::clickReachesADolbyVariantByStepping()
{
    fake->received.clear();
    QListWidget *list = parts().modeList;
    QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(list->item(1)).center());
    QTRY_VERIFY_WITH_TIMEOUT(isReached(u"Dolby Audio - Dolby Digital Plus"_s), 8000);
    QCOMPARE(fake->modeCommands(), QStringList{u"MSLEFT"_s});
}

void TestSoundModes::directCommandAndTheWayBack()
{
    fake->received.clear();
    state().selectModeOption(u"Mono Movie"_s);
    QTRY_VERIFY_WITH_TIMEOUT(isReached(u"Mono Movie"_s), 8000);
    QCOMPARE(fake->modeCommands(), QStringList{u"MSMONO MOVIE"_s});
    fake->received.clear();
    state().selectModeOption(u"Dolby Atmos/DSurr"_s);
    QTRY_VERIFY_WITH_TIMEOUT(isReached(u"Dolby Atmos/DSurr"_s), 10000);
    QCOMPARE(fake->modeCommands(), QStringList(4, u"MSLEFT"_s));
}

void TestSoundModes::refusedDirectCommand()
{
    fake->refused = {u"AURO2DSURR"_s};
    fake->received.clear();
    state().selectModeOption(u"AURO Surround"_s);
    QTRY_VERIFY_WITH_TIMEOUT(isReached(u"AURO Surround"_s), 10000);
    QCOMPARE(fake->modeCommands(), (QStringList{u"MSAURO2DSURR"_s, u"MSRIGHT"_s, u"MSRIGHT"_s}));
}

void TestSoundModes::dolbySurroundHasADirectCommand()
{
    fake->received.clear();
    StateProbe::setModes(state(), FakeReceiver::modeNames() << u"Dolby Surround"_s, u"Stereo"_s);
    state().selectModeOption(u"Dolby Surround"_s);
    QTRY_COMPARE(fake->modeCommands(), QStringList{u"MSDOLBY DIGITAL"_s});
}

void TestSoundModes::trayMenu()
{
    QMenu *menu = program->tray.modeMenu();
    emit menu->aboutToShow();
    const QAction *active = action(menu, u"Dolby Atmos/DSurr"_s);
    QVERIFY(active && active->isChecked());
    QVERIFY(action(menu, u"Pure Direct"_s) && action(menu, u"Auto"_s));
    action(menu, u"Mono Movie"_s)->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(isReached(u"Mono Movie"_s), 8000);
}

DENON_REMOTE_TEST_MAIN(TestSoundModes)
#include "test_sound_modes.moc"
