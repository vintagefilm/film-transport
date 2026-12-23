"""Background grab loop. The UI thread never calls into PySpin."""

from __future__ import annotations

import queue
import time
from dataclasses import replace

from PySide6.QtCore import QThread, Signal

from scanner_pc.camera.backend import CameraError, TriggerMode
from scanner_pc.camera.factory import create_backend, pyspin_status


class CameraWorker(QThread):
    frame_ready = Signal(object)
    features_ready = Signal(object)
    devices_listed = Signal(object)
    connected_changed = Signal(bool)
    notice = Signal(str)
    failed = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._queue: queue.Queue = queue.Queue()
        self._stop = False
        self._backend = None
        self._fps = 0.0
        self._fps_stamp = 0.0

    def list_devices(self, kind: str) -> None:
        self._queue.put(("list", kind))

    def open_camera(
        self,
        kind: str,
        device_id: str,
        exposure_us: float,
        gain_db: float,
        trigger_mode: str,
    ) -> None:
        self._queue.put(("open", kind, device_id, exposure_us, gain_db, trigger_mode))

    def close_camera(self) -> None:
        self._queue.put(("close",))

    def set_exposure(self, exposure_us: float) -> None:
        self._queue.put(("exposure", exposure_us))

    def set_gain(self, gain_db: float) -> None:
        self._queue.put(("gain", gain_db))

    def set_trigger(self, trigger_mode: str) -> None:
        self._queue.put(("trigger", trigger_mode))

    def pulse_trigger(self) -> None:
        self._queue.put(("pulse",))

    def refresh_features(self) -> None:
        self._queue.put(("features",))

    def set_feature(self, name: str, value) -> None:
        self._queue.put(("set_feature", name, value))

    def execute_feature(self, name: str) -> None:
        self._queue.put(("exec_feature", name))

    def shutdown(self) -> None:
        self._stop = True
        self._queue.put(("stop",))
        self.wait(4000)

    def run(self) -> None:
        try:
            while not self._stop:
                acquiring = self._backend is not None and self._backend.acquiring
                self._drain(0.0 if acquiring else 0.05)
                backend = self._backend
                if backend is None or not backend.acquiring or self._stop:
                    continue
                try:
                    packet = backend.grab(40)
                except CameraError as exc:
                    self.failed.emit(str(exc))
                    self._close_silent()
                    self.connected_changed.emit(False)
                    continue
                except Exception as exc:
                    self.failed.emit(f"Camera grab failed: {exc}")
                    self._close_silent()
                    self.connected_changed.emit(False)
                    continue
                if packet is None:
                    self.msleep(5)
                    continue
                stamped = replace(packet, fps=self._tick_fps())
                self.frame_ready.emit(stamped)
        finally:
            self._close_silent()

    def _tick_fps(self) -> float:
        now = time.perf_counter()
        if self._fps_stamp:
            dt = now - self._fps_stamp
            if dt > 0:
                instant = 1.0 / dt
                self._fps = instant if self._fps == 0 else (0.8 * self._fps + 0.2 * instant)
        self._fps_stamp = now
        return self._fps

    def _drain(self, wait_s: float) -> None:
        try:
            if wait_s > 0:
                item = self._queue.get(timeout=wait_s)
            else:
                item = self._queue.get_nowait()
        except queue.Empty:
            return
        self._handle(item)
        while not self._stop:
            try:
                item = self._queue.get_nowait()
            except queue.Empty:
                return
            self._handle(item)

    def _handle(self, item: tuple) -> None:
        op = item[0]
        if op == "stop":
            self._stop = True
        elif op == "close":
            self._close_silent()
            self.connected_changed.emit(False)
            self.notice.emit("Camera disconnected.")
        elif op == "list":
            self._list(item[1])
        elif op == "open":
            _, kind, device_id, exposure, gain, trigger = item
            self._open(kind, device_id, exposure, gain, trigger)
        elif op == "exposure" and self._backend is not None:
            self._safe(lambda: self._backend.set_exposure_us(item[1]))
        elif op == "gain" and self._backend is not None:
            self._safe(lambda: self._backend.set_gain_db(item[1]))
        elif op == "trigger" and self._backend is not None:
            self._safe(lambda: self._backend.set_trigger_mode(TriggerMode(item[1])))
        elif op == "pulse" and self._backend is not None:
            self._backend.pulse_trigger()
        elif op == "features":
            self._emit_features()
        elif op == "set_feature" and self._backend is not None:
            self._safe(lambda: self._backend.set_feature(item[1], item[2]))
            self._emit_features()
        elif op == "exec_feature" and self._backend is not None:
            self._safe(lambda: self._backend.execute_feature(item[1]))
            self._emit_features()

    def _list(self, kind: str) -> None:
        try:
            if kind == "mock":
                from scanner_pc.camera.mock import MockCameraBackend

                self.devices_listed.emit(MockCameraBackend().list_devices())
                return
            if kind == "spinnaker":
                from scanner_pc.camera.spinnaker import SpinnakerBackend

                self.devices_listed.emit(SpinnakerBackend().list_devices())
                return
            reason = pyspin_status()
            if reason:
                self.notice.emit(reason)
                from scanner_pc.camera.mock import MockCameraBackend

                self.devices_listed.emit(MockCameraBackend().list_devices())
                return
            from scanner_pc.camera.spinnaker import SpinnakerBackend

            devices = SpinnakerBackend().list_devices()
            if not devices:
                self.notice.emit("Spinnaker reported no cameras. The mock gate is still available.")
                from scanner_pc.camera.mock import MockCameraBackend

                self.devices_listed.emit(MockCameraBackend().list_devices())
                return
            self.devices_listed.emit(devices)
        except CameraError as exc:
            self.failed.emit(str(exc))
            self.devices_listed.emit([])

    def _open(self, kind: str, device_id: str, exposure: float, gain: float, trigger: str) -> None:
        self._close_silent()
        self._fps = 0.0
        self._fps_stamp = 0.0
        try:
            backend, note = create_backend(kind)
            if kind == "spinnaker":
                backend.connect(device_id or None)
            elif kind == "mock":
                backend.connect(None)
            else:
                # Auto already chose. A Spinnaker backend still needs connect;
                # the mock from a fallback connects the same way.
                backend.connect(device_id or None)
            backend.set_exposure_us(exposure)
            backend.set_gain_db(gain)
            backend.set_trigger_mode(TriggerMode(trigger))
            backend.start()
        except CameraError as exc:
            self.failed.emit(str(exc))
            self.connected_changed.emit(False)
            return
        except Exception as exc:
            self.failed.emit(f"Camera open failed: {exc}")
            self.connected_changed.emit(False)
            return
        self._backend = backend
        self.connected_changed.emit(True)
        self._emit_features()
        if note:
            self.notice.emit(note)
        else:
            self.notice.emit(f"Acquiring from {backend.label}.")

    def _safe(self, fn) -> None:
        try:
            fn()
        except CameraError as exc:
            self.failed.emit(str(exc))
        except Exception as exc:
            self.failed.emit(str(exc))

    def _emit_features(self) -> None:
        backend = self._backend
        if backend is None:
            self.features_ready.emit([])
            return
        reader = getattr(backend, "list_features", None)
        if not callable(reader):
            self.features_ready.emit([])
            return
        try:
            self.features_ready.emit(reader())
        except Exception as exc:
            self.failed.emit(f"Could not read camera features: {exc}")

    def _close_silent(self) -> None:
        backend = self._backend
        self._backend = None
        if backend is not None:
            try:
                backend.disconnect()
            except Exception:
                pass
