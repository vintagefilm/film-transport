"""Windows shell integration that is a no-op on other platforms."""

from __future__ import annotations

import sys

from scanner_pc.hardware import APP_USER_MODEL_ID


def set_app_user_model_id(app_id: str = APP_USER_MODEL_ID) -> bool:
    """Give the process its own taskbar button on Windows 11.

    Call this before ``QApplication`` is constructed, otherwise Windows
    groups the window with ``python.exe`` / ``pythonw.exe``.
    """
    if sys.platform != "win32":
        return False
    import ctypes

    ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID(app_id)
    return True
