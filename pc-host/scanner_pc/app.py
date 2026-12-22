"""Process entry: crash log, Windows taskbar id, Qt application."""

from __future__ import annotations

import sys

from scanner_pc.config import AppConfig
from scanner_pc.crashlog import install_crash_logging
from scanner_pc.hardware import APP_NAME, APP_VERSION, ORGANIZATION
from scanner_pc.win_shell import set_app_user_model_id


def main(argv: list[str] | None = None) -> int:
    set_app_user_model_id()
    install_crash_logging()
    from PySide6.QtWidgets import QApplication

    from scanner_pc.main_window import MainWindow
    from scanner_pc.theme import apply_theme, build_app_icon

    app = QApplication(sys.argv if argv is None else argv)
    app.setApplicationName(APP_NAME)
    app.setOrganizationName(ORGANIZATION)
    app.setApplicationVersion(APP_VERSION)
    apply_theme(app)
    icon = build_app_icon()
    app.setWindowIcon(icon)
    window = MainWindow(AppConfig.load())
    window.setWindowIcon(icon)
    window.show()
    return app.exec()
