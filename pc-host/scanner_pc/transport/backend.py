"""Transport backend interface shared by the serial console and the mock."""

from __future__ import annotations

from abc import ABC, abstractmethod
from dataclasses import dataclass
from enum import Enum

from scanner_pc.transport.status_line import ScannerStatus


class TransportError(RuntimeError):
    """The console could not connect, or a command was refused locally."""


class TransportAction(Enum):
    """Buttons on the v0.1 transport bar.

    On the mock Nucleo these change the simulated machine at once.
    On the live F767 text console they are not written to the port:
    ``COM3`` has no play / step / counter-reset command yet.
    """

    STOP = "stop"
    PAUSE = "pause"
    PLAY = "play"
    REV = "rev"
    STEP_BACK = "step_back"
    STEP_FWD = "step_fwd"
    RESET_COUNTER = "reset_counter"

    @property
    def label(self) -> str:
        return _ACTION_LABELS[self]


_ACTION_LABELS = {
    TransportAction.STOP: "Stop",
    TransportAction.PAUSE: "Pause",
    TransportAction.PLAY: "Play",
    TransportAction.REV: "Reverse",
    TransportAction.STEP_BACK: "Step −1",
    TransportAction.STEP_FWD: "Step +1",
    TransportAction.RESET_COUNTER: "Reset counter",
}


@dataclass(frozen=True)
class TransportAck:
    applied: bool
    message: str


@dataclass(frozen=True)
class ConsoleLine:
    """One line for the TX/RX log. ``text`` has no trailing CR/LF."""

    direction: str  # "tx" | "rx" | "info"
    text: str


@dataclass(frozen=True)
class SerialPortInfo:
    device: str
    description: str = ""

    @property
    def label(self) -> str:
        if self.description:
            return f"{self.device} — {self.description}"
        return self.device


# F767 console line buffer is LINE_MAX 96, including the terminating NUL.
CONSOLE_LINE_MAX = 95


class NucleoBackend(ABC):
    """A USART3-shaped console: 115200 8N1 text in, 4 Hz status out."""

    @abstractmethod
    def connect(self, port: str, baud: int = 115200) -> None:
        """Open the console. Raises ``TransportError`` on failure."""

    @abstractmethod
    def disconnect(self) -> None:
        """Release the port. Safe to call when already closed."""

    @abstractmethod
    def send_command(self, command: str) -> list[ConsoleLine]:
        """Send one bench command (no CR). Returns lines known immediately.

        The live port's reply arrives later through ``poll``. The mock
        returns the reply in this list because it has no real delay.
        Commands longer than 95 characters raise ``TransportError``
        (the F767 stops storing at ``LINE_MAX - 1``).
        """

    @abstractmethod
    def request_transport(self, action: TransportAction) -> TransportAck:
        """Ask the machine to change transport state.

        The mock applies it. The serial backend refuses it without
        writing the command, and says why.
        """

    @abstractmethod
    def poll(self, now: float | None = None) -> list[ConsoleLine]:
        """Lines that arrived since the last call (status, stream, RX)."""

    @abstractmethod
    def set_wind(self, feed: str, takeup: str) -> TransportAck:
        """Set feed and take-up A/B wind. Refused while the transport is moving."""
        del feed, takeup
        return TransportAck(False, "This Nucleo backend has no wind command.")

    def status(self) -> ScannerStatus | None:
        """Latest parsed 4 Hz status, if one has been seen."""

    @property
    @abstractmethod
    def connected(self) -> bool:
        ...

    @property
    @abstractmethod
    def port(self) -> str:
        ...

    @property
    def live_serial(self) -> bool:
        """True when this backend talks to a real COM port."""
        return False
