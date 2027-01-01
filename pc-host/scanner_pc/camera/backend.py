"""Camera backend interface. Frames are RGB888, top-left origin."""

from __future__ import annotations

from abc import ABC, abstractmethod
from dataclasses import dataclass
from enum import Enum


class CameraError(RuntimeError):
    """The camera could not be opened, or a setting was refused."""


class TriggerMode(Enum):
    FREE_RUN = "free_run"
    HARDWARE_LINE0 = "hardware_line0"

    @property
    def label(self) -> str:
        if self is TriggerMode.FREE_RUN:
            return "Free-Run / Continuous"
        return "Hardware Trigger Line 0"


@dataclass(frozen=True)
class CameraDevice:
    serial: str
    model: str
    kind: str  # "spinnaker" or "mock"

    @property
    def label(self) -> str:
        if self.kind == "mock":
            return "Synthetic 16mm gate"
        return f"{self.model}   SN {self.serial}"


@dataclass(frozen=True)
class FramePacket:
    """One displayed frame. ``rgb`` is contiguous RGB888, ``width * height * 3`` bytes."""

    rgb: bytes
    width: int
    height: int
    frame_id: int
    exposure_us: float
    gain_db: float
    trigger_mode: str
    source: str
    device_label: str
    fps: float = 0.0


class CameraBackend(ABC):
    @abstractmethod
    def list_devices(self) -> list[CameraDevice]:
        """Cameras that can be opened. Raises ``CameraError`` if the SDK is missing."""

    @abstractmethod
    def connect(self, device_id: str | None = None) -> None:
        """Open ``device_id`` (a serial), or the preferred camera when it is empty."""

    @abstractmethod
    def disconnect(self) -> None:
        """Stop acquisition and release the SDK. Safe when already closed."""

    @abstractmethod
    def start(self) -> None:
        """Begin acquisition. ``grab`` returns frames after this."""

    @abstractmethod
    def stop(self) -> None:
        """End acquisition but keep the camera open."""

    @abstractmethod
    def grab(self, timeout_ms: int = 50) -> FramePacket | None:
        """The next frame, or ``None`` on timeout (normal while waiting for a trigger)."""

    @abstractmethod
    def set_exposure_us(self, exposure_us: float) -> None:
        ...

    @abstractmethod
    def set_gain_db(self, gain_db: float) -> None:
        ...

    @abstractmethod
    def set_trigger_mode(self, mode: TriggerMode) -> None:
        ...

    def pulse_trigger(self) -> None:
        """Software stand-in for a Line 0 pulse. The mock uses it; Spinnaker ignores it."""

    @property
    @abstractmethod
    def connected(self) -> bool:
        ...

    @property
    @abstractmethod
    def acquiring(self) -> bool:
        ...

    @property
    @abstractmethod
    def label(self) -> str:
        ...
