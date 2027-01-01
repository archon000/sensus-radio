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

    def test_playback_control_stays_separate_from_playlist(self):
        controls = {
            item.objectName(): item
            for item in descendants(self.root)
            if item.objectName() in (
                "radioPanel",
                "previousStationButton",
                "playbackToggleButton",
                "playbackToggleLabel",
                "nextStationButton",
                "stationList",
            )
        }
        self.assertEqual(len(controls), 6)
        button = controls["playbackToggleButton"]
        playlist = controls["stationList"]
        button_point = button.mapToScene(QPointF(0, 0))
        playlist_point = playlist.mapToScene(QPointF(0, 0))
        panel_point = controls["radioPanel"].mapToScene(QPointF(0, 0))
        previous_point = controls["previousStationButton"].mapToScene(
            QPointF(0, 0)
        )
        next_point = controls["nextStationButton"].mapToScene(QPointF(0, 0))
        self.assertEqual(button_point.y(), previous_point.y())
        self.assertEqual(button_point.y(), next_point.y())
        self.assertLessEqual(button_point.x() + button.width(),
                             playlist_point.x())
        self.assertLessEqual(
            button_point.y() + button.height(),
            panel_point.y() + controls["radioPanel"].height(),
        )
        self.assertEqual(
            controls["playbackToggleLabel"].property("text"),
            "Play",
        )
        self.root.setProperty("playbackState", "streaming")
        self.app.processEvents()
        self.assertEqual(
            controls["playbackToggleLabel"].property("text"),
            "Stop",
        )

    def test_channel_art_is_used_in_current_station_and_playlist(self):
        logo = QUrl.fromLocalFile(
            os.path.join(HERE, "assets", "icon.png")
        ).toString()
        self.root.setProperty("stations", ["Test station"])
        self.root.setProperty("stationUrls", ["https://example.com/stream"])
        self.root.setProperty("stationLogos", [logo])
        self.root.setProperty("selected", 0)
        self.app.processEvents()

        images = [
            item for item in descendants(self.root)
            if item.objectName() in ("currentStationLogo", "stationLogo")
        ]
        self.assertGreaterEqual(len(images), 2)
        for image in images:
            self.assertTrue(image.property("visible"))
            self.assertEqual(image.property("source").toString(), logo)

    def test_old_service_version_explains_handover_and_shutdown_fallback(self):
        self.root.setProperty("viewVersion", "0.2.7")
        self.root.setProperty("serviceConnected", True)
        self.root.setProperty("serviceVersion", "0.2.6")
        self.root.setProperty("diagnosticsOpen", True)
        self.app.processEvents()

        warning = next(
            item for item in descendants(self.root)
            if item.objectName() == "serviceRestartWarning"
        )
        playback_status = next(
            item for item in descendants(self.root)
            if item.objectName() == "playbackStatus"
        )
        self.assertTrue(warning.isVisible())
        warning_text = warning.property("text")
        self.assertIn("handover", warning_text)
        self.assertIn("full shutdown", warning_text)
        self.assertIn("Update pending", playback_status.property("text"))

        self.root.setProperty("serviceVersion", "0.2.7")
        self.app.processEvents()
        self.assertFalse(warning.isVisible())
        self.assertTrue(
            playback_status.property("text").startswith("Playback:")
        )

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
