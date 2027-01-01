"""JSON config: last window, last COM port, last camera settings."""

from __future__ import annotations

import json
from dataclasses import asdict, dataclass

from scanner_pc.hardware import NUCLEO_BAUD, NUCLEO_PORT
from scanner_pc.paths import config_path


@dataclass
class AppConfig:
    window_x: int | None = None
    window_y: int | None = None
    window_w: int = 1440
    window_h: int = 900
    window_screen: str = ""
    window_maximized: bool = False
    camera_backend: str = "auto"  # auto | spinnaker | mock
    camera_device: str = ""
    exposure_us: int = 8000
    gain_db: float = 0.0
    trigger_mode: str = "free_run"  # free_run | hardware_line0
    fit_mode: str = "fit"  # fit | one_to_one
    nucleo_backend: str = "mock"  # mock | serial
    nucleo_port: str = NUCLEO_PORT
    nucleo_baud: int = NUCLEO_BAUD
    feed_wind: str = "A"
    takeup_wind: str = "A"

    @classmethod
    def load(cls) -> "AppConfig":
        path = config_path()
        if not path.is_file():
            return cls()
        try:
            raw = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            return cls()
        if not isinstance(raw, dict):
            return cls()
        cfg = cls()
        for key, value in raw.items():
            if not hasattr(cfg, key):
                continue
            # window_x / window_y default to None, so type() is not int.
            if key in ("window_x", "window_y"):
                if value is None:
                    setattr(cfg, key, None)
                else:
                    try:
                        setattr(cfg, key, int(value))
                    except (TypeError, ValueError):
                        pass
                continue
            expected = type(getattr(cfg, key))
            try:
                if expected is bool:
                    setattr(cfg, key, bool(value))
                elif expected is int:
                    setattr(cfg, key, int(value))
                elif expected is float:
                    setattr(cfg, key, float(value))
                elif expected is str:
                    setattr(cfg, key, str(value))
            except (TypeError, ValueError):
                continue
        cfg.camera_backend = _one_of(cfg.camera_backend, ("auto", "spinnaker", "mock"), "auto")
        cfg.trigger_mode = _one_of(cfg.trigger_mode, ("free_run", "hardware_line0"), "free_run")
        cfg.fit_mode = _one_of(cfg.fit_mode, ("fit", "one_to_one"), "fit")
        cfg.nucleo_backend = _one_of(cfg.nucleo_backend, ("mock", "serial"), "mock")
        cfg.feed_wind = _one_of(cfg.feed_wind.upper(), ("A", "B"), "A")
        cfg.takeup_wind = _one_of(cfg.takeup_wind.upper(), ("A", "B"), "A")
        cfg.exposure_us = max(100, min(50_000, cfg.exposure_us))
        cfg.gain_db = max(0.0, min(24.0, cfg.gain_db))
        cfg.window_w = max(960, min(4000, cfg.window_w))
        cfg.window_h = max(640, min(2500, cfg.window_h))
        if cfg.nucleo_baud != NUCLEO_BAUD:
            cfg.nucleo_baud = NUCLEO_BAUD
        return cfg

    def save(self) -> None:
        path = config_path()
        path.parent.mkdir(parents=True, exist_ok=True)
        payload = asdict(self)
        text = json.dumps(payload, indent=2, sort_keys=True)
        path.write_text(text + "\n", encoding="utf-8")


def _one_of(value: str, allowed: tuple[str, ...], default: str) -> str:
    return value if value in allowed else default
