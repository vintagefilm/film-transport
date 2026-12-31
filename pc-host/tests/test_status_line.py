"""4 Hz status lines from motor_hw.c, and encoder lines from console.c."""

import pytest

from scanner_pc.transport.status_line import (
    format_encoder_line,
    format_status_line,
    parse_encoder_line,
    parse_status_line,
)

# motor_hw_log, 24 fps play. Padding is %-4s, %-8s, hz=%5lu, rpm=%3lu.%02lu.
PLAY_LINE = (
    "LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 "
    "tension=1 lamp=0 alm=0 fault=0 drop=0 err=0 wind=AA alm1=0 alm2=0 "
    "lat1=0 lat2=0 acfg=1N2N"
)
OLD_PLAY_LINE = (
    "LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 "
    "tension=1 lamp=0 alm=0 fault=0 drop=0 err=0"
)
# The shorter form printed in motor-767/README.md (no drop/err).
README_PLAY = (
    "LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 tension=1 lamp=0 alm=0 fault=0"
)
README_WAIT = (
    "WAIT STOP     dir=FWD hz=    0 rpm=  0.00 frame=0 tension=0 lamp=0 alm=0 fault=0"
)


def test_formatter_matches_motor_hw_log_padding():
    text = format_status_line(
        link="LINK",
        transport="PLAY",
        direction="FWD",
        hz=6000,
        rpm_x100=9000,
        frame=12,
        tension=1,
        lamp=0,
        alarm=0,
        fault=0,
        drop=0,
        err=0,
    )
    assert text == PLAY_LINE + "\r\n"


def test_parse_full_firmware_line():
    status = parse_status_line(PLAY_LINE + "\r\n")
    assert status is not None
    assert status.link == "LINK"
    assert status.link_up is True
    assert status.transport == "PLAY"
    assert status.direction == "FWD"
    assert status.hz == 6000
    assert status.rpm == 90.0
    assert status.rpm_x100 == 9000
    assert status.frame == 12
    assert status.tension == 1
    assert status.lamp == 0
    assert status.alarm == 0
    assert status.fault == 0
    assert status.drop == 0
    assert status.err == 0


def test_parse_legacy_line_without_wind_fields():
    status = parse_status_line(OLD_PLAY_LINE)
    assert status is not None
    assert status.wind == "AA"
    assert status.alm1 == 0
    assert status.alm2 == 0


def test_parse_wind_and_per_reel_alarms():
    status = parse_status_line(
        "WAIT STOP     dir=FWD hz=    0 rpm=  0.00 frame=0 "
        "tension=0 lamp=0 alm=1 fault=1 drop=0 err=0 wind=BA alm1=0 alm2=1 "
        "lat1=0 lat2=1 acfg=1N2I"
    )
    assert status is not None
    assert status.wind == "BA"
    assert status.alm1 == 0
    assert status.alm2 == 1
    assert status.lat2 == 1
    assert status.acfg == "1N2I"
    assert status.alarm == 1


def test_parse_ignores_unknown_trailing_fields():
    status = parse_status_line(
        "WAIT STOP     dir=FWD hz=    0 rpm=  0.00 frame=0 "
        "tension=0 lamp=0 alm=0 fault=0 drop=0 err=0 wind=AA alm1=1 alm2=0 "
        "lat1=0 lat2=0 acfg=1N2N future=9"
    )
    assert status is not None
    assert status.alm1 == 1
    assert status.acfg == "1N2N"


def test_parse_readme_lines_without_drop_and_err():
    play = parse_status_line(README_PLAY)
    assert play is not None
    assert play.transport == "PLAY"
    assert play.hz == 6000
    assert play.drop is None
    assert play.err is None

    waiting = parse_status_line(README_WAIT)
    assert waiting is not None
    assert waiting.link == "WAIT"
    assert waiting.link_up is False
    assert waiting.transport == "STOP"
    assert waiting.hz == 0
    assert waiting.rpm == 0.0
    assert waiting.frame == 0
    assert waiting.tension == 0


