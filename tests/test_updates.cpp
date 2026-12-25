// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"
#include "core/updater.h"
#include "program_test.h"
#include "ui/update_window.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>

// --- Version ------------------------------------------------------------
// test_updates.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: The offer of Chrono Remote for Denon
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The updates: what the check answers, the download and its fingerprint, and the update window.

using namespace Qt::StringLiterals;

class TestUpdates : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void notInstalledFromAPackage();
    void foundSkippedAndUpToDate();
    void successor();
    void onceADay();
    void wrongFingerprint();
    void rightFingerprint();
    void lostConnectionAndStop();
    void updateWindow();

private:
    void offerFile(Updater &updater, const QString &sha256);
    QStringList downloads() const { return QDir(m_downloads->path()).entryList(QDir::Files); }

    Config m_config = Config::inMemory();
    std::unique_ptr<QTemporaryDir> m_source;
    std::unique_ptr<QTemporaryDir> m_downloads;
    const QByteArray m_package = QByteArray("package").repeated(1000);
    const QString m_right =
        QString::fromLatin1(QCryptographicHash::hash(m_package, QCryptographicHash::Sha256).toHex());
    const QString m_name = u"denon-remote-99.0.0-amd64.deb"_s;
    const QJsonArray m_newer{QJsonObject{
        {u"tag_name"_s, u"99.0.0"_s},
        {u"assets"_s, QJsonArray{QJsonObject{{u"name"_s, m_name},
                                             {u"browser_download_url"_s, u"https://github.com/x/y"_s},
                                             {u"size"_s, 10},
                                             {u"digest"_s, u"sha256:"_s + QString(64, u'a')}}}}}};
};

void TestUpdates::init()
{
    m_config = Config::inMemory();
    m_source = std::make_unique<QTemporaryDir>();
    m_downloads = std::make_unique<QTemporaryDir>();  // never the real Downloads folder
}

void TestUpdates::offerFile(Updater &updater, const QString &sha256)
{
    QFile file(m_source->filePath(m_name));
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(m_package) == m_package.size());
    updater.saveIn = m_downloads->path();
    updater.present({{99, 0, 0}, {}, m_name, QUrl::fromLocalFile(file.fileName()).toString(), m_package.size(), sha256});
}

void TestUpdates::notInstalledFromAPackage()
{
    Updater updater(m_config, InstallKind::None);
    updater.check(true);
    QCOMPARE(updater.state(), Updater::State::NotInstalled);
    QVERIFY(updater.message().contains("not installed from a package"_L1));
}

void TestUpdates::foundSkippedAndUpToDate()
{
    Updater updater(m_config, InstallKind::Deb);
    const QSignalSpy offers(&updater, &Updater::offered);
    updater.answer(m_newer, true);
    QCOMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(updater.message(),
             u"Denon Remote 99.0.0 is available. You have version %1."_s.arg(app::version()));
    QCOMPARE(offers.size(), 1);
    updater.skip();
    QCOMPARE(updater.state(), Updater::State::Idle);
    QCOMPARE(m_config.values["update_skipped"_L1].toString(), u"99.0.0"_s);
    updater.releasesAddress = updater.successorAddress = u"http://127.0.0.1:1/"_s;  // never the real GitHub
    updater.answer(m_newer, false);  // the automatic check leaves a skipped version out
    QTRY_COMPARE(updater.state(), Updater::State::Idle);
    updater.answer(m_newer, true);   // by hand it is offered all the same
    QCOMPARE(updater.state(), Updater::State::Available);
    updater.putAside();
    updater.answerSuccessor({}, true);
    QCOMPARE(updater.message(), u"You have the newest version, %1."_s.arg(app::version()));
}

// GitHub, played by a small server: no newer Denon Remote, then the releases of its successor.
void TestUpdates::successor()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArrayList asked;
    QByteArray own = "[]";
    const QString page = u"https://github.com/rob-vandenberg/chrono-remote-for-denon/releases/tag/99.0.0"_s;
    QJsonObject release = m_newer[0].toObject();
    release["html_url"_L1] = page;
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        QTcpSocket *client = server.nextPendingConnection();
        connect(client, &QTcpSocket::readyRead, client, [&, client] {
            const QByteArray path = client->readAll().split(' ').value(1);
            asked += path;
            const QByteArray body = path == "/own" ? own : QJsonDocument(QJsonArray{release}).toJson();
            client->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size())
                          + "\r\n\r\n" + body);
            client->disconnectFromHost();
        });
    });
    Updater updater(m_config, InstallKind::Deb);
    UpdateWindow window(updater);
    const QString address = u"http://127.0.0.1:%1/"_s.arg(server.serverPort());
    updater.releasesAddress = address + u"own"_s;
    updater.successorAddress = address + u"new"_s;
    updater.check(true);
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(asked, (QByteArrayList{"/own", "/new"}));
    QCOMPARE(updater.message(),
             u"Denon Remote is now called Chrono Remote for Denon. Version 99.0.0 is available."_s);
    QCOMPARE(updater.offer()->page, page);
    QVERIFY(window.notes->text().contains("What is new in Chrono Remote for Denon 99.0.0"_L1));
    updater.present(*updater.offer(), Updater::State::Installed);
    QCOMPARE(window.windowTitle(), u"Chrono Remote for Denon is installed"_s);
    updater.present(*updater.offer());
    updater.skip();
    QCOMPARE(m_config.values["update_skipped"_L1].toString(), QString());  // Denon Remote's own is another one
    m_config.values.remove("update_checked"_L1);
    updater.check(false);  // the automatic check leaves a skipped version out
    QTRY_COMPARE(updater.state(), Updater::State::Idle);
    QVERIFY(!updater.isCheckDue());
    // A newer Denon Remote comes first.
    own = QJsonDocument(m_newer).toJson();
    asked.clear();
    updater.check(true);
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(asked, QByteArrayList{"/own"});
    QVERIFY(updater.message().startsWith("Denon Remote 99.0.0 is available."_L1));
}

