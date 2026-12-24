// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "program_test.h"
#include "ui/about_box.h"
#include "ui/kwin_rule.h"
#include "ui/dialog_look.h"
#include "ui/qt_setup.h"
#include "ui/theme.h"
#include "ui/update_window.h"

#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QStyle>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// test_dialogs.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The About box, the address dialog, their colours in both themes, and the end of the program.

using namespace Qt::StringLiterals;

namespace {

// A widget's place in the window, wherever it sits inside.
QRect inWindow(const QWidget *widget)
{
    return {widget->mapTo(widget->window(), QPoint(0, 0)), widget->size()};
}

// The parts of a window whose text or background is not ours, by class name. The About box's style sheet gives some
// parts a background of their own: there only the box's is checked.
QStringList wrongColours(const QWidget *window, const QColor &text, const QColor &background, bool everyBackground)
{
    QStringList wrong;
    QList<const QWidget *> parts{window};
    for (const QWidget *part : window->findChildren<QWidget *>())
        parts.append(part);
    for (const QWidget *part : std::as_const(parts)) {
        bool right = !(everyBackground || part == window) || part->palette().color(QPalette::Window) == background;
        for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            right = right && part->palette().color(QPalette::Active, role) == text;
        if (!right)
            wrong.append(QLatin1StringView(part->metaObject()->className()));
    }
    return wrong;
}

} // namespace

class TestDialogs : public ProgramTest
{
    Q_OBJECT

private slots:
    void init() { startProgram(); }
    void cleanup() { stopProgram(); }

    void aboutBox();
    void aboutBoxMeasures();
    void addressDialog();
    void coloursNeverFollowQt();
    void quitWithEveryWindowOpen();
};

void TestDialogs::aboutBox()
{
    window().activateWindow();
    QTest::keyClick(&window(), Qt::Key_F1);
    AboutBox *about = program->about();
    QVERIFY(about && about->isVisible());
    QCOMPARE(about->name->text(), app::title());
    QCOMPARE(about->copyright->text(), u"Copyright © 2026 Rob Vandenberg"_s);
    QVERIFY(about->page->text().contains(QLatin1StringView(app::repositoryPage)));
    QVERIFY(about->licence->isReadOnly());
    QCOMPARE(about->licence->toPlainText(), app::licenceText());
    QVERIFY(app::licenceText().contains("GNU AFFERO GENERAL PUBLIC LICENSE"_L1));
    QTest::keyClick(&window(), Qt::Key_F1);
    QCOMPARE(program->about(), about);  // the same box comes forward
    QVERIFY(action(program->tray.menu(), u"About…"_s));
    about->checkButton->click();
    QVERIFY(about->answer->text().contains("not installed from a package"_L1));
    QTest::keyClick(about, Qt::Key_Escape);
    QVERIFY(!about->isVisible());
    QVERIFY(!Config::load().values["about"_L1].toString().isEmpty());  // its place is saved
    parts().themeButton->click();
    QCOMPARE(about->palette().color(QPalette::Window), QColor(0xEF, 0xEF, 0xEF));
}

void TestDialogs::aboutBoxMeasures()
{
    qt_setup::useNotoSans(*qApp);
    QCOMPARE(QApplication::font().family(), u"Noto Sans"_s);
    Config config = Config::inMemory();
    for (const int size : {100, 200}) {
        theme::setSize(size);
        const int unit = size / 100;
        AboutBox box(program->updater, config);
        box.show();
        QVERIFY(QTest::qWaitForWindowExposed(&box));
        const QRect icon = inWindow(box.icon);
        QCOMPARE(inWindow(box.name).top(), icon.top());  // the three lines are as tall as the icon
        QCOMPARE(inWindow(box.page).bottom(), icon.bottom());
        QCOMPARE(icon.topLeft(), QPoint(18, 18) * unit);
        QCOMPARE(inWindow(box.name).left() - icon.right() - 1, 18 * unit);
        QCOMPARE(inWindow(box.licence).top() - icon.bottom() - 1, 18 * unit);
        QCOMPARE(inWindow(box.scroll).left() - inWindow(box.licence).right() - 1, 6 * unit);
        QCOMPARE(box.scroll->width(), 18 * unit);
        QCOMPARE(box.checkButton->size(), QSize(150, 36) * unit);
        QCOMPARE(box.closeButton->size(), QSize(100, 36) * unit);
        QCOMPARE(box.minimumSize(), QSize(689, 496) * unit);
        QVERIFY(box.closeButton->isDefault() && !box.checkButton->isDefault());
        QCOMPARE(box.copyright->font().family(), u"Noto Sans"_s);
        QCOMPARE(box.copyright->font().pointSizeF(), 11.0 * unit);
        QVERIFY(box.name->font().bold());
    }
    theme::setSize(100);
}

