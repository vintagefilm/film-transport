"""Per-PC data directory.

On Windows this is ``%LOCALAPPDATA%\\OpenScannerPC``. Elsewhere (unit tests,
a Linux checkout) it follows ``$XDG_DATA_HOME`` or ``~/.local/share``.
``OPENSCANNER_DATA_DIR`` overrides both.
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

from scanner_pc.hardware import DATA_DIR_NAME


def data_dir() -> Path:
    override = os.environ.get("OPENSCANNER_DATA_DIR")
    if override:
        return Path(override)
    if sys.platform == "win32":
        base = os.environ.get("LOCALAPPDATA")
        if not base:
            base = str(Path.home() / "AppData" / "Local")
        return Path(base) / DATA_DIR_NAME
    xdg = os.environ.get("XDG_DATA_HOME")
    root = Path(xdg) if xdg else Path.home() / ".local" / "share"
    return root / DATA_DIR_NAME


def log_dir() -> Path:
    return data_dir() / "logs"


def config_path() -> Path:
    return data_dir() / "config.json"


def snapshot_dir() -> Path:
    return data_dir() / "snapshots"
