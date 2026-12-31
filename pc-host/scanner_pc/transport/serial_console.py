"""Live F767 USART3 console over pyserial (115200 8N1).

The port is the ST-LINK virtual COM port, ``COM3`` on DDR5X. It prints
the 4 Hz ``motor_hw_log`` line and accepts the ``console.c`` bench
commands. It does not accept transport commands. ``request_transport``
returns a Phase 2 notice and writes nothing.
"""

from __future__ import annotations

from scanner_pc.hardware import NUCLEO_BAUD
from scanner_pc.transport.backend import (
    CONSOLE_LINE_MAX,
    ConsoleLine,
    NucleoBackend,
    SerialPortInfo,
    TransportAck,
    TransportAction,
    TransportError,
)
from scanner_pc.transport.status_line import ScannerStatus, parse_status_line

_PHASE2 = (
    "Two-way transport control awaits Phase 2 firmware. "
    "{label} was not sent to {port}. "
    "COM3 is the F767 text console: it prints the 4 Hz status line and "
    "accepts help / enc. Play, step and counter reset are the binary "
    "link (0xA5 PANEL_STATE / STEP / COUNTER_RESET), which is UART4 "
    "between the panel and the F767 today."
)


def list_serial_ports() -> list[SerialPortInfo]:
    try:
        from serial.tools import list_ports
    except ImportError as exc:  # pragma: no cover - pyserial is a required dep
        raise TransportError("pyserial is not installed.") from exc
    found: list[SerialPortInfo] = []
    for port in list_ports.comports():
        found.append(SerialPortInfo(port.device, port.description or ""))
    return found


class SerialConsoleBackend(NucleoBackend):
    """Reads and writes one COM port. Call it from a single worker thread."""

    def __init__(self, port_factory=None) -> None:
        self._port_factory = port_factory or _open_serial
        self._ser = None
        self._port = ""
        self._rx = bytearray()
        self._latest: ScannerStatus | None = None

    def connect(self, port: str, baud: int = NUCLEO_BAUD) -> None:
        if self._ser is not None:
            self.disconnect()
        if not port:
            raise TransportError("No COM port selected.")
        try:
            self._ser = self._port_factory(port, baud)
        except TransportError:
            raise
        except Exception as exc:
            raise TransportError(f"Could not open {port} at {baud} 8N1: {exc}") from exc
        self._port = port
        self._rx.clear()
        self._latest = None

    def disconnect(self) -> None:
        ser = self._ser
        self._ser = None
        if ser is not None:
            try:
                ser.close()
            except Exception:
                pass

    def send_command(self, command: str) -> list[ConsoleLine]:
        if not self.connected:
            raise TransportError("Serial console is not connected.")
        if "\n" in command or "\r" in command:
            raise TransportError("Send one command, without CR or LF.")
        if len(command) > CONSOLE_LINE_MAX:
            raise TransportError(
                f"Command is {len(command)} characters; the F767 line buffer holds {CONSOLE_LINE_MAX}."
            )
        try:
            payload = (command + "\r").encode("ascii")
        except UnicodeEncodeError as exc:
            raise TransportError("Console commands are ASCII.") from exc
        try:
            self._ser.write(payload)
        except Exception as exc:
            raise TransportError(f"Write to {self._port} failed: {exc}") from exc
        return [ConsoleLine("tx", command)]

    def panel_action(self, action: str, value: int | None = None) -> TransportAck:
        del value
        return TransportAck(
            False,
            _PHASE2.format(label=action, port=self._port or "COM3"),
        )

    def set_wind(self, feed: str, takeup: str) -> TransportAck:
        command = f"wind {feed.upper()} {takeup.upper()}"
        self.send_command(command)
        return TransportAck(True, f"Sent {command} to {self._port or 'COM3'}.")

    def request_transport(self, action: TransportAction) -> TransportAck:
        return TransportAck(
            False,
            _PHASE2.format(label=action.label, port=self._port or "COM3"),
        )

    def poll(self, now: float | None = None) -> list[ConsoleLine]:
        del now
        if not self.connected:
            return []
        lines: list[ConsoleLine] = []
        for text in self._read_text():
            parsed = parse_status_line(text)
            if parsed is not None:
                self._latest = parsed
            lines.append(ConsoleLine("rx", text))
        return lines

    def status(self) -> ScannerStatus | None:
        return self._latest

    @property
    def connected(self) -> bool:
        return self._ser is not None and bool(getattr(self._ser, "is_open", True))

    @property
    def port(self) -> str:
        return self._port

    @property
    def live_serial(self) -> bool:
        return True

    def _read_text(self) -> list[str]:
        ser = self._ser
        if ser is None:
            return []
        try:
            waiting = int(getattr(ser, "in_waiting", 0) or 0)
            if waiting <= 0:
                return []
            chunk = ser.read(waiting)
        except Exception as exc:
            raise TransportError(f"Read from {self._port} failed: {exc}") from exc
        if not chunk:
            return []
        self._rx.extend(chunk)
        lines: list[str] = []
        while True:
            break_at = _next_break(self._rx)
            if break_at is None:
                break
            raw = self._rx[:break_at]
            drop = break_at + 1
            if self._rx[break_at : break_at + 1] == b"\r" and self._rx[break_at + 1 : break_at + 2] == b"\n":
                drop = break_at + 2
            del self._rx[:drop]
            text = raw.decode("ascii", errors="replace").strip()
            if text:
                lines.append(text)
        if len(self._rx) > 8192:
            del self._rx[:-1024]
        return lines


def _next_break(buf: bytearray) -> int | None:
    newline = buf.find(b"\n")
    carriage = buf.find(b"\r")
    if newline < 0 and carriage < 0:
        return None
    if newline < 0:
        return carriage
    if carriage < 0:
        return newline
    return min(newline, carriage)


def _open_serial(port: str, baud: int):
    try:
        import serial
    except ImportError as exc:  # pragma: no cover
        raise TransportError("pyserial is not installed.") from exc
    try:
        return serial.Serial(
            port=port,
            baudrate=baud,
            bytesize=serial.EIGHTBITS,
            parity=serial.PARITY_NONE,
            stopbits=serial.STOPBITS_ONE,
            timeout=0.05,
            write_timeout=0.5,
        )
    except serial.SerialException as exc:
        text = str(exc)
        lowered = text.lower()
        if "permission" in lowered or "access is denied" in lowered or "busy" in lowered:
            raise TransportError(
                f"{port} is busy. Close PuTTY or any other program that has the port open."
            ) from exc
        raise TransportError(f"Could not open {port} at {baud} 8N1: {exc}") from exc
