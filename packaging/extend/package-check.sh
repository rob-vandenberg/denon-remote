#!/usr/bin/env bash
# --- Version ------------------------------------------------------------
# package-check.sh 1.0.49
# --- Version history ----------------------------------------------------
# v1.0.49: The program must have the network right CAP_NET_RAW, given by the package's postinstall.sh
# v1.0.47: The logo for models without a photo must be in the program folder
# v1.0.46: The receiver photos must be in the program folder
# v1.0.43: The Noto Sans fonts must be in the program folder
# v1.0.34: Initial: the About box shows the licence, so the program folder must hold LICENSE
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
GETCAP=$(command -v getcap || echo /usr/sbin/getcap)
"$GETCAP" /opt/denon-remote/denon-remote | grep -q cap_net_raw \
    || { echo "/opt/denon-remote/denon-remote lacks the network right: the receiver may not be found after a restart." >&2; exit 1; }
echo "package-check: the program has the network right CAP_NET_RAW."
