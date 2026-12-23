"""U575 keypad order, screen strings, and mock panel rules."""

from scanner_pc.transport.mock import MockNucleoBackend
from scanner_pc.transport.panel import (
    KEY_ACTIONS,
    KEY_LABELS,
    SCREEN_BUTTONS,
    frame_text,
    info_text,
    look_for,
    state_text,
)
from scanner_pc.transport.serial_console import SerialConsoleBackend


def test_key_map_matches_model_cpp():
    assert KEY_LABELS == (
        "spare",
        "FAST REV",
        "STEP BACK",
        "PLAY REV",
        "PLAY",
        "STEP FWD",
        "FAST FWD",
        "spare",
    )
    assert KEY_ACTIONS[1] == "fast_rev"
    assert KEY_ACTIONS[4] == "play"
    assert [label for label, _action in SCREEN_BUTTONS] == ["<<", "<|", "<", ">", "|>", ">>"]


def test_screen_strings_match_screen1_view():
    assert frame_text(12) == "0000012"
    assert frame_text(-3) == "-000003"
    assert state_text("PLAY") == "PLAY >"
    assert state_text("PLAY_REV") == "< PLAY REVERSE"
    assert state_text("FAST_FWD") == "FAST FORWARD >>"
    assert state_text("STOP", blocked="no_tension") == "NO TENSION"
    assert info_text(0, 0) == "0.00 FPS"
    assert "24.00 FPS" in info_text(48, 2400)
    assert look_for("play", "PLAY", "STOP") == "run"
    assert look_for("play", "STOP", "PLAY") == "stopped"
    assert look_for(None, "STOP", "STOP") == "off"


def test_mock_panel_blocks_play_until_tension_is_taut():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    nucleo.poll(0.0)
    blocked = nucleo.panel_action("play")
    assert blocked.applied is False
    assert blocked.message == "NO TENSION"
    assert nucleo.status().transport == "STOP"

    nucleo.panel_action("tension")
    nucleo.poll(0.2)
    assert nucleo.panel_snapshot().tension_label == "TENSIONING"
    nucleo.poll(1.3)
    assert nucleo.status().tension == 1
    started = nucleo.panel_action("play")
    assert started.applied is True
    assert nucleo.status().transport == "PLAY"
    assert nucleo.status().hz == 6000

    nucleo.panel_action("lamp")
    assert nucleo.status().transport == "STOP"
    assert nucleo.status().lamp == 1


def test_serial_panel_action_is_not_written():
    class Port:
        def __init__(self):
            self.written = bytearray()
            self.is_open = True
            self.in_waiting = 0

        def write(self, data):
            self.written.extend(data)
            return len(data)

        def read(self, count):
            return b""

        def close(self):
            self.is_open = False

    port = Port()
    backend = SerialConsoleBackend(port_factory=lambda _port, _baud: port)
    backend.connect("COM3")
    ack = backend.panel_action("play")
    assert ack.applied is False
    assert "Phase 2" in ack.message
    assert port.written == b""
