import sys
from pathlib import Path

from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView

FULL_WIDTH = 768
FULL_HEIGHT = 1024
HALF_HEIGHT = 540

full = "--full" in sys.argv
height = FULL_HEIGHT if full else HALF_HEIGHT

app = QGuiApplication([sys.argv[0]])
qml = Path(__file__).parent / "qml" / "main.qml"

view = QQuickView()
view.setResizeMode(QQuickView.SizeRootObjectToView)
view.setSource(QUrl.fromLocalFile(str(qml.resolve())))

view.resize(FULL_WIDTH, height)

root = view.rootObject()

if root is not None:
    root.setProperty("safeX", 0)
    root.setProperty("safeY", 0)
    root.setProperty("safeWidth", FULL_WIDTH)
    root.setProperty("safeHeight", height)
    root.setProperty("layoutState", 3 if full else 2)

view.setTitle(
    "Sensus Radio v0.2.5 - " +
    ("Full screen" if full else "Half screen")
)

view.show()
sys.exit(app.exec())