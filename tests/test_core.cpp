// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "core/arp_question.h"
#include "core/autostart.h"
#include "core/command_line.h"
#include "core/config.h"
#include "core/device_info.h"
#include "core/install_kind.h"
#include "core/model_picture.h"
#include "core/protocol.h"
#include "core/receiver.h"
#include "core/releases.h"
#include "core/running_copy.h"
#include "program_test.h"
#include "ui/kwin_rule.h"
#include "ui/qt_setup.h"
#include "ui/taskbar_theme.h"

#include <QJsonObject>
#include <QLocalServer>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>

// --- Version ------------------------------------------------------------
// test_core.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The parts that need no receiver and no window.

using namespace Qt::StringLiterals;

namespace {

void writeFile(const QString &path, const QByteArray &text = {})
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QJsonObject asset(const QString &name, const QString &digest = u"sha256:"_s + QString(64, u'a'))
{
    return {{u"name"_s, name}, {u"browser_download_url"_s, u"https://github.com/x/"_s + name}, {u"size"_s, 10},
            {u"digest"_s, digest}};
}

QJsonObject release(const QString &tag, const QJsonArray &assets, const QString &flag = {})
{
    QJsonObject release{{u"tag_name"_s, tag}, {u"assets"_s, assets},
                        {u"html_url"_s, QLatin1StringView(app::repositoryPage) + u"/releases/tag/"_s + tag}};
    if (!flag.isEmpty())
        release[flag] = true;
    return release;
}

} // namespace

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void protocolWords();
    void commandsArePaced();
    void deviceInfo();
    void photoByModelNumber();
    void choiceOfTheRelease();
    void directQuestion();
    void whenTheDirectQuestionIsSent();
    void commandLine();
    void qtGetsNoGrab();
    void settings();
    void startAtLogin();
    void kwinRule();
    void secondStart();
    void taskbarTheme();
};

void TestCore::protocolWords()
{
    LineParser parser;
    QCOMPARE(parser.feed("PWON\rMV5"), QStringList{u"PWON"_s});
    QCOMPARE(parser.feed("05\r"), QStringList{u"MV505"_s});
    QCOMPARE(protocol::parseVolume(u"50"_s), 100);
    QCOMPARE(protocol::parseVolume(u"505"_s), 101);
    QVERIFY(!protocol::parseVolume(u"x"_s));
    QCOMPARE(protocol::volumeCommand(100), u"50"_s);
    QCOMPARE(protocol::volumeCommand(101), u"505"_s);
    QCOMPARE(protocol::volumeCommand(9), u"045"_s);
    QCOMPARE(protocol::modeName(u"PURE DIRECT"_s), u"Pure Direct"_s);
    QCOMPARE(protocol::modeName(u"ROCK ARENA"_s), u"Rock Arena"_s);
}

void TestCore::commandsArePaced()
{
    FakeReceiver fake;
    Receiver receiver(u"127.0.0.1"_s, fake.port());
    receiver.connectNow();
    QTRY_VERIFY(receiver.isOnline());
    for (const QString &command : {u"PW?"_s, u"MV50"_s, u"MV51"_s, u"SI?"_s})
        receiver.send(command);
    // One goes out at once; the rest waits its turn, and a newer volume replaces the waiting one.
    QCOMPARE(receiver.waitingCommands(), (QStringList{u"MV51"_s, u"SI?"_s}));
    QTRY_COMPARE(fake.received, (QStringList{u"PW?"_s, u"MV51"_s, u"SI?"_s}));
}

void TestCore::deviceInfo()
{
    const DeviceDetails details =
        parseDeviceInfo(u"<a><ModelName>AVC-X3900H</ModelName><MacAddress>00AA</MacAddress></a>"_s);
    QCOMPARE(details.model, u"AVC-X3900H"_s);
    QCOMPARE(details.mac, u"00AA"_s);
    QVERIFY(details.zones.isEmpty());
}

