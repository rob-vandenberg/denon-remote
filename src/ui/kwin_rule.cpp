// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/kwin_rule.h"

#include "core/app_info.h"

#include <QProcess>

#include <optional>

// --- Version ------------------------------------------------------------
// kwin_rule.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace kwin_rule {

namespace {

const QString rule = u"denon-remote-position"_s;
const QString oldRule = u"denonremote-position"_s;  // matched the old window class denonremote
constexpr int waitMs = 2000;

// Runs one of KDE's settings tools on the file with the window rules; nothing when it can't be run.
std::optional<QString> run(const QString &tool, const QString &group, const QStringList &arguments)
{
    QProcess process;
    process.start(tool, QStringList{u"--file"_s, u"kwinrulesrc"_s, u"--group"_s, group} + arguments);
    if (process.waitForFinished(waitMs))
        return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    app::warn(u"Could not change the KWin window rule: %1: %2"_s.arg(tool, process.errorString()));
    process.kill();
    process.waitForFinished(waitMs);
    return std::nullopt;
}

std::optional<QString> read(const QString &group, const QString &key)
{
    return run(u"kreadconfig6"_s, group, {u"--key"_s, key});
}

bool write(const QString &group, const QString &key, const QString &value)
{
    // The two dashes: a position such as "-5,10" is a value, not an option.
    return run(u"kwriteconfig6"_s, group, {u"--key"_s, key, u"--"_s, value}).has_value();
}

bool remove(const QString &group, const QString &key)
{
    return run(u"kwriteconfig6"_s, group, {u"--key"_s, key, u"--delete"_s}).has_value();
}

bool limitToRemoteWindow()
{
    return write(rule, u"title"_s, remoteTitle) && write(rule, u"titlematch"_s, u"3"_s);  // a regular expression
}

bool create(const QString &position)
{
    bool written = write(rule, u"Description"_s, QLatin1StringView(app::name) + u" window position"_s)
                   && write(rule, u"wmclass"_s, QLatin1StringView(app::id)) && write(rule, u"wmclassmatch"_s, u"1"_s)
                   && write(rule, u"types"_s, u"1"_s) && write(rule, u"positionrule"_s, u"4"_s)
                   && limitToRemoteWindow();
    if (written && !position.isEmpty())  // the window keeps the position the old rule held
        written = write(rule, u"position"_s, position);
    return written;
}

} // namespace

bool ensure()
{
    const std::optional<QString> listed = read(u"General"_s, u"rules"_s);
    if (!listed)
        return false;
    QStringList rules = listed->split(u',', Qt::SkipEmptyParts);
    if (rules.contains(rule) && !rules.contains(oldRule))
        return read(rule, u"title"_s) != remoteTitle && limitToRemoteWindow();
    QString position;
    if (rules.contains(oldRule)) {
        position = read(oldRule, u"position"_s).value_or(QString());
        for (const QString &key : {u"Description"_s, u"wmclass"_s, u"wmclassmatch"_s, u"types"_s, u"positionrule"_s,
                                   u"position"_s}) {  // an empty group is dropped from the file
            if (!remove(oldRule, key))
                return false;
        }
        rules.removeAll(oldRule);
    }
    if (!rules.contains(rule)) {
        if (!create(position))
            return false;
        rules.append(rule);
    }
    return write(u"General"_s, u"rules"_s, rules.join(u','))
           && write(u"General"_s, u"count"_s, QString::number(rules.size()));
}

void storePosition(const QString &position)
{
    write(rule, u"position"_s, position);
}

} // namespace kwin_rule
