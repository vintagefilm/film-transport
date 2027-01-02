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
    QTabWidget,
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
from scanner_pc.widgets.encoder_panel import EncoderPanel
from scanner_pc.widgets.lamp_test_panel import LampTestPanel
from scanner_pc.widgets.nucleo_panel import NucleoPanel
from scanner_pc.transport.panel import PanelSnapshot
from scanner_pc.widgets.panel_deck import PanelDeck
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
        self._transport = PanelDeck()
        self._encoders = EncoderPanel()
        self._lamp_test = LampTestPanel()
        self.setMinimumSize(1320, 860)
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
        splitter.setSizes([360, 700, 340])
        splitter.setChildrenCollapsible(False)

        body = QWidget()
        layout = QVBoxLayout(body)
        layout.setContentsMargins(10, 10, 10, 10)
        layout.setSpacing(8)
        layout.addWidget(self._header)
        layout.addWidget(splitter, 1)
        deck_row = QHBoxLayout()
        deck_row.setContentsMargins(0, 0, 0, 0)
        deck_row.addWidget(self._transport, 0, Qt.AlignLeft | Qt.AlignTop)
        deck_row.addWidget(self._encoders, 0, Qt.AlignLeft | Qt.AlignTop)
        deck_row.addStretch(1)
        bench = QWidget()
        bench.setLayout(deck_row)
        tabs = QTabWidget()
        tabs.setObjectName("BenchTabs")
        tabs.addTab(bench, "Transport")
        tabs.addTab(self._lamp_test, "Lamp Test")
        layout.addWidget(tabs)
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
    def transport_bar(self) -> PanelDeck:
        return self._transport

    def closeEvent(self, event) -> None:
        self._closing = True
        self._save_config()
        self._nucleo.send_command("lamp stop")
        self._camera.blockSignals(True)
        self._nucleo.blockSignals(True)
        self._camera.shutdown()
        self._nucleo.shutdown()
        super().closeEvent(event)

    def _wire(self) -> None:
        self._camera.frame_ready.connect(self._on_frame)
        self._camera.features_ready.connect(self._camera_panel.set_features)
        self._camera.devices_listed.connect(self._camera_panel.set_devices)
        self._camera.connected_changed.connect(self._camera_panel.set_connected)
        self._camera.notice.connect(self._on_camera_notice)
        self._camera.failed.connect(lambda text: self._camera_panel.set_notice(text, "error"))

        self._nucleo.log_line.connect(self._on_log)
        self._nucleo.status_received.connect(self._on_status)
        self._nucleo.panel_changed.connect(self._transport.set_snapshot)
        self._nucleo.connected_changed.connect(self._on_nucleo_connected)
        self._nucleo.connected_changed.connect(self._lamp_test.set_connected)
        self._nucleo.notice.connect(self._on_nucleo_notice)
        self._nucleo.failed.connect(self._on_nucleo_failed)
        self._nucleo.encoder_received.connect(self._encoders.set_reading)
        self._nucleo.link_received.connect(self._encoders.set_link)
        self._nucleo.can_reply.connect(self._encoders.append_can_reply)

        self._camera_panel.refresh_requested.connect(self._camera.list_devices)
        self._camera_panel.connect_requested.connect(self._connect_camera)
        self._camera_panel.disconnect_requested.connect(self._camera.close_camera)
        self._camera_panel.exposure_changed.connect(self._camera.set_exposure)
        self._camera_panel.gain_changed.connect(self._camera.set_gain)
        self._camera_panel.trigger_changed.connect(self._on_trigger)
        self._camera_panel.feature_changed.connect(self._camera.set_feature)
        self._camera_panel.feature_executed.connect(self._camera.execute_feature)
        self._camera_panel.features_refresh_requested.connect(self._camera.refresh_features)

        self._nucleo_panel.refresh_requested.connect(self._refresh_ports)
        self._nucleo_panel.connect_requested.connect(self._connect_nucleo)
        self._nucleo_panel.disconnect_requested.connect(self._nucleo.close_backend)
        self._nucleo_panel.command_requested.connect(self._nucleo.send_command)
        self._lamp_test.command_requested.connect(self._nucleo.send_command)
        self._nucleo_panel.backend_changed.connect(self._on_nucleo_backend)
        self._encoders.refresh_requested.connect(self._refresh_ports)
        self._encoders.connect_requested.connect(self._connect_encoders)
        self._encoders.disconnect_requested.connect(self._nucleo.close_backend)
        self._encoders.zero_requested.connect(self._nucleo.zero_encoder)
        self._encoders.can_requested.connect(self._nucleo.send_can)

        self._transport.action.connect(self._on_panel_action)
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
        feed = self._cfg.feed_wind
        takeup = self._cfg.takeup_wind
        if kind == "serial":
            self._nucleo.open_serial(port or NUCLEO_PORT, feed_wind=feed, takeup_wind=takeup)
        else:
            self._nucleo.open_mock(feed_wind=feed, takeup_wind=takeup)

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
        self._encoders.set_ports(ports)

    def _on_frame(self, packet: FramePacket) -> None:
        if self._closing:
            return
        self._viewport.set_frame(packet)

    def _on_status(self, status: ScannerStatus) -> None:
        if self._closing:
            return
        self._nucleo_panel.set_status(status)
        if status.wind in ("AA", "AB", "BA", "BB"):
            self._cfg.feed_wind = status.wind[0]
            self._cfg.takeup_wind = status.wind[1]
        if self._nucleo_panel.backend_kind() == "serial":
            self._transport.set_snapshot(_serial_snapshot(status))
        if self._camera_panel.trigger_mode() != "hardware_line0":
            self._last_trigger_frame = status.frame
            return
        if self._last_trigger_frame == status.frame:
            return
        self._last_trigger_frame = status.frame
        self._camera.pulse_trigger()

    def _on_panel_action(self, action: str, value) -> None:
        if action in ("feed_wind", "takeup_wind"):
            feed = self._cfg.feed_wind
            takeup = self._cfg.takeup_wind
            if action == "feed_wind":
                feed = "B" if feed == "A" else "A"
            else:
                takeup = "B" if takeup == "A" else "A"
            self._cfg.feed_wind = feed
            self._cfg.takeup_wind = takeup
            self._nucleo.set_wind(feed, takeup)
            self._save_config()
            return
        number = int(value) if isinstance(value, int) else None
        self._nucleo.panel_action(action, number)

    def keyPressEvent(self, event) -> None:
        focus = self.focusWidget()
        typing = focus is not None and focus.inherits("QLineEdit")
        if not typing and self._transport.handle_shortcut(event.key(), event.modifiers()):
            return
        super().keyPressEvent(event)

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

    def _connect_encoders(self, port: str) -> None:
        self._nucleo_panel.apply_settings(backend="serial", port=port)
        try:
            ports = list_serial_ports()
        except TransportError:
            ports = []
        self._nucleo_panel.set_ports(ports, port)
        self._encoders.set_ports(ports)
        self._nucleo.open_serial(
            port, feed_wind=self._cfg.feed_wind, takeup_wind=self._cfg.takeup_wind
        )

    def _on_nucleo_failed(self, text: str) -> None:
        self._nucleo_panel.set_notice(text, "error")
        self._encoders.set_notice(text, "error")

    def _on_nucleo_connected(self, connected: bool) -> None:
        if self._closing:
            return
        self._nucleo_panel.set_connected(connected)
        self._encoders.set_connected(connected)
        if connected:
            self._encoders.set_notice("Live encoders. Polling enc about 6 times a second.", "ok")
        else:
            self._encoders.set_notice("Not connected.", "info")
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
        cfg.feed_wind = self._cfg.feed_wind
        cfg.takeup_wind = self._cfg.takeup_wind
        try:
            cfg.save()
        except OSError:
            pass


def _serial_snapshot(status: ScannerStatus) -> PanelSnapshot:
    """Map the F767 4 Hz line onto the U575 screen fields it can actually fill."""
    fps_x100 = (status.hz * 100) // 250
    link_ok = status.link == "LINK"
    return PanelSnapshot(
        link_text="767 LINK OK" if link_ok else "LINK LOST",
        link_tone="good" if link_ok else "bad",
        frame=status.frame,
        fps_x100=fps_x100,
        transport=status.transport,
        tension_wanted=bool(status.tension),
        tension_taut=bool(status.tension),
        lamp_wanted=bool(status.lamp),
        lamp_on=bool(status.lamp),
        motor=status.hz > 0,
        keys_text="COM3 CONSOLE",
        hz=status.hz,
        rpm=status.rpm,
        direction=status.direction,
        alarm=status.alarm,
        alm1=status.alm1,
        alm2=status.alm2,
        feed_wind=status.wind[0] if status.wind else "A",
        takeup_wind=status.wind[1] if len(status.wind) > 1 else "A",
        fault=status.fault,
        drop=status.drop,
        err=status.err,
        live_serial=True,
    )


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
