#!/bin/sh
# --- Version ------------------------------------------------------------
# postinstall.sh 1.0.50
# --- Version history ----------------------------------------------------
# v1.0.50: The right is permitted only (+p): Linux then starts the program also where the right is not available
# v1.0.49: Initial: gives the program the network right CAP_NET_RAW
#
# Runs as root after every install and update of the .deb and .rpm. The right lets Denon Remote ask the receiver
# directly at its network card address: some receivers ignore the system's broadcast lookup, and are otherwise
# unreachable for minutes after a restart. Without the right the program works as before.
PROGRAM=/opt/denon-remote/denon-remote
if ! setcap cap_net_raw+p "$PROGRAM"; then
    echo "denon-remote: could not give $PROGRAM the network right; after a restart it may take minutes to find" \
         "the receiver." >&2
fi
exit 0
