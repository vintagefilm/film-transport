"""Pick a camera backend. Auto falls back to the mock with a clear reason."""

from __future__ import annotations

from scanner_pc.camera.backend import CameraBackend, CameraError
from scanner_pc.camera.mock import MockCameraBackend
from scanner_pc.camera.spinnaker import SpinnakerBackend, pyspin_import_error
from scanner_pc.hardware import BLACKFLY_MODEL, BLACKFLY_SERIAL


def pyspin_status() -> str:
    """One line for the camera panel. Empty when PySpin imported cleanly."""
    reason = pyspin_import_error()
    if reason is None:
        return ""
    return (
        f"PySpin is not available ({reason}). "
        f"The Blackfly S {BLACKFLY_MODEL} SN {BLACKFLY_SERIAL} needs the "
        "Teledyne Spinnaker SDK and the Python 3.12 cp312 win_amd64 wheel. "
        "The mock camera runs until that wheel is installed."
    )


def create_backend(kind: str) -> tuple[CameraBackend, str]:
    """Return ``(backend, note)``.

    ``kind`` is ``auto``, ``spinnaker`` or ``mock``. Auto uses Spinnaker
    when the SDK imports and a camera is attached, and the mock otherwise.
    The note is shown in the camera panel; it is empty when nothing fell back.
    """
    if kind == "mock":
        return MockCameraBackend(), "Mock camera. No Blackfly required."
    if kind == "spinnaker":
        # Constructing the backend does not import PySpin. The first
        # list/connect does, and raises CameraError with install steps.
        return SpinnakerBackend(), ""
    if kind != "auto":
        raise CameraError(f"Unknown camera backend {kind!r}.")
    reason = pyspin_import_error()
    if reason is not None:
        return MockCameraBackend(), pyspin_status()
    try:
        backend = SpinnakerBackend()
        devices = backend.list_devices()
    except CameraError as exc:
        return MockCameraBackend(), str(exc)
    except Exception as exc:
        return MockCameraBackend(), f"Spinnaker could not list cameras ({exc}). Using the mock camera."
    if not devices:
        return (
            MockCameraBackend(),
            f"Spinnaker is installed but no camera was found "
            f"({BLACKFLY_MODEL} SN {BLACKFLY_SERIAL}). Using the mock camera.",
        )
    return backend, ""
