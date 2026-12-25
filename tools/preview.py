#!/usr/bin/env python3
"""See and use the app on a PC: its real screen in a window, and the real service (the PC build) behind it, against a
folder that stands in for the unit's drives.

    python build.py host           once, and after changing the service
    python tools/preview.py        [--fresh] [--widget]

  --fresh     forget the sessions and settings of the preview
  --widget    the size of the app's place on the unit's home screen (748 x 397)

Choose "Try the simulation" there, or connect to a real adapter: from a PC in the adapter's Wi-Fi that works as well.
Needs PySide6 (pip install PySide6-Essentials). The stand-in unit is build/preview/unit; a folder UH10 in it is the USB stick."""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.join(HERE, "build", "preview", "unit")
SVC = os.path.join(HERE, "build", "host", "diagsvc.exe")
sys.path.insert(0, HERE)


def main():
    args = sys.argv[1:]
    if not os.path.isfile(SVC):
        sys.exit("build the PC service first: python build.py host")
    if "--fresh" in args:
        shutil.rmtree(ROOT, ignore_errors=True)
    import build
    build.content(os.path.join(ROOT, "HDD3", "Qt", "0x000000D1", "app"))
    for d in ("SD", "UH10"):
        os.makedirs(os.path.join(ROOT, d), exist_ok=True)
    try:
        from PySide6.QtCore import QUrl
        from PySide6.QtGui import QGuiApplication
        from PySide6.QtQuick import QQuickView
    except ImportError:
        sys.exit("the preview needs PySide6: pip install PySide6-Essentials")
    service = subprocess.Popen([SVC, "--root", ROOT], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        app = QGuiApplication(sys.argv[:1])
        view = QQuickView()
        view.setTitle("OpenIHU Diagnostics - preview on a PC")
        view.setResizeMode(QQuickView.ResizeMode.SizeRootObjectToView)
        view.setSource(QUrl.fromLocalFile(os.path.join(HERE, "qml", "main.qml")))
        if view.errors():
            sys.exit("\n".join(e.toString() for e in view.errors()))
        if "--widget" in args:
            view.rootObject().setProperty("layoutState", 3)
            view.resize(748, 397)
        else:
            view.resize(748, 856)
        view.show()
        app.exec()
    finally:
        service.kill()


if __name__ == "__main__":
    main()