void TestUpdates::onceADay()
{
    const Updater updater(m_config, InstallKind::Deb);
    QVERIFY(updater.isCheckDue());
    const double now = double(QDateTime::currentSecsSinceEpoch());
    m_config.values["update_checked"_L1] = now;
    QVERIFY(!updater.isCheckDue());
    m_config.values["update_checked"_L1] = now - 24 * 60 * 60 - 1;
    QVERIFY(updater.isCheckDue());
    m_config.values["update_checked"_L1] = now + 1000;  // the clock was set back
    QVERIFY(updater.isCheckDue());
}

void TestUpdates::wrongFingerprint()
{
    Updater updater(m_config, InstallKind::Deb);
    offerFile(updater, QString(64, u'b'));
    updater.download();
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QVERIFY(updater.problem().contains("does not match GitHub's fingerprint"_L1));
    QCOMPARE(downloads(), QStringList());
}

void TestUpdates::rightFingerprint()
{
    Updater updater(m_config, InstallKind::Deb);
    offerFile(updater, m_right);
    updater.download();
    QTRY_COMPARE(updater.state(), Updater::State::Downloaded);
    QCOMPARE(downloads(), QStringList{m_name});
    QCOMPARE(updater.progress(), 1.0);
    // A file changed after the check is never installed.
    QFile kept(m_downloads->filePath(m_name));
    QVERIFY(kept.open(QIODevice::WriteOnly));
    kept.write("changed");
    kept.close();
    updater.install();
    QCOMPARE(updater.state(), Updater::State::Available);
    QVERIFY(updater.problem().contains("has changed since it was checked"_L1));
}

void TestUpdates::lostConnectionAndStop()
{
    QTcpServer server;  // sends the start of the file and then nothing more
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray asked;
    connect(&server, &QTcpServer::newConnection, &server, [&server, &asked] {
        QTcpSocket *client = server.nextPendingConnection();
        connect(client, &QTcpSocket::readyRead, client, [client, &asked] { asked += client->readAll(); });
        client->write("HTTP/1.1 200 OK\r\nContent-Length: 1000\r\n\r\nstart");
    });
    Updater updater(m_config, InstallKind::Deb);
    updater.saveIn = m_downloads->path();
    const QString url = u"http://127.0.0.1:%1/file"_s.arg(server.serverPort());
    updater.present({{99, 0, 0}, {}, m_name, url, 1000, u"0"_s});
    updater.waitMs = 300;
    updater.download();
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(updater.problem(), u"The download did not complete. Nothing was installed. Choose Download to try again."_s);
    QVERIFY(asked.contains("User-Agent: "));
    QVERIFY2(asked.contains("Accept-Language: en\r\n"), asked.constData());  // never the person's own language
    updater.waitMs = 30'000;
    updater.download();
    QTRY_VERIFY(updater.progress() > 0);
    updater.stopDownload();
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(updater.problem(), u"The download was stopped. Nothing was installed."_s);
    QCOMPARE(downloads(), QStringList());
}

void TestUpdates::updateWindow()
{
    Updater updater(m_config, InstallKind::Deb);
    UpdateWindow window(updater);
    offerFile(updater, m_right);
    QCOMPARE(window.windowTitle(), u"Update available"_s);
    QVERIFY(window.downloadButton->isVisibleTo(&window) && window.skipButton->isVisibleTo(&window));
    QVERIFY(!window.installButton->isVisibleTo(&window));
    QCOMPARE(window.closeButton->text(), u"Cancel"_s);
    window.downloadButton->click();
    QTRY_VERIFY(window.installButton->isVisibleTo(&window) && window.installButton->isEnabled());
    QCOMPARE(window.windowTitle(), u"Update downloaded"_s);
    QVERIFY(window.folder->isVisibleTo(&window));
    updater.present(*updater.offer(), Updater::State::Installed);
    QCOMPARE(window.windowTitle(), u"Denon Remote was updated"_s);
    QCOMPARE(window.restartButton->isVisibleTo(&window), !app::windows);  // on Windows the setup restarts it
    QCOMPARE(window.closeButton->text(), u"Close"_s);
}

DENON_REMOTE_TEST_MAIN(TestUpdates)
#include "test_updates.moc"