void TestDialogs::addressDialog()
{
    QString question;
    QString value;
    QTimer::singleShot(100, this, [&] {
        auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        question = dialog->findChild<QLabel *>()->text();
        value = dialog->textValue();
        dialog->setTextValue(u"127.0.0.9"_s);
        dialog->reject();
    });
    program->askAddress();
    QCOMPARE(question, u"Receiver IP address or hostname:"_s);
    QCOMPARE(value, u"127.0.0.1"_s);
    QCOMPARE(program->receiver.host(), u"127.0.0.1"_s);  // Cancel keeps the address
    if (app::onLinux) {  // KWin keeps the place of the remote window only
        const QRegularExpression remote(kwin_rule::remoteTitle);
        QVERIFY(remote.match(window().windowTitle()).hasMatch());
        QVERIFY(!remote.match(program->addressDialog()->windowTitle()).hasMatch());
    }
}

void TestDialogs::coloursNeverFollowQt()
{
    const QPalette before = QApplication::palette();
    Config config = Config::inMemory();
    for (const bool dark : {true, false}) {
        QApplication::setPalette(dialog_look::palette(!dark));  // Qt in the other theme, as on such a desktop
        theme::setDark(dark);
        const QColor boxText = dark ? QColor(0xE8, 0xE8, 0xE8) : QColor(0x1C, 0x1C, 0x1C);
        const QColor boxBackground = dark ? QColor(0x2B, 0x2D, 0x30) : QColor(0xEF, 0xEF, 0xEF);
        AboutBox box(program->updater, config);
        box.answer->setText(u"You have the newest version."_s);
        box.show();
        QCOMPARE(wrongColours(&box, boxText, boxBackground, false), QStringList());
        const QImage answer = box.answer->grab().toImage();
        bool drawn = false;
        for (int y = 0; y < answer.height(); ++y) {
            for (int x = 0; x < answer.width(); ++x)
                drawn = drawn || answer.pixelColor(x, y) == boxText;
        }
        QVERIFY(drawn);

        const QPalette ours = dialog_look::palette(dark);
        const QColor text = ours.color(QPalette::WindowText);
        const QColor background = ours.color(QPalette::Window);
        const UpdateWindow update(program->updater);
        QCOMPARE(wrongColours(&update, text, background, true), QStringList());
        const std::unique_ptr<QInputDialog> dialog = program->addressDialog();
        dialog->show();
        QCOMPARE(wrongColours(dialog.get(), text, background, true), QStringList());
        QVERIFY(!dialog->parent() && !dialog->windowIcon().isNull());
        QCOMPARE(dialog->style()->name().toLower(), u"fusion"_s);
        const QList<QPushButton *> buttons = dialog->findChildren<QPushButton *>();
        for (const QPushButton *button : buttons)
            QVERIFY(button->icon().isNull());  // no icons of the desktop
    }
    QApplication::setPalette(before);
}

// Restart and Quit end the program, whatever is open: no window can refuse it.
void TestDialogs::quitWithEveryWindowOpen()
{
    program->showAbout();
    program->updater.present({{99, 0, 0}, {}, u"x"_s, {}, 1, {}}, Updater::State::Installed);
    UpdateWindow update(program->updater);
    update.show();
    QTimer::singleShot(0, this, [this] { emit program->updater.quitRequested(); });
    QTimer::singleShot(5000, qApp, [] { QApplication::exit(1); });
    QCOMPARE(QApplication::exec(), 0);
}

DENON_REMOTE_TEST_MAIN(TestDialogs)
#include "test_dialogs.moc"
