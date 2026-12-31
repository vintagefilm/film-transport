"""Mock F767 console: 4 Hz line, enc commands, transport bar vs text commands."""

import pytest

from scanner_pc.transport.backend import TransportAction, TransportError
from scanner_pc.transport.mock import HELP_TEXT, MockNucleoBackend, rpm_x100_from_hz
from scanner_pc.transport.status_line import parse_encoder_line, parse_status_line


def _rx(lines):
    return [line.text for line in lines if line.direction == "rx"]


def test_rpm_scale_matches_the_motor_board():
    # 6000 Hz at 4000 pulses/rev is 90.00 rpm. 24 fps * 250 pulses.
    assert rpm_x100_from_hz(6000) == 9000
    assert rpm_x100_from_hz(0) == 0
    assert rpm_x100_from_hz(24000) == 36000


def test_status_line_is_four_hertz_and_parses():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    first = nucleo.poll(10.0)
    status_lines = [line.text for line in first if parse_status_line(line.text)]
    assert status_lines
    status = parse_status_line(status_lines[0])
    assert status.link == "LINK"
    assert status.transport == "STOP"
    assert status.hz == 0
    assert status.frame == 0
    assert status.tension == 0
    assert status.lamp == 0
    assert any("console: help" in line.text for line in first)

    assert nucleo.poll(10.1) == []
    later = nucleo.poll(10.25)
    assert len([line for line in later if parse_status_line(line.text)]) == 1


def test_play_advances_frames_and_text_play_does_not():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    nucleo.poll(20.0)
    ack = nucleo.request_transport(TransportAction.PLAY)
    assert ack.applied is True
    status = nucleo.status()
    assert status.transport == "PLAY"
    assert status.direction == "FWD"
    assert status.hz == 6000
    assert status.rpm == 90.0

    nucleo.poll(21.0)
    assert nucleo.status().frame == 24

    reply = _rx(nucleo.send_command("play"))
    assert reply == ["unknown command. type help"]
    assert nucleo.status().transport == "PLAY"
    assert nucleo.status().frame == 24


def test_stop_pause_reverse_step_and_counter_reset():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    nucleo.poll(0.0)
    nucleo.request_transport(TransportAction.REV)
    nucleo.poll(1.0)
    assert nucleo.status().transport == "PLAY_REV"
    assert nucleo.status().direction == "REV"
    assert nucleo.status().frame == -24

    nucleo.request_transport(TransportAction.PAUSE)
    assert nucleo.status().transport == "PAUSE"
    assert nucleo.status().hz == 0

    nucleo.request_transport(TransportAction.STEP_FWD)
    assert nucleo.status().frame == -23
    assert nucleo.status().transport == "STOP"
    nucleo.request_transport(TransportAction.STEP_BACK)
    assert nucleo.status().frame == -24

    nucleo.request_transport(TransportAction.RESET_COUNTER)
    assert nucleo.status().frame == 0
    nucleo.request_transport(TransportAction.STOP)
    assert nucleo.status().transport == "STOP"


def test_help_and_encoder_commands_match_console_c():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    help_text = "\n".join(_rx(nucleo.send_command("help")))
    assert "USART3 bench commands (115200 8N1):" in help_text
    assert "ENC1 (gate) is the Gate Counter Encoder." in help_text
    assert help_text in HELP_TEXT.replace("\r\n", "\n")

    one = _rx(nucleo.send_command("enc 1"))
    assert one == [
        "ENC1 (gate) pos=0 raw_cnt=0 z_count=0 last_z_pos=0 counts_per_rev=0 rpm=0.00"
    ]
    assert parse_encoder_line(one[0]).label == "ENC1 (gate)"

    all_three = _rx(nucleo.send_command("enc"))
    assert [parse_encoder_line(line).label for line in all_three] == [
        "ENC1 (gate)",
        "ENC2 (dancer1)",
        "ENC3 (dancer2)",
    ]

    zeroed = _rx(nucleo.send_command("enc zero 2"))
    assert zeroed[0] == "enc zeroed"
    assert zeroed[1].startswith("ENC2 (dancer1) pos=0 ")

    assert _rx(nucleo.send_command("enc stream 9")) == ["usage: enc stream | enc stream 1|2|3"]
    assert _rx(nucleo.send_command("enc zero 4")) == ["usage: enc zero | enc zero 1|2|3"]
    assert _rx(nucleo.send_command("?"))[0].startswith("USART3 bench commands")


def test_stream_suppresses_the_status_line_until_any_command():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    started = _rx(nucleo.send_command("enc stream 1"))
    assert started == ["enc stream 8 Hz. any key or enc stop to halt"]

    opening = nucleo.poll(5.0)
    assert any(line.text.startswith("console:") for line in opening)
    assert not any(parse_status_line(line.text) for line in opening)

    streamed = nucleo.poll(5.13)
    texts = [line.text for line in streamed]
    assert len(texts) == 1
    assert texts[0].startswith("ENC1 (gate) ")
    assert parse_status_line(texts[0]) is None

    # The first byte while streaming stops the print and eats the command.
    stopped = _rx(nucleo.send_command("enc stop"))
    assert stopped == ["enc stream stopped"]
    again = _rx(nucleo.send_command("enc stop"))
    assert again == ["enc stream already stopped"]

    resumed = nucleo.poll(5.13 + 0.25)
    assert any(parse_status_line(line.text) for line in resumed)


def test_command_longer_than_the_line_buffer_is_refused():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    with pytest.raises(TransportError):
        nucleo.send_command("e" * 40)
    # 39 characters is the last one the firmware stores.
    nucleo.send_command("e" * 39)


def test_wind_defaults_and_refuses_while_moving():
    nucleo = MockNucleoBackend()
    nucleo.connect()
    nucleo.poll(0.0)
    assert nucleo.status().wind == "AA"
    ack = nucleo.set_wind("B", "A")
    assert ack.applied is True
    assert nucleo.status().wind == "BA"
    nucleo.panel_action("tension")
    nucleo.poll(1.1)
    nucleo.poll(2.2)
    play = nucleo.panel_action("play")
    assert play.applied is True
    assert nucleo.status().hz > 0
    refused = nucleo.set_wind("A", "A")
    assert refused.applied is False
    assert "moving" in refused.message
    assert nucleo.status().wind == "BA"
    nucleo.panel_action("play")
    accepted = nucleo.set_wind("A", "B")
    assert accepted.applied is True
    assert nucleo.status().wind == "AB"
    nucleo.set_alarms(0, 1)
    assert nucleo.status().alm2 == 1
    assert nucleo.status().alarm == 1
