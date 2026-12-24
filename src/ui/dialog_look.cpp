// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/dialog_look.h"

#include "ui/theme.h"

#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QDialogButtonBox>
#include <QStyle>
#include <QStyleFactory>

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// dialog_look.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;
using theme::px;

namespace dialog_look {

QPalette palette(bool dark)
{
    struct Entry {
        QPalette::ColorRole role;
        const char *light;
        const char *dark;
    };
    static const Entry entries[]{
        {QPalette::Window, "#eef1f4", "#2a2e33"},          {QPalette::WindowText, "#1b1f24", "#e6e9ec"},
        {QPalette::Base, "#ffffff", "#1e2226"},            {QPalette::AlternateBase, "#f5f7f9", "#25292e"},
        {QPalette::Text, "#1b1f24", "#e6e9ec"},            {QPalette::PlaceholderText, "#78828c", "#89939d"},
        {QPalette::Button, "#e3e8ed", "#363b41"},          {QPalette::ButtonText, "#1b1f24", "#e6e9ec"},
        {QPalette::BrightText, "#ffffff", "#ffffff"},      {QPalette::Highlight, "#2f72b5", "#3b7dc0"},
        {QPalette::HighlightedText, "#ffffff", "#ffffff"}, {QPalette::Link, "#1b5fa5", "#70aeee"},
        {QPalette::LinkVisited, "#6b429c", "#b294e0"},     {QPalette::ToolTipBase, "#fbfbe6", "#3a4047"},
        {QPalette::ToolTipText, "#1b1f24", "#e6e9ec"},     {QPalette::Light, "#ffffff", "#464c53"},
        {QPalette::Midlight, "#f3f5f7", "#393e44"},        {QPalette::Mid, "#b5bdc5", "#22262a"},
        {QPalette::Dark, "#8e98a2", "#191c20"},            {QPalette::Shadow, "#6a737c", "#121417"},
        {QPalette::Accent, "#2f72b5", "#3b7dc0"}};
    QPalette palette;
    for (const Entry &entry : entries)
        palette.setColor(entry.role, QColor(QLatin1StringView(dark ? entry.dark : entry.light)));
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, dark ? QColor(0x73, 0x7b, 0x83) : QColor(0x9a, 0xa2, 0xaa));
    return palette;
}

void apply(QWidget *window)
{
    QStyle *fusion = window->findChild<QStyle *>(u"fusion"_s);
    if (!fusion) {  // the window owns its style, so it lives exactly as long as the window
        fusion = QStyleFactory::create(u"Fusion"_s);
        fusion->setObjectName(u"fusion"_s);
        fusion->setParent(window);
    }
    window->setStyle(fusion);
    const QList<QWidget *> parts = window->findChildren<QWidget *>();
    for (QWidget *part : parts)  // a style is not passed on to the children
        part->setStyle(fusion);
    setColours(window, palette(theme::isDark()));
    const QList<QDialogButtonBox *> boxes = window->findChildren<QDialogButtonBox *>();
    for (const QDialogButtonBox *box : boxes) {  // the desktop's icons follow the desktop, not our theme
        const QList<QAbstractButton *> buttons = box->buttons();
        for (QAbstractButton *button : buttons)
            button->setIcon(QIcon());
    }
    QFont font = QApplication::font();
    if (font.pointSizeF() > 0)
        font.setPointSizeF(font.pointSizeF() * theme::scale());
    else  // a system font given in pixels
        font.setPixelSize(std::max(1, qRound(font.pixelSize() * theme::scale())));
    window->setFont(font);
}

void setColours(QWidget *window, const QPalette &palette)
{
    window->setPalette(palette);
    const QList<QWidget *> parts = window->findChildren<QWidget *>();
    for (QWidget *part : parts)
        part->setPalette(palette);
}

QString link(const QString &address, const QString &text)
{
    return u"<a href=\"%1\" style=\"color: %2;\">%3</a>"_s.arg(
        address.toHtmlEscaped(), palette(theme::isDark()).color(QPalette::Link).name(), text.toHtmlEscaped());
}

void setSpacing(QBoxLayout *layout, QSpacerItem *room)
{
    layout->setContentsMargins(px(12), px(12), px(12), px(12));
    room->changeSize(0, std::max(0, px(24) - std::max(layout->spacing(), 0)), QSizePolicy::Minimum,
                     QSizePolicy::Fixed);
    layout->invalidate();
}

} // namespace dialog_look
