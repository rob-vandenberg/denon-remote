"""Makes the Windows icon (.ico) of Denon Remote from art/denon-remote.svg, so there is only one icon to keep.

One PNG per size inside one .ico, as Windows reads them since Vista. packaging/build_windows.ps1 runs it at every build:

    python packaging/make_windows_icon.py art/denon-remote.svg build/windows/denon-remote.ico
"""
import os
import struct
import sys

from PySide6.QtCore import QBuffer, QByteArray, QIODevice
from PySide6.QtGui import QGuiApplication, QImage, QPainter
from PySide6.QtSvg import QSvgRenderer

# --- Version ------------------------------------------------------------
__version__ = "make_windows_icon.py 0.0.30"

# --- Version history ----------------------------------------------------
# v0.0.30: Initial: the .ico of the Windows program and setup, made from art/denon-remote.svg

SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def png_of(renderer: QSvgRenderer, size: int) -> bytes:
    image = QImage(size, size, QImage.Format.Format_ARGB32)
    image.fill(0)
    painter = QPainter(image)
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    renderer.render(painter)
    painter.end()
    data = QByteArray()
    buffer = QBuffer(data)
    buffer.open(QIODevice.OpenModeFlag.WriteOnly)
    if not image.save(buffer, "PNG"):
        raise SystemExit(f"Could not make the {size} px picture")
    buffer.close()
    return bytes(data.data())


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("Use: make_windows_icon.py <icon.svg> <icon.ico>")
    source, target = sys.argv[1], sys.argv[2]
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    application = QGuiApplication(sys.argv[:1])
    renderer = QSvgRenderer(source)
    if not renderer.isValid():
        raise SystemExit(f"{source} is not an SVG Qt can read")
    pictures = [(size, png_of(renderer, size)) for size in SIZES]
    # The .ico header, then one 16-byte entry per picture (0 stands for 256), then the PNGs themselves.
    header = struct.pack("<HHH", 0, 1, len(pictures))
    offset = len(header) + 16 * len(pictures)
    entries, body = b"", b""
    for size, png in pictures:
        side = size if size < 256 else 0
        entries += struct.pack("<BBBBHHII", side, side, 0, 0, 1, 32, len(png), offset)
        body += png
        offset += len(png)
    with open(target, "wb") as handle:
        handle.write(header + entries + body)
    del application
    print(f"{target}: {len(pictures)} sizes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
