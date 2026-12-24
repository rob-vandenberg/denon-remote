// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "program_test.h"
#include "ui/flyouts.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QButtonGroup>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QWheelEvent>

// --- Version ------------------------------------------------------------
// test_remote.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The remote window and the tray against the stand-in receiver: reading its state, inputs, volume, zones, keys.

using namespace Qt::StringLiterals;

class TestRemote : public ProgramTest
{
    Q_OBJECT

private slots:
    void init() { startProgram(); }
    void cleanup() { stopProgram(); }

    void readsTheReceiver();
    void photoOrLogo();
    void inputs();
    void moreInputsThanFit();
    void volume();
    void decibels();
    void muteAndEsc();
    void keysAndQuickSelect();
    void zone2();
    void trayMenu();
    void linkLossAndOddMessages();
    void unknownAddress();

private:
    QAbstractButton *input(const QString &name);
    void pressAll(const QStringList &names);
};

QAbstractButton *TestRemote::input(const QString &name)
{
    const QList<QAbstractButton *> buttons = parts().inputGroup->buttons();
    for (QAbstractButton *button : buttons) {
        if (button->text().trimmed() == name)
            return button;
    }
    return nullptr;
}

// Clicks every button of the home page with one of these texts, tool tips or object names.
void TestRemote::pressAll(const QStringList &names)
{
    const QList<QAbstractButton *> buttons = parts().mainPage->findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons) {
        if (names.contains(button->text()) || names.contains(button->toolTip()) || names.contains(button->objectName()))
            button->click();
    }
}

void TestRemote::readsTheReceiver()
{
    for (const QString &command : std::as_const(fake->received))
        QVERIFY2(command.endsWith(u'?'), qPrintable(command));  // the start only asks
    QCOMPARE(state().volume(1), 100);
    QVERIFY(state().isOn(1));
    QStringList names;
    for (const Selector &selector : state().selectors())
        names.append(selector.name);
    QCOMPARE(names, (QStringList{u"Blu-ray"_s, u"TV Audio"_s, u"SHIELD"_s, u"Media Player"_s, u"Game"_s, u"AUX1"_s,
                                 u"CD"_s, u"AUX2"_s, u"Phono"_s, u"Tuner"_s, u"HEOS Music"_s, u"Source"_s}));
    QCOMPARE(state().zones().size(), 2);
    QCOMPARE(parts().volumeFlyout->slider->maximum(), 80);
    QCOMPARE(parts().volumeFlyout->slider->value(), 50);
    QCOMPARE(parts().volumeFlyout->label->text(), u"50"_s);
    QCOMPARE(parts().sourceLabel->text(), u"SHIELD"_s);
    QCOMPARE(parts().tiles[u"SAT/CBL"_s]->text().trimmed(), u"SHIELD"_s);
    QCOMPARE(window().activeMode(), u"Dolby Atmos/DSurr"_s);
    QCOMPARE(program->tray.icon().toolTip(), u"AVC-X3900H\nSHIELD · 50\nDolby Atmos/DSurr"_s);
    QCOMPARE(Config::load().values["mac"_L1].toString(), u"000678E95350"_s);
    QCOMPARE(window().windowTitle(), app::title());
}

void TestRemote::photoOrLogo()
{
    const QLabel *place = parts().modelPhoto;
    if (QFile::exists(app::modelsFolder() + u"/AVC-X3900H.png"_s))  // the photos are not in git
        QCOMPARE(place->pixmap().deviceIndependentSize().height(), double(place->height()));
    state().setModel(u"AVC-X9999H"_s);
    for (const bool dark : {true, false}) {
        window().chooseTheme(dark ? u"dark"_s : u"light"_s);
        place = parts().modelPhoto;
        QCOMPARE(place->pixmap().deviceIndependentSize().width(), double(place->width()));
        const QImage logo = place->pixmap().toImage();
        QSet<QString> colours;
        for (int x = 0; x < logo.width(); ++x) {
            const QColor colour = logo.pixelColor(x, logo.height() / 2);
            if (colour.alpha() == 255)
                colours.insert(colour.name());
        }
        QCOMPARE(colours, QSet<QString>{theme::colour(u"text_dim"_s)});
    }
}

