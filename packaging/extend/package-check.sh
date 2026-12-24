#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Denon Remote, a system tray remote control for Denon AV receivers.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
#
# --- Version ------------------------------------------------------------
# package-check.sh 2.0.52
#
# --- Version history ----------------------------------------------------
# v2.0.52: Initial release
#
# Runs in every test container of build.sh, as an ordinary person, after the package is installed (G-18.7).
set -euo pipefail
LICENSE_FILE=/opt/denon-remote/LICENSE
[[ -s "$LICENSE_FILE" ]] || { echo "$LICENSE_FILE is missing: the About box would show no licence." >&2; exit 1; }
grep -q "GNU AFFERO GENERAL PUBLIC LICENSE" "$LICENSE_FILE" || { echo "$LICENSE_FILE is not the AGPL-3.0." >&2; exit 1; }
echo "package-check: LICENSE is in the program folder."
for font in NotoSans-Regular.ttf NotoSans-Bold.ttf OFL.txt; do
    [[ -s "/opt/denon-remote/fonts/$font" ]] || { echo "/opt/denon-remote/fonts/$font is missing." >&2; exit 1; }
done
echo "package-check: the Noto Sans fonts are in the program folder."
PHOTO=/opt/denon-remote/art/models/AVC-X3900H.png
[[ -s "$PHOTO" ]] || { echo "$PHOTO is missing: the window would show no receiver photo." >&2; exit 1; }
LOGO=/opt/denon-remote/art/models/denon.svg
[[ -s "$LOGO" ]] || { echo "$LOGO is missing: a model without a photo would show no logo." >&2; exit 1; }
echo "package-check: the receiver photos and the logo are in the program folder."
THEME=/opt/denon-remote/plugins/platformthemes/libqgtk3.so
[[ -s "$THEME" ]] || { echo "$THEME is missing: the window would not follow a dark GTK desktop." >&2; exit 1; }
echo "package-check: the plugin for the theme of GTK desktops is in the program folder."
GETCAP=$(command -v getcap || echo /usr/sbin/getcap)
"$GETCAP" /opt/denon-remote/denon-remote | grep -q cap_net_raw \
    || { echo "/opt/denon-remote/denon-remote lacks the network right: the receiver may not be found after a restart." >&2; exit 1; }
echo "package-check: the program has the network right CAP_NET_RAW."
