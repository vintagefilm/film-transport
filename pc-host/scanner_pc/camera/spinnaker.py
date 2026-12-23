"""FLIR Spinnaker (PySpin) backend for the Blackfly S.

``PySpin`` is imported inside the functions that need it. The desktop
shell imports this module at startup and still runs when the Spinnaker
SDK is not installed — ``list_devices`` and ``connect`` raise
``CameraError`` with install instructions instead of failing at import.

Acquisition cleanup, in order, when a camera was started:

1. ``Image.Release()`` on every grabbed image
2. ``EndAcquisition()`` if ``BeginAcquisition()`` succeeded
3. ``DeInit()``
4. drop the camera reference
5. ``CameraList.Clear()``
6. ``System.ReleaseInstance()`` for the matching ``GetInstance()``
"""

from __future__ import annotations

from scanner_pc.camera.backend import (
    CameraBackend,
    CameraDevice,
    CameraError,
    FramePacket,
    TriggerMode,
)
from scanner_pc.hardware import BLACKFLY_MODEL, BLACKFLY_SERIAL

_INSTALL = (
    "PySpin is not installed, so the Blackfly S cannot be opened. "
    "Install the Teledyne Spinnaker SDK for Windows (the same version as "
    "the wheel), then install the Python 3.12 win_amd64 wheel "
    "(spinnaker_python-*-cp312-cp312-win_amd64.whl) into this venv. "
    "Setup-ScannerPC.ps1 picks the wheel up from pc-host\\wheels or from "
    "PYSPIN_WHEEL. Until then, choose Mock Camera — the shell runs without it."
)

_PIXEL_PREFERENCE = ("RGB8", "BGR8", "BayerRG8", "BayerBG8", "BayerGR8", "BayerGB8", "Mono8")


def pyspin_import_error() -> str | None:
    """``None`` when ``PySpin`` imports, otherwise a short reason."""
    try:
        import PySpin  # noqa: F401
    except Exception as exc:
        return f"{type(exc).__name__}: {exc}"
    return None


def _require_pyspin():
    try:
        import PySpin
    except Exception as exc:
        raise CameraError(f"{_INSTALL} ({type(exc).__name__}: {exc})") from exc
    return PySpin


