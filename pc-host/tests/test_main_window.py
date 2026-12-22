"""Headless PySide6 smoke test of the shell."""

import time

import pytest

pytest.importorskip("PySide6")
pytest.importorskip("PySide6.QtWidgets")

from PySide6.QtWidgets import QAbstractButton, QApplication  # noqa: E402

from scanner_pc.config import AppConfig  # noqa: E402
from scanner_pc.main_window import MainWindow  # noqa: E402
from scanner_pc.transport.backend import TransportAction  # noqa: E402
from scanner_pc.widgets.transport_bar import TransportBar  # noqa: E402


@pytest.fixture(scope="module")
def qapp():
    application = QApplication.instance() or QApplication([])
    yield application


def test_transport_bar_warns_that_live_com3_is_not_phase_2(qapp):
    del qapp
    bar = TransportBar()
    bar.set_link_mode("serial", "COM3")
    text = bar.notice_text()
    assert "Phase 2" in text
    assert "COM3" in text
    seen = []
    bar.action_triggered.connect(seen.append)
    bar.findChild(QAbstractButton, "transportPlay").click()
    assert seen == [TransportAction.PLAY]

    bar.set_link_mode("mock", "MOCK")
    assert "simulated" in bar.notice_text().lower()


def test_window_shows_mock_video_and_play_moves_the_frame_counter(qapp, tmp_path, monkeypatch):
    del qapp
    monkeypatch.setenv("OPENSCANNER_DATA_DIR", str(tmp_path))
    window = MainWindow(AppConfig())
    window.show()
    try:
        play = window.findChild(QAbstractButton, "transportPlay")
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

        png = tmp_path / "snap.png"
        assert window.viewport.save_png(str(png))
        assert png.stat().st_size > 1000
    finally:
        window.close()
