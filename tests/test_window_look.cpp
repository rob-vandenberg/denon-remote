// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "core/autostart.h"
#include "program_test.h"
#include "ui/flyouts.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/volume_slider.h"

#include <QJsonArray>
#include <QMenu>
#include <QStackedWidget>

// --- Version ------------------------------------------------------------
// test_window_look.cpp 2.0.55

// --- Version history ----------------------------------------------------
// v2.0.55: The keys of the interface size
// v2.0.54: The window moves onto the screen
// v2.0.53: The interface size is limited by the screen
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The interface size, the themes, the icons, the window position and "Start at login" in the tray menu.

using namespace Qt::StringLiterals;

namespace {

bool sameImage(const QIcon &one, const QIcon &other)
{
    return one.pixmap(22, 22).toImage() == other.pixmap(22, 22).toImage();
}

} // namespace

class TestWindowLook : public ProgramTest
{
    Q_OBJECT

private slots:
    void init() { startProgram(); }
    void cleanup() { stopProgram(); }

    void interfaceSize();
    void sizeFitsOnTheScreen();
    void movesOntoTheScreen();
    void sizeKeys();
    void savedSizeAndTheme();
    void themeButton();
    void followsTheDesktop();
    void trayIcon();
    void everyIconInBothThemes();
    void positionIsStored();
    void positionOfAnOpenWindow();
    void closingHides();
    void trayClick();
    void startAtLogin();

private:
    bool allPartsShown();
};

bool TestWindowLook::allPartsShown()
{
    const QList<QWidget *> widgets = window().findChildren<QWidget *>(Qt::FindDirectChildrenOnly);
    return std::none_of(widgets.cbegin(), widgets.cend(),
                        [](const QWidget *part) { return !part->isWindow() && part->isHidden(); });
}

void TestWindowLook::interfaceSize()
{
    QCOMPARE(window().size(), QSize(680, 688));
    window().openSize();
    QVERIFY(parts().sizeFlyout->isVisible());
    QCOMPARE(parts().sizeFlyout->slider->minimum() * 5, 50);
    QCOMPARE(parts().sizeFlyout->slider->maximum() * 5, 200);
    parts().sizeFlyout->slider->setSliderDown(true);
    parts().sizeFlyout->slider->setValue(30);
    QCoreApplication::processEvents();
    QCOMPARE(parts().sizeFlyout->label->text(), u"150%"_s);  // a drag only shows the percentage
    QCOMPARE(window().width(), 680);
    parts().sizeFlyout->slider->setSliderDown(false);
    QTRY_COMPARE(window().size(), QSize(1020, 1032));
    QCOMPARE(Config::load().values["size"_L1].toInt(), 150);
    QVERIFY(parts().sizeFlyout->isVisible() && allPartsShown());
    QTest::keyClick(&window(), Qt::Key_Right);
    QTRY_COMPARE(window().width(), 1054);
    QTest::keyClick(&window(), Qt::Key_Left);
    QTRY_COMPARE(window().width(), 1020);
    QTest::keyClick(&window(), Qt::Key_Escape);
    QVERIFY(!parts().sizeFlyout->isVisible());
    window().openSize();
    parts().sizeFlyout->slider->setValue(20);  // a wheel notch applies at once
    QTRY_COMPARE(window().size(), QSize(680, 688));
    // A press on the track, a drag from there, and the release: only the release changes the window.
    QSlider *slider = parts().sizeFlyout->slider;
    const QPoint middle = slider->rect().center();
    QTest::mousePress(slider, Qt::LeftButton, {}, middle);
    QCoreApplication::processEvents();
    QVERIFY(slider->value() > 20 && slider->isSliderDown());
    QCOMPARE(window().width(), 680);
    QTest::mouseMove(slider, QPoint(slider->width() - 1, middle.y()));
    QCOMPARE(slider->value(), slider->maximum());
    QCOMPARE(window().width(), 680);
    QTest::mouseRelease(slider, Qt::LeftButton, {}, QPoint(slider->width() - 1, middle.y()));
    QTRY_COMPARE(window().width(), 1360);
    slider = parts().sizeFlyout->slider;
    slider->setValue(20);
    QTRY_COMPARE(window().width(), 680);
    QVERIFY(allPartsShown());
}

