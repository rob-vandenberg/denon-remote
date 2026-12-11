# Status of Denon Remote

Version 1.0.49.

The tray remote works on Linux (X11 and Wayland) and on Windows 10 and 11, in a dark and a light theme. It is
published on GitHub, with `.deb`, `.rpm` and Windows setup packages on the releases page. F1 and About… in the tray
menu open the About box, whose Check for update finds, downloads, checks and installs a newer version; the app also
looks for one daily by itself. Beside the model name the window shows a photo of the recognised receiver, for the models
with a photo in `art/models/`, and the DENON logo for the others.

On Linux the app finds the receiver at once after a restart of the computer, also when the receiver ignores the
system's broadcast lookup: it asks the receiver directly at its remembered network card address (D-001).