void TestRemote::inputs()
{
    parts().tiles[u"BD"_s]->click();
    QTRY_COMPARE(parts().sourceLabel->text(), u"Blu-ray"_s);
    fake->received.clear();
    parts().tiles[u"GAME1"_s]->click();  // this firmware takes GAME only
    QTRY_COMPARE(fake->state[u"SI"_s], u"GAME"_s);
    QCOMPARE(fake->received.filter(u"SIGAME"_s), (QStringList{u"SIGAME1"_s, u"SIGAME"_s}));
    window().showPage(1);
    QVERIFY(parts().bar->isHidden());
    QTRY_VERIFY(input(u"Game"_s)->isChecked());
    QCOMPARE(parts().inputGroup->buttons().size(), 11);
    QVERIFY(!input(u"Source"_s));  // only zone 2 has it
    window().showPage(0);
    parts().navShortcuts[u"SAT/CBL"_s]->click();
    QTRY_COMPARE(fake->state[u"SI"_s], u"SAT/CBL"_s);
}

void TestRemote::moreInputsThanFit()
{
    window().showPage(1);
    const QScrollArea *area = parts().inputArea;
    QCOMPARE(area->verticalScrollBar()->maximum(), 0);  // eleven inputs: nothing scrolls
    QStringList all;
    for (const QString &code : {u"BD"_s, u"TV"_s, u"SAT/CBL"_s, u"MPLAY"_s, u"GAME1"_s, u"GAME2"_s, u"AUX1"_s, u"AUX2"_s,
                                u"CD"_s, u"PHONO"_s, u"TUNER"_s, u"NET"_s, u"BT"_s, u"DVD"_s})
        all.append(u"SSSOD"_s + code + u" USE"_s);
    fake->push(all << u"SSSOD END"_s);
    QTRY_COMPARE(parts().inputGroup->buttons().size(), 14);
    const QAbstractButton *last = parts().inputGroup->buttons().constLast();
    QVERIFY(!area->viewport()->rect().contains(last->geometry()));
    for (int notch = 0; notch < 3; ++notch) {
        QWheelEvent down({5, 5}, {5, 5}, {}, {0, -120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(area->viewport(), &down);
    }
    QVERIFY(area->viewport()->rect().contains(QRect(last->mapTo(area->viewport(), QPoint()), last->size())));
}

void TestRemote::volume()
{
    window().openVolume();
    VolumeSlider *slider = parts().volumeFlyout->slider;
    fake->received.clear();
    for (int value = 51; value < 60; ++value) {  // a drag within one sending interval sends its end only
        slider->setValue(value);
    }
    QCOMPARE(parts().volumeFlyout->label->text(), u"59"_s);
    QTRY_COMPARE(fake->state[u"MV"_s], u"59"_s);
    QCOMPARE(fake->received.filter(QRegularExpression(u"^MV"_s)), QStringList{u"MV59"_s});

    QTest::qWait(RemoteWindow::volumeHoldMs + 100);  // the slider was let go
    fake->push({u"MV505"_s});
    QTRY_COMPARE(parts().volumeFlyout->label->text(), u"50.5"_s);
    QWheelEvent notch({5, 5}, {5, 5}, {}, {0, 120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(slider, &notch);
    QTRY_COMPARE(fake->state[u"MV"_s], u"51"_s);
    QTest::mouseClick(slider, Qt::LeftButton, {}, slider->rect().center());
    QVERIFY(std::abs(slider->value() - 40) <= 2);
    QTRY_COMPARE(fake->state[u"MV"_s], QString::number(slider->value()));
}

void TestRemote::decibels()
{
    fake->push({u"SSVCTZMADIS REL"_s});
    QTRY_COMPARE(parts().volumeFlyout->label->text(), u"-30.0 dB"_s);
    fake->push({u"SSVCTZMADIS ABS"_s});
    QTRY_COMPARE(parts().volumeFlyout->label->text(), u"50"_s);
}

void TestRemote::muteAndEsc()
{
    window().openVolume();
    parts().volumeFlyout->muteButton->click();
    QTRY_VERIFY(state().isMuted(1));
    QVERIFY(program->tray.icon().toolTip().contains("muted"_L1));
    program->tray.onActivated(QSystemTrayIcon::MiddleClick);
    QTRY_VERIFY(!state().isMuted(1));
    QVERIFY(parts().volumeFlyout->isVisible());
    QTest::keyClick(&window(), Qt::Key_Escape);
    QVERIFY(!parts().volumeFlyout->isVisible());
}

void TestRemote::keysAndQuickSelect()
{
    parts().quickButtons[1]->click();
    QTRY_VERIFY(parts().quickButtons[1]->isChecked() && fake->state[u"QUICK"_s] == "2"_L1);
    QVERIFY(!parts().quickButtons[0]->isChecked());
    fake->received.clear();
    pressAll({u"pad"_s, u"Option"_s, u"Info"_s, u"Back"_s});
    QTRY_COMPARE(fake->received.size(), 8);
    fake->received.sort();
    QCOMPARE(fake->received, (QStringList{u"MNCDN"_s, u"MNCLT"_s, u"MNCRT"_s, u"MNCUP"_s, u"MNENT"_s, u"MNINF"_s,
                                          u"MNOPT"_s, u"MNRTN"_s}));
    pressAll({u"Setup menu"_s});
    QTRY_VERIFY(state().isMenuOpen());
    pressAll({u"Setup menu"_s});
    QTRY_VERIFY(!state().isMenuOpen());
}

void TestRemote::zone2()
{
    window().setZone(2);
    QVERIFY(input(u"Source"_s));
    QCOMPARE(parts().zoneLabel->text(), u"Zone 2"_s);
    QCOMPARE(parts().volumeFlyout->slider->value(), 40);
    parts().volumeFlyout->slider->setValue(30);
    QTRY_COMPARE(fake->state[u"Z2MV"_s], u"30"_s);
    input(u"CD"_s)->click();
    QTRY_COMPARE(state().source(2), u"CD"_s);
    parts().zonePower[2]->click();
    QTRY_VERIFY(!state().isOn(2));
    QVERIFY(!parts().volumeFlyout->slider->isEnabled());
    QCOMPARE(fake->state[u"ZM"_s], u"ON"_s);  // the main zone stays on
    window().setZone(1);
    QCOMPARE(parts().volumeFlyout->slider->value(), 50);
}

void TestRemote::trayMenu()
{
    action(program->tray.inputMenu(), u"Phono"_s)->trigger();
    QTRY_COMPARE(fake->state[u"SI"_s], u"PHONO"_s);
    action(program->tray.quickMenu(), u"Quick Select 3"_s)->trigger();
    QTRY_COMPARE(fake->state[u"QUICK"_s], u"3"_s);
    program->tray.powerAction()->trigger();
    QTRY_COMPARE(parts().sourceLabel->text(), u"Standby"_s);
    QVERIFY(!parts().tiles[u"BD"_s]->isEnabled());
    QCOMPARE(fake->state[u"Z2"_s], u"ON"_s);  // zone 2 keeps running
    program->tray.powerAction()->trigger();
    QTRY_VERIFY(state().isOn(1));
}

void TestRemote::linkLossAndOddMessages()
{
    fake->drop();
    QTRY_VERIFY(!state().isOnline());
    QCOMPARE(program->tray.icon().toolTip(), u"Not connected"_s);
    QCOMPARE(parts().sourceLabel->text(), u"Not connected"_s);
    fake->received.clear();
    QTRY_VERIFY(state().isOnline() && isSettled());
    for (const QString &junk : {u"MV"_s, u"MVxx"_s, u"SSFUN"_s, u"SSSODGARBAGE"_s, u"OPSML x"_s, u"Z2"_s,
                                u"Z2CVFL 50"_s, u"ÿÿ"_s, u"MSQUICKx"_s})
        state().onMessage(junk);
    QCOMPARE(state().volume(1), 100);
    QCOMPARE(state().source(2), u"SOURCE"_s);
}

// A manual address replaces the remembered receiver.
void TestRemote::unknownAddress()
{
    QVERIFY(program->config.values.contains("model"_L1));
    program->receiver.card = u"02:00:00:00:00:51"_s;
    program->useAddress(u"127.0.0.1"_s);  // the address in use
    QVERIFY(program->config.values.contains("mac"_L1) && program->config.values.contains("model"_L1));
    QVERIFY(!program->receiver.card.isEmpty() && state().isOnline());
    program->useAddress(u"127.0.0.2"_s);
    QCOMPARE(Config::load().values["host"_L1].toString(), u"127.0.0.2"_s);
    QVERIFY(!program->config.values.contains("mac"_L1) && !program->config.values.contains("model"_L1));
    QVERIFY(program->receiver.card.isEmpty());
    QCOMPARE(program->receiver.host(), u"127.0.0.2"_s);
}

DENON_REMOTE_TEST_MAIN(TestRemote)
#include "test_remote.moc"
