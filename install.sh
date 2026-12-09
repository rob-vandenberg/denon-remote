#!/bin/sh
# Installs DenonRemote for the current user and adds it to the application menu.
#
#   ./install.sh                  install or update (keeps your autostart choice)
#   ./install.sh --autostart      also start DenonRemote when you log in
#   ./install.sh --no-autostart   stop starting it at login
#   ./install.sh --uninstall      remove it (your settings are kept)
#
# Run it again after changing denon_remote.py, art/denon-remote.svg (start menu), art/denon-remote-icon-*.svg
# (window), art/denon-remote-tray-*.svg (system tray) or art/icons-dark/ and art/icons-light/ (the icons in the
# window) to update the installed copy.
set -e

src=$(dirname "$(readlink -f "$0")")
data="${XDG_DATA_HOME:-$HOME/.local/share}"
config="${XDG_CONFIG_HOME:-$HOME/.config}"

share="$data/denon-remote"
bin="$HOME/.local/bin/denon-remote"
menu="$data/applications/denon-remote.desktop"
icon="$data/icons/hicolor/scalable/apps/denon-remote.svg"
auto="$config/autostart/denon-remote.desktop"
rule=denon-remote-position

# Earlier versions of this app were installed as "denonremote" and, before that, "DenRemote".
old_shares="$data/denonremote $data/denremote"
old_files=""
for name in denonremote denremote; do
    old_files="$old_files $HOME/.local/bin/$name $data/applications/$name.desktop
$data/icons/hicolor/scalable/apps/$name.svg $config/autostart/$name.desktop"
done
old_autos="$config/autostart/denonremote.desktop $config/autostart/denremote.desktop"
old_rules="denonremote-position denremote-position"
running="$data/denon-?remote/denon_?remote.py|$data/denremote/denremote.py"  # every name it was installed under

has() { command -v "$1" >/dev/null 2>&1; }

stop_app() {
    pkill -f "$running" 2>/dev/null || true
    # Give it a moment to let go of its lock, tray icon and receiver connection.
    for _ in 1 2 3 4 5 6 7 8 9 10; do
        pgrep -f "$running" >/dev/null || return 0
        sleep 0.2
    done
}

# KWin rule list helpers. Wayland apps cannot place their own windows, so a KWin
# rule restores the position that DenonRemote saves when its window hides.
rules_without() {
    kreadconfig6 --file kwinrulesrc --group General --key rules |
        tr ',' '\n' | grep -vx -e "$1" -e '' | paste -sd, -
}
set_rule_list() {
    kwriteconfig6 --file kwinrulesrc --group General --key rules "$1"
    kwriteconfig6 --file kwinrulesrc --group General --key count \
        "$(printf '%s' "$1" | tr ',' '\n' | grep -c . || true)"
}
delete_rule() {
    [ -f "$config/kwinrulesrc" ] || return 0
    set_rule_list "$(rules_without "$1")"
    sed -i "/^\[$1\]\$/,/^\$/d" "$config/kwinrulesrc"
}
add_rule() {
    position=$(kreadconfig6 --file kwinrulesrc --group "$rule" --key position)
    for old_rule in $old_rules; do
        [ -n "$position" ] || position=$(kreadconfig6 --file kwinrulesrc --group "$old_rule" --key position)
        delete_rule "$old_rule"
    done
    others=$(rules_without "$rule")
    set_rule_list "${others:+$others,}$rule"
    for pair in "Description=DenonRemote window position" wmclass=denon-remote wmclassmatch=1 \
                types=1 positionrule=4 ${position:+position=$position}; do
        kwriteconfig6 --file kwinrulesrc --group "$rule" --key "${pair%%=*}" "${pair#*=}"
    done
}
reload_kwin() {
    gdbus call --session -d org.kde.KWin -o /KWin -m org.kde.KWin.reconfigure >/dev/null 2>&1 || true
}
refresh_menu() {
    # Plasma caches icons by name and would keep showing an older denon-remote.svg.
    rm -f "${XDG_CACHE_HOME:-$HOME/.cache}/icon-cache.kcache"
    has kbuildsycoca6 && kbuildsycoca6 >/dev/null 2>&1 || true
    has update-desktop-database && update-desktop-database "$data/applications" >/dev/null 2>&1 || true
    # Only refresh a GTK icon cache that already exists; creating one could hide icons added later.
    if [ -f "$data/icons/hicolor/icon-theme.cache" ] && has gtk-update-icon-cache; then
        gtk-update-icon-cache -q -t "$data/icons/hicolor" >/dev/null 2>&1 || true
    fi
}