void TestWindowLook::sizeFitsOnTheScreen()
{
    // 1920 x 1080 without the taskbar and the title bar: 145% is 986 x 998, 150% is 1020 x 1032.
    RemoteWindow::roomForTests = QSize(1920, 1010);
    window().openSize();
    QCOMPARE(parts().sizeFlyout->slider->maximum() * 5, 145);
    parts().sizeFlyout->slider->setValue(40);
    QTRY_COMPARE(window().size(), QSize(986, 998));
    QTest::keyClick(&window(), Qt::Key_Right);
    QCoreApplication::processEvents();
    QCOMPARE(window().width(), 986);
    QCOMPARE(Config::load().values["size"_L1].toInt(), 145);

    // Moved to a smaller screen while open: it fits there when the slider opens, and when it is shown again.
    RemoteWindow::roomForTests = QSize(1280, 690);
    window().closeSize();
    QCOMPARE(window().width(), 986);
    window().openSize();
    QVERIFY(parts().sizeFlyout->isVisible());
    QCOMPARE(window().size(), QSize(680, 688));
    QCOMPARE(parts().sizeFlyout->slider->value() * 5, 100);
    QCOMPARE(parts().sizeFlyout->slider->maximum() * 5, 100);
    QCoreApplication::processEvents();
    RemoteWindow::roomForTests = QSize(4000, 4000);
    window().hide();
    window().show();
    QCOMPARE(window().width(), 986);
    RemoteWindow::roomForTests = QSize(1280, 690);
    window().hide();
    window().show();
    QCOMPARE(window().size(), QSize(680, 688));
    QCOMPARE(Config::load().values["size"_L1].toInt(), 145);  // the choice stays remembered
    RemoteWindow::roomForTests = QSize(4000, 4000);
    window().hide();
    window().show();
    QCOMPARE(window().size(), QSize(986, 998));
    window().openSize();
    QCOMPARE(parts().sizeFlyout->slider->maximum() * 5, 200);

    RemoteWindow::roomForTests = QSize(600, 4000);  // the width counts too
    window().hide();
    window().show();
    QCOMPARE(window().width(), 578);
    RemoteWindow::roomForTests.reset();  // the real way to ask: the test platform's screen is 800 x 800
    window().hide();
    window().show();
    QCOMPARE(window().width(), 782);
}

void TestWindowLook::movesOntoTheScreen()
{
    RemoteWindow::roomForTests.reset();  // the test platform's screen is 800 x 800
    program->saver.placesItself = true;
    const auto inside = [this] {
        const QRect seen(QPoint(window().x(), window().y()), window().geometry().bottomRight());
        return window().screen()->availableGeometry().contains(app::onLinux ? window().frameGeometry() : seen);
    };
    const auto choose = [this](int percent) {
        if (!parts().sizeFlyout->isVisible())
            window().openSize();
        parts().sizeFlyout->slider->setValue(percent / theme::sizeStep);
        QTRY_COMPARE(theme::size(), percent);
    };
    choose(50);
    window().move(20, 30);
    choose(80);  // completely visible: it stays
    QCOMPARE(window().pos(), QPoint(20, 30));
    window().move(200, 300);
    choose(100);  // too low and too far right
    QVERIFY(inside());
    QVERIFY(window().x() > 100 && window().y() > 90);  // just far enough
    const QPoint button = parts().sizeButton->mapToGlobal(QPoint());
    QCOMPARE(parts().sizeFlyout->x(), button.x());  // the slider goes along

    window().move(400, 500);  // moved there by hand: it is left there until it opens again
    QCoreApplication::processEvents();
    QCOMPARE(window().pos(), QPoint(400, 500));
    window().hide();
    window().show();
    QTRY_VERIFY(inside());
    program->saver.placesItself = false;
}

