# Architecture of Denon Remote

## About box and updates (1.0.34)

All in `denon_remote.py`, section "about box and updates":

1. `newest_update()` chooses the release from GitHub's list; `install_kind()` tells how this copy was installed.
2. `Updater` holds the state of an update (checking, available, downloading, downloaded, installing, installed) and
   does the network work with Qt's `QNetworkAccessManager`. The Linux install runs `pkexec` with the system's package
   tool (apt-get, dnf, zypper or rpm): PySide6 cannot send PackageKit's 64-bit argument.
3. `AboutBox` and `UpdateWindow` show it; `App` opens them, and they restyle with the remote window's `restyled`
   signal. Their settings (`about`, `update_checked`, `update_skipped`) live in `config.json`.
4. `LICENSE` goes into the program folder of every package; `packaging/extend/package-check.sh` checks it.
