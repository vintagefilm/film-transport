"""Mock camera that renders a 16mm gate without Spinnaker or a Blackfly."""

from __future__ import annotations

import time

import numpy as np

from scanner_pc.camera.backend import (
    CameraBackend,
    CameraDevice,
    CameraError,
    FramePacket,
    TriggerMode,
)
from scanner_pc.camera.features import LOCKED_WHILE_STREAMING, FeatureNode
from scanner_pc.camera.film import render_frame
from scanner_pc.camera.mock_features import MockFeatureStore

# Quarter of the Blackfly S raster (2448 x 2048). Same 6:5 aspect, light
# enough to paint many times a second on the PC while the viewport scales it.
MOCK_WIDTH = 816
MOCK_HEIGHT = 680
_FREE_RUN_FPS = 12.0


class MockCameraBackend(CameraBackend):
    def __init__(self, width: int = MOCK_WIDTH, height: int = MOCK_HEIGHT, pace_s: float | None = None) -> None:
        self._width = width
        self._height = height
        self._period = (1.0 / _FREE_RUN_FPS) if pace_s is None else max(0.0, pace_s)
        self._connected = False
        self._acquiring = False
        self._exposure_us = 8000.0
        self._gain_db = 0.0
        self._trigger = TriggerMode.FREE_RUN
        self._frame_id = 0
        self._armed = False
        self._last_grab = 0.0
        self._features = MockFeatureStore()
        self._paused_for_write = False

    def list_devices(self) -> list[CameraDevice]:
        return [CameraDevice("MOCK", "Synthetic 16mm gate", "mock")]

    def connect(self, device_id: str | None = None) -> None:
        del device_id
        self._connected = True
        self._frame_id = 0
        self._armed = False

    def disconnect(self) -> None:
        self._acquiring = False
        self._connected = False
        self._armed = False

    def start(self) -> None:
        if not self._connected:
            raise CameraError("Mock camera is not connected.")
        self._acquiring = True
        self._last_grab = 0.0

    def stop(self) -> None:
        self._acquiring = False

    def grab(self, timeout_ms: int = 50) -> FramePacket | None:
        if not self._acquiring:
            return None
        if self._trigger is TriggerMode.HARDWARE_LINE0:
            if not self._armed:
                return None
            self._armed = False
            return self._packet()
        now = time.perf_counter()
        period = self._period
        if period > 0 and self._last_grab:
            remaining = period - (now - self._last_grab)
            if remaining > 0:
                budget = max(0.0, timeout_ms / 1000.0)
                if remaining > budget:
                    if budget:
                        time.sleep(budget)
                    return None
                time.sleep(remaining)
        self._frame_id += 1
        self._last_grab = time.perf_counter()
        return self._packet()

    def set_exposure_us(self, exposure_us: float) -> None:
        self._exposure_us = float(np.clip(exposure_us, 100.0, 50_000.0))

    def set_gain_db(self, gain_db: float) -> None:
        self._gain_db = float(np.clip(gain_db, 0.0, 24.0))

    def set_trigger_mode(self, mode: TriggerMode) -> None:
        self._trigger = mode
        self._armed = False

    def list_features(self) -> list[FeatureNode]:
        if not self._connected:
            return []
        return self._features.nodes(
            exposure_us=self._exposure_us,
            gain_db=self._gain_db,
            trigger_mode=self._trigger.value,
            acquiring=self._acquiring,
        )

    def set_feature(self, name: str, value) -> None:
        if not self._connected:
            raise CameraError("Mock camera is not connected.")
        nodes = {node.name: node for node in self.list_features()}
        node = nodes.get(name)
        if node is None:
            raise CameraError(f"{name} is not on the mock camera.")
        if not node.writable or node.kind == "command":
            raise CameraError(f"{name} is not writable.")
        resume = False
        if self._acquiring and name in LOCKED_WHILE_STREAMING:
            self.stop()
            resume = True
        try:
            self._apply_feature(name, value, node)
        finally:
            if resume:
                self.start()

    def execute_feature(self, name: str) -> None:
        if name == "TriggerSoftware":
            if self._trigger is TriggerMode.HARDWARE_LINE0:
                self.pulse_trigger()
            return
        if name in ("UserSetLoad", "UserSetSave"):
            return
        raise CameraError(f"{name} is not a mock command.")

    def pulse_trigger(self) -> None:
        if self._trigger is not TriggerMode.HARDWARE_LINE0:
            return
        self._frame_id += 1
        self._armed = True

    @property
    def connected(self) -> bool:
        return self._connected

    @property
    def acquiring(self) -> bool:
        return self._acquiring

    @property
    def label(self) -> str:
        return f"Mock 16mm gate  {self._width}×{self._height}"

    def _apply_feature(self, name: str, value, node: FeatureNode) -> None:
        if name == "ExposureTime":
            self.set_exposure_us(float(value))
            return
        if name == "Gain":
            self.set_gain_db(float(value))
            return
        if name == "TriggerMode":
            self.set_trigger_mode(
                TriggerMode.HARDWARE_LINE0 if str(value) == "On" else TriggerMode.FREE_RUN
            )
            return
        if node.kind == "enum" and str(value) not in node.entries:
            raise CameraError(f"{name} has no entry {value!r}.")
        if node.kind in ("float", "int") and node.minimum is not None and node.maximum is not None:
            number = float(value)
            if number < node.minimum or number > node.maximum:
                raise CameraError(f"{name} {value} is outside {node.minimum}..{node.maximum}.")
            value = int(number) if node.kind == "int" else number
        if node.kind == "bool":
            value = bool(value)
        self._features.remember(name, value)

    def _packet(self) -> FramePacket:
        image = render_frame(
            self._width,
            self._height,
            self._frame_id,
            self._exposure_us,
            self._gain_db,
            self._trigger.value,
            seed=1,
        )
        return FramePacket(
            rgb=np.ascontiguousarray(image).tobytes(),
            width=self._width,
            height=self._height,
            frame_id=self._frame_id,
            exposure_us=self._exposure_us,
            gain_db=self._gain_db,
            trigger_mode=self._trigger.value,
            source="mock",
            device_label=self.label,
        )
