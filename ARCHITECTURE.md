# Architecture of Denon Remote

## Reaching the receiver after a restart (1.0.49)

All in `denon_remote.py`, section "connection" (decision D-001):

1. `card_address()` reads the receiver's card address from the system's table (`read_arp_table()`, `/proc/net/arp`);
   `App._remember_device()` saves it as `card` in `config.json` after each connection, and `Receiver.card` holds it.
2. `Receiver.connect_now()` starts the timer `ask`; 0.3 s later `Receiver._ask_directly()` calls `ask_directly()` when
   the attempt is still under way, the host is an IPv4 address and the system has no complete entry for it.
3. `ask_directly()` builds the ARP request with `arp_request()` and sends it on the network card whose network holds
   the receiver, through a raw socket. That needs CAP_NET_RAW, which `packaging/postinstall.sh` gives the program in
   the `.deb` and `.rpm` as permitted only; `switch_on_network_right()` makes it effective right before sending, and
   `packaging/extend/package-check.sh` checks that the program holds it. Without it nothing is sent.
4. With that right Linux ignores library paths relative to the program, so `packaging/build_in_container.sh` makes
   every library path of the program folder a full path under `/opt/denon-remote`. The folder therefore runs only
   from there, as installed by the packages.

## About box and updates (1.0.34)

All in `denon_remote.py`, section "about box and updates":

1. `newest_update()` chooses the release from GitHub's list; `install_kind()` tells how this copy was installed.
2. `Updater` holds the state of an update (checking, available, downloading, downloaded, installing, installed) and
   does the network work with Qt's `QNetworkAccessManager`. The Linux install runs `pkexec` with the system's package
   tool (apt-get, dnf, zypper or rpm): PySide6 cannot send PackageKit's 64-bit argument.
3. `AboutBox` and `UpdateWindow` show it; `App` opens them, and they restyle with the remote window's `restyled`
   signal. Their settings (`about`, `update_checked`, `update_skipped`) live in `config.json`.
4. `LICENSE` goes into the program folder of every package; `packaging/extend/package-check.sh` checks it.
