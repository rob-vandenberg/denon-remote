# Architecture of Denon Remote

C++20 and Qt 6. Everything but `main()` is a library (`src/CMakeLists.txt`), so the tests run the same code.

## The parts

1. `src/core/` knows no window:
   1. `protocol`: the words of the Denon control protocol. `receiver`: the TCP link, which reconnects by itself, paces
      the commands and lets a newer volume replace a waiting one. `discovery`: the network search (SSDP).
      `device_info`: the receiver's info page.
   2. `state`: what the receiver last said (`state_messages.cpp`) and the commands (`state_commands.cpp`). A sound mode
      is reached by its direct command, else by steps; after every step the receiver's list says where it is.
   3. `config`: `config.json`, the same file as the Python version's; unknown keys are kept. `autostart`,
      `running_copy` (one copy at a time, shared with the Python version), `command_line`, `model_picture`.
   4. `releases` chooses the update, `updater` checks, downloads (`updater_download.cpp`) and installs
      (`updater_install.cpp`), `install_kind` tells how this copy was installed.
2. `src/ui/`:
   1. `remote_window`: the window; building it (`_build`), its flyouts and menus (`_flyouts`), what it shows
      (`_refresh`), its size and place within the screen (`_size`, with `free_place` for the screen without its panels). It is built again for another size or theme (`theme`,
      `icons`).
   2. `tray`, `about_box`, `update_window`, with the dialogs' look in `dialog_look`.
   3. `taskbar_theme` reports a change of the Windows taskbar's own theme.
   4. `position_saver` keeps the window's place; on KDE Wayland through a KWin script and `kwin_rule`; the same script moves
      the window onto the screen.
   5. `application` owns all of it, in the order of its members: the windows go before what they show.
3. `src/app/main.cpp`: the start. `src/tools/icon_maker.cpp`: the Windows icon, made at every build.
4. `tests/`: a stand-in receiver and six test programs. They use no real screen and settings in a temporary folder.

The program reads `art/`, `fonts/` and `LICENSE` beside itself (`cmake/program_files.cmake`).

## Reaching the receiver after a restart (decision D-001)

1. After each connection `Application::rememberDevice()` saves the card address the receiver answers from (`card`).
2. 0.3 s after a connection attempt starts, `Receiver::shouldAskDirectly()` decides, and `arp::askDirectly()` sends one
   ARP request to that card. It needs CAP_NET_RAW, which `packaging/postinstall.sh` gives as permitted only and
   `arp::switchOnNetworkRight()` makes effective.
3. With that right Linux ignores library paths relative to the program, so `packaging/builder/build_in_container.sh`
   makes every library path a full path under `/opt/denon-remote`: the program folder runs only from there.

## The packages

`packaging/nfpm.yaml` makes the `.deb` and `.rpm` from the program folder built in `packaging/builder/`;
`packaging/denon-remote.iss` makes the Windows setup. Both carry the names and the identity of the Python version, so
they install over it; the setup first takes away that version's libraries. `packaging/extend/` holds the checks.
