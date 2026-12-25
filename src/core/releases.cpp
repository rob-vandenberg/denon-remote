// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/releases.h"

#include "core/app_info.h"

#include <QJsonObject>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// releases.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: Reads the releases of the program that takes this one's place too
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

std::optional<VersionNumbers> versionNumbers(const QString &text)
{
    static const QRegularExpression pattern(u"\\A([0-9]{1,9})\\.([0-9]{1,9})\\.([0-9]{1,9})\\z"_s);
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    return VersionNumbers{match.captured(1).toInt(), match.captured(2).toInt(), match.captured(3).toInt()};
}

QString versionText(const VersionNumbers &version)
{
    return u"%1.%2.%3"_s.arg(version[0]).arg(version[1]).arg(version[2]);
}

namespace {

// The end of the file name of each kind of install in a release, as build.sh names them.
QString fileEnding(InstallKind kind)
{
    switch (kind) {
    case InstallKind::Deb:
        return u"-amd64.deb"_s;
    case InstallKind::Rpm:
        return u"-x86_64.rpm"_s;
    case InstallKind::Setup:
        return u"-x64-setup.exe"_s;
    case InstallKind::None:
        break;
    }
    return {};
}

// A downloadable file of a release; nothing when a part of it is missing or odd.
std::optional<UpdateOffer> releaseFile(const QJsonObject &asset)
{
    static const QRegularExpression fingerprint(u"\\Asha256:([0-9a-f]{64})\\z"_s);
    UpdateOffer file;
    file.name = asset["name"_L1].toString();
    file.url = asset["browser_download_url"_L1].toString();
    file.size = asset["size"_L1].toInteger();
    const QRegularExpressionMatch digest = fingerprint.match(asset["digest"_L1].toString());
    file.sha256 = digest.captured(1);
    const bool oddName = file.name.isEmpty() || file.name.contains(u'/') || file.name.contains(u'\\')
                         || file.name.startsWith(u'.');
    if (oddName || !file.url.startsWith("https://"_L1) || file.size <= 0 || !digest.hasMatch())
        return std::nullopt;
    return file;
}

} // namespace

std::optional<UpdateOffer> newestUpdate(const QJsonArray &releases, InstallKind kind, const VersionNumbers &running,
                                        const std::optional<VersionNumbers> &skipped, bool successor)
{
    const QString notes = QLatin1StringView(successor ? app::successorPage : app::repositoryPage) + u"/releases/"_s;
    const QString ending = fileEnding(kind);
    if (ending.isEmpty())
        return std::nullopt;
    std::optional<UpdateOffer> best;
    for (const QJsonValue &value : releases) {
        const QJsonObject release = value.toObject();
        if (release["draft"_L1].toBool() || release["prerelease"_L1].toBool())
            continue;
        const std::optional<VersionNumbers> version = versionNumbers(release["tag_name"_L1].toString());
        if (!version || *version <= running || (skipped && *version <= *skipped) || (best && *version <= best->version))
            continue;
        const QJsonArray assets = release["assets"_L1].toArray();
        for (const QJsonValue &asset : assets) {
            std::optional<UpdateOffer> file = releaseFile(asset.toObject());
            if (!file || !file->name.endsWith(ending))
                continue;
            const QString page = release["html_url"_L1].toString();
            file->version = *version;
            file->page = page.startsWith(notes) ? page : QString();
            file->successor = successor;
            best = file;
            break;
        }
    }
    return best;
}
