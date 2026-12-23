"""Serial console: parse the live line, never write a transport command."""

import pytest

from scanner_pc.transport.backend import TransportAction, TransportError
from scanner_pc.transport.serial_console import SerialConsoleBackend
from scanner_pc.transport.status_line import parse_status_line

PLAY = (
    "LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 "
    "tension=1 lamp=0 alm=0 fault=0 drop=1 err=0\r\n"
)


class FakePort:
    def __init__(self):
        self.written = bytearray()
        self.rx = bytearray()
        self.is_open = True
        self.baud = None
        self.port = None

    def write(self, data):
        self.written.extend(data)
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


def test_reads_a_split_status_line_and_does_not_send_transport():
    port = FakePort()

    def factory(name, baud):
        port.port = name
        port.baud = baud
        return port

    backend = SerialConsoleBackend(port_factory=factory)
    backend.connect("COM3", 115200)
    assert port.port == "COM3"
    assert port.baud == 115200

    payload = PLAY.encode("ascii")
    port.rx.extend(payload[:20])
    assert backend.poll() == []
    port.rx.extend(payload[20:])
    lines = backend.poll()
    assert len(lines) == 1
    status = parse_status_line(lines[0].text)
    assert status.frame == 12
    assert status.hz == 6000
    assert status.drop == 1
    assert backend.status().transport == "PLAY"

    ack = backend.request_transport(TransportAction.PLAY)
    assert ack.applied is False
    assert "Phase 2" in ack.message
    assert port.written == b""

    backend.send_command("help")
    assert port.written == b"help\r"
    with pytest.raises(TransportError):
        backend.send_command("x" * 40)
    assert port.written == b"help\r"

    backend.disconnect()
    assert port.is_open is False
    assert backend.connected is False
