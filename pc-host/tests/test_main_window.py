"""Headless PySide6 smoke test of the shell."""

import time

import pytest

pytest.importorskip("PySide6")
pytest.importorskip("PySide6.QtWidgets")

from PySide6.QtWidgets import QApplication, QPushButton, QTreeWidget  # noqa: E402

from scanner_pc.config import AppConfig  # noqa: E402
from scanner_pc.main_window import MainWindow  # noqa: E402
from scanner_pc.widgets.panel_deck import PanelDeck  # noqa: E402


@pytest.fixture(scope="module")
def qapp():
    application = QApplication.instance() or QApplication([])
    yield application


def test_panel_deck_warns_that_live_com3_is_not_phase_2(qapp):
    del qapp
    deck = PanelDeck()
    deck.set_link_mode("serial", "COM3")
    text = deck.notice_text()
    assert "Phase 2" in text
    assert "COM3" in text
    seen = []
    deck.action.connect(lambda action, _value: seen.append(action))
    deck.findChild(QPushButton, "key4").click()
    assert seen == ["play"]

    deck.set_link_mode("mock", "MOCK")
    assert "u575" in deck.notice_text().lower() or "mock" in deck.notice_text().lower()
    feed = deck.findChild(QPushButton, "FeedWind")
    takeup = deck.findChild(QPushButton, "TakeupWind")
    assert feed is not None and takeup is not None
    assert feed.isEnabled()
    seen.clear()
    feed.click()
    assert seen == ["feed_wind"]


def test_window_shows_mock_video_and_play_moves_the_frame_counter(qapp, tmp_path, monkeypatch):
    del qapp
    monkeypatch.setenv("OPENSCANNER_DATA_DIR", str(tmp_path))
    # Pin the mock camera. Default "auto" opens the real Blackfly when
    # PySpin and the camera are present, which is true on DDR5X.
    window = MainWindow(AppConfig(camera_backend="mock", nucleo_backend="mock"))
    window.show()
    try:
        play = window.findChild(QPushButton, "key4")
        assert play is not None
        assert "Open Film Scanner" in window.windowTitle()

        deadline = time.monotonic() + 6.0
        while time.monotonic() < deadline:
            from PySide6.QtTest import QTest

            QTest.qWait(50)
            if (
                play.isEnabled()
                and window.viewport.has_frame
                and window.nucleo_panel.readout("link") == "LINK"
            ):
                break
        else:
            pytest.fail(
                "shell did not come up: "
                f"enabled={play.isEnabled()} frame={window.viewport.has_frame} "
                f"link={window.nucleo_panel.readout('link')!r} "
                f"notice={window.camera_panel.notice_text()!r}"
            )

        assert window.nucleo_panel.readout("transport") == "STOP"
        assert window.transport_bar.width() <= 700
        assert window.transport_bar.width() < window.width() - 200
        assert window.findChild(QPushButton, "ZeroAll") is not None
        assert window.findChild(QPushButton, "SafeStop") is not None
        assert window.findChild(QPushButton, "CanPulsePos") is not None
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline:
            from PySide6.QtTest import QTest

            QTest.qWait(50)
            if window._encoders.pos_text(1) not in ("", "—"):
                break
        else:
            pytest.fail("encoder panel never showed a live ENC1 reading")
        assert "rev" in window._encoders._turns[1].text()
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and "dir" not in window._encoders.link_text():
            from PySide6.QtTest import QTest

            QTest.qWait(50)
        assert "dir" in window._encoders.link_text()
        assert "frame" in window._encoders.link_text()
        window.transport_bar.action.emit("tension", None)

        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline:
            from PySide6.QtTest import QTest

            QTest.qWait(50)
            if window.nucleo_panel.readout("tension") == "1":
                break
        else:
            pytest.fail("mock tension never became taut")

        play.click()

        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline:
            from PySide6.QtTest import QTest

            QTest.qWait(50)
            if window.nucleo_panel.readout("transport") == "PLAY":
                frame = window.nucleo_panel.readout("frame")
                if frame.lstrip("-").isdigit() and int(frame) > 0:
                    break
        else:
            pytest.fail(
                "play did not move the mock gate: "
                f"state={window.nucleo_panel.readout('transport')!r} "
                f"frame={window.nucleo_panel.readout('frame')!r}"
            )

        overlay = " ".join(window.viewport.overlay_lines())
        assert "fps" in overlay
        assert "Free-Run" in overlay

        tree = window.findChild(QTreeWidget, "FeatureTree")
        assert tree is not None
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline and tree.topLevelItemCount() == 0:
            from PySide6.QtTest import QTest

            QTest.qWait(50)
        assert tree.topLevelItemCount() > 10
        names = {tree.topLevelItem(i).text(0) for i in range(tree.topLevelItemCount())}
        assert "ExposureTime" in names
        assert "DeviceSerialNumber" in names

        png = tmp_path / "snap.png"
        assert window.viewport.save_png(str(png))
        assert png.stat().st_size > 1000
    finally:
        window.close()