remove_old_install() {
    for dir in $old_shares; do rm -rf "$dir"; done
    for file in $old_files; do rm -f "$file"; done
}

case "$1" in
    "" | --autostart | --no-autostart) ;;
    --uninstall)
        stop_app
        rm -rf "$share"
        rm -f "$bin" "$menu" "$icon" "$auto"
        remove_old_install
        if has kwriteconfig6; then
            for name in $rule $old_rules; do delete_rule "$name"; done
            reload_kwin
        fi
        refresh_menu
        echo "DenonRemote has been removed. Your settings were kept."
        exit 0
        ;;
    *)
        sed -n '2,10s/^# \{0,1\}//p' "$0"
        exit 2
        ;;
esac

icons="denon-remote-icon-dark.svg denon-remote-icon-light.svg denon-remote-tray-dark.svg denon-remote-tray-light.svg"
for file in denon_remote.py LICENSE fonts/NotoSans-Regular.ttf fonts/NotoSans-Bold.ttf fonts/OFL.txt art/denon-remote.svg $(for i in $icons; do echo "art/$i"; done) \
        art/icons-dark/theme.svg art/icons-light/theme.svg; do
    if [ ! -f "$src/$file" ]; then
        echo "$file was not found next to install.sh in $src." >&2
        exit 1
    fi
done
if ! python3 -c "from PySide6 import QtDBus, QtNetwork, QtSvg, QtWidgets" 2>/dev/null; then
    echo "PySide6 is missing. Install it with:" >&2
    echo "  sudo apt install python3-pyside6.qtcore python3-pyside6.qtgui python3-pyside6.qtwidgets \\" >&2
    echo "      python3-pyside6.qtnetwork python3-pyside6.qtsvg python3-pyside6.qtdbus" >&2
    exit 1
fi

# Decide on autostart before anything is removed, so an existing choice carries over.
autostart=no
for file in "$auto" $old_autos; do [ -f "$file" ] && autostart=yes; done
[ "$1" = --autostart ] && autostart=yes
[ "$1" = --no-autostart ] && autostart=no

was_running=no
pgrep -f "$running" >/dev/null && was_running=yes
stop_app
remove_old_install

rm -rf "$share"  # drops the files of an install from before the rename
mkdir -p "$share/art" "$(dirname "$bin")" "$(dirname "$menu")" "$(dirname "$icon")"
cp "$src/denon_remote.py" "$src/pyproject.toml" "$share/"  # the title shows the version from pyproject.toml
cp "$src/LICENSE" "$share/"  # the About box shows it
cp -r "$src/fonts" "$share/"  # the app's font, Noto Sans
for i in $icons; do cp "$src/art/$i" "$share/art/"; done
cp -r "$src/art/icons-dark" "$src/art/icons-light" "$share/art/"
if [ -d "$src/art/models" ]; then  # the receiver photos; a copy from GitHub has none
    mkdir -p "$share/art/models"
    for photo in "$src"/art/models/*.png "$src/art/models/denon.svg"; do [ -f "$photo" ] && cp "$photo" "$share/art/models/"; done
fi
cp "$src/art/denon-remote.svg" "$icon"

cat > "$bin" <<EOF
#!/bin/sh
exec python3 "$share/denon_remote.py" "\$@"
EOF
chmod +x "$bin"

cat > "$menu" <<EOF
[Desktop Entry]
Type=Application
Name=DenonRemote
GenericName=AV Receiver Remote
Comment=Remote control for Denon AV receivers
Exec=$bin
Icon=denon-remote
Terminal=false
StartupWMClass=denon-remote
Categories=AudioVideo;Audio;Qt;
Keywords=Denon;HEOS;receiver;amplifier;remote;volume;
EOF

if [ "$autostart" = yes ]; then
    mkdir -p "$(dirname "$auto")"
    cp "$menu" "$auto"
else
    rm -f "$auto"
fi

if has kwriteconfig6 && has kreadconfig6; then
    add_rule
    reload_kwin
fi
refresh_menu

echo "DenonRemote is installed. Find it in the application menu, or run: denon-remote"
if [ "$autostart" = yes ]; then
    echo "It starts automatically when you log in."
fi
if [ "$was_running" = yes ]; then
    setsid "$bin" >/dev/null 2>&1 < /dev/null &
    echo "Restarted the running copy."
fi
