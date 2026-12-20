# Development log of Denon Remote

Append-only: one entry per finished task.

## 2026-11-29, 0.0.17: the app joins the project

The existing app was copied in and renamed to `denon_remote.py`, with version 0.0.17 in the file and in
`pyproject.toml`. Its icons moved to `art/denon-remote.svg` and `art/denon-remote-tray.svg` and are loaded from there;
`tests/test_app.py` and `install.sh` follow the new names. `REQUIREMENTS.md` was written from what the app does.

## 2026-11-29, 0.0.18: PySide6

`denon_remote.py` moved from PyQt6 to PySide6 (imports, `Signal`, `Slot`, `ClassInfo`); nothing the user sees changed.
`install.sh` checks for PySide6 and names the apt packages. The tests run in `.venv/` with PySide6 6.12. Two test
faults came out: PySide6's `QTest.qWait` keeps Python's lock for the whole wait, which froze the fake receiver, so
`spin()` now waits in an event loop; and a push from the test could mix with a reply from the fake's own thread on
the same connection, so the fake writes each reply under a lock.

## 2026-11-29, 0.0.19: the app makes its own KWin rule

On KDE Wayland the app creates the window rule `denonremote-position` in `kwinrulesrc` when it is missing (the same
rule `install.sh` makes) and asks KWin to reload, so an install from a package also keeps the window position. Other
rules are kept; the rule is made only once. Tested against a temporary config folder.

## 2026-11-29, 0.0.20: Start at login

The tray menu has a tick-box "Start at login", off by default. Ticked, it writes `~/.config/autostart/denonremote.desktop`
(a copy of the menu entry, or a small entry that starts this same copy when there is no menu entry); unticked, it
removes it, together with an old `denremote.desktop` from the earlier name. The tick shows whether such a file
exists, so an autostart set by `install.sh` shows ticked. When the file cannot be written, the tray shows why.

## 2026-11-29, 0.0.21–0.0.22: the .deb and .rpm

`packaging/` holds the Linux build, adapted from chrono-mail: Nuitka 4.2.2 compiles `denon_remote.py` with PySide6
6.12.0 and the icons in an Ubuntu 22.04 container (podman); nFPM makes `dist/denon-remote_<version>_amd64.deb` and
`_x86_64.rpm`. A private release script in the project root commits open changes, builds both packages and starts
each in a bare Ubuntu 22.04 and Fedora 43 container. 0.0.22: the first build failed because Nuitka comes as source;
every package is now kept as a wheel. The packages were built and the unpacked program started headless.

## 2026-11-29, 0.0.23: the version in the title bar

The remote window's title bar shows "Denon Remote <version>", the version read from `pyproject.toml`, which now also
goes into the program folder of the packages and into the copy `install.sh` installs. The application display name
is the same text, so Qt adds nothing after it; the "Receiver address" dialog carries the same title.

## 2026-11-29, 0.0.24: the sound modes as a list

The receiver's sound modes for the current input are plain lines right of the arrow cross, as in the owner's
mockup: a click selects that mode, the active one is lit in the app's blue, a longer list scrolls with the wheel. The current mode is named
above the list as plain text, also a mode the list does not hold (Pure Direct); the lit line scrolls into view. The
drop-down under Movie, Music, Game and Pure is gone; the tray menu keeps its "Sound mode" submenu. A style rule for the
list's lines (`::item` with a height or padding) hides the lit line, so the line height is set in code. The private
release script now raises the version by one before its commit when code changed and the version was not raised yet.

## 2026-11-29, 0.0.25: a quieter sound mode list

The list and the mode name above it start right after the arrow cross (x 200). No blue bar any more: the other modes
are light grey, the active one white with a small white dot in front; every line keeps room for the dot, so the names
stay in line. A line under the mouse turns white.

## 2026-11-29, 0.0.26: the sound mode list as in the owner's mockup

Measured against Quick Select 1 in the owner's mockup: the list moved 38 px right (dot at x 241, names at x 255) and
7 px up (its first line level with the top of Quick Select 1). The line above it that named the current mode is gone,
at the owner's word; a mode the receiver's list does not hold (Pure Direct) is then named nowhere on the page.

## 2026-11-29, 0.0.27: one name, denon-remote

