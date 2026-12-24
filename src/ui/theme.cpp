// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/theme.h"

#include "core/app_info.h"
#include "ui/taskbar_theme.h"

#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleHints>

#include <algorithm>

// --- Version ------------------------------------------------------------
// theme.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace theme {

std::optional<bool> desktopDarkForTests;

namespace {
int currentSize = standardSize;
bool currentDark = true;
} // namespace

int size()
{
    return currentSize;
}

double scale()
{
    return currentSize / 100.0;
}

void setSize(int percent)
{
    currentSize = percent;
}

int validSize(const QJsonValue &saved)
{
    const double value = saved.toDouble();
    if (value < smallestSize || value > largestSize)
        return standardSize;
    return qRound(value / sizeStep) * sizeStep;
}

int px(double designPixels)
{
    const int scaled = int(std::abs(designPixels) * scale() + 0.5);
    if (designPixels < 0)
        return -scaled;
    return designPixels > 0 ? std::max(scaled, 1) : 0;
}

QSize square(double designPixels)
{
    return {px(designPixels), px(designPixels)};
}

// Every colour in the remote window comes from here. "icon" is also the colour the icon files in art/icons-dark/ and
// art/icons-light/ are drawn in, which the program swaps for another where it needs one.
const Colours &dark()
{
    static const Colours all{
        {u"window"_s, u"#1e2124"_s},         // page background
        {u"bar"_s, u"#2a2e32"_s},            // top and bottom bars
        {u"bar_hover"_s, u"#3a4046"_s},
        {u"text"_s, u"#eceff1"_s},
        {u"text_dim"_s, u"#9aa1a7"_s},       // the sound modes that are not active
        {u"icon"_s, u"#dfe3e6"_s},
        {u"tile"_s, u"#33383d"_s},           // buttons and tiles
        {u"tile_hover"_s, u"#3f454b"_s},
        {u"tile_pressed"_s, u"#4b5259"_s},
        {u"tile_disabled"_s, u"#26292d"_s},
        {u"text_disabled"_s, u"#61686e"_s},
        {u"accent"_s, u"#2b6cb0"_s},         // selected input, zone, quick select; the blue from the icon
        {u"accent_light"_s, u"#5aa0e6"_s},
        {u"border"_s, u"#4a5056"_s},
        {u"flyout"_s, u"#2a2e32"_s},
        {u"nav_icon"_s, u"#ffffff"_s},       // the icons of the top bar
        {u"on_accent"_s, u"#ffffff"_s},      // text and icons on the accent blue
        {u"mode_active"_s, u"#ffffff"_s},    // the active sound mode and its dot
    };
    return all;
}

const Colours &light()
{
    static const Colours all{
        {u"window"_s, u"#f3f4f6"_s},        {u"bar"_s, u"#e2e5e8"_s},           {u"bar_hover"_s, u"#d2d6da"_s},
        {u"text"_s, u"#1e2124"_s},          {u"text_dim"_s, u"#6b7177"_s},      {u"icon"_s, u"#3a3f44"_s},
        {u"tile"_s, u"#e6e9ec"_s},          {u"tile_hover"_s, u"#d9dde1"_s},    {u"tile_pressed"_s, u"#cbd0d5"_s},
        {u"tile_disabled"_s, u"#eceef0"_s}, {u"text_disabled"_s, u"#a3a9ae"_s}, {u"accent"_s, u"#2b6cb0"_s},
        {u"accent_light"_s, u"#3d85d0"_s},  {u"border"_s, u"#c2c7cc"_s},        {u"flyout"_s, u"#e2e5e8"_s},
        {u"nav_icon"_s, u"#1e2124"_s},      {u"on_accent"_s, u"#ffffff"_s},     {u"mode_active"_s, u"#000000"_s},
    };
    return all;
}

const Colours &colours()
{
    return currentDark ? dark() : light();
}

QString colour(const QString &name)
{
    Q_ASSERT(colours().contains(name));
    return colours().value(name);
}

bool isDark()
{
    return currentDark;
}

void setDark(bool on)
{
    currentDark = on;
}

QString validTheme(const QJsonValue &saved)
{
    const QString value = saved.toString();
    return value == "dark"_L1 || value == "light"_L1 ? value : QString();
}

bool isDesktopDark(bool taskbar)
{
    if (desktopDarkForTests)
        return *desktopDarkForTests;
    if (app::windows && taskbar) {
        const QSettings personalize(
            u"HKEY_CURRENT_USER\\"_s + TaskbarTheme::settingsKey(), QSettings::NativeFormat);
        const QVariant light = personalize.value(u"SystemUsesLightTheme"_s);
        if (light.isValid())  // an older Windows does not have the setting
            return light.toInt() == 0;
    }
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme != Qt::ColorScheme::Unknown)
        return scheme == Qt::ColorScheme::Dark;
    return QGuiApplication::palette().window().color().lightness() < 128;
}

QString fillStyleSheet(const QString &sheet, const Colours &colours)
{
    static const QRegularExpression field(u"\\$(-?[0-9]+|[a-z_]+)"_s);
    QString result;
    qsizetype done = 0;
    for (const QRegularExpressionMatch &match : field.globalMatch(sheet)) {
        const QString name = match.captured(1);
        bool isNumber = false;
        const int number = name.toInt(&isNumber);
        Q_ASSERT(isNumber || colours.contains(name));
        result += QStringView(sheet).sliced(done, match.capturedStart() - done);
        result += isNumber ? QString::number(px(number)) : colours.value(name);
        done = match.capturedEnd();
    }
    return result + QStringView(sheet).sliced(done);
}

QString remoteWindowStyleSheet()
{
    static const QString sheet = uR"(
#remote { background: $window; }
#remote QLabel { color: $text; background: transparent; }
#nav { background: $bar; }
#nav QLabel { color: $text; font-size: $18px; }
#bar { background: $bar; }
#separator { background: $text_dim; }
QToolButton { border: none; background: transparent; }
#nav QToolButton:hover, #bar QToolButton:hover, #plain:hover { background: $bar_hover; }
#nav QToolButton:disabled { background: transparent; }
QPushButton { background: $tile; color: $text; border: none; font-size: $16px; }
QPushButton:hover { background: $tile_hover; }
QPushButton:pressed { background: $tile_pressed; }
QPushButton:checked { background: $accent; color: $on_accent; }
QPushButton:disabled { background: $tile_disabled; color: $text_disabled; }
#tile { font-size: $13px; text-align: left; padding-left: $10px; }
#modelist { background: transparent; color: $text_dim; border: none; outline: none; font-size: $14px; }
#modelist::item:hover { color: $text; }  /* no other ::item rule: it would hide the active line's colour */
#modelist:disabled { color: $text_disabled; }
#pad { background: $tile; border: 1px solid $border; }
#pad:hover { background: $tile_hover; }
#pad:pressed { background: $tile_pressed; }
#flyout { background: $flyout; border: 1px solid $border; }
#flyout QLabel { color: $text; background: transparent; }
QSlider::groove:horizontal { height: $4px; background: $border; }
QSlider::sub-page:horizontal { background: $accent_light; }
QSlider::handle:horizontal { background: $text; width: $10px; margin: $-10px 0; }
QSlider::handle:horizontal:disabled, QSlider::sub-page:horizontal:disabled { background: $border; }
)"_s;
    return fillStyleSheet(sheet, colours());
}

} // namespace theme
