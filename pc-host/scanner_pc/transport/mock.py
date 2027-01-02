"""Mock NUCLEO-F767ZI console and transport.

Speaks the same USART3 text the bench does:

* a status line in the ``motor_hw_log`` format, four times a second
* the ``help`` / ``enc`` command set from ``console.c``
* streaming encoder lines at 8 Hz, which suppress the status line the
  way ``motor_hw_log`` returns early while ``console_streaming()`` is set

Transport-bar actions update this model directly. They are not console
commands: typing ``play`` on the real board (and here) answers
``unknown command``.
"""

from __future__ import annotations

import time
from dataclasses import dataclass

from scanner_pc.hardware import PULSES_PER_FRAME, PULSES_PER_REV, RUN_FPS_DEFAULT
from scanner_pc.transport.backend import (
    CONSOLE_LINE_MAX,
    ConsoleLine,
    NucleoBackend,
    TransportAck,
    TransportAction,
    TransportError,
)
from scanner_pc.transport.status_line import (
    ScannerStatus,
    format_encoder_line,
    format_status_line,
    parse_status_line,
)

# console_help() in motor-767/Core/Src/console.c, kept in step with that text.
HELP_TEXT = (
    "\r\nUSART3 bench commands (115200 8N1):\r\n"
    "  help                 this list\r\n"
    "  enc                  all three encoders\r\n"
    "  enc 1|2|3            one encoder: pos, raw_cnt, z_count,\r\n"
    "                       last_z_pos, counts_per_rev, rpm\r\n"
    "  enc stream           live print of all three at 8 Hz\r\n"
    "  enc stream 1|2|3     live print of one encoder\r\n"
    "  enc watch            same as enc stream\r\n"
    "  enc stop             stop the live print\r\n"
    "  enc zero             zero all three encoders\r\n"
    "  enc zero 1|2|3       zero one encoder\r\n"
    "  wind                 print feed/take-up A or B\r\n"
    "  wind A A             set feed and take-up wind, stopped only\r\n"
    "  alm                  print reel alarm config\r\n"
    "  alm 1|2 on|off|normal|invert\r\n"
    "                       off ignores that input; invert: low = alarm\r\n"
    "                       invert can hide an unplugged wire, which reads high\r\n"
    "  can status           CAN1 HAL state, bitrate, tx/rx, errors\r\n"
    "  can scan             Exit Motor Mode probe of IDs 0x01..0x10\r\n"
    "  can enable [id]      Enter Motor Mode, default id 0x01\r\n"
    "  can disable [id]     Exit Motor Mode, default id 0x01\r\n"
    "  can zero [id]        Zero Position, default id 0x01\r\n"
    "  can pulse [id] <nm> <ms>\r\n"
    "                       Stage 4 torque pulse, |nm|<=0.15, 1..200 ms\r\n"
    "  can raw <id> <b0> <b1> <b2> <b3> <b4> <b5> <b6> <b7>\r\n"
    "                       send one 8-byte frame; bytes are hex.\r\n"
    "                       can raw is not torque-capped; can pulse is\r\n"
    "  lamp test 1|2|3|4    one COB lamp, 20 us at 500 Hz for 2 s\r\n"
    "  lamp stop            cut the lamp test now\r\n"
    "While streaming, any key stops the live print.\r\n"
    "ENC1 (gate) is the Gate Counter Encoder. ENC2 (dancer1) and\r\n"
    "ENC3 (dancer2) are the dancer encoders. One shaft turn is\r\n"
    "+/-10000 counts. The first Z after boot or enc zero only\r\n"
    "latches; the next Z fills counts_per_rev. Z edges closer than\r\n"
    "500 counts are treated as ringing.\r\n"
    "CAN1 is 1 Mbit/s on PD0/PD1 for the CubeMars GL60 II. Boot\r\n"
    "starts CAN1 and never transmits. Live GL60 II flash:\r\n"
    "P_MAX=12.5 rad, V_MAX=30 rad/s, T_MAX=10 N.m.\r\n"
    "MIT torque: t_ff=(int)((nm+10)*4096/20). 0 N.m is 0x800.\r\n"
)