void TestCore::photoByModelNumber()
{
    const QTemporaryDir photos;
    for (const QString &name : {u"AVC-A10H"_s, u"AVC-A1H"_s, u"AVC-X3900H"_s, u"DRA-900H"_s})
        writeFile(photos.filePath(name + u".png"_s));
    const auto found = [&photos](const QString &model) {
        return QFileInfo(modelPicture(model, photos.path())).completeBaseName();
    };
    for (const QString &model : {u"AVC-X3900H"_s, u"avc_x3900h"_s, u"AVR-X3900H"_s, u"X3900"_s})
        QCOMPARE(found(model), u"AVC-X3900H"_s);
    QCOMPARE(found(u"AVC-A1H"_s), u"AVC-A1H"_s);
    QCOMPARE(found(u"AVC-A10H"_s), u"AVC-A10H"_s);
    QCOMPARE(found(u"DRA-900"_s), u"DRA-900H"_s);
    QCOMPARE(found(u"AVC-X6800H"_s), QString());
    QCOMPARE(found({}), QString());
    // The prefix decides between photos of one number.
    writeFile(photos.filePath(u"AVR-X3900H.png"_s));
    QCOMPARE(found(u"AVR-X3900H"_s), u"AVR-X3900H"_s);
    QCOMPARE(found(u"AVC-X3900H"_s), u"AVC-X3900H"_s);
}

void TestCore::choiceOfTheRelease()
{
    const QJsonArray releases{
        release(u"1.0.40"_s, {asset(u"denon-remote-1.0.40-amd64.deb"_s)}, u"draft"_s),
        release(u"1.0.39"_s, {asset(u"denon-remote-1.0.39-amd64.deb"_s)}, u"prerelease"_s),
        release(u"1.0.38"_s, {asset(u"denon-remote-1.0.38-x86_64.rpm"_s)}),
        release(u"1.0.37"_s, {asset(u"denon-remote-1.0.37-amd64.deb"_s), asset(u"denon-remote-1.0.37-x64-setup.exe"_s)}),
        release(u"1.0.9"_s, {asset(u"denon-remote-1.0.9-amd64.deb"_s)}),
        release(u"not-a-version"_s, {asset(u"denon-remote-9.9.9-amd64.deb"_s)})};
    const VersionNumbers running{1, 0, 34};
    const std::optional<UpdateOffer> deb = newestUpdate(releases, InstallKind::Deb, running);
    QVERIFY(deb);
    QCOMPARE(deb->name, u"denon-remote-1.0.37-amd64.deb"_s);
    QVERIFY(deb->page.endsWith("/releases/tag/1.0.37"_L1));
    QCOMPARE(deb->sha256, QString(64, u'a'));
    QCOMPARE(versionText(newestUpdate(releases, InstallKind::Rpm, running)->version), u"1.0.38"_s);
    QVERIFY(newestUpdate(releases, InstallKind::Setup, running)->name.endsWith("-x64-setup.exe"_L1));
    QVERIFY(!newestUpdate(releases, InstallKind::None, running));
    // Number by number: 1.0.9 is below 1.0.34.
    QVERIFY(!newestUpdate({releases[4], releases[5]}, InstallKind::Deb, running));
    // A skipped version is left out, and every version below it.
    QVERIFY(!newestUpdate(releases, InstallKind::Deb, running, VersionNumbers{1, 0, 37}));
    QVERIFY(!newestUpdate(releases, InstallKind::Rpm, running, VersionNumbers{1, 0, 39}));
    // Never a file without GitHub's fingerprint, or with a folder in its name.
    QVERIFY(!newestUpdate({release(u"2.0.0"_s, {asset(u"a-amd64.deb"_s, {})})}, InstallKind::Deb, running));
    QVERIFY(!newestUpdate({release(u"2.0.0"_s, {asset(u"../a-amd64.deb"_s)})}, InstallKind::Deb, running));
    for (const QString &text : {u"v1.0.34"_s, u"1.0"_s, QString()})
        QVERIFY(!versionNumbers(text));
    QCOMPARE(installKind(), InstallKind::None);  // the tests are not installed by an installer
}

namespace {
const QString arpTable = u"IP address       HW type     Flags       HW address            Mask     Device\n"
                         "192.0.2.51        0x1         0x2         02:00:00:00:00:51     *        wlp3s0\n"
                         "192.0.2.52        0x1         0x0         00:00:00:00:00:00     *        wlp3s0\n"
                         "192.0.2.200       0x1         0x2         02:00:00:00:02:00     *        wlp3s0\n"_s;
const QString receiverCard = u"02:00:00:00:00:51"_s;
} // namespace

