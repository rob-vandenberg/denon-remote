// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/free_place.h"

#include <QGuiApplication>
#include <QScreen>

#ifdef Q_OS_LINUX
#include <xcb/xcb.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>
#endif

// --- Version ------------------------------------------------------------
// free_place.cpp 2.0.54

// --- Version history ----------------------------------------------------
// v2.0.54: Initial release: the part of a screen the desktop's own bars leave free

using namespace Qt::StringLiterals;

#ifdef Q_OS_LINUX
namespace {

template<typename T>
using Reply = std::unique_ptr<T, decltype(&std::free)>;

// The numbers of a property of a window; none when it has no such property.
std::vector<std::uint32_t> numbers(xcb_connection_t *x, xcb_window_t window, const QByteArray &property)
{
    const Reply<xcb_intern_atom_reply_t> atom(
        xcb_intern_atom_reply(x, xcb_intern_atom(x, 1, static_cast<std::uint16_t>(property.size()),
                                                 property.constData()), nullptr), &std::free);
    if (!atom || atom->atom == XCB_ATOM_NONE)
        return {};
    const Reply<xcb_get_property_reply_t> reply(
        xcb_get_property_reply(x, xcb_get_property(x, 0, window, atom->atom, XCB_GET_PROPERTY_TYPE_ANY, 0, 4096),
                               nullptr), &std::free);
    if (!reply || reply->format != 32)
        return {};
    const auto *first = static_cast<const std::uint32_t *>(xcb_get_property_value(reply.get()));
    return {first, first + xcb_get_property_value_length(reply.get()) / 4};
}

QRect placeOf(xcb_connection_t *x, xcb_window_t window, xcb_window_t root)
{
    const Reply<xcb_get_geometry_reply_t> size(xcb_get_geometry_reply(x, xcb_get_geometry(x, window), nullptr),
                                               &std::free);
    const Reply<xcb_translate_coordinates_reply_t> corner(
        xcb_translate_coordinates_reply(x, xcb_translate_coordinates(x, window, root, 0, 0), nullptr), &std::free);
    return size && corner ? QRect(corner->dst_x, corner->dst_y, size->width, size->height) : QRect();
}

// What the panels leave free of a screen, in the pixels of X11. Qt does not tell it when there are several screens.
QRect withoutPanels(xcb_connection_t *x, QRect screen)
{
    const xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(x)).data->root;
    // GNOME and Cinnamon draw their panels themselves, and tell the free place of every screen.
    const std::vector<std::uint32_t> desktop = numbers(x, root, "_NET_CURRENT_DESKTOP");
    const std::vector<std::uint32_t> places =
        numbers(x, root, "_GTK_WORKAREAS_D" + QByteArray::number(desktop.empty() ? 0 : desktop.front()));
    for (std::size_t i = 0; i + 3 < places.size(); i += 4) {
        const QRect place(static_cast<int>(places[i]), static_cast<int>(places[i + 1]),
                          static_cast<int>(places[i + 2]), static_cast<int>(places[i + 3]));
        if (screen.contains(place))
            return place;
    }
    // Everywhere else a panel is a window that tells how wide a strip it keeps along an edge of all screens together.
    const QRect all = placeOf(x, root, root);
    const QRect whole = screen;
    for (const xcb_window_t window : numbers(x, root, "_NET_CLIENT_LIST")) {
        const std::vector<std::uint32_t> strip = numbers(x, window, "_NET_WM_STRUT_PARTIAL");
        if (strip.size() < 4 || !placeOf(x, window, root).intersects(whole))
            continue;
        const auto edge = [&strip](std::size_t i) { return static_cast<int>(strip[i]); };
        if (edge(0) > 0)
            screen.setLeft(std::max(screen.left(), edge(0)));
        if (edge(1) > 0)
            screen.setRight(std::min(screen.right(), all.right() - edge(1)));
        if (edge(2) > 0)
            screen.setTop(std::max(screen.top(), edge(2)));
        if (edge(3) > 0)
            screen.setBottom(std::min(screen.bottom(), all.bottom() - edge(3)));
    }
    return screen.isValid() ? screen : whole;
}

} // namespace
#endif

QRect freePlace(const QScreen *screen)
{
#ifdef Q_OS_LINUX
    const auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (x11 && QGuiApplication::screens().size() > 1) {
        // Qt keeps the corner of a screen as X11 has it, and divides only what lies within the screen by its scale.
        const QRect logical = screen->geometry();
        const qreal scale = screen->devicePixelRatio();
        const QRect found = withoutPanels(x11->connection(), QRect(logical.topLeft(), logical.size() * scale));
        return QRect(logical.topLeft() + (found.topLeft() - logical.topLeft()) / scale, found.size() / scale);
    }
#endif
    return screen->availableGeometry();
}
