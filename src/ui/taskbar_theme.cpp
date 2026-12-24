// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/taskbar_theme.h"

#ifdef Q_OS_WIN
#include <QWinEventNotifier>
#include <qt_windows.h>
#endif

// --- Version ------------------------------------------------------------
// taskbar_theme.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

QString TaskbarTheme::settingsKey()
{
    return u"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"_s;
}

#ifdef Q_OS_WIN

struct TaskbarTheme::Watch {
    HKEY key = nullptr;
    HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::unique_ptr<QWinEventNotifier> notifier;

    // Windows reports one change only: it is asked again after each.
    void ask() const { RegNotifyChangeKeyValue(key, FALSE, REG_NOTIFY_CHANGE_LAST_SET, event, TRUE); }

    ~Watch()
    {
        notifier.reset();
        if (key)
            RegCloseKey(key);
        if (event)
            CloseHandle(event);
    }
};

TaskbarTheme::TaskbarTheme(const QString &key, QObject *parent) : QObject(parent), m_watch(std::make_unique<Watch>())
{
    if (!m_watch->event
        || RegOpenKeyExW(HKEY_CURRENT_USER, key.toStdWString().c_str(), 0, KEY_NOTIFY, &m_watch->key) != ERROR_SUCCESS)
        return;
    m_watch->notifier = std::make_unique<QWinEventNotifier>(m_watch->event);
    connect(m_watch->notifier.get(), &QWinEventNotifier::activated, this, [this] {
        m_watch->ask();
        emit changed();
    });
    m_watch->ask();
}

#else

struct TaskbarTheme::Watch {
};

TaskbarTheme::TaskbarTheme(const QString &, QObject *parent) : QObject(parent)
{
}

#endif

TaskbarTheme::~TaskbarTheme() = default;