The title bar showed an icon without the white square: on X11 KWin drew the icon it found under the window's desktop
file name `denonremote`, not the icon the window carries (which was right). The app id, the menu entry, the icon, the
window class, the autostart entry, the KWin rule, the lock file and the settings folder are now named `denon-remote`
(D-Bus: `org.denon_remote`). The settings, the autostart entry and the KWin rule (with its position) of the old name
are taken over; the packages and `install.sh` install the new names and drop the old ones. Only the two icons the app
uses go into the program folder.

## 2026-11-29, 0.0.28: interface size

A new icon left in the bottom bar (x 332) opens a flyout like the volume flyout: a slider from 50% to 200% in steps of
5%, with the percentage. Every design pixel of the window (positions, sizes, text, icons, line height, both flyouts)
goes through one factor, so the measured design keeps its proportions. While dragging only the percentage changes;
on release (or a click on the track, a wheel notch, Left or Right) the window is built again at the new size, on the
same page and zone, with the flyout open again. The size is saved as "size" in config.json.

## 2026-11-29, 0.0.29: the window shows all its parts after a size change

After a size change only the bottom bar showed, also after hiding to the tray and showing again: parts made inside a
window that is already shown stay hidden in Qt until they are shown themselves. They are now shown right after they
are built; a test checks that no part of the window is hidden after a size change.

## 2026-11-29, 0.0.30: Windows 10 and 11

Denon Remote runs on Windows. D-Bus and KWin are used on Linux only; on Windows the window stores and restores its own
position (as on X11), the settings are in `%APPDATA%\denon-remote`, "Start at login" is the value "Denon Remote" in
the user's Run key (the uninstaller removes it), and the lock file is in the temp folder (Qt names the home folder as
its runtime folder on Windows). Qt gets `-nograb` on every platform (L-10). `packaging/build_windows.ps1` makes the
program folder with Nuitka 4.2.2 and PySide6 6.12.0, its `.ico` from `art/denon-remote.svg`
(`packaging/make_windows_icon.py`), and the setup with Inno Setup 6 (`packaging/denon-remote.iss`). The Windows twin
is `C:\Python\denon-remote` on DEVELOPMENT; the tests pass there and on Linux. The buttons of the "Receiver address…" dialog
have room again (they took the tile style of the window), and the claim that the receiver accepts only one
connection is gone (both copies were connected at once).

## 2026-11-29, 0.0.31: a second start brings the running copy forward

The running copy listens on a local channel of its own (Qt's QLocalServer, one name per user). A second start finds
the lock taken, sends "show" on that channel and quits; the running copy shows its window in front, also from the
tray or minimised. On Windows Qt writes to the channel in the background, so the second start waits (at most 1 s)
until the message has gone out before it quits.

## 2026-11-30, 0.0.32: the icons follow the dark or light theme

`art/` holds five icons. `denon-remote.svg` stays the Start menu icon (Linux menu entry, Windows `.ico`). The window
shows `denon-remote-icon-dark.svg` or `-light.svg`, the tray `denon-remote-tray-dark.svg` or `-light.svg`, chosen by
Qt's colour scheme (the window colour's brightness when Qt does not know it); on Windows the tray follows the
taskbar's own theme (`SystemUsesLightTheme`). Both change when Qt reports a new colour scheme. The packages, the
Windows setup and `install.sh` carry the four new files instead of the old `denon-remote-tray.svg`.

## 2026-12-01, 0.0.33: dark and light theme, icons as files

The 29 icon shapes left `denon_remote.py` for SVG files in `art/icons-dark/` and `art/icons-light/` (one per icon
and theme, in the theme's icon colour; the app swaps that colour where it needs another). A light colour set
(`LIGHT`) stands next to the dark one (`DARK`), including the colours that were white in the code. A new button left
of the interface size icon (`theme.svg`, drawn by the owner) switches the window between the two at once; the
window is built again as after a size change. The choice is saved as `"theme"` in `config.json`; without it the
window follows the desktop. The tray keeps following the desktop. The packages, the Windows setup and `install.sh`
carry both folders.

## 2026-12-07, 1.0.34: GitHub, About box and updates

The project is on GitHub (`rob-vandenberg/denon-remote`), with a README in Chrono IP Scanner's style and pictures of
both themes in `images/readme/`. F1 and About… in the tray menu open an About box copied from Chrono IP Scanner's:
icon, name and version, copyright, repository link, the licence, Check for update and Close. The update works as
Chrono IP Scanner's (GitHub releases, the install kind's file, SHA-256 fingerprint, Download, Skip, Install,
Restart), with a daily automatic check. On Linux the install runs the package tool through `pkexec`, because PySide6
cannot send PackageKit's 64-bit argument. `LICENSE` goes into every program folder. Tests: `tests/test_update.py`.

