"""Per-PC JSON config."""

import json

from scanner_pc.config import AppConfig
from scanner_pc.paths import config_path


def test_round_trip_and_defaults(tmp_path, monkeypatch):
    monkeypatch.setenv("OPENSCANNER_DATA_DIR", str(tmp_path))
    cfg = AppConfig.load()
    assert cfg.nucleo_port == "COM3"
    assert cfg.nucleo_baud == 115200
    assert cfg.camera_backend == "auto"
    assert cfg.exposure_us == 8000
    assert cfg.feed_wind == "A"
    assert cfg.takeup_wind == "A"

    cfg.window_x = 40
    cfg.window_y = 50
    cfg.window_w = 1280
    cfg.window_h = 800
    cfg.window_screen = "\\\\.\\DISPLAY1"
    cfg.nucleo_backend = "serial"
    cfg.nucleo_port = "COM3"
    cfg.exposure_us = 12000
    cfg.gain_db = 2.5
    cfg.trigger_mode = "hardware_line0"
    cfg.fit_mode = "one_to_one"
    cfg.feed_wind = "B"
    cfg.takeup_wind = "A"
    cfg.save()

    raw = json.loads(config_path().read_text(encoding="utf-8"))
    assert raw["nucleo_port"] == "COM3"
    assert raw["window_screen"] == "\\\\.\\DISPLAY1"

    loaded = AppConfig.load()
    assert loaded.window_x == 40
    assert loaded.window_w == 1280
    assert loaded.exposure_us == 12000
    assert loaded.gain_db == 2.5
    assert loaded.trigger_mode == "hardware_line0"
    assert loaded.fit_mode == "one_to_one"
    assert loaded.nucleo_backend == "serial"
    assert loaded.feed_wind == "B"
    assert loaded.takeup_wind == "A"


def test_corrupt_file_falls_back_to_defaults(tmp_path, monkeypatch):
    monkeypatch.setenv("OPENSCANNER_DATA_DIR", str(tmp_path))
    path = config_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("{not json", encoding="utf-8")
    cfg = AppConfig.load()
    assert cfg.camera_backend == "auto"
    assert cfg.nucleo_port == "COM3"


def test_crash_log_directory(tmp_path, monkeypatch):
    monkeypatch.setenv("OPENSCANNER_DATA_DIR", str(tmp_path))
    import sys

    import scanner_pc.crashlog as crashlog

    monkeypatch.setattr(crashlog, "_INSTALLED", False)
    previous = sys.excepthook
    try:
        path = crashlog.install_crash_logging()
        assert path == tmp_path / "logs" / "crash.log"
        assert (tmp_path / "logs" / "faulthandler.log").is_file()
    finally:
        sys.excepthook = previous
