"""Python codec for ``common/link_protocol.h`` (protocol version 1).

Wire format, little-endian::

    0xA5 | type | len | payload[len] | crc8

``crc8`` is CRC-8, polynomial 0x07, init 0x00, no reflection, over
``type``, ``len`` and ``payload`` — the same bytes ``link_crc8()`` walks
in the header. ``len`` is at most 32.

This module does not open a serial port. USART3 (COM3) on the F767 is
still the text console. The binary frames run today on UART4 between the
U575 panel and the F767. Phase 2 will use this codec when the PC is
allowed to send ``PANEL_STATE``, ``STEP`` and ``COUNTER_RESET``.

A receiver ignores frame types it does not know, and extra payload bytes
at the end of a type it knows. A bad CRC drops one byte and resynchronises.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass

LINK_PROTOCOL_VERSION = 1
LINK_BAUD = 115200
LINK_MAX_PAYLOAD = 32
LINK_FPS_CHOICES = (6, 12, 16, 18, 24)
LINK_FPS_DEFAULT = 24
LINK_LOSS_MS = 1000
LINK_SOF = 0xA5

LINK_PANEL_STATE = 0x10
LINK_STEP = 0x11
LINK_COUNTER_RESET = 0x12
LINK_TELEMETRY = 0x80

LINK_PANEL_TENSION = 0x01
LINK_PANEL_PREVIEW_LAMP = 0x02

LINK_FLAG_MOTOR = 0x0001
LINK_FLAG_PREVIEW = 0x0002
LINK_FLAG_TENSION = 0x0004
LINK_FLAG_LIMIT = 0x0008

LINK_TRANSPORT_STOP = 0
LINK_TRANSPORT_PAUSE = 1
LINK_TRANSPORT_PLAY = 2
LINK_TRANSPORT_PLAY_REV = 3
LINK_TRANSPORT_FAST_FWD = 4
LINK_TRANSPORT_FAST_REV = 5
LINK_TRANSPORT_COUNT = 6

TRANSPORT_NAMES = {
    LINK_TRANSPORT_STOP: "STOP",
    LINK_TRANSPORT_PAUSE: "PAUSE",
    LINK_TRANSPORT_PLAY: "PLAY",
    LINK_TRANSPORT_PLAY_REV: "PLAY_REV",
    LINK_TRANSPORT_FAST_FWD: "FAST_FWD",
    LINK_TRANSPORT_FAST_REV: "FAST_REV",
}

# Canonical payload sizes. Shorter PANEL_STATE frames are still accepted
# (the panel sim treats flags and fps_set as optional).
PANEL_STATE_LEN = 8
STEP_LEN = 2
COUNTER_RESET_LEN = 1
TELEMETRY_LEN = 11


class LinkProtocolError(ValueError):
    """A value cannot be encoded because it breaks the v1 contract."""


def link_crc8(data: bytes, crc: int = 0) -> int:
    """CRC-8, polynomial 0x07, init ``crc`` (0 at the start of a frame)."""
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x80:
                crc = ((crc << 1) ^ 0x07) & 0xFF
            else:
                crc = (crc << 1) & 0xFF
    return crc


def transport_name(transport: int) -> str:
    return TRANSPORT_NAMES.get(transport, "UNKNOWN")


@dataclass(frozen=True)
class LinkFrame:
    type: int
    payload: bytes

    @property
    def known(self) -> bool:
        return self.type in (
            LINK_PANEL_STATE,
            LINK_STEP,
            LINK_COUNTER_RESET,
            LINK_TELEMETRY,
        )


@dataclass(frozen=True)
class PanelState:
    """``0x10`` panel → motor. Version, transport, framing, exposure, flags, fps."""

    version: int = LINK_PROTOCOL_VERSION
    transport: int = LINK_TRANSPORT_STOP
    framing: int = 0
    exposure: int = 500
    flags: int = 0
    fps_set: int = LINK_FPS_DEFAULT

    @property
    def tension(self) -> bool:
        return bool(self.flags & LINK_PANEL_TENSION)

    @property
    def preview_lamp(self) -> bool:
        return bool(self.flags & LINK_PANEL_PREVIEW_LAMP)


@dataclass(frozen=True)
class StepCommand:
    """``0x11``. ``seq`` repeats are duplicates. ``frames`` is a signed int8."""

    seq: int
    frames: int


@dataclass(frozen=True)
class CounterReset:
    """``0x12``. The panel sends each ``seq`` three times; act on it once."""

    seq: int


@dataclass(frozen=True)
class Telemetry:
    """``0x80`` motor → panel, about 10 Hz."""

    version: int
    transport: int
    flags: int
    frame: int
    fps_x100: int
    panel_rx: int

    @property
    def fps(self) -> float:
        return self.fps_x100 / 100.0

    @property
    def motor(self) -> bool:
        return bool(self.flags & LINK_FLAG_MOTOR)

    @property
    def preview(self) -> bool:
        return bool(self.flags & LINK_FLAG_PREVIEW)

    @property
    def tension(self) -> bool:
        return bool(self.flags & LINK_FLAG_TENSION)

    @property
    def limit(self) -> bool:
        return bool(self.flags & LINK_FLAG_LIMIT)


def encode_frame(frame_type: int, payload: bytes) -> bytes:
    if not 0 <= frame_type <= 0xFF:
        raise LinkProtocolError(f"frame type {frame_type} does not fit in one byte")
    if len(payload) > LINK_MAX_PAYLOAD:
        raise LinkProtocolError(
            f"payload is {len(payload)} bytes; LINK_MAX_PAYLOAD is {LINK_MAX_PAYLOAD}"
        )
    body = bytes((frame_type, len(payload))) + payload
    return bytes((LINK_SOF,)) + body + bytes((link_crc8(body),))


def encode_panel_state(state: PanelState) -> bytes:
    _check_u8("version", state.version)
    _check_transport(state.transport)
    if not -500 <= state.framing <= 500:
        raise LinkProtocolError(f"framing {state.framing} is outside -500..+500")
    if not 0 <= state.exposure <= 1000:
        raise LinkProtocolError(f"exposure {state.exposure} is outside 0..1000")
    _check_u8("flags", state.flags)
    if state.fps_set not in LINK_FPS_CHOICES:
        raise LinkProtocolError(
            f"fps_set {state.fps_set} is not one of {LINK_FPS_CHOICES}"
        )
    payload = struct.pack(
        "<BBhHBB",
        state.version,
        state.transport,
        state.framing,
        state.exposure,
        state.flags,
        state.fps_set,
    )
    return encode_frame(LINK_PANEL_STATE, payload)


def encode_step(step: StepCommand) -> bytes:
    _check_u8("seq", step.seq)
    if not -128 <= step.frames <= 127:
        raise LinkProtocolError(f"frames {step.frames} does not fit in int8")
    return encode_frame(LINK_STEP, struct.pack("<Bb", step.seq, step.frames))


def encode_counter_reset(reset: CounterReset) -> bytes:
    _check_u8("seq", reset.seq)
    return encode_frame(LINK_COUNTER_RESET, struct.pack("<B", reset.seq))


def encode_telemetry(telemetry: Telemetry) -> bytes:
    _check_u8("version", telemetry.version)
    _check_transport(telemetry.transport)
    if not 0 <= telemetry.flags <= 0xFFFF:
        raise LinkProtocolError(f"flags {telemetry.flags} does not fit in u16")
    if not -2_147_483_648 <= telemetry.frame <= 2_147_483_647:
        raise LinkProtocolError(f"frame {telemetry.frame} does not fit in int32")
    if not 0 <= telemetry.fps_x100 <= 0xFFFF:
        raise LinkProtocolError(f"fps_x100 {telemetry.fps_x100} does not fit in u16")
    _check_u8("panel_rx", telemetry.panel_rx)
    payload = struct.pack(
        "<BBHiHB",
        telemetry.version,
        telemetry.transport,
        telemetry.flags,
        telemetry.frame,
        telemetry.fps_x100,
        telemetry.panel_rx,
    )
    return encode_frame(LINK_TELEMETRY, payload)


def decode_payload(frame: LinkFrame) -> PanelState | StepCommand | CounterReset | Telemetry | None:
    """Turn a CRC-valid frame into a message.

    Unknown types return ``None`` (the receiver ignores them). A known
    type whose payload is shorter than the required prefix also returns
    ``None``. Extra trailing bytes are ignored.
    """
    payload = frame.payload
    if frame.type == LINK_PANEL_STATE:
        if len(payload) < 6:
            return None
        version, transport, framing, exposure = struct.unpack_from("<BBhH", payload)
        flags = payload[6] if len(payload) >= 7 else 0
        fps_set = payload[7] if len(payload) >= 8 else LINK_FPS_DEFAULT
        return PanelState(version, transport, framing, exposure, flags, fps_set)
    if frame.type == LINK_STEP:
        if len(payload) < STEP_LEN:
            return None
        seq, frames = struct.unpack_from("<Bb", payload)
        return StepCommand(seq, frames)
    if frame.type == LINK_COUNTER_RESET:
        if len(payload) < COUNTER_RESET_LEN:
            return None
        return CounterReset(payload[0])
    if frame.type == LINK_TELEMETRY:
        if len(payload) < TELEMETRY_LEN:
            return None
        version, transport, flags, frame_count, fps_x100, panel_rx = struct.unpack_from(
            "<BBHiHB", payload
        )
        return Telemetry(version, transport, flags, frame_count, fps_x100, panel_rx)
    return None


class LinkParser:
    """Streaming decoder. Feed bytes, get every CRC-valid frame back.

    A bad CRC, or a length above ``LINK_MAX_PAYLOAD``, drops the current
    start byte and tries again, matching the resync rule in the header.
    """

    def __init__(self) -> None:
        self._buf = bytearray()

    def reset(self) -> None:
        self._buf.clear()

    def feed(self, data: bytes) -> list[LinkFrame]:
        self._buf.extend(data)
        frames: list[LinkFrame] = []
        while self._buf:
            if self._buf[0] != LINK_SOF:
                del self._buf[0]
                continue
            if len(self._buf) < 4:
                break
            length = self._buf[2]
            if length > LINK_MAX_PAYLOAD:
                del self._buf[0]
                continue
            total = length + 4
            if len(self._buf) < total:
                break
            body = bytes(self._buf[1 : length + 3])
            crc = self._buf[length + 3]
            if link_crc8(body) != crc:
                del self._buf[0]
                continue
            payload = bytes(self._buf[3 : 3 + length])
            frames.append(LinkFrame(self._buf[1], payload))
            del self._buf[:total]
        return frames


class SeqDeduper:
    """Accept a ``seq`` once. A repeat of the last value is a duplicate.

    STEP and COUNTER_RESET both use this rule. The panel sends each
    counter reset three times, about 10 ms apart.
    """

    def __init__(self) -> None:
        self.last: int | None = None

    def accept(self, seq: int) -> bool:
        if self.last is not None and seq == self.last:
            return False
        self.last = seq & 0xFF
        return True


def _check_u8(name: str, value: int) -> None:
    if not 0 <= value <= 0xFF:
        raise LinkProtocolError(f"{name} {value} does not fit in u8")


def _check_transport(value: int) -> None:
    if not 0 <= value < LINK_TRANSPORT_COUNT:
        raise LinkProtocolError(f"transport {value} is outside 0..{LINK_TRANSPORT_COUNT - 1}")