void TestWindowLook::sizeKeys()
{
    const auto press = [this](Qt::Key key, Qt::KeyboardModifiers more = {}) {
        QTest::keyClick(&window(), key, Qt::ControlModifier | more);
        QCoreApplication::processEvents();
    };
    const auto saved = [] { return Config::load().values["size"_L1].toInt(); };
    press(Qt::Key_0);
    QCOMPARE(window().size(), QSize(680, 688));
    press(Qt::Key_Plus);
    QCOMPARE(theme::size(), 105);
    QCOMPARE(window().width(), 714);
    QCOMPARE(saved(), 105);
    press(Qt::Key_Plus);
    press(Qt::Key_Equal);
    press(Qt::Key_Plus, Qt::KeypadModifier);
    QCOMPARE(theme::size(), 120);
    press(Qt::Key_Minus);
    press(Qt::Key_Minus, Qt::KeypadModifier);
    QCOMPARE(theme::size(), 110);
    press(Qt::Key_0, Qt::KeypadModifier);
    QCOMPARE(theme::size(), 100);
    QCOMPARE(saved(), 100);
    QTest::keyClick(&window(), Qt::Key_Minus);  // without Ctrl nothing happens
    QCoreApplication::processEvents();
    QCOMPARE(theme::size(), 100);

    window().openSize();  // the slider goes along
    press(Qt::Key_Plus);
    QVERIFY(parts().sizeFlyout->isVisible() && allPartsShown());
    QCOMPARE(parts().sizeFlyout->percent(), 105);
    QCOMPARE(parts().sizeFlyout->label->text(), u"105%"_s);
    window().closeSize();
    window().showPage(1);
    press(Qt::Key_Minus);
    QCOMPARE(theme::size(), 100);
    QCOMPARE(parts().pages->currentIndex(), 1);
    window().showPage(0);

    RemoteWindow::roomForTests = QSize(600, 4000);  // 85% fits
    press(Qt::Key_0);
    QCOMPARE(theme::size(), 85);
    QCOMPARE(saved(), 100);
    press(Qt::Key_Plus);
    QCOMPARE(theme::size(), 85);
    QCOMPARE(saved(), 100);
    press(Qt::Key_Minus);
    QCOMPARE(saved(), 80);
    for (int i = 0; i < 8; ++i)
        press(Qt::Key_Minus);
    QCOMPARE(theme::size(), 50);
    RemoteWindow::roomForTests = QSize(4000, 4000);
    for (int i = 0; i < 32; ++i)
        press(Qt::Key_Plus);
    QCOMPARE(theme::size(), 200);
    press(Qt::Key_0);
}

void TestWindowLook::savedSizeAndTheme()
{
    for (const QJsonValue &bad : {QJsonValue(), QJsonValue(u"150"_s), QJsonValue(300), QJsonValue(20), QJsonValue(true)})
        QCOMPARE(theme::validSize(bad), 100);
    QCOMPARE(theme::validSize(72), 70);
    QCOMPARE(theme::validTheme(u"light"_s), u"light"_s);
    QCOMPARE(theme::validTheme(u"blue"_s), QString());
    QCOMPARE(theme::validTheme(1), QString());

    Config saved = Config::inMemory();
    saved.values = {{u"size"_s, 150}, {u"theme"_s, u"light"_s}};
    const Application other(saved, u"127.0.0.1"_s, fake->port(), false, InstallKind::None);
    QCOMPARE(other.window.width(), 1020);
    QVERIFY(!theme::isDark());
    theme::setSize(100);
}

void TestWindowLook::themeButton()
{
    QVERIFY(theme::isDark());
    const QString trayLook = program->tray.look();
    parts().themeButton->click();
    QVERIFY(!theme::isDark());
    QVERIFY(window().styleSheet().contains(theme::light()[u"window"_s]));
    QCOMPARE(parts().themeButton->toolTip(), u"Dark theme"_s);
    QVERIFY(icons::file(u"theme"_s).contains("icons-light"_L1));
    QCOMPARE(parts().themeButton->icon().pixmap(24, 24).toImage(),
             icons::icon(u"theme"_s).pixmap(24, 24).toImage());
    QCOMPARE(program->tray.look(), trayLook);  // the tray keeps the desktop's theme
    QCOMPARE(Config::load().values["theme"_L1].toString(), u"light"_s);
    parts().themeButton->click();
    QVERIFY(theme::isDark());
    QCOMPARE(Config::load().values["theme"_L1].toString(), u"dark"_s);
    theme::desktopDarkForTests = false;
    window().onDesktopTheme();
    QVERIFY(theme::isDark());  // a chosen theme ignores the desktop
}

void TestWindowLook::followsTheDesktop()
{
    theme::desktopDarkForTests = false;
    window().onDesktopTheme();
    QVERIFY(!theme::isDark());
    theme::desktopDarkForTests = true;
    window().onDesktopTheme();
    QVERIFY(theme::isDark());
}