## 2026-12-07, 1.0.35: package names with hyphens

The packages are named as the delivery scripts expect: `denon-remote-<version>-amd64.deb`,
`denon-remote-<version>-x86_64.rpm` and `denon-remote-<version>-x64-setup.exe`. The update looks for these names; the
README and the requirements name them.

## 2026-12-07, 1.0.36: the About box looks as Chrono IP Scanner's

The About box and the update window were hand-styled and did not look like Chrono IP Scanner's (the owner's
screenshots). They are now dialogs in Qt's Fusion style with Chrono IP Scanner's dark and light colours and the system
font at the interface size, as Chrono IP Scanner builds them; Check for update is the default button. Qt no longer
adds "Denon Remote <version>" to window titles: the app sets no display name, as Chrono IP Scanner.

## 2026-12-07, 1.0.37: Restart and Quit always end the app

After Restart at the end of an update the dialog stayed and the app kept running (the owner). Qt's
`QApplication.quit()` first asks every visible window to close and gives up when one refuses; the remote window always
refuses (closing hides it to the tray), and with a dialog open Qt could ask it first. Quitting now uses
`QApplication.exit(0)`, which no window can refuse; the position is still saved first and the new version still
starts after a Restart. The tray menu's Quit had the same weakness and is fixed with it.

## 2026-12-07, 1.0.38: the lines beside the About box icon are as tall as the icon

As in Chrono Vault's About box (the owner's screenshot): the name lines up with the top of the icon and the link with
its bottom, the gaps between the three lines take up the rest, at every interface size; when the system font makes
the lines taller than the icon, the icon grows with them. Each dialog now owns its Fusion style, so a second dialog
never uses a style deleted with the first.

## 2026-12-07, 1.0.39: room between the About box's icon and the licence

The About box had Fusion's 6 pixels between the icon's row and the licence; Chrono Vault's has 12 (the owner). The
About box now keeps 12 pixels between its parts at the interface size; the buttons keep their 24 pixels above. The three lines sit in a column held at the icon's height, with
elastic gaps between them, so a window too small for its interface size never squeezes them.

## 2026-12-07, 1.0.40: the receiver address dialog is readable on Windows

On Windows the question "Receiver IP address or hostname:" was invisible (the owner's screenshots). The dialog was a
child of the remote window, whose style sheet made its label white, while Windows drew the dialog light grey. The
dialog now has no parent and the About box's look (Fusion, Chrono IP Scanner's colours, the system font at the
interface size); it opens centred over the remote window and blocks the app until answered, as before.

## 2026-12-07, 1.0.41: the About box shows only the licence; 16 pixels around the icon's row

