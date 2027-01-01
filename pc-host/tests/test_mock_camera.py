"""Synthetic 16mm frames: sprockets, exposure, gain, and the hardware trigger."""

import numpy as np
import pytest

from scanner_pc.camera.backend import CameraError, TriggerMode
from scanner_pc.camera.film import aperture_rect, perf_rects, render_frame
from scanner_pc.camera.mock import MockCameraBackend
from scanner_pc.camera.spinnaker import SpinnakerBackend


def _mean_aperture(image: np.ndarray) -> float:
    x0, y0, x1, y1 = aperture_rect(image.shape[1], image.shape[0])
    # Stay off the burn-in in the lower-left of the aperture.
    y0 = y0 + (y1 - y0) // 5
    y1 = y0 + (y1 - y0) // 2
    return float(image[y0:y1, x0:x1].mean())


def test_sprocket_holes_are_dark_against_the_film_base():
    image = render_frame(320, 240, 4, 8000, 0.0, "free_run", seed=0)
    assert image.shape == (240, 320, 3)
    assert image.dtype == np.uint8
    rects = perf_rects(320, 240, 4, hardware=False)
    assert len(rects) >= 4
    for x0, y0, x1, y1 in rects:
        hole = image[y0:y1, x0:x1]
        assert hole.mean() < 20
    # Film base beside the holes is lighter than the punched opening.
    x0, y0, x1, y1 = rects[0]
    beside = image[y0:y1, x1 + 2 : x1 + 6]
    assert beside.size
    assert beside.mean() > hole.mean() + 10


def test_exposure_brightens_the_picture_and_gain_adds_noise():
    dark = render_frame(320, 240, 3, 1000, 0.0, "free_run", seed=1)
    bright = render_frame(320, 240, 3, 8000, 0.0, "free_run", seed=1)
    assert _mean_aperture(bright) > _mean_aperture(dark) * 2

    quiet_a = render_frame(160, 128, 2, 8000, 0.0, "free_run", seed=1)
    quiet_b = render_frame(160, 128, 2, 8000, 0.0, "free_run", seed=2)
    assert np.array_equal(quiet_a, quiet_b)

    noisy_a = render_frame(160, 128, 2, 8000, 12.0, "free_run", seed=1)
    noisy_b = render_frame(160, 128, 2, 8000, 12.0, "free_run", seed=2)
    assert not np.array_equal(noisy_a, noisy_b)
    assert noisy_a.std() > quiet_a.std()


def test_frame_number_changes_the_burn_in():
    first = render_frame(320, 240, 1, 8000, 0.0, "hardware_line0", seed=0)
    second = render_frame(320, 240, 2, 8000, 0.0, "hardware_line0", seed=0)
    assert not np.array_equal(first, second)
    # Hardware-triggered frames carry the amber bar; free-run does not.
    assert first[0, 10, 0] > 180
    free = render_frame(320, 240, 1, 8000, 0.0, "free_run", seed=0)
    assert free[0, 10, 0] < 40


def test_mock_backend_free_run_and_hardware_trigger():
    cam = MockCameraBackend(width=160, height=128, pace_s=0)
    cam.connect()
    cam.set_exposure_us(4000)
    cam.set_gain_db(1.5)
    cam.start()
    first = cam.grab(10)
    second = cam.grab(10)
    assert first is not None and second is not None
    assert first.width == 160 and first.height == 128
    assert len(first.rgb) == 160 * 128 * 3
    assert second.frame_id == first.frame_id + 1
    assert first.trigger_mode == "free_run"
    assert first.exposure_us == 4000
    assert first.source == "mock"

    cam.set_trigger_mode(TriggerMode.HARDWARE_LINE0)
    assert cam.grab(10) is None
    cam.pulse_trigger()
    triggered = cam.grab(10)
    assert triggered is not None
    assert triggered.trigger_mode == "hardware_line0"
    assert triggered.frame_id == second.frame_id + 1
    # One pulse, one frame.
    assert cam.grab(10) is None
    cam.stop()
    assert cam.acquiring is False
    cam.disconnect()
    assert cam.connected is False


def test_spinnaker_reports_a_clear_error_when_pyspin_is_missing():
    import importlib.util

    if importlib.util.find_spec("PySpin") is not None:
        pytest.skip("PySpin is installed; the missing-SDK path is not under test")
    backend = SpinnakerBackend()
    with pytest.raises(CameraError) as raised:
        backend.list_devices()
    message = str(raised.value)
    assert "PySpin" in message
    assert "Spinnaker" in message
    assert "cp312" in message
