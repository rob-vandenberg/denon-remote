#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Denon Remote, a system tray remote control for Denon AV receivers.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
#
# --- Version ------------------------------------------------------------
# build_in_container.sh 2.0.52
#
# --- Version history ----------------------------------------------------
# v2.0.52: Initial release
#
# Runs inside the builder image, started by build.sh. /src is the project, read only; /out receives the
# program folder; /cache keeps the compiler's cache between builds.
#
# It builds the program in Release against our own Qt and makes the program folder: the program,
# qt.conf, lib/ with every library of Qt it needs, plugins/ with Qt's plugins, and licences/ with the terms of
# everything that ships. The folder is checked: nothing in it
# may need a library that is neither in it nor on this old system.
set -euo pipefail

QT=/opt/qt/6.10.2/gcc_64
OUT=/out/denon-remote
export PATH="/opt/tools/bin:$PATH"
export CCACHE_DIR=/cache/ccache

stop() {
    echo "STOPPED: $1" >&2
    exit 1
}

# Only what a build needs is copied in, never the whole folder.
rm -rf /work
mkdir -p /work
tar -C /src -cf - CMakeLists.txt LICENSE cmake src art fonts packaging | tar -C /work -xf -

cmake -S /work -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_PREFIX_PATH="$QT" -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DCMAKE_INSTALL_PREFIX="$OUT" >/dev/null
cmake --build /work/build
rm -rf "$OUT"
cmake --install /work/build >/dev/null
cp /work/packaging/qt.conf "$OUT/qt.conf"

# --- Qt's plugins: what Denon Remote on X11 or Wayland needs -----------------------------------------------------
copy_plugins() {
    local kind="$1"
    shift
    mkdir -p "$OUT/plugins/$kind"
    local wanted
    for wanted in "$@"; do
        cp -a "$QT/plugins/$kind/"$wanted "$OUT/plugins/$kind/"
    done
}
copy_plugins platforms 'libqxcb.so' 'libqwayland*.so' 'libqoffscreen.so'
copy_plugins platforminputcontexts '*.so'
# The theme of the desktop: GNOME, XFCE, MATE and Cinnamon through the system's own GTK, the others through the portal.
copy_plugins platformthemes 'libqgtk3.so' 'libqxdgdesktopportal.so'
copy_plugins xcbglintegrations '*.so'
copy_plugins imageformats 'libqsvg.so' 'libqico.so' 'libqjpeg.so'
copy_plugins iconengines 'libqsvgicon.so'
# HTTPS, for Check for update.
copy_plugins tls 'libqopensslbackend.so'
for kind in "$QT"/plugins/wayland-*; do
    copy_plugins "$(basename "$kind")" '*.so'
done

# --- Every library the program and its plugins need from our Qt ----------------------
mkdir -p "$OUT/lib"
export LD_LIBRARY_PATH="$QT/lib"
gather() {
    local added=1 file needed name
    while [[ $added -eq 1 ]]; do
        added=0
        while IFS= read -r file; do
            while IFS= read -r needed; do
                name="$(basename "$needed")"
                if [[ "$needed" == "$QT"/lib/* ]]; then
                    if [[ ! -e "$OUT/lib/$name" ]]; then
                        cp -L "$needed" "$OUT/lib/$name"
                        added=1
                    fi
                fi
            done < <(ldd "$file" | awk '/=> \// { print $3 }')
        done < <(find "$OUT" -type f \( -name '*.so*' -o -name denon-remote \))
    done
}
gather
unset LD_LIBRARY_PATH

# Every library is looked for in the installed program's own lib folder, by its full path: the program holds a network
# right (postinstall.sh), and for such a program Linux ignores a path relative to the file ($ORIGIN).
INSTALLED=/opt/denon-remote
while IFS= read -r file; do
    patchelf --set-rpath "$INSTALLED/lib" "$file"
done < <(find "$OUT" -type f \( -name '*.so*' -o -name denon-remote \))
ln -sfn "$OUT" "$INSTALLED"  # so the checks below find the libraries where the packages put them

# GTK is not in this image: the packages depend on it. The GTK plugin's Qt libraries must be here.
MISSING="$(find "$OUT" -type f \( -name '*.so*' -o -name denon-remote \) ! -name libqgtk3.so -exec ldd {} + 2>/dev/null | grep 'not found' | sort -u || true)"
MISSING+="$(ldd "$OUT/plugins/platformthemes/libqgtk3.so" | grep 'libQt6.*not found' || true)"
[[ -z "$MISSING" ]] || stop "a library is missing from the program folder:
$MISSING"

# --- The licences: the terms of everything that ships, beside the program, in every package ---------------------
LICENCES="$OUT/licences"
rm -rf "$LICENCES"
licence() {
    local into="$1" file
    shift
    mkdir -p "$LICENCES/$into"
    for file in "$@"; do
        [[ -f "$file" ]] || stop "a licence text is missing: $file."
        cp -L "$file" "$LICENCES/$into/"
    done
}
licence qt /work/packaging/licences/LGPL-3.0.txt /work/packaging/licences/GPL-3.0.txt \
    /work/packaging/licences/GPL-2.0.txt "$QT"/sbom/*.spdx*
licence noto-fonts /work/fonts/OFL.txt
find "$LICENCES" -type f -exec chmod 0644 {} +

# The program starts here, with no screen, and keeps running: a first check before the packages.
QT_QPA_PLATFORM=offscreen timeout 5 "$OUT/denon-remote" --host 127.0.0.1 >/dev/null 2>&1 && RESULT=0 || RESULT=$?
[[ $RESULT -eq 124 ]] || stop "the built program stopped at once (exit $RESULT)."

echo "Program folder ready: $(du -sh "$OUT" | cut -f1)."
