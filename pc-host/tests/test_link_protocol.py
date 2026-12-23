"""CRC-8 and 0xA5 frames against common/link_protocol.h."""

import struct

from scanner_pc.transport.link_protocol import (
    LINK_COUNTER_RESET,
    LINK_FPS_DEFAULT,
    LINK_PANEL_STATE,
    LINK_SOF,
    LINK_STEP,
    LINK_TELEMETRY,
    CounterReset,
    LinkParser,
    PanelState,
    SeqDeduper,
    StepCommand,
    Telemetry,
    decode_payload,
    encode_counter_reset,
    encode_frame,
    encode_panel_state,
    encode_step,
    encode_telemetry,
    link_crc8,
)


def test_crc8_matches_the_header_polynomial():
    # Hand-walked: type 0x10, len 0. Same poly 0x07, init 0, no reflection.
    assert link_crc8(bytes([0x10, 0x00])) == 0x57
    assert link_crc8(bytes([0x11, 0x02, 0x03, 0xFF])) == 0x6B
    assert link_crc8(bytes([0x12, 0x01, 0x04])) == 0x7D
    # A one-byte body that the C function would also fold bit by bit.
    assert link_crc8(b"\x00") == 0x00
    assert encode_frame(0x10, b"") == bytes([LINK_SOF, 0x10, 0x00, 0x57])


def test_panel_state_round_trip_little_endian():
    state = PanelState(
        version=1,
        transport=2,
        framing=-500,
        exposure=1000,
        flags=0x03,
        fps_set=24,
    )
    frame = encode_panel_state(state)
    assert frame[0] == LINK_SOF
    assert frame[1] == LINK_PANEL_STATE
    assert frame[2] == 8
    # version, transport, framing i16, exposure u16, flags, fps
    assert frame[3:11] == struct.pack("<BBhHBB", 1, 2, -500, 1000, 0x03, 24)
    assert frame[-1] == link_crc8(frame[1:-1])

    parsed = LinkParser().feed(frame)
    assert len(parsed) == 1
    assert decode_payload(parsed[0]) == state


def test_panel_state_ignores_extra_bytes_and_fills_optional_tail():
    # Six-byte form: version, transport, framing, exposure. Flags and fps default.
    payload = struct.pack("<BBhH", 1, 0, 0, 500)
    raw = encode_frame(LINK_PANEL_STATE, payload)
    message = decode_payload(LinkParser().feed(raw)[0])
    assert message == PanelState(1, 0, 0, 500, 0, LINK_FPS_DEFAULT)

    longer = payload + bytes([0x01, 18, 0xAA, 0xBB])
    message = decode_payload(LinkParser().feed(encode_frame(LINK_PANEL_STATE, longer))[0])
    assert isinstance(message, PanelState)
    assert message.flags == 0x01
    assert message.fps_set == 18
    assert message.tension is True
    assert message.preview_lamp is False


def test_step_and_counter_reset_round_trip():
    step = StepCommand(seq=3, frames=-1)
    raw = encode_step(step)
    assert raw[1] == LINK_STEP
    assert raw[3:5] == bytes([0x03, 0xFF])
    assert decode_payload(LinkParser().feed(raw)[0]) == step

    reset = CounterReset(seq=4)
    raw = encode_counter_reset(reset)
    assert raw[1] == LINK_COUNTER_RESET
    assert decode_payload(LinkParser().feed(raw)[0]) == reset


def test_telemetry_layout_and_flags():
    telemetry = Telemetry(
        version=1,
        transport=2,
        flags=0x0005,  # MOTOR | TENSION
        frame=12,
        fps_x100=2400,
        panel_rx=7,
    )
    raw = encode_telemetry(telemetry)
    assert raw[0] == LINK_SOF
    assert raw[1] == LINK_TELEMETRY
    assert raw[2] == 11
    assert raw[3:-1] == struct.pack("<BBHiHB", 1, 2, 0x0005, 12, 2400, 7)
    # Locked CRC for this exact body (type, len, payload).
    assert link_crc8(raw[1:-1]) == 0x57
    assert raw[-1] == 0x57

    parsed = decode_payload(LinkParser().feed(raw)[0])
    assert parsed == telemetry
    assert parsed.fps == 24.0
    assert parsed.motor is True
    assert parsed.tension is True
    assert parsed.preview is False
    assert parsed.limit is False


def test_parser_resyncs_after_a_bad_crc_and_skips_unknown_types():
    good_step = encode_step(StepCommand(9, 1))
    noise = bytes([0x00, 0xA5, 0x10, 0x00, 0x00])  # SOF with a bad CRC
    unknown_body = bytes([0x55, 0x01, 0x42])
    unknown = bytes([LINK_SOF]) + unknown_body + bytes([link_crc8(unknown_body)])
    parser = LinkParser()
    frames = parser.feed(noise + unknown + good_step + b"\x11 trailing")
    assert [frame.type for frame in frames] == [0x55, LINK_STEP]
    assert decode_payload(frames[0]) is None
    assert decode_payload(frames[1]) == StepCommand(9, 1)

    # A length above LINK_MAX_PAYLOAD (32) drops the SOF and keeps going.
    too_long = bytes([LINK_SOF, LINK_STEP, 33]) + good_step
    frames = LinkParser().feed(too_long)
    assert len(frames) == 1
    assert decode_payload(frames[0]) == StepCommand(9, 1)


def test_partial_frames_wait_for_the_rest():
    raw = encode_counter_reset(CounterReset(1))
    parser = LinkParser()
    assert parser.feed(raw[:3]) == []
    frames = parser.feed(raw[3:])
    assert decode_payload(frames[0]) == CounterReset(1)


def test_duplicate_seq_is_ignored_once():
    steps = SeqDeduper()
    assert steps.accept(1) is True
    assert steps.accept(1) is False
    assert steps.accept(2) is True
    resets = SeqDeduper()
    assert resets.accept(7) is True
    assert resets.accept(7) is False
    assert resets.accept(8) is True
