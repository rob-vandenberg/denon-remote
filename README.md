# Denon Remote

> **Denon Remote is now called [Chrono Remote for Denon](https://github.com/rob-vandenberg/chrono-remote-for-denon).**
> New versions appear there. Version 2.0.58 is the last Denon Remote; its update check offers you the new program, which
> takes over your settings.

Denon Remote is a remote control for Denon AV receivers that lives in the system tray. It talks to the receiver over
your network: power, volume, mute, inputs, sound modes, Quick Select and zones. Everything it shows, the names of the
inputs included, comes from the receiver itself; you type nothing in.

It runs on Linux and on Windows 10 and 11, in a dark or a light theme, and scales from 50% to 200%.

![The remote window (dark theme)](images/readme/main-window-dark.png)

*The remote window, dark theme. The receiver in these pictures is a stand-in.*

![The remote window (light theme)](images/readme/main-window-light.png)

*The same window in the light theme.*

![All zones and inputs (dark theme)](images/readme/inputs-dark.png)

*The second page: every zone and every input.*

## What it does

1. **Finds the receiver by itself** on your network, and keeps following it when it gets a new address. Only the
   receiver it knows is followed, never another Denon on the same network. You can also type its address
   (Receiver address… in the tray menu, or the gear in the bottom bar).
2. **The tray icon:** a left click shows or hides the remote, a middle click mutes, a right click opens the quick
   menu: Power, Mute, the inputs, the sound modes, Quick Select 1 to 4, Display dimmer, Start at login, Receiver
   address…, About… and Quit. The tooltip shows the input, the volume and the sound mode.
3. **The remote window:** power and mute, the receiver's model, the inputs as tiles with the receiver's own names,
   the volume slider (in dB when the receiver uses dB, up to the receiver's own limit), the menu keys and the Setup
   menu.
4. **Sound modes:** Movie, Music, Game and Pure with one click, and the receiver's full list for the current input
   right of the arrow keys, with the active mode lit.
5. **Zones:** Zone 2, when the receiver has it, with its own power, input and volume.
6. **Theme and size:** the theme button switches between dark and light at once; without a choice the window follows
   your desktop. The size button scales the whole window from 50% to 200%, as far as it
   fits on your screen, and the window moves up or aside when a part would be off the screen (on
   Wayland only KDE allows that). Ctrl++ and Ctrl+- change the size too, and Ctrl+0 sets it to 100%. Both are
   remembered.
7. **One copy at a time:** starting it again brings the running copy's window to the front.
8. **Start at login**, if you want it, from the tray menu.
9. **Updates itself:** it finds a newer version on GitHub, downloads it, checks it against GitHub's SHA-256
   fingerprint and installs it, after you agree.

## Installing

Download the package for your system from the
[releases page](https://github.com/rob-vandenberg/denon-remote/releases):

| System | Package |
|---|---|
| Debian, Ubuntu, Linux Mint and others | `denon-remote-<version>-amd64.deb` |
| Fedora, openSUSE and others | `denon-remote-<version>-x86_64.rpm` |
| Windows 10 and 11 | `denon-remote-<version>-x64-setup.exe` |

Open the package with your software installer, or install it from a terminal, for example:

```bash
sudo apt install ./denon-remote-2.0.58-amd64.deb
```

```bash
sudo dnf install ./denon-remote-2.0.58-x86_64.rpm
```

On Windows, run the setup; it installs for all users or for you alone, with a Start menu entry and an uninstaller.

The packages bring their own Qt, so nothing else needs to be installed. They install over an older version, which was
written in Python; your settings stay.

## Updates

Denon Remote looks for a newer version on GitHub by itself once a day, and whenever you click **Check for update** in
the About box (F1 in the remote window, or About… in the tray menu).

![An update is available (light theme)](images/readme/update-available-light.png)

*An update is offered.*

1. **Download** saves the new package in your Downloads folder, shows its progress and can be stopped. The file is
   checked against GitHub's SHA-256 fingerprint; a file that does not match is thrown away.
2. **Install** hands the package to your system's package tool, which asks for your password. On Windows the program
   closes and the setup installs the new version.
3. **Restart** closes the program and starts the new version. **Close** closes only the window; the new version
   runs the next time you start the program.
4. **Skip this update** stops the daily check from offering this version again.

The requests to GitHub carry only the program's name and version. A copy that was not installed from a package
cannot update itself, and says so.

![The About box (dark theme)](images/readme/about-dark.png)

*The About box, dark theme.*

## Building from source

You need a C++20 compiler, CMake 3.21 or newer, Ninja and Qt 6.8 or newer with its SVG module; on Linux
also pkg-config and the development files of libxcb.

```bash
cmake -S . -B build -G Ninja
```

```bash
cmake --build build
```

```bash
./build/denon-remote --show
```

The tests drive the real window against a stand-in receiver:

```bash
ctest --test-dir build --output-on-failure
```

The photos of the receivers are in the packages, not in this repository; without them the window shows the logo.

## Licence

Copyright © 2026 Rob Vandenberg.

Denon Remote is free software under the
[GNU Affero General Public License, version 3](LICENSE).
