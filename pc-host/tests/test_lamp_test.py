"""Lamp Test tab and mock console commands."""

from __future__ import annotations

import time

import pytest

from scanner_pc.transport.mock import MockNucleoBackend

pytest.importorskip("PySide6")
pytest.importorskip("PySide6.QtWidgets")

from PySide6.QtWidgets import QApplication, QPushButton  # noqa: E402

from scanner_pc.widgets.lamp_test_panel import LampTestPanel  # noqa: E402


def _rx(lines):
    return [line.text for line in lines if line.direction == "rx"]


@pytest.fixture(scope="module")
def qapp():
    application = QApplication.instance() or QApplication([])
    yield application


def test_mock_lamp_commands_match_firmware_text():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    help_text = "\n".join(_rx(nucleo.send_command("help")))
    assert "lamp test 1|2|3|4" in help_text
    assert "lamp stop" in help_text

    started = _rx(nucleo.send_command("lamp test 2"))
    assert started == ["lamp test started"]
    busy = _rx(nucleo.send_command("lamp test 1"))
    assert busy == ["lamp test rejected: already running"]
    stopped = _rx(nucleo.send_command("lamp stop"))
    assert stopped[0].startswith("lamp stop pulses=")

    bad = _rx(nucleo.send_command("lamp test 9"))
    assert "usage: lamp test 1|2|3|4" in bad[0]


def test_mock_lamp_finishes_after_two_seconds():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    nucleo.send_command("lamp test 1")
    later = _rx(nucleo.poll(time.monotonic() + 2.1))
    assert "lamp test 1 done pulses=1000" in later


def test_lamp_panel_sends_exact_commands_and_stop_stays_enabled(qapp):
    del qapp
    panel = LampTestPanel()
    seen: list[str] = []
    panel.command_requested.connect(seen.append)
    panel.set_connected(True)
    panel.findChild(QPushButton, "LampTest3").click()
    panel.findChild(QPushButton, "LampTestStop").click()
    assert seen == ["lamp test 3", "lamp stop"]
    panel.set_connected(False)
    assert not panel.findChild(QPushButton, "LampTestStop").isEnabled()
