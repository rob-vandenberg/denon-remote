// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// model_picture.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// A receiver model's name, compared as people write it: "AVC-X3900H" is AVC and X3900, "x3900" is only X3900. Case and
// punctuation do not count, nor do the letters after the number (the region letter H, and extras like DAB).
struct ModelKey {
    QString prefix;  // the three letters in front (AVR, AVC, DRA); may be empty
    QString number;
};

std::optional<ModelKey> modelKey(const QString &name);

// The photo in folder of a reported model: the one with the same number. The prefix decides only between photos of the
// same number: then the one with the receiver's prefix, else the first by name. Empty when there is none.
QString modelPicture(const QString &model, const QString &folder);
