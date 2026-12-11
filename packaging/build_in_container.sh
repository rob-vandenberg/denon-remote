#!/usr/bin/env bash
# --- Version ------------------------------------------------------------
# build_in_container.sh 1.0.49
# --- Version history ----------------------------------------------------
# v1.0.49: Library paths become full paths under /opt/denon-remote, so the program runs with its network right
# v1.0.47: The logo for models without a photo (art/models/denon.svg) goes into the program folder
# v1.0.46: The receiver photos (art/models/*.png) go into the program folder; the WebP originals do not
# v1.0.45: The application icon is art/denon-remote.svg (G-51), also in the window and the About box; the tray keeps its theme icons
# v1.0.43: The Noto Sans fonts (fonts/) go into the program folder: the app uses them
# v1.0.34: LICENSE goes into the program folder: the About box shows it
# v0.0.33: The icon folders art/icons-dark and art/icons-light go into the program folder
# v0.0.32: The four icons the app uses (app and tray, dark and light) go into the program folder
# v0.0.27: Only the two icons the app uses go into the program folder, not the whole art folder
# v0.0.23: pyproject.toml goes into the program folder: the window title shows the version from it
# v0.0.22: Every package is kept as a wheel, so Nuitka (which comes as source) installs without PyPI
# v0.0.21: Initial: compiles denon_remote.py with Nuitka into one program folder, with its own Python and PySide6
#
# Runs inside the builder image started by build_linux.sh: /src is the project (read only), /out receives the program
# folder, /cache keeps what was fetched once between builds (the wheels and Nuitka's own cache).
set -euo pipefail
export PIP_CACHE_DIR=/cache/pip NUITKA_CACHE_DIR=/cache/nuitka

# Only what the build needs is copied, never the whole project folder (it holds private files).
mkdir -p /work
tar -C /src -cf - denon_remote.py pyproject.toml art fonts LICENSE | tar -C /work -xf -
python3.14 -m venv /work/venv
# Nuitka 4.3 corrupts compiled inner functions with PySide6 and Python 3.14 (startup crash, Nuitka issue 4081); 4.2.2 is
# the last good version. The Python packages come from the wheel folder in /cache/wheels; only a missing one is fetched.
WANTED=(nuitka==4.2.2 ordered-set zstandard PySide6==6.12.0)
mkdir -p /cache/wheels
if ! /work/venv/bin/pip install -q --no-index --find-links /cache/wheels "${WANTED[@]}" 2>/dev/null; then
    # Nuitka comes as source: kept as a wheel, it installs later without PyPI (a source package would need setuptools).
    /work/venv/bin/pip wheel -q --wheel-dir /cache/wheels "${WANTED[@]}"
    /work/venv/bin/pip install -q --no-index --find-links /cache/wheels "${WANTED[@]}"
fi

cd /work
/work/venv/bin/python -m nuitka \
    --mode=standalone \
    --assume-yes-for-downloads \
    --enable-plugin=pyside6 \
    --include-qt-plugins=sensible \
    --include-data-files=art/denon-remote.svg=art/denon-remote.svg \
    --include-data-files=art/denon-remote-icon-dark.svg=art/denon-remote-icon-dark.svg \
    --include-data-files=art/denon-remote-icon-light.svg=art/denon-remote-icon-light.svg \
    --include-data-files=art/denon-remote-tray-dark.svg=art/denon-remote-tray-dark.svg \
    --include-data-files=art/denon-remote-tray-light.svg=art/denon-remote-tray-light.svg \
    --include-data-dir=art/icons-dark=art/icons-dark \
    --include-data-dir=art/icons-light=art/icons-light \
    --include-data-files=pyproject.toml=pyproject.toml \
    --include-data-files=LICENSE=LICENSE \
    --include-data-dir=fonts=fonts \
    --include-data-files="art/models/*.png=art/models/" \
    --include-data-files=art/models/denon.svg=art/models/denon.svg \
    --output-dir=/out \
    --output-filename=denon-remote \
    denon_remote.py
# Nuitka names the folder after the script; the packages expect denon-remote.dist.
mv /out/denon_remote.dist /out/denon-remote.dist
for icon in denon-remote.svg denon-remote-icon-dark.svg denon-remote-icon-light.svg denon-remote-tray-dark.svg denon-remote-tray-light.svg \
        icons-dark/theme.svg icons-light/theme.svg; do
    [[ -f /out/denon-remote.dist/art/$icon ]] || { echo "art/$icon is missing from the program folder." >&2; exit 1; }
done
[[ -f /out/denon-remote.dist/art/models/AVC-X3900H.png ]] || { echo "art/models/AVC-X3900H.png is missing from the program folder." >&2; exit 1; }
[[ -f /out/denon-remote.dist/art/models/denon.svg ]] || { echo "art/models/denon.svg is missing from the program folder." >&2; exit 1; }
for font in NotoSans-Regular.ttf NotoSans-Bold.ttf OFL.txt; do
    [[ -f /out/denon-remote.dist/fonts/$font ]] || { echo "fonts/$font is missing from the program folder." >&2; exit 1; }
done

# The packages give the program the network right CAP_NET_RAW (postinstall.sh, decision D-001). A program with such a
# right runs in Linux's secure mode, which ignores library paths relative to the program ($ORIGIN): the program would
# load the system's Python and Qt instead of its own and crash. So every library path becomes the full path where the
# packages install the program folder, /opt/denon-remote.
INSTALLED=/opt/denon-remote
rewritten=0
while IFS= read -r -d "" file; do
    head -c4 "$file" | grep -q ELF || continue
    path=$(patchelf --print-rpath "$file" 2>/dev/null) || continue
    [[ "$path" == *'$ORIGIN'* ]] || continue
    folder=$(dirname "$file")
    patchelf --set-rpath "${path//\$ORIGIN/$INSTALLED${folder#/out/denon-remote.dist}}" "$file"
    rewritten=$((rewritten + 1))
done < <(find /out/denon-remote.dist -type f -print0)
[[ $rewritten -gt 0 ]] || { echo "No library path was made absolute: the program would crash with its network right." >&2; exit 1; }
grep -q '\$ORIGIN' <(patchelf --print-rpath /out/denon-remote.dist/denon-remote) \
    && { echo "The program still finds its libraries relative to itself." >&2; exit 1; }
echo "Library paths made absolute ($INSTALLED) in $rewritten files."