BOOT_BANNER = "console: help | enc | wind | alm | enc stream | enc stop | enc zero | can | lamp\r\n"

_ENCODER_LABELS = ("ENC1 (gate)", "ENC2 (dancer1)", "ENC3 (dancer2)")

_STATUS_PERIOD_S = 0.250
_STREAM_PERIOD_S = 0.125


def rpm_x100_from_hz(hz: int) -> int:
    """``motor_hz_to_rpm_x100`` for 4000 pulses/rev: ``hz * 60 * 100 / 4000``."""
    return (hz * 3) // 2


@dataclass
class _Encoder:
    label: str
    pos: int = 0
    raw_cnt: int = 0
    z_count: int = 0
    last_z_pos: int = 0
    counts_per_rev: int = 0
    rpm_x100: int = 0

    def zero(self) -> None:
        self.pos = 0
        self.raw_cnt = 0
        self.z_count = 0
        self.last_z_pos = 0
        self.counts_per_rev = 0
        self.rpm_x100 = 0


class MockNucleoBackend(NucleoBackend):
    """In-process F767 console plus a small transport model."""

    def __init__(self, fps: int = RUN_FPS_DEFAULT) -> None:
        self._fps = fps
        self._connected = False
        self._port = ""
        self._encoders = [_Encoder(label) for label in _ENCODER_LABELS]
        self._link = "LINK"
        self._transport = "STOP"
        self._direction = "FWD"
        self._hz = 0
        self._frame = 0
        self._tension = 0
        self._tension_wanted = False
        self._tension_since: float | None = None
        self._fps_set = RUN_FPS_DEFAULT
        self._framing = 0
        self._exposure = 500
        self._stopped_from = "STOP"
        self._blocked = ""
        self._last_step = 0
        self._lamp = 0
        self._alarm = 0
        self._alm1 = 0
        self._alm2 = 0
        self._lat1 = 0
        self._lat2 = 0
        self._alm1_on = 1
        self._alm2_on = 1
        self._alm1_invert = 0
        self._alm2_invert = 0
        self._feed_wind = "A"
        self._takeup_wind = "A"
        self._fault = 0
        self._drop = 0
        self._err = 0
        self._streaming = False
        self._stream_sel = 0  # 0 = all, 1..3 = one encoder
        self._clock_ready = False
        self._last_status = 0.0
        self._last_stream = 0.0
        self._last_motion = 0.0
        self._pulse_residual = 0.0
        self._pulses_into_frame = 0
        self._latest: ScannerStatus | None = None
        self._banner_pending = False
        self._lamp_channel = 0
        self._lamp_started = 0.0
        self._lamp_pulses = 0

    def connect(self, port: str = "MOCK", baud: int = 115200) -> None:
        del baud
        self._connected = True
        self._port = port or "MOCK"
        self._clock_ready = False
        self._banner_pending = True
        self._streaming = False
        self._lamp_channel = 0
        self._latest = self._make_status()

    def disconnect(self) -> None:
        self._connected = False
        self._streaming = False
        self._hz = 0
        self._transport = "STOP"
        self._lamp_channel = 0

    def send_command(self, command: str) -> list[ConsoleLine]:
        if not self._connected:
            raise TransportError("Mock Nucleo is not connected.")
        if "\n" in command or "\r" in command:
            raise TransportError("Send one command, without CR or LF.")
        if len(command) > CONSOLE_LINE_MAX:
            raise TransportError(
                f"Command is {len(command)} characters; the F767 line buffer holds {CONSOLE_LINE_MAX}."
            )
        lines = [ConsoleLine("tx", command)]
        # While streaming, the first received byte stops the print and the
        # rest of that line is discarded. The command is not executed.
        if self._streaming:
            self._streaming = False
            lines.append(ConsoleLine("rx", "enc stream stopped"))
            return lines
        for text in self._exec(command):
            for part in _split_reply(text):
                lines.append(ConsoleLine("rx", part))
        return lines

    def panel_action(self, action: str, value: int | None = None) -> TransportAck:
        """U575 key or screen button. Enforces tension and the preview lamp."""
        if not self._connected:
            raise TransportError("Mock Nucleo is not connected.")
        self._blocked = ""
        self._last_step = 0
        if action == "tension":
            self._set_tension(not self._tension_wanted)
            return TransportAck(True, "Mock tension " + ("on" if self._tension_wanted else "off"))
        if action == "lamp":
            self._set_lamp(not bool(self._lamp))
            return TransportAck(True, "Mock preview lamp " + ("on" if self._lamp else "off"))
        if action == "fps":
            choices = (6, 12, 16, 18, 24)
            index = choices.index(self._fps_set) if self._fps_set in choices else 4
            self._fps_set = choices[(index + 1) % len(choices)]
            self._fps = self._fps_set
            if self._transport in ("PLAY", "PLAY_REV"):
                self._hz = self._fps_set * PULSES_PER_FRAME
            return TransportAck(True, f"Mock FPS SET {self._fps_set}")
        if action == "framing" and value is not None:
            self._framing = max(-500, min(500, int(value)))
            return TransportAck(True, f"Mock framing {self._framing}")
        if action == "exposure" and value is not None:
            self._exposure = max(0, min(1000, int(value)))
            return TransportAck(True, f"Mock exposure {self._exposure}")
        if action == "counter_reset":
            self._frame = 0
            self._latest = self._make_status()
            return TransportAck(True, "Mock counter reset")
        if action == "feed_wind":
            nxt = "B" if self._feed_wind == "A" else "A"
            return self.set_wind(nxt, self._takeup_wind)
        if action == "takeup_wind":
            nxt = "B" if self._takeup_wind == "A" else "A"
            return self.set_wind(self._feed_wind, nxt)

        running = {
            "play": "PLAY",
            "play_rev": "PLAY_REV",
            "fast_fwd": "FAST_FWD",
            "fast_rev": "FAST_REV",
        }
        if action in running and self._transport == running[action]:
            self._stop_transport()
            return TransportAck(True, "Mock transport STOP")

        moving = action in running or action in ("step_fwd", "step_rev")
        if moving:
            if not self._tension:
                self._blocked = "no_tension"
                return TransportAck(False, "NO TENSION")
            if self._lamp:
                self._blocked = "lamp_on"
                return TransportAck(False, "PREVIEW LAMP ON")

        play_hz = self._fps_set * PULSES_PER_FRAME
        fast_hz = min(24000, play_hz * 4)
        if action == "play":
            self._start("PLAY", "FWD", play_hz)
        elif action == "play_rev":
            self._start("PLAY_REV", "REV", play_hz)
        elif action == "fast_fwd":
            self._start("FAST_FWD", "FWD", fast_hz)
        elif action == "fast_rev":
            self._start("FAST_REV", "REV", fast_hz)
        elif action == "step_fwd":
            self._stop_transport()
            self._frame += 1
            self._direction = "FWD"
            self._last_step = 1
            self._nudge_encoders(PULSES_PER_FRAME)
        elif action == "step_rev":
            self._stop_transport()
            self._frame -= 1
            self._direction = "REV"
            self._last_step = -1
            self._nudge_encoders(-PULSES_PER_FRAME)
        else:
            return TransportAck(False, f"Unknown panel action {action}")
        self._latest = self._make_status()
        return TransportAck(True, f"Mock transport {self._transport}")

    def panel_snapshot(self):
        from scanner_pc.transport.panel import PanelSnapshot

        taut = bool(self._tension)
        return PanelSnapshot(
            link_text="PC SIMULATOR",
            link_tone="warn",
            fps_set=self._fps_set,
            frame=self._frame,
            fps_x100=(self._hz * 100) // PULSES_PER_FRAME,
            transport=self._transport,
            stopped_from=self._stopped_from,
            step=self._last_step,
            blocked=self._blocked,
            tension_wanted=self._tension_wanted,
            tension_taut=taut,
            lamp_wanted=bool(self._lamp),
            lamp_on=bool(self._lamp),
            motor=self._hz > 0,
            framing=self._framing,
            exposure=self._exposure,
            hz=self._hz,
            rpm=rpm_x100_from_hz(self._hz) / 100.0,
            direction=self._direction,
            alarm=self._alarm,
            alm1=self._alm1,
            alm2=self._alm2,
            feed_wind=self._feed_wind,
            takeup_wind=self._takeup_wind,
            fault=self._fault,
            drop=self._drop,
            err=self._err,
        )

    def request_transport(self, action: TransportAction) -> TransportAck:
        if not self._connected:
            raise TransportError("Mock Nucleo is not connected.")
        self._apply(action)
        self._latest = self._make_status()
        return TransportAck(
            True,
            f"Mock transport: {self._transport}  dir={self._direction}  frame={self._frame}",
        )

    def poll(self, now: float | None = None) -> list[ConsoleLine]:
        if not self._connected:
            return []
        if now is None:
            now = time.monotonic()
        lines: list[ConsoleLine] = []
        if not self._clock_ready:
            self._last_status = now - _STATUS_PERIOD_S
            self._last_stream = now
            self._last_motion = now
            self._clock_ready = True
        if self._banner_pending:
            self._banner_pending = False
            lines.append(ConsoleLine("rx", BOOT_BANNER.strip()))
        self._advance(now)
        self._settle_tension(now)
        done = self._finish_lamp_if_due(now)
        if done:
            lines.append(ConsoleLine("rx", done))
        if self._streaming:
            if now - self._last_stream >= _STREAM_PERIOD_S:
                self._last_stream = now
                for text in self._encoder_dump(self._stream_sel):
                    lines.append(ConsoleLine("rx", text.strip()))
            return lines
        if now - self._last_status >= _STATUS_PERIOD_S:
            self._last_status = now
            raw = format_status_line(
                link=self._link,
                transport=self._transport,
                direction=self._direction,
                hz=self._hz,
                rpm_x100=rpm_x100_from_hz(self._hz),
                frame=self._frame,
                tension=self._tension,
                lamp=self._lamp,
                alarm=self._alarm,
                fault=self._fault,
                drop=self._drop,
                err=self._err,
                wind=f"{self._feed_wind}{self._takeup_wind}",
                alm1=self._alm1,
                alm2=self._alm2,
                lat1=self._lat1,
                lat2=self._lat2,
                acfg=self._acfg(),
            )
            self._latest = parse_status_line(raw)
            lines.append(ConsoleLine("rx", raw.strip()))
        return lines

    def status(self) -> ScannerStatus | None:
        if self._latest is None and self._connected:
            self._latest = self._make_status()
        return self._latest

    @property
    def connected(self) -> bool:
        return self._connected

    @property
    def port(self) -> str:
        return self._port

    def _set_tension(self, on: bool) -> None:
        self._tension_wanted = on
        if not on:
            self._tension = 0
            if self._hz > 0:
                self._stop_transport()
        else:
            # Firmware brings the simulated taut flag on 1000 ms after the request.
            self._tension_since = None

    def _settle_tension(self, now: float) -> None:
        if not self._tension_wanted or self._tension:
            return
        if self._tension_since is None:
            self._tension_since = now
            return
        if now - self._tension_since >= 1.0:
            self._tension = 1

    def _set_lamp(self, on: bool) -> None:
        self._lamp = 1 if on else 0
        if on and self._hz > 0:
            self._stop_transport()

    def _start(self, transport: str, direction: str, hz: int) -> None:
        self._transport = transport
        self._direction = direction
        self._hz = hz
        self._stopped_from = "STOP"
        signed = rpm_x100_from_hz(hz)
        self._set_encoder_rpm(signed if direction == "FWD" else -signed)
        self._latest = self._make_status()

    def _stop_transport(self) -> None:
        if self._transport in ("PLAY", "PLAY_REV", "FAST_FWD", "FAST_REV"):
            self._stopped_from = self._transport
        self._transport = "STOP"
        self._hz = 0
        self._set_encoder_rpm(0)
        self._latest = self._make_status()

    def _apply(self, action: TransportAction) -> None:
        play_hz = self._fps_set * PULSES_PER_FRAME
        if action is TransportAction.STOP:
            self._transport = "STOP"
            self._hz = 0
            self._set_encoder_rpm(0)
        elif action is TransportAction.PAUSE:
            self._transport = "PAUSE"
            self._hz = 0
            self._set_encoder_rpm(0)
        elif action is TransportAction.PLAY:
            self._transport = "PLAY"
            self._direction = "FWD"
            self._hz = play_hz
            self._set_encoder_rpm(rpm_x100_from_hz(play_hz))
        elif action is TransportAction.REV:
            self._transport = "PLAY_REV"
            self._direction = "REV"
            self._hz = play_hz
            self._set_encoder_rpm(-rpm_x100_from_hz(play_hz))
        elif action is TransportAction.STEP_FWD:
            self._frame += 1
            self._direction = "FWD"
            self._transport = "STOP"
            self._hz = 0
            self._set_encoder_rpm(0)
            self._nudge_encoders(+PULSES_PER_FRAME)
        elif action is TransportAction.STEP_BACK:
            self._frame -= 1
            self._direction = "REV"
            self._transport = "STOP"
            self._hz = 0
            self._set_encoder_rpm(0)
            self._nudge_encoders(-PULSES_PER_FRAME)
        elif action is TransportAction.RESET_COUNTER:
            self._frame = 0
        self._pulse_residual = 0.0
        self._pulses_into_frame = 0

    def _advance(self, now: float) -> None:
        dt = now - self._last_motion
        self._last_motion = now
        if dt <= 0 or self._hz <= 0:
            return
        self._pulse_residual += self._hz * dt
        whole = int(self._pulse_residual)
        if whole <= 0:
            return
        self._pulse_residual -= whole
        signed = whole if self._direction == "FWD" else -whole
        self._nudge_encoders(signed)
        self._pulses_into_frame += whole
        frames = self._pulses_into_frame // PULSES_PER_FRAME
        self._pulses_into_frame %= PULSES_PER_FRAME
        if self._direction == "REV":
            self._frame -= frames
        else:
            self._frame += frames
        self._latest = self._make_status()

    def _nudge_encoders(self, pulses: int) -> None:
        # 10000 counts/rev and 4000 pulses/rev → 2.5 counts per pulse.
        # Keep it integral: 5 counts per 2 pulses, with the remainder dropped
        # on a single step (250 pulses → 625 counts). Close enough for the log.
        counts = int(pulses * 10000 / PULSES_PER_REV)
        for enc in self._encoders:
            enc.pos += counts
            enc.raw_cnt = enc.pos & 0xFFFF

    def _set_encoder_rpm(self, rpm_x100: int) -> None:
        for enc in self._encoders:
            enc.rpm_x100 = rpm_x100

    def _make_status(self) -> ScannerStatus:
        parsed = parse_status_line(
            format_status_line(
                link=self._link,
                transport=self._transport,
                direction=self._direction,
                hz=self._hz,
                rpm_x100=rpm_x100_from_hz(self._hz),
                frame=self._frame,
                tension=self._tension,
                lamp=self._lamp,
                alarm=self._alarm,
                fault=self._fault,
                drop=self._drop,
                err=self._err,
                wind=f"{self._feed_wind}{self._takeup_wind}",
                alm1=self._alm1,
                alm2=self._alm2,
                lat1=self._lat1,
                lat2=self._lat2,
                acfg=self._acfg(),
            )
        )
        assert parsed is not None
        return parsed

    def set_wind(self, feed: str, takeup: str) -> TransportAck:
        feed = feed.upper()
        takeup = takeup.upper()
        if feed not in ("A", "B") or takeup not in ("A", "B"):
            return TransportAck(False, "wind refused: bad value")
        if self._hz > 0 or self._transport not in ("STOP", "PAUSE"):
            return TransportAck(False, "wind refused: transport moving")
        self._feed_wind = feed
        self._takeup_wind = takeup
        self._latest = self._make_status()
        return TransportAck(True, f"wind ok {feed}{takeup}")

    def _acfg(self) -> str:
        def one(on: int, invert: int) -> str:
            if not on:
                return "X"
            return "I" if invert else "N"

        return f"1{one(self._alm1_on, self._alm1_invert)}2{one(self._alm2_on, self._alm2_invert)}"

    def _alarm_active(self, raw: int, on: int, invert: int) -> int:
        if not on:
            return 0
        if invert:
            return 0 if raw else 1
        return 1 if raw else 0

    def set_alarms(self, alm1: int, alm2: int) -> None:
        self._alm1 = 1 if alm1 else 0
        self._alm2 = 1 if alm2 else 0
        if self._alarm_active(self._alm1, self._alm1_on, self._alm1_invert):
            self._lat1 = 1
        if self._alarm_active(self._alm2, self._alm2_on, self._alm2_invert):
            self._lat2 = 1
        self._alarm = 1 if (self._lat1 or self._lat2) else 0
        self._fault = self._alarm
        if self._lat1 and self._lat2:
            self._stop_transport()
        self._latest = self._make_status()

    def _exec(self, command: str) -> list[str]:
        parts = command.strip().split()
        if not parts:
            return []
        cmd, rest = parts[0], parts[1:]
        if cmd in ("help", "?"):
            if rest:
                return ["unknown command. type help\r\n"]
            return [HELP_TEXT]
        if cmd == "can":
            return self._exec_can(rest)
        if cmd == "wind":
            return self._exec_wind(rest)
        if cmd == "alm":
            return self._exec_alm(rest)
        if cmd == "lamp":
            return self._exec_lamp(rest)
        if cmd != "enc":
            return ["unknown command. type help\r\n"]
        if not rest:
            return self._encoder_dump(0)
        verb = rest[0]
        which = rest[1] if len(rest) > 1 else ""
        extra = rest[2:]
        if extra:
            return ["usage: enc | enc 1|2|3 | enc stream | enc stop | enc zero\r\n"]
        index = _parse_index(verb)
        if index is not None and which == "":
            return self._encoder_dump(index)
        if verb in ("stream", "watch"):
            sel = 0
            if which:
                sel_index = _parse_index(which)
                if sel_index is None:
                    return ["usage: enc stream | enc stream 1|2|3\r\n"]
                sel = sel_index
            self._streaming = True
            self._stream_sel = sel
            return ["enc stream 8 Hz. any key or enc stop to halt\r\n"]
        if verb == "stop":
            if which:
                return ["usage: enc | enc 1|2|3 | enc stream | enc stop | enc zero\r\n"]
            return ["enc stream already stopped\r\n"]
        if verb == "zero":
            index = 0
            if which:
                parsed = _parse_index(which)
                if parsed is None:
                    return ["usage: enc zero | enc zero 1|2|3\r\n"]
                index = parsed
            self._zero(index)
            return ["enc zeroed\r\n", *self._encoder_dump(index)]
        return ["usage: enc | enc 1|2|3 | enc stream | enc stop | enc zero\r\n"]

    def _motors_busy(self) -> bool:
        return self._hz > 0 or self._transport not in ("STOP", "PAUSE")

    def _finish_lamp_if_due(self, now: float) -> str | None:
        if self._lamp_channel == 0:
            return None
        if self._alarm:
            pulses = min(1000, int((now - self._lamp_started) * 500))
            self._lamp_channel = 0
            return f"lamp off: alarm pulses={pulses}"
        if self._motors_busy():
            pulses = min(1000, int((now - self._lamp_started) * 500))
            self._lamp_channel = 0
            return f"lamp off: motor started pulses={pulses}"
        if now - self._lamp_started >= 2.0:
            channel = self._lamp_channel
            self._lamp_channel = 0
            return f"lamp test {channel} done pulses=1000"
        return None

    def _exec_lamp(self, rest: list[str]) -> list[str]:
        if rest == ["stop"]:
            if self._lamp_channel == 0:
                return ["lamp stop pulses=0\r\n"]
            pulses = min(1000, int((time.monotonic() - self._lamp_started) * 500))
            self._lamp_channel = 0
            return [f"lamp stop pulses={pulses}\r\n"]
        if len(rest) == 2 and rest[0] == "test" and rest[1] in ("1", "2", "3", "4"):
            if self._lamp_channel:
                return ["lamp test rejected: already running\r\n"]
            if self._motors_busy():
                return ["lamp test rejected: motor moving or commanded\r\n"]
            self._lamp_channel = int(rest[1])
            self._lamp_started = time.monotonic()
            self._lamp_pulses = 0
            return ["lamp test started\r\n"]
        return ["usage: lamp test 1|2|3|4 | lamp stop\r\n"]

    def _exec_wind(self, rest: list[str]) -> list[str]:
        if not rest:
            return [
                f"wind={self._feed_wind}{self._takeup_wind} "
                f"alm1={self._alm1} alm2={self._alm2}\r\n"
            ]
        if len(rest) == 1 and len(rest[0]) == 2:
            feed, takeup = rest[0][0], rest[0][1]
        elif len(rest) == 2:
            feed, takeup = rest[0], rest[1]
        else:
            return ["usage: wind | wind A A | wind A B\r\n"]
        ack = self.set_wind(feed, takeup)
        return [ack.message + "\r\n"]

    def _exec_alm(self, rest: list[str]) -> list[str]:
        if rest:
            if len(rest) != 2 or rest[0] not in ("1", "2") or rest[1] not in (
                "on",
                "off",
                "normal",
                "invert",
            ):
                return ["usage: alm | alm 1|2 on|off|normal|invert\r\n"]
            reel, action = rest
            if reel == "1":
                if action == "on":
                    self._alm1_on = 1
                elif action == "off":
                    self._alm1_on = 0
                    self._lat1 = 0
                elif action == "normal":
                    self._alm1_invert = 0
                else:
                    self._alm1_invert = 1
            else:
                if action == "on":
                    self._alm2_on = 1
                elif action == "off":
                    self._alm2_on = 0
                    self._lat2 = 0
                elif action == "normal":
                    self._alm2_invert = 0
                else:
                    self._alm2_invert = 1
            self._alarm = 1 if (self._lat1 or self._lat2) else 0
            self._fault = self._alarm
        return [
            f"alm acfg={self._acfg()} lat1={self._lat1} lat2={self._lat2} "
            f"alm1={self._alm1} alm2={self._alm2}\r\n"
        ]

    def _exec_can(self, rest: list[str]) -> list[str]:
        """Short CAN1 replies so the bench card can be tried on the mock."""
        if not rest:
            return ["usage: can status | scan | enable | disable | zero | pulse | raw\r\n"]
        verb = rest[0]
        if verb == "status" and len(rest) == 1:
            return [
                "CAN1 state=READY bitrate=1000000 tx_count=0 rx_count=0 "
                "hal_err=0x00000000 esr ewg=0 epv=0 bof=0 ready=1\r\n",
                "last_rx none\r\n",
            ]
        if verb == "scan" and len(rest) == 1:
            return [
                "can scan 0x01..0x10 Exit Motor Mode\r\n",
                "can scan: no replies\r\n",
            ]
        if verb in ("enable", "disable", "zero"):
            motor_id = rest[1] if len(rest) > 1 else "0x01"
            return [
                f"tx id={motor_id} data=FF FF FF FF FF FF FF FF\r\n",
                "rx none\r\n",
            ]
        if verb == "pulse" and len(rest) >= 3:
            motor_id, nm, ms = rest[-3], rest[-2], rest[-1]
            return [
                f"can pulse id={motor_id} nm_mnm=30 ms={ms} t_ff=0x805\r\n",
                "ENC3 before=0 after=0 delta_counts=0\r\n",
                "rx none\r\n",
            ]
        return ["usage: can status | scan | enable | disable | zero | pulse | raw\r\n"]

    def _zero(self, index: int) -> None:
        if index == 0:
            for enc in self._encoders:
                enc.zero()
            return
        self._encoders[index - 1].zero()

    def _encoder_dump(self, sel: int) -> list[str]:
        if 1 <= sel <= 3:
            chosen = [self._encoders[sel - 1]]
        else:
            chosen = list(self._encoders)
        return [
            format_encoder_line(
                label=enc.label,
                pos=enc.pos,
                raw_cnt=enc.raw_cnt,
                z_count=enc.z_count,
                last_z_pos=enc.last_z_pos,
                counts_per_rev=enc.counts_per_rev,
                rpm_x100=enc.rpm_x100,
            )
            for enc in chosen
        ]


def _parse_index(text: str) -> int | None:
    if len(text) == 1 and text in "123":
        return int(text)
    return None


def _split_reply(text: str) -> list[str]:
    parts = text.replace("\r\n", "\n").split("\n")
    return [part for part in parts if part != ""]
