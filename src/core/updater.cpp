// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/updater.h"

#include "core/app_info.h"
#include "core/config.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

// --- Version ------------------------------------------------------------
// updater.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: Offers Chrono Remote for Denon when there is no newer Denon Remote
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The check: which version is the newest, and what the user is told.

using namespace Qt::StringLiterals;

namespace {
const QString repositories = u"https://api.github.com/repos/rob-vandenberg/"_s;
const QString allReleases = u"/releases?per_page=100"_s;
// The skipped versions of the two programs are kept apart: skipping one never hides a version of the other.
const QString skippedOwn = u"update_skipped"_s;
const QString skippedSuccessor = u"successor_skipped"_s;
constexpr qint64 checkEverySeconds = 24 * 60 * 60;
constexpr int firstCheckMs = 10'000;     // the first automatic check, after the start
constexpr int hourMs = 60 * 60 * 1000;   // and after that it looks every hour whether a day has passed
constexpr qint64 largestAnswer = 4 * 1024 * 1024;
} // namespace

Updater::Updater(Config &config, InstallKind kind, QObject *parent) 
    : QObject(parent), releasesAddress(repositories + u"denon-remote"_s + allReleases),
      successorAddress(repositories + u"chrono-remote-for-denon"_s + allReleases), m_config(config), m_kind(kind)
{
    m_hourly.setInterval(hourMs);
    connect(&m_hourly, &QTimer::timeout, this, [this] { check(false); });
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &Updater::afterQuit);
}

void Updater::startAutomaticChecks()
{
    QTimer::singleShot(firstCheckMs, this, [this] { check(false); });
    m_hourly.start();
}

QString Updater::newVersion() const
{
    return m_offer ? versionText(m_offer->version) : QString();
}

QString Updater::newProgram() const
{
    return QLatin1StringView(m_offer && m_offer->successor ? app::successorName : app::name);
}

QString Updater::availableText() const
{
    if (m_offer && m_offer->successor)
        return u"Denon Remote is now called %1. Version %2 is available."_s.arg(newProgram(), newVersion());
    return u"Denon Remote %1 is available. You have version %2."_s.arg(newVersion(), app::version());
}

void Updater::set(State state, const QString &message, const QString &problem)
{
    // The texts may be the members themselves.
    const QString newMessage = message;
    const QString newProblem = problem;
    m_state = state;
    m_message = newMessage;
    m_problem = newProblem;
    emit stateChanged();
}

QNetworkRequest Updater::request(const QString &address) const
{
    QNetworkRequest request{QUrl(address)};
    // Nothing about the person: the program's name and version only.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Denon-Remote/"_s + app::version());
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("Accept-Language", "en");  // otherwise Qt sends the language of the person's system
    request.setTransferTimeout(waitMs);
    return request;
}

bool Updater::isCheckDue() const
{
    const QJsonValue last = m_config.values["update_checked"_L1];
    if (!last.isDouble())
        return true;
    const double passed = double(QDateTime::currentSecsSinceEpoch()) - last.toDouble();
    return passed >= double(checkEverySeconds) || passed < -1;  // a clock set back never stops the check
}

void Updater::check(bool byHand)
{
    const QString looking = u"Looking for a newer version…"_s;
    if (m_state == State::Checking) {
        if (byHand && !m_byHand) {  // an automatic check runs: its answer is shown as one by hand
            m_byHand = true;
            set(State::Checking, looking);
        }
        return;
    }
    if (isOffering()) {
        if (byHand)  // an update found earlier waits: it comes forward again
            emit offered(true);
        return;
    }
    if (m_kind == InstallKind::None) {
        if (byHand)
            set(State::NotInstalled, u"This copy of Denon Remote was not installed from a package, so it cannot "
                                     "update itself. It is version %1."_s.arg(app::version()));
        return;
    }
    if (!byHand && !isCheckDue())
        return;
    m_byHand = byHand;
    set(State::Checking, byHand ? looking : QString());
    ask(releasesAddress, &Updater::answer);
}

void Updater::ask(const QString &address, Answer then)
{
    QNetworkReply *reply = m_network.get(request(address));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, then] { onAnswer(reply, then); });
}

void Updater::onAnswer(QNetworkReply *reply, Answer then)
{
    reply->deleteLater();
    const bool asked = m_byHand;
    const QByteArray body = reply->read(largestAnswer + 1);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument answered = QJsonDocument::fromJson(body);
    if (reply->error() == QNetworkReply::NoError && body.size() <= largestAnswer && answered.isArray()) {
        (this->*then)(answered.array(), asked);
        return;
    }
    if (!asked) {  // an automatic check says nothing and is tried again later
        set(State::Idle);
        return;
    }
    if (status >= 400)
        set(State::Unreachable, u"GitHub did not answer the question (error %1). Try again later."_s.arg(status));
    else if (status != 0)
        set(State::Unreachable, u"GitHub could not be reached: the answer was not GitHub's. Try again later."_s);
    else
        set(State::Unreachable, u"GitHub could not be reached. Is this computer connected to the internet?"_s);
}

void Updater::answer(const QJsonArray &releases, bool byHand)
{
    if (offerNewest(releases, byHand, false))
        return;
    m_byHand = byHand;
    ask(successorAddress, &Updater::answerSuccessor);
}

void Updater::answerSuccessor(const QJsonArray &releases, bool byHand)
{
    if (offerNewest(releases, byHand, true))
        return;
    m_config.store(u"update_checked"_s, double(QDateTime::currentMSecsSinceEpoch()) / 1000);
    if (byHand)
        set(State::Current, u"You have the newest version, %1."_s.arg(app::version()));
    else
        set(State::Idle);
}

// Whether the releases hold an update; it is offered then.
bool Updater::offerNewest(const QJsonArray &releases, bool byHand, bool successor)
{
    const VersionNumbers running = versionNumbers(app::version()).value_or(VersionNumbers{});
    // A skipped version is only kept from the automatic check.
    const std::optional<VersionNumbers> skipped =
        byHand ? std::nullopt : versionNumbers(
                                m_config.values[successor ? skippedSuccessor : skippedOwn].toString());
    m_offer = newestUpdate(releases, m_kind, running, skipped, successor);
    if (!m_offer)
        return false;
    m_config.store(u"update_checked"_s, double(QDateTime::currentMSecsSinceEpoch()) / 1000);
    set(State::Available, availableText());
    emit offered(byHand);
    return true;
}

void Updater::present(const UpdateOffer &offer, State state)
{
    m_offer = offer;
    set(state, availableText());
}

void Updater::skip()
{
    if (m_offer)
        m_config.store(m_offer->successor ? skippedSuccessor : skippedOwn, newVersion());
    putAside();
}

void Updater::putAside()
{
    if (m_state == State::Installing || m_state == State::Installed)
        return;
    stopDownload();
    m_offer.reset();
    set(State::Idle);
}