void TestCore::directQuestion()
{
    QCOMPARE(arp::cardAddress(u"192.0.2.51"_s, arpTable), receiverCard);
    QCOMPARE(arp::cardAddress(u"192.0.2.52"_s, arpTable), QString());  // incomplete
    QCOMPARE(arp::cardAddress(u"192.0.2.53"_s, arpTable), QString());  // absent
    QCOMPARE(arp::cardAddress(u"192.0.2.51"_s, {}), QString());

    const QByteArray frame =
        arp::request(u"02:00:00:00:00:76"_s, u"192.0.2.76"_s, receiverCard, u"192.0.2.51"_s);
    QCOMPARE(frame.toHex(), QByteArray("020000000051" "020000000076" "0806"  // to its card, from ours, ARP
                                       "0001" "0800" "0604" "0001"
                                       "020000000076" "c000024c" "000000000000" "c0000233"));
    if (!app::onLinux)
        QVERIFY(!arp::switchOnNetworkRight());
    // An address of no network of this computer: nothing is sent, with or without the network right.
    QVERIFY(!arp::askDirectly(u"192.0.2.51"_s, receiverCard));
    QVERIFY(!arp::askDirectly(u"192.0.2.51"_s, u"nonsense"_s));
}

void TestCore::whenTheDirectQuestionIsSent()
{
    constexpr auto connecting = QAbstractSocket::ConnectingState;
    const QString host = u"192.0.2.51"_s;
    QVERIFY(Receiver::shouldAskDirectly(false, receiverCard, connecting, host, {}));
    QVERIFY(!Receiver::shouldAskDirectly(false, receiverCard, connecting, host, arpTable));  // the system knows it
    QVERIFY(!Receiver::shouldAskDirectly(false, {}, connecting, host, {}));                  // no remembered card
    QVERIFY(!Receiver::shouldAskDirectly(false, receiverCard, QAbstractSocket::UnconnectedState, host, {}));
    QVERIFY(!Receiver::shouldAskDirectly(false, receiverCard, connecting, u"receiver.local"_s, {}));
    QVERIFY(!Receiver::shouldAskDirectly(true, receiverCard, connecting, host, {}));
}

void TestCore::commandLine()
{
    const Options none = parseCommandLine({u"denon-remote"_s});
    QVERIFY(none.host.isEmpty() && none.port == 23 && !none.show && !none.help && none.error.isEmpty());
    const Options all = parseCommandLine({u"denon-remote"_s, u"--host"_s, u"192.0.2.51"_s, u"--port=2323"_s,
                                          u"--show"_s});
    QVERIFY(all.host == "192.0.2.51"_L1 && all.port == 2323 && all.show && all.error.isEmpty());
    QVERIFY(parseCommandLine({u"denon-remote"_s, u"--help"_s}).help);
    QVERIFY(!parseCommandLine({u"denon-remote"_s, u"--port"_s, u"abc"_s}).error.isEmpty());
    QVERIFY(!parseCommandLine({u"denon-remote"_s, u"--nonsense"_s}).error.isEmpty());
}

void TestCore::qtGetsNoGrab()
{
    const qt_setup::Arguments &arguments = qt_setup::arguments("denon-remote");
    QCOMPARE(arguments.count, 2);
    QCOMPARE(arguments.values[0], "denon-remote");
    QCOMPARE(arguments.values[1], "-nograb");
}

void TestCore::settings()
{
    QFile::remove(Config::filePath());
    writeFile(Config::oldFilePaths().first(), R"({"host": "old-name-host", "unknown": [1]})");
    Config config = Config::load();
    QCOMPARE(config.values["host"_L1].toString(), u"old-name-host"_s);
    config.store(u"size"_s, 150);
    const Config stored = Config::load();
    QCOMPARE(stored.values["size"_L1].toInt(), 150);
    QVERIFY(stored.values.contains("unknown"_L1));  // what the program does not know is kept
    QFile::remove(Config::filePath());
    QFile::remove(Config::oldFilePaths().first());
}