The owner: the licence field held an extra first line ("Denon Remote <version>: GNU Affero General Public License,
version 3"), and the gaps right of the icon and below its row must be 16 pixels at 100%. `LICENSE` itself now has one
line per paragraph (no line breaks inside sentences; every word unchanged; the title lines and the sample notice keep
their own lines), and the About box shows the file exactly as it is, wrapping with the field's width. Both gaps are
16 pixels at the interface size.

## 2026-12-07, 1.0.42: the About box follows the chrono application requirements

The owner's new About box specifications (section 6.1 of the chrono application requirements): 18 pixels of margin
and between the parts, an 80-pixel icon, 11 pt text with the name bold at 1.4 times, the licence field 629 × 302 with
12 pixels inside its border and an 18-pixel scroll bar outside it (6 pixels beside it, always shown, with arrows),
Check for update 150 × 36 with its answer 16 pixels after it in a 360-pixel column, Close 100 × 36 and the default
button, a first and smallest window of 689 × 496, and the mandatory dark and light colours. Home and End go to the
start and the end of the licence. Sizes are at 100% and grow with the interface size.

## 2026-12-07, 1.0.43: Noto Sans

All chrono programs use Noto Sans and carry it in their package (the owner; chrono application requirements 8.1).
`fonts/` holds NotoSans-Regular.ttf, NotoSans-Bold.ttf and the SIL Open Font License (OFL.txt), copied from
chrono-ip-scanner. The app loads them at start and makes Noto Sans the font of every window at the system's size; the
.deb, .rpm, Windows setup and `install.sh` carry the folder, and the package checks look for it.

## 1.0.45 (2026-12-08): The application icon in the window

The window and the About box show `art/denon-remote.svg`, the application icon, in both themes (G-51, the owner, 8 December 2026); the tray keeps its dark and light icons. Both builds carry the file into the program folder.

## 2026-12-08, 1.0.46: a photo of the receiver beside the model name

The owner's screenshot marked the empty place right of the model name, between it and Option and Info; the photo of
the recognised receiver now shows there (about 221 × 67 design pixels, measured from his screenshot taken at about
106%), as high as its place, centred, at every interface size. The photos are the owner's PNGs in `art/models/`
(640 pixels wide, named after the models); `art/models/` is in `.gitignore`, the packages carry the PNGs only. The
photo is found by the model number, by the owner's rules: case and punctuation do not count, the letters after the
number do not count, the three letters in front count only between photos of the same number. `push.sh` already
sends the whole `art` folder to the Windows twin, so `delivery.conf` needed no `TWIN_EXTRA` (it would have sent the
folder twice).

## 2026-12-09, 1.0.47: the DENON logo when the model has no photo

The owner added `art/models/denon.svg` (the DENON letters in a strip across a 128 × 128 canvas, grey #808080) and
asked for it when the model is not among the photos, looking good in both themes. The app draws the letters only
(cropped from the canvas), as large as fit the photo's place (about 221 × 52 at 100%), recoloured to the theme's dim
text colour (#9aa1a7 dark, #6b7177 light); a theme switch rebuilds the window and so the logo. While searching the
place stays empty. Both builds, `install.sh` and the package check carry the file.

## 2026-12-09, 1.0.48: every part of the dialogs in our theme's colours

The owner's screenshot (Windows, light desktop, the app's dark theme): "You have the newest version" was black in the
dark About box. Cause: the dialogs set our palette on the window only; the About box's style sheet stops a window's
palette from reaching its parts, so plain lines took Qt's colours, which follow the desktop. Now every part of the
About box, the update window and the address dialog gets our theme's palette by name, and the dialogs' buttons carry
no desktop icons. `tests/test_update.py` checks it with Qt's colours set to the other theme.

## 2026-12-11, 1.0.49: the receiver is found at once after a restart (Linux)

After a restart of the computer the app could not reach the receiver for one to several minutes. Measured: the
receiver answers no broadcast ARP lookup (nor SSDP or mDNS), on or in standby, from wired and Wi-Fi machines alike; a
computer finds it only when the receiver itself checks its entry for that computer. A lookup sent straight to the
receiver's card address is answered at once. The app now remembers that card address (`card` in the settings) and,
0.3 s after a connection attempt while the system has not found the receiver, sends that direct lookup. It needs
CAP_NET_RAW: the packages give it to the program (`packaging/postinstall.sh`). With the right the first build crashed
(Linux's secure mode ignores `$ORIGIN` library paths and loaded the system's Python and Qt), so the build makes every
library path a full path under `/opt/denon-remote`. Decision D-001; tests in `tests/test_direct_question.py`.

## 2026-12-11, 1.0.50: the program starts also where the network right is not available

`build.sh` stopped 1.0.49 in its Ubuntu test container: the program, holding CAP_NET_RAW as effective, could not
even be started there (exit 126), because Linux refuses to start a program whose effective right the environment does
not allow. The packages now give the right as permitted only (`cap_net_raw+p`), and the app makes it effective itself
right before it asks the receiver directly (`switch_on_network_right()`, through `ctypes`). 1.0.49 is tagged and
pushed but was never released.

## 2026-12-20, 1.0.51: Dolby Surround is selected with its own command

Tested on the AVC-X3900H with a stereo signal: `MSDOLBY DIGITAL` switches straight to Dolby Surround (reported as
`MSDOLBY AUDIO-DSUR`). Without effect: `MSDOLBY SURROUND`, `MSDOLBY AUDIO-DSUR`, `MSVIRTUAL`, `MSVIRTUAL:X`,
`MSVIRTUAL X`, `MSDTS VIRTUAL:X`, `MSDTS:X`. DTS Virtual:X is reported as `MSVIRTUAL:X` but accepts no command, so
it stays reached by stepping, as do the Dolby entries of other signals ("Dolby Atmos/DSurr" with Dolby Digital Plus,
not tested). `MODE_COMMANDS` holds "Dolby Surround": "DOLBY DIGITAL".
