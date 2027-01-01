#!/usr/bin/env python3
"""Focused UI checks for the radio diagnostics overlay. Needs PySide6."""
import os
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QPA_FONTDIR", r"C:\Windows\Fonts")

from PySide6.QtCore import QPoint, QPointF, QUrl, Qt  # noqa: E402
from PySide6.QtGui import QGuiApplication  # noqa: E402
from PySide6.QtQuick import QQuickView  # noqa: E402
from PySide6.QtTest import QTest  # noqa: E402

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(HERE, "qml", "main.qml")


def descendants(item):
    yield item
    for child in item.childItems():
        yield from descendants(child)


class RadioScreenTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QGuiApplication.instance() or QGuiApplication([])

    def setUp(self):
        self.view = QQuickView()
        self.view.setSource(QUrl.fromLocalFile(QML))
        self.assertFalse(self.view.errors(), [e.toString() for e in self.view.errors()])
        self.view.resize(768, 1024)
        self.view.show()
        self.app.processEvents()
        self.root = self.view.rootObject()
        for key, value in dict(safeX=10, safeY=84, safeWidth=748, safeHeight=540).items():
            self.root.setProperty(key, value)
        self.app.processEvents()

    def tearDown(self):
        self.view.close()

    def test_settings_button_opens_diagnostics(self):
        button = next(
            item for item in descendants(self.root)
            if item.objectName() == "diagnosticsButton"
        )
        point = button.mapToScene(QPointF(button.width() / 2, button.height() / 2))
        QTest.mouseClick(
            self.view,
            Qt.MouseButton.LeftButton,
            Qt.KeyboardModifier.NoModifier,
            QPoint(round(point.x()), round(point.y())),
        )
        self.app.processEvents()
        self.assertTrue(self.root.property("diagnosticsOpen"))

    def test_diagnostics_actions_are_below_the_header(self):
        self.root.setProperty("diagnosticsOpen", True)
        self.app.processEvents()
        controls = {
            item.objectName(): item
            for item in descendants(self.root)
            if item.objectName() in (
                "diagnosticsTitle",
                "diagnosticsRetryButton",
                "diagnosticsBackButton",
            )
        }
        self.assertEqual(len(controls), 3)
        title_y = controls["diagnosticsTitle"].mapToScene(
            QPointF(0, controls["diagnosticsTitle"].height())
        ).y()
        for name in ("diagnosticsRetryButton", "diagnosticsBackButton"):
            button_y = controls[name].mapToScene(QPointF(0, 0)).y()
            self.assertGreater(button_y, title_y)

    def test_playlist_url_editor_uses_spappstore_keyboard(self):
        self.root.setProperty("diagnosticsOpen", True)
        self.app.processEvents()
        edit = next(
            item for item in descendants(self.root)
            if item.objectName() == "editPlaylistUrlButton"
        )
        point = edit.mapToScene(QPointF(edit.width() / 2, edit.height() / 2))
        QTest.mouseClick(
            self.view,
            Qt.MouseButton.LeftButton,
            Qt.KeyboardModifier.NoModifier,
            QPoint(round(point.x()), round(point.y())),
        )
        self.app.processEvents()
        keyboard = next(
            item for item in descendants(self.root)
            if item.objectName() == "playlistUrlKeyboard"
        )
        self.assertTrue(keyboard.isVisible())
        for key_name in ("urlKey_https://", "urlKey_a"):
            key = next(
                item for item in descendants(keyboard)
                if item.objectName() == key_name
            )
            point = key.mapToScene(QPointF(key.width() / 2, key.height() / 2))
            QTest.mouseClick(
                self.view,
                Qt.MouseButton.LeftButton,
                Qt.KeyboardModifier.NoModifier,
                QPoint(round(point.x()), round(point.y())),
            )
            self.app.processEvents()
        self.assertEqual(keyboard.property("text"), "https://a")

    def test_tile_diagnostics_can_scroll(self):
        self.root.setProperty("diagnosticsOpen", True)
        self.app.processEvents()
        scroll = next(
            item for item in descendants(self.root)
            if item.objectName() == "diagnosticsScroll"
        )
        self.assertEqual(round(scroll.height()), 540)
        self.assertGreater(scroll.property("contentHeight"), scroll.height())

        start = QPoint(680, 590)
        end = QPoint(680, 160)
        QTest.mouseEvent(
            QTest.MouseAction.MousePress, self.view, Qt.MouseButton.LeftButton,
            Qt.KeyboardModifier.NoModifier, start, 10,
        )
        for y in (500, 400, 300, 220, 160):
            QTest.mouseEvent(
                QTest.MouseAction.MouseMove, self.view, Qt.MouseButton.NoButton,
                Qt.KeyboardModifier.NoModifier, QPoint(680, y), 40,
            )
        QTest.mouseEvent(
            QTest.MouseAction.MouseRelease, self.view, Qt.MouseButton.LeftButton,
            Qt.KeyboardModifier.NoModifier, end, 10,
        )
        self.app.processEvents()
        self.assertGreater(scroll.property("contentY"), 0)

    def test_audio_test_requires_manual_safety_confirmation(self):
        self.assertEqual(self.root.property("audioTestState"), "idle")
        self.assertFalse(self.root.property("audioTestConfirmed"))
        self.root.setProperty("diagnosticsOpen", True)
        self.app.processEvents()
        controls = {
            item.objectName(): item
            for item in descendants(self.root)
            if item.objectName() in (
                "audioTestButton", "audioTestConfirmation"
            )
        }
        self.assertIn("audioTestButton", controls)
        self.assertIn("audioTestConfirmation", controls)
        self.assertFalse(controls["audioTestButton"].property("enabled"))
        self.root.setProperty("audioTestConfirmed", True)
        self.app.processEvents()
        self.assertTrue(controls["audioTestButton"].property("enabled"))


if __name__ == "__main__":
    unittest.main()