void TestWindowLook::trayIcon()
{
    for (const bool dark : {true, false}) {
        theme::desktopDarkForTests = dark;
        program->tray.updateLook();
        QCOMPARE(program->tray.look(),
                 app::artFile(dark ? u"denon-remote-tray-dark.svg"_s : u"denon-remote-tray-light.svg"_s));
        QVERIFY(sameImage(program->tray.icon().icon(), icons::fromFile(icons::trayIconFile(dark))));
    }
    QVERIFY(!sameImage(icons::fromFile(icons::trayIconFile(true)), icons::fromFile(icons::trayIconFile(false))));
    QVERIFY(sameImage(window().windowIcon(), icons::fromFile(app::artFile(u"denon-remote.svg"_s))));
}

void TestWindowLook::everyIconInBothThemes()
{
    // The icons the window draws are watched for by every test; these belong to inputs the stand-in does not have.
    for (const QString &name : {u"bluetooth"_s, u"pc"_s, u"receiver"_s, u"auxiliary"_s, u"mute"_s, u"speaker"_s}) {
        for (const QString &folder : {u"icons-dark/"_s, u"icons-light/"_s})
            QVERIFY2(QFile::exists(app::artFile(folder + name + u".svg"_s)), qPrintable(folder + name));
    }
    QCOMPARE(QDir(app::artFile(u"icons-dark"_s)).entryList(QDir::Files),
             QDir(app::artFile(u"icons-light"_s)).entryList(QDir::Files));
}

void TestWindowLook::positionIsStored()
{
    program->saver.placesItself = true;  // as on X11 and Windows
    window().move(12, 34);
    const QPoint position = window().pos();
    bool stored = false;
    program->saver.capture(position, [&stored] { stored = true; });
    QVERIFY(stored);
    QCOMPARE(Config::load().values["window"_L1].toArray(), (QJsonArray{position.x(), position.y()}));
    window().hide();
    window().move(100, 100);
    window().show();
    QCOMPARE(window().pos(), position);
}

// Moved and left open: stored when another window takes the focus, as the menu for shutting down does.
void TestWindowLook::positionOfAnOpenWindow()
{
    program->saver.placesItself = true;  // as on X11 and Windows
    window().activateWindow();
    QTRY_VERIFY(window().isActiveWindow());
    window().move(56, 78);
    QWidget other;
    other.show();
    other.activateWindow();
    QTRY_COMPARE(Config::load().values["window"_L1].toArray(), (QJsonArray{56, 78}));
}

void TestWindowLook::closingHides()
{
    window().close();
    QVERIFY(!window().isVisible());
    window().bringForward();
    QVERIFY(window().isVisible());
    QVERIFY(!window().close());
    window().bringForward();
    // The Windows setup asks the program to quit: Qt says so first and then closes the windows.
    QVERIFY(QMetaObject::invokeMethod(qApp, "aboutToQuit"));
    QVERIFY(window().close());
}

void TestWindowLook::trayClick()
{
    window().activateWindow();
    QTRY_VERIFY(window().isActiveWindow());
    QWidget taskbar;  // takes the focus at the click, as the taskbar of Windows does
    taskbar.show();
    taskbar.activateWindow();
    QTRY_VERIFY(!window().isActiveWindow());
    program->tray.onActivated(QSystemTrayIcon::Trigger);
    QVERIFY(!window().isVisible());
    program->tray.onActivated(QSystemTrayIcon::Trigger);
    QVERIFY(window().isVisible());
    window().showMinimized();
    program->tray.onActivated(QSystemTrayIcon::Trigger);
    QVERIFY(window().isVisible() && !window().isMinimized());
}

void TestWindowLook::startAtLogin()
{
    if (app::windows)
        QSKIP("test_core tests this on Windows, in a key of its own");
    QAction *login = program->tray.autostartAction();
    QVERIFY(!login->isChecked());
    login->trigger();
    QVERIFY(login->isChecked() && autostart::isEnabled());
    login->trigger();
    QVERIFY(!login->isChecked() && !autostart::isEnabled());
    // A folder the program cannot write to leaves the tick off. The system's superuser can write everywhere.
    const QString folder = QFileInfo(autostart::entryPath()).path();
    QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);
    const bool refused = !QFileInfo(folder).isWritable();
    login->trigger();
    QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (refused)
        QVERIFY(!login->isChecked());
    autostart::set(false);
}

DENON_REMOTE_TEST_MAIN(TestWindowLook)
#include "test_window_look.moc"
