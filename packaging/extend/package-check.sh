#!/usr/bin/env bash
# --- Version ------------------------------------------------------------
# package-check.sh 1.0.34
# --- Version history ----------------------------------------------------
# v1.0.34: Initial: the About box shows the licence, so the program folder must hold LICENSE
#
# Runs in every test container of build.sh, as an ordinary person, after the package is installed (G-18.7).
set -euo pipefail
LICENSE_FILE=/opt/denon-remote/LICENSE
[[ -s "$LICENSE_FILE" ]] || { echo "$LICENSE_FILE is missing: the About box would show no licence." >&2; exit 1; }
grep -q "GNU AFFERO GENERAL PUBLIC LICENSE" "$LICENSE_FILE" || { echo "$LICENSE_FILE is not the AGPL-3.0." >&2; exit 1; }
echo "package-check: LICENSE is in the program folder."