class SpinnakerBackend(CameraBackend):
    def __init__(self) -> None:
        self._system = None
        self._cam_list = None
        self._cam = None
        self._pyspin = None
        self._processor = None
        self._acquiring = False
        self._exposure_us = 8000.0
        self._gain_db = 0.0
        self._trigger = TriggerMode.FREE_RUN
        self._frame_id = 0
        self._label = "Spinnaker"
        self._serial = ""
        self._pixel_format = ""

    def list_devices(self) -> list[CameraDevice]:
        PySpin = _require_pyspin()
        system = PySpin.System.GetInstance()
        cam_list = system.GetCameras()
        cam = None
        try:
            devices: list[CameraDevice] = []
            for index in range(int(cam_list.GetSize())):
                # PySpin keeps the camera alive while this name is bound.
                # ReleaseInstance raises SpinnakerException -1004 if any
                # camera handle is still held, which is what happened on
                # DDR5X with the Blackfly attached.
                cam = cam_list.GetByIndex(index)
                try:
                    serial, model = _identity(PySpin, cam)
                    devices.append(CameraDevice(serial or "?", model or "Unknown", "spinnaker"))
                finally:
                    del cam
                    cam = None
            devices.sort(key=lambda item: (item.serial != BLACKFLY_SERIAL, item.model, item.serial))
            return devices
        finally:
            if cam is not None:
                del cam
                cam = None
            try:
                cam_list.Clear()
            finally:
                del cam_list
                system.ReleaseInstance()

    def connect(self, device_id: str | None = None) -> None:
        PySpin = _require_pyspin()
        self.disconnect()
        system = PySpin.System.GetInstance()
        cam_list = system.GetCameras()
        self._pyspin = PySpin
        self._system = system
        self._cam_list = cam_list
        try:
            if cam_list.GetSize() == 0:
                raise CameraError(
                    "Spinnaker is installed but no camera was found. "
                    "Check the USB3 cable on the Blackfly S "
                    f"({BLACKFLY_MODEL}, SN {BLACKFLY_SERIAL})."
                )
            cam = self._pick(cam_list, device_id)
            cam.Init()
            self._cam = cam
            serial, model = _identity(PySpin, cam)
            self._serial = serial
            self._label = f"{model or BLACKFLY_MODEL}   SN {serial or '?'}"
            self._processor = PySpin.ImageProcessor()
            try:
                self._processor.SetColorProcessing(PySpin.SPINNAKER_COLOR_PROCESSING_EDGE_SENSING)
            except Exception:
                pass
            self._configure_stream()
            self._apply_pixel_format()
            self._apply_trigger()
            self._apply_exposure()
            self._apply_gain()
        except CameraError:
            self.disconnect()
            raise
        except Exception as exc:
            self.disconnect()
            raise CameraError(f"Could not open the Blackfly: {exc}") from exc

    def disconnect(self) -> None:
        cam = self._cam
        self._cam = None
        if cam is not None:
            try:
                if self._acquiring:
                    cam.EndAcquisition()
            except Exception:
                pass
            try:
                if cam.IsInitialized():
                    cam.DeInit()
            except Exception:
                pass
        self._acquiring = False
        self._processor = None
        cam_list = self._cam_list
        self._cam_list = None
        if cam_list is not None:
            try:
                cam_list.Clear()
            except Exception:
                pass
        system = self._system
        self._system = None
        if system is not None:
            try:
                system.ReleaseInstance()
            except Exception:
                pass
        self._pyspin = None

    def start(self) -> None:
        cam = self._require_cam()
        if self._acquiring:
            return
        try:
            cam.BeginAcquisition()
        except Exception as exc:
            raise CameraError(f"BeginAcquisition failed: {exc}") from exc
        self._acquiring = True

    def stop(self) -> None:
        cam = self._cam
        if cam is None or not self._acquiring:
            self._acquiring = False
            return
        try:
            cam.EndAcquisition()
        except Exception as exc:
            self._acquiring = False
            raise CameraError(f"EndAcquisition failed: {exc}") from exc
        self._acquiring = False

    def grab(self, timeout_ms: int = 50) -> FramePacket | None:
        cam = self._require_cam()
        if not self._acquiring:
            return None
        PySpin = self._pyspin
        image = None
        try:
            image = cam.GetNextImage(int(timeout_ms))
            if image.IsIncomplete():
                return None
            rgb, width, height = self._to_rgb(image)
        except Exception as exc:
            if _is_timeout(exc):
                return None
            raise CameraError(f"GetNextImage failed: {exc}") from exc
        finally:
            if image is not None:
                try:
                    image.Release()
                except Exception:
                    pass
        self._frame_id += 1
        return FramePacket(
            rgb=rgb,
            width=width,
            height=height,
            frame_id=self._frame_id,
            exposure_us=self._exposure_us,
            gain_db=self._gain_db,
            trigger_mode=self._trigger.value,
            source="spinnaker",
            device_label=self._label,
        )

    def list_features(self) -> list:
        from scanner_pc.camera.genicam import read_nodes

        cam = self._require_cam()
        nodes = read_nodes(cam.GetNodeMap())
        try:
            nodes.extend(read_nodes(cam.GetTLDeviceNodeMap()))
        except Exception:
            pass
        try:
            nodes.extend(read_nodes(cam.GetTLStreamNodeMap()))
        except Exception:
            pass
        return nodes

    def set_feature(self, name: str, value) -> None:
        from scanner_pc.camera.genicam import needs_pause, write_node

        cam = self._require_cam()
        resume = False
        if self._acquiring and needs_pause(name):
            self.stop()
            resume = True
        try:
            write_node(cam.GetNodeMap(), name, value)
        finally:
            if resume:
                self.start()
        if name == "ExposureTime":
            self._exposure_us = float(value)
        elif name == "Gain":
            self._gain_db = float(value)
        elif name == "TriggerMode":
            self._trigger = TriggerMode.HARDWARE_LINE0 if str(value) == "On" else TriggerMode.FREE_RUN

    def execute_feature(self, name: str) -> None:
        from scanner_pc.camera.genicam import execute_node

        cam = self._require_cam()
        execute_node(cam.GetNodeMap(), name)
        if name == "TriggerSoftware" and self._trigger is TriggerMode.HARDWARE_LINE0:
            return

    def set_exposure_us(self, exposure_us: float) -> None:
        self._exposure_us = float(max(100.0, min(50_000.0, exposure_us)))
        if self._cam is not None:
            self._apply_exposure()

    def set_gain_db(self, gain_db: float) -> None:
        self._gain_db = float(max(0.0, min(24.0, gain_db)))
        if self._cam is not None:
            self._apply_gain()

    def set_trigger_mode(self, mode: TriggerMode) -> None:
        self._trigger = mode
        if self._cam is None:
            return
        was_on = self._acquiring
        if was_on:
            self.stop()
        self._apply_trigger()
        if was_on:
            self.start()

    @property
    def connected(self) -> bool:
        return self._cam is not None

    @property
    def acquiring(self) -> bool:
        return self._acquiring

    @property
    def label(self) -> str:
        return self._label

    def _require_cam(self):
        if self._cam is None:
            raise CameraError("Spinnaker camera is not connected.")
        return self._cam

    def _pick(self, cam_list, device_id: str | None):
        wanted = device_id or BLACKFLY_SERIAL
        cam = None
        try:
            cam = cam_list.GetBySerial(wanted)
        except Exception:
            cam = None
        if _valid(cam):
            serial, _model = _identity(self._pyspin, cam)
            if serial == wanted:
                return cam
        if device_id:
            raise CameraError(f"No Spinnaker camera with serial {device_id}.")
        cam = cam_list.GetByIndex(0)
        if not _valid(cam):
            raise CameraError("Spinnaker returned a camera list but no usable device.")
        return cam

    def _configure_stream(self) -> None:
        PySpin = self._pyspin
        nodemap = self._cam.GetTLStreamNodeMap()
        _set_enum(PySpin, nodemap, "StreamBufferHandlingMode", "NewestOnly")

    def _apply_pixel_format(self) -> None:
        PySpin = self._pyspin
        nodemap = self._cam.GetNodeMap()
        for name in _PIXEL_PREFERENCE:
            if _set_enum(PySpin, nodemap, "PixelFormat", name):
                self._pixel_format = name
                return
        self._pixel_format = ""

    def _apply_trigger(self) -> None:
        PySpin = self._pyspin
        nodemap = self._cam.GetNodeMap()
        # TriggerMode has to be off before the source can change.
        _set_enum(PySpin, nodemap, "TriggerMode", "Off")
        if self._trigger is TriggerMode.FREE_RUN:
            _set_enum(PySpin, nodemap, "AcquisitionMode", "Continuous")
            return
        _set_enum(PySpin, nodemap, "TriggerSelector", "FrameStart")
        if not _set_enum(PySpin, nodemap, "TriggerSource", "Line0"):
            raise CameraError("This camera has no Trigger Source Line 0.")
        _set_enum(PySpin, nodemap, "TriggerActivation", "RisingEdge")
        _set_enum(PySpin, nodemap, "TriggerOverlap", "ReadOut")
        _set_enum(PySpin, nodemap, "AcquisitionMode", "Continuous")
        if not _set_enum(PySpin, nodemap, "TriggerMode", "On"):
            raise CameraError("Could not enable the hardware trigger.")

    def _apply_exposure(self) -> None:
        PySpin = self._pyspin
        nodemap = self._cam.GetNodeMap()
        _set_enum(PySpin, nodemap, "ExposureAuto", "Off")
        _set_enum(PySpin, nodemap, "ExposureMode", "Timed")
        node = PySpin.CFloatPtr(nodemap.GetNode("ExposureTime"))
        if not PySpin.IsAvailable(node) or not PySpin.IsWritable(node):
            return
        value = max(node.GetMin(), min(node.GetMax(), self._exposure_us))
        node.SetValue(value)
        self._exposure_us = value

    def _apply_gain(self) -> None:
        PySpin = self._pyspin
        nodemap = self._cam.GetNodeMap()
        _set_enum(PySpin, nodemap, "GainAuto", "Off")
        _set_enum(PySpin, nodemap, "GainSelector", "All")
        node = PySpin.CFloatPtr(nodemap.GetNode("Gain"))
        if not PySpin.IsAvailable(node) or not PySpin.IsWritable(node):
            return
        value = max(node.GetMin(), min(node.GetMax(), self._gain_db))
        node.SetValue(value)
        self._gain_db = value

    def _to_rgb(self, image) -> tuple[bytes, int, int]:
        import numpy as np

        PySpin = self._pyspin
        width = int(image.GetWidth())
        height = int(image.GetHeight())
        fmt = image.GetPixelFormat()
        mono = getattr(PySpin, "PixelFormat_Mono8", None)
        bgr = getattr(PySpin, "PixelFormat_BGR8", None)
        rgb = getattr(PySpin, "PixelFormat_RGB8", None)
        if mono is not None and fmt == mono:
            plane = _ndarray(image).reshape(height, width)
            array = np.repeat(plane[:, :, None], 3, axis=2)
            return np.ascontiguousarray(array).tobytes(), width, height
        if bgr is not None and fmt == bgr:
            array = _ndarray(image).reshape(height, width, 3)[:, :, ::-1]
            return np.ascontiguousarray(array).tobytes(), width, height
        if rgb is not None and fmt == rgb:
            array = _ndarray(image).reshape(height, width, 3)
            return np.ascontiguousarray(array).tobytes(), width, height
        converted = self._convert_rgb(image)
        try:
            array = _ndarray(converted).reshape(height, width, 3)
            payload = np.ascontiguousarray(array).tobytes()
        finally:
            try:
                converted.Release()
            except Exception:
                pass
        return payload, width, height

    def _convert_rgb(self, image):
        PySpin = self._pyspin
        target = PySpin.PixelFormat_RGB8
        if self._processor is not None:
            return self._processor.Convert(image, target)
        return image.Convert(target, PySpin.HQ_LINEAR)