def test_reverse_negative_frame_and_fast_wind_round_trip():
    cases = [
        ("LINK", "PLAY_REV", "REV", 1500, 2250, -3, 1, 0, 0, 1, 2, 4),
        ("WAIT", "FAST_FWD", "FWD", 24000, 36000, 100, 1, 0, 0, 0, 0, 0),
        ("LINK", "FAST_REV", "REV", 24000, 36000, -8, 1, 0, 1, 0, 9, 1),
        ("LINK", "PAUSE", "FWD", 0, 0, 0, 1, 0, 0, 0, 0, 0),
        ("WAIT", "UNKNOWN", "FWD", 0, 0, 0, 0, 0, 0, 0, 0, 0),
    ]
    for args in cases:
        raw = format_status_line(
            link=args[0],
            transport=args[1],
            direction=args[2],
            hz=args[3],
            rpm_x100=args[4],
            frame=args[5],
            tension=args[6],
            lamp=args[7],
            alarm=args[8],
            fault=args[9],
            drop=args[10],
            err=args[11],
        )
        parsed = parse_status_line(raw)
        assert parsed is not None
        assert parsed.transport == args[1]
        assert parsed.direction == args[2]
        assert parsed.hz == args[3]
        assert parsed.frame == args[5]
        assert parsed.rpm_x100 == args[4]
        assert parsed.fault == args[9]
        assert parsed.drop == args[10]


def test_console_text_is_not_a_status_line():
    # Real strings from console.c. They share the UART with the 4 Hz line
    # and must not be mistaken for one.
    assert parse_status_line("USART3 bench commands (115200 8N1):") is None
    assert parse_status_line("enc stream stopped") is None
    assert parse_status_line("enc stream already stopped") is None
    assert parse_status_line("unknown command. type help") is None
    assert parse_status_line("usage: enc | enc 1|2|3 | enc stream | enc stop | enc zero") is None
    assert parse_status_line("console: help | enc | enc stream | enc stop | enc zero") is None
    assert parse_status_line("") is None
    assert parse_status_line("LINK") is None


def test_encoder_line_from_console_print_one():
    text = format_encoder_line(
        label="ENC1 (gate)",
        pos=-15,
        raw_cnt=400,
        z_count=2,
        last_z_pos=10000,
        counts_per_rev=10000,
        rpm_x100=-150,
    )
    assert text == (
        "ENC1 (gate) pos=-15 raw_cnt=400 z_count=2 last_z_pos=10000 "
        "counts_per_rev=10000 rpm=-1.50\r\n"
    )
    reading = parse_encoder_line(text)
    assert reading is not None
    assert reading.label == "ENC1 (gate)"
    assert reading.pos == -15
    assert reading.raw_cnt == 400
    assert reading.z_count == 2
    assert reading.last_z_pos == 10000
    assert reading.counts_per_rev == 10000
    assert reading.rpm == -1.5
    # Encoder lines are not status lines.
    assert parse_status_line(text) is None
    assert parse_encoder_line(PLAY_LINE) is None


def test_live_ddr5x_encoder_and_link_lines():
    link = parse_status_line(
        "LINK STOP     dir=FWD hz=    0 rpm=  0.00 frame=76 "
        "tension=1 lamp=0 alm=0 fault=0 drop=0 err=0"
    )
    assert link is not None
    assert link.transport == "STOP"
    assert link.frame == 76
    assert link.tension == 1

    lines = (
        "ENC1 (gate) pos=0 raw_cnt=0 z_count=1 last_z_pos=-2 counts_per_rev=0 rpm=0.00",
        "ENC2 (dancer1) pos=49 raw_cnt=49 z_count=1 last_z_pos=0 counts_per_rev=0 rpm=0.00",
        "ENC3 (dancer2) pos=-2847 raw_cnt=62689 z_count=234 last_z_pos=-2499 counts_per_rev=-500 rpm=0.00",
    )
    readings = [parse_encoder_line(line) for line in lines]
    assert all(item is not None for item in readings)
    assert [item.index for item in readings] == [1, 2, 3]
    assert readings[1].pos == 49
    assert readings[1].turns == pytest.approx(0.0049)
    assert readings[2].pos == -2847
    assert readings[2].raw_cnt == 62689
    assert readings[2].z_count == 234
    assert readings[2].counts_per_rev == -500
    assert f"{readings[2].turns:+.3f} rev" == "-0.285 rev"
