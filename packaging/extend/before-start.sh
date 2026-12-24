#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Denon Remote, a system tray remote control for Denon AV receivers.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
#
# --- Version ------------------------------------------------------------
# before-start.sh 2.0.52
#
# --- Version history ----------------------------------------------------
# v2.0.52: Initial release
#
# Sourced in every test container right before the start of the program: settings that name a receiver that does not
# exist, so a test never connects to a real receiver on the network.
mkdir -p "$HOME/.config/denon-remote"
echo '{"host": "127.0.0.1", "mac": "000000000000"}' >"$HOME/.config/denon-remote/config.json"