#ifdef Q_OS_WIN
void TestCore::startAtLogin()
{
    const QString testKey = u"Software\\denon-remote-test"_s;
    autostart::windowsRunKey = testKey + u"\\Run"_s;  // never the real Run key
    QVERIFY(!autostart::isEnabled());
    QCOMPARE(autostart::set(true), QString());
    QVERIFY(autostart::isEnabled());
    const QSettings key(u"HKEY_CURRENT_USER\\"_s + autostart::windowsRunKey, QSettings::NativeFormat);
    QCOMPARE(key.value(u"Denon Remote"_s).toString(), autostart::startCommand());
    QCOMPARE(autostart::set(false), QString());
    QVERIFY(!autostart::isEnabled());
    QSettings(u"HKEY_CURRENT_USER\\Software"_s, QSettings::NativeFormat).remove(u"denon-remote-test"_s);
}
#else
void TestCore::startAtLogin()
{
    const QString old = autostart::oldEntryPaths().first();
    QVERIFY(!autostart::isEnabled());
    QCOMPARE(autostart::set(true), QString());
    QVERIFY(autostart::isEnabled());
    QVERIFY(readFile(autostart::entryPath()).contains("Exec="));
    QCOMPARE(autostart::set(false), QString());
    QVERIFY(!autostart::isEnabled());
    // An entry of an old name counts, goes away too, and is renamed at the start.
    writeFile(old, "[Desktop Entry]\n");
    QVERIFY(autostart::isEnabled());
    QCOMPARE(autostart::set(false), QString());
    QVERIFY(!QFile::exists(old));
    writeFile(old, "[Desktop Entry]\n");
    autostart::moveOldEntry();
    QVERIFY(QFile::exists(autostart::entryPath()) && !QFile::exists(old));
    QCOMPARE(autostart::set(false), QString());
}
#endif

void TestCore::kwinRule()
{
    if (app::windows || QStandardPaths::findExecutable(u"kwriteconfig6"_s).isEmpty())
        QSKIP("KDE's settings tools are not on this computer");
    const QString path = app::configHome() + u"/kwinrulesrc"_s;
    writeFile(path, "[General]\ncount=2\nrules=other-rule,denonremote-position\n\n[other-rule]\n"
                    "Description=Someone else's rule\n\n[denonremote-position]\n"
                    "Description=DenonRemote window position\nposition=10,20\npositionrule=4\ntypes=1\n"
                    "wmclass=denonremote\nwmclassmatch=1\n");
    QVERIFY(kwin_rule::ensure());
    QVERIFY(!kwin_rule::ensure());  // made only once
    QByteArray text = readFile(path);
    QCOMPARE(text.count("[denon-remote-position]"), 1);
    for (const char *line : {"wmclass=denon-remote", "positionrule=4", "position=10,20", "[other-rule]", "count=2",
                             "rules=other-rule,denon-remote-position", "title=^Denon Remote [0-9.]+$", "titlematch=3"})
        QVERIFY2(text.contains(line), line);
    QVERIFY(!text.contains("denonremote"));  // the old rule is gone
    kwin_rule::storePosition(u"-5,30"_s);    // partly left of the screen
    QVERIFY(readFile(path).contains("position=-5,30"));
    // The rule of an earlier version, for every window of the program, is limited to the remote window.
    writeFile(path, "[General]\ncount=1\nrules=denon-remote-position\n\n[denon-remote-position]\nposition=1,2\n");
    QVERIFY(kwin_rule::ensure());
    text = readFile(path);
    QVERIFY(text.contains("titlematch=3") && text.contains("position=1,2"));
    QVERIFY(!kwin_rule::ensure());
    QFile::remove(path);
}

void TestCore::secondStart()
{
    const QString name = u"denon-remote-test-%1"_s.arg(QCoreApplication::applicationPid());  // never a real copy's
    bool shown = false;
    const std::unique_ptr<QLocalServer> server(running_copy::listen(nullptr, name, [&shown] { shown = true; }));
    QVERIFY(running_copy::ask(name));
    QTRY_VERIFY(shown);
    server->close();
    QVERIFY(!running_copy::ask(name));
}

void TestCore::taskbarTheme()
{
    if (!app::windows)
        QSKIP("Only Windows has a theme for the taskbar alone");
    const QString key = u"Software\\denon-remote-test-theme"_s;  // never the real theme
    QSettings settings(u"HKEY_CURRENT_USER\\"_s + key, QSettings::NativeFormat);
    settings.setValue(u"SystemUsesLightTheme"_s, 0);
    settings.sync();
    {
        const TaskbarTheme watch(key);
        QSignalSpy changes(&watch, &TaskbarTheme::changed);
        for (const int light : {1, 0}) {  // more than once
            changes.clear();
            settings.setValue(u"SystemUsesLightTheme"_s, light);
            settings.sync();
            QTRY_VERIFY(!changes.isEmpty());
        }
    }
    QSettings(u"HKEY_CURRENT_USER\\Software"_s, QSettings::NativeFormat).remove(u"denon-remote-test-theme"_s);
}

DENON_REMOTE_TEST_MAIN(TestCore)
#include "test_core.moc"
