"""Crash and fatal-signal logging under the per-PC data directory."""

from __future__ import annotations

import faulthandler
import sys
import traceback
from datetime import datetime
from pathlib import Path

from scanner_pc.paths import log_dir

_FAULT_FILE = None
_INSTALLED = False


def install_crash_logging() -> Path:
    """Send uncaught exceptions and fatal faults to disk.

    ``faulthandler`` covers hard crashes (segfaults in PySpin or Qt) on
    every thread. ``sys.excepthook`` covers ordinary Python tracebacks.
    The hooks are installed once per process.
    """
    global _FAULT_FILE, _INSTALLED
    directory = log_dir()
    directory.mkdir(parents=True, exist_ok=True)
    crash_path = directory / "crash.log"
    if _INSTALLED:
        return crash_path

    fault_path = directory / "faulthandler.log"
    # Binary, unbuffered: faulthandler writes via the OS descriptor and
    # a text-mode wrapper on Windows can drop the last line.
    fault_file = open(fault_path, "ab", buffering=0)
    stamp = datetime.now().isoformat(timespec="seconds").encode("ascii")
    fault_file.write(b"\n--- faulthandler " + stamp + b" ---\n")
    faulthandler.enable(file=fault_file, all_threads=True)
    _FAULT_FILE = fault_file

    def _hook(exc_type, exc, tb) -> None:
        try:
            with crash_path.open("a", encoding="utf-8") as handle:
                handle.write(f"\n--- {datetime.now().isoformat(timespec='seconds')} ---\n")
                traceback.print_exception(exc_type, exc, tb, file=handle)
        except OSError:
            pass
        sys.__excepthook__(exc_type, exc, tb)

    sys.excepthook = _hook
    _INSTALLED = True
    return crash_path
