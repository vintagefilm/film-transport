"""CAN bench command formatting, clamping, and reply routing."""

import time

import pytest

pytest.importorskip("PySide6")

from PySide6.QtTest import QTest  # noqa: E402
from PySide6.QtWidgets import QApplication, QPushButton  # noqa: E402

from scanner_pc.transport.can_cli import (  # noqa: E402
    can_disable,
    can_enable,
    can_hold_seconds,
    can_pulse,
    can_scan,
    can_status,
    clamp_pulse_ms,
    clamp_pulse_nm,
    is_can_reply,
)
from scanner_pc.transport.worker import NucleoWorker  # noqa: E402
from scanner_pc.widgets.encoder_panel import EncoderPanel  # noqa: E402

ENC_LINES = (
    "ENC1 (gate) pos=0 raw_cnt=0 z_count=1 last_z_pos=-2 counts_per_rev=0 rpm=0.00\r\n"
    "ENC2 (dancer1) pos=49 raw_cnt=49 z_count=1 last_z_pos=0 counts_per_rev=0 rpm=0.00\r\n"
    "ENC3 (dancer2) pos=-2847 raw_cnt=62689 z_count=234 last_z_pos=-2499 counts_per_rev=-500 rpm=0.00\r\n"
)
LINK = (
    "LINK STOP     dir=FWD hz=    0 rpm=  0.00 frame=76 "
    "tension=1 lamp=0 alm=0 fault=0 drop=0 err=0\r\n"
)


class FakePort:
    def __init__(self):
        self.written = bytearray()
        self.rx = bytearray()
        self.is_open = True
        self.hold_can = False

    def write(self, data):
        self.written.extend(data)
        if data == b"enc\r":
            self.rx.extend(ENC_LINES.encode("ascii"))
        elif data == b"can scan\r":
            if not self.hold_can:
                self.rx.extend(
                    b"can scan 0x01..0x10 Exit Motor Mode\r\n"
                    b"can scan: no replies\r\n"
                )
        elif data.startswith(b"can pulse"):
            self.rx.extend(
                b"can pulse id=0x001 nm_mnm=30 ms=50 t_ff=0x805\r\n"
                b"ENC3 before=0 after=4 delta_counts=4\r\n"
                b"rx none\r\n"
            )
        elif data.startswith(b"can "):
            self.rx.extend(b"CAN1 state=READY bitrate=1000000\r\nlast_rx none\r\n")
        return len(data)

    def read(self, count):
        chunk = bytes(self.rx[:count])
        del self.rx[:count]
        return chunk

    def close(self):
        self.is_open = False

    @property
    def in_waiting(self):
        return len(self.rx)


@pytest.fixture(scope="module")
def qapp():
    application = QApplication.instance() or QApplication([])
    yield application


def test_can_commands_match_the_f767_cli():
    assert can_status() == "can status"
    assert can_scan() == "can scan"
    assert can_enable(1) == "can enable 0x01"
    assert can_disable(1) == "can disable 0x01"
    assert can_pulse(1, 0.03, 50) == "can pulse 0x01 0.03 50"
    assert can_pulse(1, -0.03, 50) == "can pulse 0x01 -0.03 50"


def test_pulse_fields_are_clamped():
    assert clamp_pulse_nm(0.001) == 0.01
    assert clamp_pulse_nm(0.4) == 0.15
    assert clamp_pulse_nm(-0.4) == -0.15
    assert clamp_pulse_ms(1) == 10
    assert clamp_pulse_ms(500) == 200
    assert can_pulse(0x01, 0.4, 5) == "can pulse 0x01 0.15 10"
    assert can_pulse(0x99, -0.02, 80) == "can pulse 0x7F -0.02 80"


def test_can_replies_are_not_link_or_encoder_lines():
    assert is_can_reply("CAN1 state=READY bitrate=1000000")
    assert is_can_reply("can scan: no replies")
    assert is_can_reply("ENC3 before=0 after=4 delta_counts=4")
    assert is_can_reply("rx none")
    assert not is_can_reply(LINK.strip())
    assert not is_can_reply(ENC_LINES.splitlines()[0])
    minimum, timeout = can_hold_seconds("can pulse 0x01 0.03 50")
    assert minimum > 0.05
    assert timeout > minimum


def test_can_buttons_emit_clamped_commands(qapp):
    del qapp
    panel = EncoderPanel()
    panel.set_connected(True)
    seen = []
    panel.can_requested.connect(seen.append)
    panel.findChild(QPushButton, "CanPulsePos").click()
    panel.findChild(QPushButton, "CanPulseNeg").click()
    panel.findChild(QPushButton, "SafeStop").click()
    assert seen == [
        "can pulse 0x01 0.03 50",
        "can pulse 0x01 -0.03 50",
        "can disable 0x01",
    ]
    panel.append_can_reply("LINK STOP")
    panel.append_can_reply("can scan: no replies")
    assert "can scan: no replies" in panel.can_reply_text()


def test_worker_holds_enc_poll_until_can_reply(qapp, monkeypatch):
    fake = FakePort()
    fake.hold_can = True

    def factory(port, baud):
        del port, baud
        return fake

    monkeypatch.setattr("scanner_pc.transport.serial_console._open_serial", factory)
    worker = NucleoWorker()
    replies = []
    worker.can_reply.connect(replies.append)
    worker.start()
    try:
        worker.open_serial("COM3")
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and b"enc\r" not in bytes(fake.written):
            QTest.qWait(30)
        worker.send_can("can scan")
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and b"can scan\r" not in bytes(fake.written):
            QTest.qWait(30)
        assert b"can scan\r" in bytes(fake.written)
        mark = len(fake.written)
        QTest.qWait(250)
        assert b"enc\r" not in bytes(fake.written)[mark:]
        fake.rx.extend(LINK.encode("ascii"))
        fake.rx.extend(b"can scan 0x01..0x10 Exit Motor Mode\r\ncan scan: no replies\r\n")
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and "can scan: no replies" not in replies:
            QTest.qWait(30)
        assert "can scan: no replies" in replies
        assert all("LINK" not in line and not line.startswith("ENC1") for line in replies)
    finally:
        worker.shutdown()
