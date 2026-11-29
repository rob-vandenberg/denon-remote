# Development log of Denon Remote

Append-only: one entry per finished task.

## 2026-11-29, 0.0.17: the app joins the project

The existing app was copied in and renamed to `denon_remote.py`, with version 0.0.17 in the file and in
`pyproject.toml`. Its icons moved to `art/denon-remote.svg` and `art/denon-remote-tray.svg` and are loaded from there;
`tests/test_app.py` and `install.sh` follow the new names. `REQUIREMENTS.md` was written from what the app does.
