"""F767 encoder panel, port choice, and mocked serial polling."""

import time

import pytest

pytest.importorskip("PySide6")

from PySide6.QtTest import QTest  # noqa: E402
from PySide6.QtWidgets import QApplication, QPushButton  # noqa: E402

from scanner_pc.transport.backend import SerialPortInfo, TransportError  # noqa: E402
from scanner_pc.transport.status_line import parse_encoder_line  # noqa: E402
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

    def write(self, data):
        self.written.extend(data)
        if data == b"enc\r":
            self.rx.extend(ENC_LINES.encode("ascii"))
        elif data == b"enc stream\r":
            self.rx.extend(b"enc stream 8 Hz. any key stops\r\n")
        elif data == b"\r":
            self.rx.extend(b"enc stream stopped\r\n")
        elif data.startswith(b"enc zero"):
            self.rx.extend(b"enc zeroed\r\n")
            self.rx.extend(ENC_LINES.encode("ascii"))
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


def test_encoder_panel_prefers_com3_and_refuses_com5(qapp):
    del qapp
    panel = EncoderPanel()
    panel.set_ports(
        [
            SerialPortInfo("COM5", "U575"),
            SerialPortInfo("COM3", "ST-LINK"),
        ]
    )
    assert panel.selected_port() == "COM3"
    panel.set_reading(parse_encoder_line(ENC_LINES.splitlines()[2]))
    assert panel.pos_text(3) == "-2847"
    assert panel.findChild(QPushButton, "ZeroEnc1") is not None
    assert panel.findChild(QPushButton, "ZeroAll") is not None

    seen = []
    panel.connect_requested.connect(seen.append)
    # Force the reserved panel port and press Connect.
    index = panel._port.findData("COM5")
    panel._port.setCurrentIndex(index)
    panel._emit_connect()
    assert seen == []
    assert "COM5" in panel._notice.text()


def test_worker_polls_enc_and_zeros_after_stopping_a_stream(qapp, monkeypatch):
    fake = FakePort()

    def factory(port, baud):
        del baud
        if port == "COM3":
            return fake
        raise TransportError(f"{port} is busy. Close PuTTY or any other program that has the port open.")

    monkeypatch.setattr("scanner_pc.transport.serial_console._open_serial", factory)

    worker = NucleoWorker()
    readings = []
    links = []
    failures = []
    worker.encoder_received.connect(readings.append)
    worker.link_received.connect(links.append)
    worker.failed.connect(failures.append)
    worker.start()
    try:
        worker.open_serial("COM3")
        fake.rx.extend(LINK.encode("ascii"))
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline and (len(readings) < 3 or not links):
            QTest.qWait(30)
        assert failures == []
        assert b"enc\r" in bytes(fake.written)
        assert {item.index for item in readings} >= {1, 2, 3}
        assert links[-1].frame == 76

        worker.send_command("enc stream")
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and b"enc stream\r" not in bytes(fake.written):
            QTest.qWait(30)
        QTest.qWait(80)
        before = bytes(fake.written)
        worker.zero_encoder(1)
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and b"enc zero 1\r" not in bytes(fake.written):
            QTest.qWait(30)
        written = bytes(fake.written)
        assert b"enc zero 1\r" in written
        # The stop byte is sent before the zero command, so the F767 does
        # not discard "enc zero 1" as the key that ends the stream.
        stop_at = written.find(b"\r", len(before) - 1)
        zero_at = written.find(b"enc zero 1\r")
        assert stop_at >= 0 and zero_at > stop_at
    finally:
        worker.shutdown()


def test_busy_port_is_reported(qapp, monkeypatch):
    def factory(port, baud):
        del port, baud
        raise TransportError("COM3 is busy. Close PuTTY or any other program that has the port open.")

    monkeypatch.setattr("scanner_pc.transport.serial_console._open_serial", factory)
    worker = NucleoWorker()
    failures = []
    worker.failed.connect(failures.append)
    worker.start()
    try:
        worker.open_serial("COM3")
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and not failures:
            QTest.qWait(30)
        assert failures
        assert "busy" in failures[0]
        assert "PuTTY" in failures[0]
    finally:
        worker.shutdown()
