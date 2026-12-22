"""Main window: camera viewport, camera panel, Nucleo panel, transport bar."""

from __future__ import annotations

from datetime import datetime

from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import (
    QApplication,
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QMainWindow,
    QSplitter,
    QVBoxLayout,
    QWidget,
)

from scanner_pc.camera.backend import FramePacket
from scanner_pc.camera.factory import pyspin_status
from scanner_pc.camera.worker import CameraWorker
from scanner_pc.config import AppConfig
from scanner_pc.hardware import APP_NAME, APP_VERSION, BLACKFLY_MODEL, NUCLEO_PORT
from scanner_pc.paths import snapshot_dir
from scanner_pc.transport.backend import TransportError
from scanner_pc.transport.serial_console import list_serial_ports
from scanner_pc.transport.status_line import ScannerStatus
from scanner_pc.transport.worker import NucleoWorker
from scanner_pc.widgets.camera_panel import CameraPanel
from scanner_pc.widgets.nucleo_panel import NucleoPanel
from scanner_pc.widgets.transport_bar import TransportBar
from scanner_pc.widgets.viewport import LiveViewport


class MainWindow(QMainWindow):
    def __init__(self, config: AppConfig) -> None:
        super().__init__()
        self._cfg = config
        self._closing = False
        self._last_trigger_frame: int | None = None

        self.setWindowTitle(f"{APP_NAME}  {APP_VERSION}")
        self.setMinimumSize(1100, 700)
        self.resize(config.window_w, config.window_h)

        self._camera_panel = CameraPanel()
        self._nucleo_panel = NucleoPanel()
        self._viewport = LiveViewport()
        self._transport = TransportBar()
        self._header = _header()

        self._camera_panel.apply_settings(
            backend=config.camera_backend,
            exposure_us=config.exposure_us,
            gain_db=config.gain_db,
            trigger_mode=config.trigger_mode,
        )
        self._nucleo_panel.apply_settings(backend=config.nucleo_backend, port=config.nucleo_port)
        self._viewport.set_fit_mode(config.fit_mode)

        splitter = QSplitter(Qt.Horizontal)
        splitter.addWidget(self._camera_panel)
        splitter.addWidget(self._viewport)
        splitter.addWidget(self._nucleo_panel)
        splitter.setStretchFactor(0, 0)
        splitter.setStretchFactor(1, 1)
        splitter.setStretchFactor(2, 0)
        splitter.setSizes([300, 820, 360])
        splitter.setChildrenCollapsible(False)

        body = QWidget()
        layout = QVBoxLayout(body)
        layout.setContentsMargins(10, 10, 10, 10)
        layout.setSpacing(8)
        layout.addWidget(self._header)
        layout.addWidget(splitter, 1)
        layout.addWidget(self._transport)
        self.setCentralWidget(body)

        self._camera = CameraWorker(self)
        self._nucleo = NucleoWorker(self)
        self._wire()

        note = pyspin_status()
        if note and config.camera_backend in ("auto", "spinnaker"):
            self._camera_panel.set_notice(note, "warn")

        self._restore_geometry()
        self._camera.start()
        self._nucleo.start()
        QTimer.singleShot(0, self._startup)

    @property
    def viewport(self) -> LiveViewport:
        return self._viewport

    @property
    def nucleo_panel(self) -> NucleoPanel:
        return self._nucleo_panel

    @property
    def camera_panel(self) -> CameraPanel:
        return self._camera_panel

    @property
    def transport_bar(self) -> TransportBar:
        return self._transport

    def closeEvent(self, event) -> None:
        self._closing = True
        self._save_config()
        self._camera.blockSignals(True)
        self._nucleo.blockSignals(True)
        self._camera.shutdown()
        self._nucleo.shutdown()
        super().closeEvent(event)

    def _wire(self) -> None:
        self._camera.frame_ready.connect(self._on_frame)
        self._camera.devices_listed.connect(self._camera_panel.set_devices)
        self._camera.connected_changed.connect(self._camera_panel.set_connected)
        self._camera.notice.connect(self._on_camera_notice)
        self._camera.failed.connect(lambda text: self._camera_panel.set_notice(text, "error"))

        self._nucleo.log_line.connect(self._on_log)
        self._nucleo.status_received.connect(self._on_status)
        self._nucleo.connected_changed.connect(self._on_nucleo_connected)
        self._nucleo.notice.connect(self._on_nucleo_notice)
        self._nucleo.failed.connect(lambda text: self._nucleo_panel.set_notice(text, "error"))

        self._camera_panel.refresh_requested.connect(self._camera.list_devices)
        self._camera_panel.connect_requested.connect(self._connect_camera)
        self._camera_panel.disconnect_requested.connect(self._camera.close_camera)
        self._camera_panel.exposure_changed.connect(self._camera.set_exposure)
        self._camera_panel.gain_changed.connect(self._camera.set_gain)
        self._camera_panel.trigger_changed.connect(self._on_trigger)

        self._nucleo_panel.refresh_requested.connect(self._refresh_ports)
        self._nucleo_panel.connect_requested.connect(self._connect_nucleo)
        self._nucleo_panel.disconnect_requested.connect(self._nucleo.close_backend)
        self._nucleo_panel.command_requested.connect(self._nucleo.send_command)
        self._nucleo_panel.backend_changed.connect(self._on_nucleo_backend)

        self._transport.action_triggered.connect(self._nucleo.request_transport)
        self._viewport.snapshot_requested.connect(self._snapshot)
        self._viewport.fit_changed.connect(lambda _mode: self._save_config())

    def _startup(self) -> None:
        if self._closing:
            return
        self._refresh_ports()
        kind = self._camera_panel.backend_kind()
        self._camera.list_devices(kind)
        self._connect_camera(kind, self._cfg.camera_device)
        if self._nucleo_panel.backend_kind() == "serial":
            self._connect_nucleo("serial", self._nucleo_panel.selected_port())
        else:
            self._connect_nucleo("mock", "MOCK")

    def _connect_camera(self, kind: str, serial: str) -> None:
        self._camera.open_camera(
            kind,
            serial,
            self._camera_panel.exposure_us(),
            self._camera_panel.gain_db(),
            self._camera_panel.trigger_mode(),
        )

    def _connect_nucleo(self, kind: str, port: str) -> None:
        if kind == "serial":
            self._nucleo.open_serial(port or NUCLEO_PORT)
        else:
            self._nucleo.open_mock()

    def _on_nucleo_backend(self, kind: str) -> None:
        if kind == "serial":
            self._refresh_ports()

    def _refresh_ports(self) -> None:
        try:
            ports = list_serial_ports()
        except TransportError as exc:
            self._nucleo_panel.set_notice(str(exc), "error")
            ports = []
        preferred = self._nucleo_panel.selected_port() or self._cfg.nucleo_port
        self._nucleo_panel.set_ports(ports, preferred)

    def _on_frame(self, packet: FramePacket) -> None:
        if self._closing:
            return
        self._viewport.set_frame(packet)

    def _on_status(self, status: ScannerStatus) -> None:
        if self._closing:
            return
        self._nucleo_panel.set_status(status)
        self._transport.set_active_transport(status.transport)
        if self._camera_panel.trigger_mode() != "hardware_line0":
            self._last_trigger_frame = status.frame
            return
        if self._last_trigger_frame == status.frame:
            return
        self._last_trigger_frame = status.frame
        self._camera.pulse_trigger()

    def _on_log(self, direction: str, text: str) -> None:
        if self._closing:
            return
        self._nucleo_panel.append_log(direction, text)

    def _on_trigger(self, mode: str) -> None:
        self._camera.set_trigger(mode)
        if mode == "hardware_line0":
            self._camera_panel.set_notice(
                "Hardware Trigger Line 0. On the mock camera a frame is grabbed when the "
                "Nucleo frame counter changes. On the Blackfly S this is GPIO Line 0.",
                "info",
            )
        self._save_config()

    def _on_camera_notice(self, text: str) -> None:
        lowered = text.lower()
        if "could not" in lowered or "failed" in lowered:
            level = "error"
        elif "mock" in lowered or "not installed" in lowered or "not available" in lowered or "no camera" in lowered:
            level = "warn"
        else:
            level = "ok"
        self._camera_panel.set_notice(text, level)

    def _on_nucleo_connected(self, connected: bool) -> None:
        if self._closing:
            return
        self._nucleo_panel.set_connected(connected)
        if not connected:
            self._transport.set_link_mode("offline", "")
            self._nucleo_panel.set_status(None)
            return
        if self._nucleo_panel.backend_kind() == "mock":
            self._transport.set_link_mode("mock", "MOCK")
        else:
            self._transport.set_link_mode("serial", self._nucleo_panel.selected_port())
        self._save_config()

    def _on_nucleo_notice(self, text: str) -> None:
        lowered = text.lower()
        if "not sent" in lowered or "awaits" in lowered:
            level = "warn"
        elif "mock" in lowered:
            level = "ok"
        else:
            level = "info"
        self._nucleo_panel.set_notice(text, level)

    def _snapshot(self) -> None:
        if not self._viewport.has_frame:
            self._camera_panel.set_notice("No frame to save yet.", "warn")
            return
        directory = snapshot_dir()
        directory.mkdir(parents=True, exist_ok=True)
        suggested = directory / datetime.now().strftime("frame_%Y%m%d_%H%M%S.png")
        path, _selected = QFileDialog.getSaveFileName(
            self, "Save frame", str(suggested), "PNG (*.png)"
        )
        if not path:
            return
        if not path.lower().endswith(".png"):
            path += ".png"
        if self._viewport.save_png(path):
            self._camera_panel.set_notice(f"Saved {path}", "ok")
        else:
            self._camera_panel.set_notice("Could not write the PNG.", "error")

    def _restore_geometry(self) -> None:
        cfg = self._cfg
        if cfg.window_x is not None and cfg.window_y is not None:
            self.move(cfg.window_x, cfg.window_y)
        if not _on_any_screen(self):
            self.resize(1440, 900)
            frame = self.frameGeometry()
            screen = QApplication.primaryScreen()
            if screen is not None:
                frame.moveCenter(screen.availableGeometry().center())
                self.move(frame.topLeft())
        if cfg.window_maximized:
            self.showMaximized()

    def _save_config(self) -> None:
        cfg = self._cfg
        screen = self.screen()
        cfg.window_screen = screen.name() if screen is not None else ""
        cfg.window_maximized = self.isMaximized()
        geo = self.normalGeometry() if self.isMaximized() else self.geometry()
        cfg.window_x = geo.x()
        cfg.window_y = geo.y()
        cfg.window_w = max(960, geo.width())
        cfg.window_h = max(640, geo.height())
        cfg.camera_backend = self._camera_panel.backend_kind()
        serial = self._camera_panel.selected_serial()
        if serial and serial != "MOCK":
            cfg.camera_device = serial
        cfg.exposure_us = self._camera_panel.exposure_us()
        cfg.gain_db = self._camera_panel.gain_db()
        cfg.trigger_mode = self._camera_panel.trigger_mode()
        cfg.fit_mode = self._viewport.fit_mode
        cfg.nucleo_backend = self._nucleo_panel.backend_kind()
        cfg.nucleo_port = self._nucleo_panel.selected_port() or NUCLEO_PORT
        try:
            cfg.save()
        except OSError:
            pass


def _header() -> QFrame:
    frame = QFrame()
    frame.setObjectName("HeaderBar")
    title = QLabel("OPEN FILM SCANNER")
    title.setObjectName("HeaderTitle")
    meta = QLabel(
        f"PC HOST    ·    {APP_VERSION}    ·    {BLACKFLY_MODEL}    ·    NUCLEO-F767ZI USART3"
    )
    meta.setObjectName("HeaderMeta")
    layout = QHBoxLayout(frame)
    layout.setContentsMargins(14, 8, 14, 8)
    layout.addWidget(title)
    layout.addStretch(1)
    layout.addWidget(meta)
    return frame


def _on_any_screen(window: QMainWindow) -> bool:
    rect = window.frameGeometry()
    if rect.width() < 100 or rect.height() < 100:
        return False
    for screen in QApplication.screens():
        if screen.availableGeometry().intersects(rect):
            return True
    return False
