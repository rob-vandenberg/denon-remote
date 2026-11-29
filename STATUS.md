# Status of Denon Remote

Version 0.0.20.

The tray remote works on Linux (X11 and KDE Wayland) and is installed with `install.sh`. It now lives in this project
as `denon_remote.py`, with its icons in `art/`. It runs on PySide6 and makes its own KWin rule on KDE Wayland. It has a "Start at login" setting in the tray menu. Next: `.deb` and `.rpm` packages; Windows 10 and 11 after that.
