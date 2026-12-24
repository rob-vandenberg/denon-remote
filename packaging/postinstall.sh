#!/bin/sh
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Denon Remote, a system tray remote control for Denon AV receivers.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
#
# --- Version ------------------------------------------------------------
# postinstall.sh 2.0.52
#
# --- Version history ----------------------------------------------------
# v2.0.52: Initial release
#
# Runs as root after every install and update of the .deb and .rpm. The right lets Denon Remote ask the receiver
# directly at its network card address: some receivers ignore the system's broadcast lookup, and are otherwise
# unreachable for minutes after a restart. The right is
# permitted only (+p): Linux then starts the program also where the right is not available. Without the right the
# program works, without that question.
PROGRAM=/opt/denon-remote/denon-remote
if ! setcap cap_net_raw+p "$PROGRAM"; then
    echo "denon-remote: could not give $PROGRAM the network right; after a restart it may take minutes to find" \
         "the receiver." >&2
fi
exit 0
