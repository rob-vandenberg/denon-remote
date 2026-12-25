# Development log of Denon Remote

Append-only: one entry per finished task.

## 2026-12-24, 2.0.52: the program in C++

The Python version 1.0.51 was converted 1-on-1 to C++20 and Qt 6: the receiver link, the state, the remote window, the
tray, the About box, the updates, the start and the settings, the packages for Linux and Windows, and the tests. The
windows of both versions were drawn against the same stand-in receiver, in both themes and at two sizes: they are the
same to the pixel, but for the version number. The tests pass on Linux and on Windows, and the window's place was kept
in a virtual KDE Wayland session. Faults of the Python version that are gone:

1. On KDE Wayland a window partly left of the screen keeps its place (KDE's settings tool took "-5,10" for an option).
2. On KDE Wayland an open About box, update window or address dialog no longer changes the remote's stored place.
3. On Windows a left click on the tray icon hides the remote, though the click itself takes the focus from it.
4. A left click on the tray icon brings back a minimised remote.
5. On Windows the tray icon follows a change of the taskbar's theme alone.
6. On openSUSE an update can be installed: its package tool refused the unsigned package.
7. The second page shows more than twelve inputs: the wheel scrolls to the further ones.
8. A download that loses its connection says that it did not complete, not that it was stopped.
9. The remote's place is also kept when the computer is shut down with the window open.
10. OK on an unchanged receiver address no longer makes the program forget the receiver.
11. The interface size changes when the mouse button is released, also after a press on the slider's track.
12. The Windows setup can close the program with the About box open beside the remote.
13. The requests to GitHub no longer carry the language of the person's system.

## 2026-12-24, 2.0.53: the interface size fits on the screen

The size slider stops at the largest size at which the remote with its title bar fits on its screen, without the
taskbar. A remembered size that does not fit opens at the largest that does, and stays remembered for a larger screen.
On X11 and Windows Qt tells the free part of the screen; on KDE Wayland KWin tells it, through the script that reports
the window's place; on other Wayland desktops, and on X11 with several screens, nobody tells it, and 48 pixels are kept
free for the bar. Tried in a virtual KDE session on Wayland and on X11.

## 2026-12-24, 2.0.54: the window moves back onto the screen

After a change of the interface size, and when the window opens, it is moved just far enough to be completely visible,
without the taskbar covering it. A window that is completely visible already, also across two screens, stays. On X11 and
Windows the program moves it; on KDE Wayland the KWin script that reports the window's place does. Other Wayland
desktops let no program move its window. With several screens on X11 Qt does not tell where the panels are, so
`free_place` reads them from X11 itself (libxcb, which Qt on X11 needs too); the size limit uses this as well. Tried in
a virtual KDE session, on X11 with one and two screens and on Wayland.

This is the first release of the C++ version: its history was joined to the Python version's in the same repository.

## 2026-12-24, 2.0.55: keys for the interface size

Ctrl++ (also Ctrl+=) and Ctrl+- change the interface size by 5%, and Ctrl+0 sets it to 100%, or to the largest size that
fits; 100% is remembered then. On KDE Wayland KWin is asked first how much room the screen has, as when the slider opens.

## 2026-12-24, 2.0.56: the photo of the AVR-X3500H

The owner added a front photo of the AVR-X3500H to `art/models/`; the program finds it by its name, without a code change.

## 2026-12-24, 2.0.57: a sharper photo of the AVR-X3500H

The owner replaced the photo of the AVR-X3500H in `art/models/` by a larger, sharper one; no code change.

## 2026-12-25, 2.0.58: the last version, which offers Chrono Remote for Denon

The update check first looks for a newer Denon Remote, as before. When there is none, it looks at the releases of Chrono
Remote for Denon, the program that goes on under a new name, and offers its newest version with the same window. Restart
starts the new program. A skipped version of the one program never hides a version of the other.