def _identity(PySpin, cam) -> tuple[str, str]:
    nodemap = cam.GetTLDeviceNodeMap()
    return _read_string(PySpin, nodemap, "DeviceSerialNumber"), _read_string(
        PySpin, nodemap, "DeviceModelName"
    )


def _read_string(PySpin, nodemap, name: str) -> str:
    node = PySpin.CStringPtr(nodemap.GetNode(name))
    if not PySpin.IsAvailable(node) or not PySpin.IsReadable(node):
        return ""
    return str(node.GetValue())


def _set_enum(PySpin, nodemap, name: str, entry_name: str) -> bool:
    node = PySpin.CEnumerationPtr(nodemap.GetNode(name))
    if not PySpin.IsAvailable(node) or not PySpin.IsWritable(node):
        return False
    entry = node.GetEntryByName(entry_name)
    if not PySpin.IsAvailable(entry) or not PySpin.IsReadable(entry):
        return False
    node.SetIntValue(int(entry.GetValue()))
    return True


def _ndarray(image):
    import numpy as np

    if hasattr(image, "GetNDArray"):
        return np.array(image.GetNDArray(), copy=True)
    width = int(image.GetWidth())
    height = int(image.GetHeight())
    data = np.frombuffer(image.GetData(), dtype=np.uint8).copy()
    # GetData length tells us the channel count; the caller reshapes.
    del width, height
    return data


def _valid(cam) -> bool:
    if cam is None:
        return False
    is_valid = getattr(cam, "IsValid", None)
    if callable(is_valid):
        try:
            return bool(is_valid())
        except Exception:
            return False
    return True


def _is_timeout(exc: Exception) -> bool:
    name = type(exc).__name__
    if "Spinnaker" not in name and "Timeout" not in name:
        return False
    text = str(exc).lower()
    return "timeout" in text or "-1011" in text or "err_timeout" in text
