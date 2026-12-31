"""F767 console: port, 4 Hz readouts, bench commands, TX/RX log."""

from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QComboBox,
    QFrame,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPlainTextEdit,
    QPushButton,
    QVBoxLayout,
)

from scanner_pc.hardware import NUCLEO_BAUD, NUCLEO_PORT
from scanner_pc.transport.backend import SerialPortInfo
from scanner_pc.transport.status_line import ScannerStatus

_BACKENDS = (
    ("serial", "Real Serial (COM)"),
    ("mock", "Mock Nucleo"),
)

_FIELDS = (
    ("link", "Link"),
    ("transport", "State"),
    ("direction", "Dir"),
    ("hz", "Hz"),
    ("rpm", "RPM"),
    ("frame", "Frame"),
    ("tension", "Tension"),
    ("lamp", "Lamp"),
    ("alarm", "Alarm"),
    ("alm1", "ALM1"),
    ("alm2", "ALM2"),
    ("lat1", "LAT1"),
    ("lat2", "LAT2"),
    ("acfg", "ACFG"),
    ("wind", "Wind"),
    ("fault", "Fault"),
    ("drop", "Drop"),
    ("err", "Err"),
)

_COMMANDS = (
    ("help", "help"),
    ("enc", "enc"),
    ("enc zero", "enc zero"),
    ("enc stream", "enc stream"),
    ("enc stop", "enc stop"),
)


class NucleoPanel(QFrame):
    refresh_requested = Signal()
    connect_requested = Signal(str, str)
    disconnect_requested = Signal()
    command_requested = Signal(str)
    backend_changed = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self.setMinimumWidth(320)
        self._values: dict[str, QLabel] = {}
        self._command_buttons: list[QPushButton] = []

        title = QLabel("SCANNER  ·  NUCLEO-F767ZI")
        title.setObjectName("SectionTitle")

        self._backend = QComboBox()
        for key, label in _BACKENDS:
            self._backend.addItem(label, key)
        self._port = QComboBox()
        self._port.setEditable(False)
        self._baud = QLabel(f"{NUCLEO_BAUD}  8N1")
        self._baud.setObjectName("ReadoutValue")

        self._refresh = QPushButton("Refresh")
        self._connect = QPushButton("Connect")
        self._connect.setObjectName("Primary")
        self._disconnect = QPushButton("Disconnect")
        self._disconnect.setEnabled(False)

        grid = QGridLayout()
        grid.setHorizontalSpacing(8)
        grid.setVerticalSpacing(4)
        for index, (key, caption) in enumerate(_FIELDS):
            row, col = divmod(index, 2)
            name = QLabel(caption)
            name.setObjectName("ReadoutName")
            value = QLabel("—")
            value.setObjectName("ReadoutValue")
            value.setProperty("state", "idle")
            value.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
            value.setMinimumWidth(72)
            self._values[key] = value
            grid.addWidget(name, row, col * 2)
            grid.addWidget(value, row, col * 2 + 1)

        commands = QHBoxLayout()
        commands.setSpacing(4)
        for label, command in _COMMANDS:
            button = QPushButton(label)
            button.setEnabled(False)
            button.clicked.connect(lambda _checked=False, cmd=command: self.command_requested.emit(cmd))
            self._command_buttons.append(button)
            commands.addWidget(button)

        self._command = QLineEdit()
        self._command.setPlaceholderText("Custom command, 95 characters max")
        self._command.setMaxLength(95)
        self._command.returnPressed.connect(self._send_custom)
        self._send = QPushButton("Send")
        self._send.setEnabled(False)
        self._send.clicked.connect(self._send_custom)

        self._log = QPlainTextEdit()
        self._log.setReadOnly(True)
        self._log.setMaximumBlockCount(1500)
        self._log.setPlaceholderText("TX / RX")
        self._log.setMinimumHeight(140)

        self._notice = QLabel("Idle.")
        self._notice.setObjectName("Notice")
        self._notice.setWordWrap(True)
        self._notice.setProperty("level", "info")

        self._backend.currentIndexChanged.connect(self._on_backend)
        self._refresh.clicked.connect(self.refresh_requested.emit)
        self._connect.clicked.connect(self._emit_connect)
        self._disconnect.clicked.connect(self.disconnect_requested.emit)

        port_row = QHBoxLayout()
        port_row.setSpacing(6)
        port_row.addWidget(self._port, 1)
        port_row.addWidget(self._refresh)

        buttons = QHBoxLayout()
        buttons.setSpacing(6)
        buttons.addWidget(self._connect)
        buttons.addWidget(self._disconnect)

        custom = QHBoxLayout()
        custom.setSpacing(6)
        custom.addWidget(self._command, 1)
        custom.addWidget(self._send)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(12, 12, 12, 12)
        layout.setSpacing(8)
        layout.addWidget(title)
        layout.addWidget(_caption("Backend"))
        layout.addWidget(self._backend)
        layout.addWidget(_caption("Port"))
        layout.addLayout(port_row)
        layout.addWidget(_caption("Baud"))
        layout.addWidget(self._baud)
        layout.addLayout(buttons)
        layout.addWidget(self._notice)
        layout.addLayout(grid)
        layout.addLayout(commands)
        layout.addLayout(custom)
        layout.addWidget(self._log, 1)

    def backend_kind(self) -> str:
        return str(self._backend.currentData())

    def selected_port(self) -> str:
        data = self._port.currentData()
        if data:
            return str(data)
        return NUCLEO_PORT

    def readout(self, key: str) -> str:
        label = self._values.get(key)
        return "" if label is None else label.text()

    def apply_settings(self, *, backend: str, port: str) -> None:
        self._set_combo_data(self._backend, backend)
        self._on_backend_silent()

    def set_ports(self, ports: list[SerialPortInfo], preferred: str) -> None:
        """Fill the combo. Keep the saved port selected, and offer COM3."""
        devices = list(ports)
        known = {port.device for port in devices}
        missing: list[SerialPortInfo] = []
        if preferred and preferred not in known:
            missing.append(SerialPortInfo(preferred, "not present"))
        if NUCLEO_PORT not in known and all(item.device != NUCLEO_PORT for item in missing):
            missing.append(SerialPortInfo(NUCLEO_PORT, "not present"))
        if preferred:
            choice = preferred
        elif NUCLEO_PORT in known or any(item.device == NUCLEO_PORT for item in missing):
            choice = NUCLEO_PORT
        elif devices:
            choice = devices[0].device
        else:
            choice = NUCLEO_PORT

        self._port.blockSignals(True)
        self._port.clear()
        for port in missing:
            self._port.addItem(port.label, port.device)
        for port in devices:
            self._port.addItem(port.label, port.device)
        if self._port.count() == 0:
            self._port.addItem(f"{NUCLEO_PORT} — not present", NUCLEO_PORT)
            choice = NUCLEO_PORT
        index = self._port.findData(choice)
        if index < 0:
            index = 0
        self._port.setCurrentIndex(index)
        self._port.blockSignals(False)

    def set_connected(self, connected: bool) -> None:
        self._connect.setEnabled(not connected)
        self._disconnect.setEnabled(connected)
        self._backend.setEnabled(not connected)
        serial = self.backend_kind() == "serial"
        self._port.setEnabled((not connected) and serial)
        self._refresh.setEnabled((not connected) and serial)
        for button in self._command_buttons:
            button.setEnabled(connected)
        self._send.setEnabled(connected)
        self._command.setEnabled(connected)

    def set_status(self, status: ScannerStatus | None) -> None:
        if status is None:
            for label in self._values.values():
                label.setText("—")
                self._paint(label, "idle")
            return
        values = {
            "link": status.link,
            "transport": status.transport,
            "direction": status.direction,
            "hz": str(status.hz),
            "rpm": f"{status.rpm:.2f}",
            "frame": str(status.frame),
            "tension": str(status.tension),
            "lamp": str(status.lamp),
            "alarm": str(status.alarm),
            "alm1": str(status.alm1),
            "alm2": str(status.alm2),
            "lat1": str(status.lat1),
            "lat2": str(status.lat2),
            "acfg": status.acfg or "—",
            "wind": status.wind,
            "fault": str(status.fault),
            "drop": "—" if status.drop is None else str(status.drop),
            "err": "—" if status.err is None else str(status.err),
        }
        states = {
            "link": "good" if status.link == "LINK" else "warn",
            "transport": "good" if status.transport in ("PLAY", "PLAY_REV") else "idle",
            "tension": "good" if status.tension else "warn",
            "lamp": "warn" if status.lamp else "idle",
            "alarm": "bad" if status.alarm else "idle",
            "alm1": "idle",
            "alm2": "idle",
            "lat1": "bad" if status.lat1 else "idle",
            "lat2": "bad" if status.lat2 else "idle",
            "fault": "bad" if status.fault else "idle",
        }
        for key, text in values.items():
            label = self._values[key]
            label.setText(text)
            self._paint(label, states.get(key, "idle"))

    def append_log(self, direction: str, text: str) -> None:
        prefix = {"tx": "TX", "rx": "RX", "info": ".."}.get(direction, direction.upper())
        self._log.appendPlainText(f"{prefix}  {text}")

    def set_notice(self, text: str, level: str = "info") -> None:
        self._notice.setText(text)
        self._notice.setProperty("level", level)
        style = self._notice.style()
        style.unpolish(self._notice)
        style.polish(self._notice)

    def _emit_connect(self) -> None:
        self.connect_requested.emit(self.backend_kind(), self.selected_port())

    def _send_custom(self) -> None:
        command = self._command.text().strip()
        if not command:
            return
        self.command_requested.emit(command)
        self._command.clear()

    def _on_backend(self) -> None:
        self._on_backend_silent()
        self.backend_changed.emit(self.backend_kind())

    def _on_backend_silent(self) -> None:
        serial = self.backend_kind() == "serial"
        self._port.setEnabled(serial and self._connect.isEnabled())
        self._refresh.setEnabled(serial and self._connect.isEnabled())

    @staticmethod
    def _set_combo_data(combo: QComboBox, data: str) -> None:
        combo.blockSignals(True)
        index = combo.findData(data)
        if index >= 0:
            combo.setCurrentIndex(index)
        combo.blockSignals(False)

    @staticmethod
    def _paint(label: QLabel, state: str) -> None:
        label.setProperty("state", state)
        style = label.style()
        style.unpolish(label)
        style.polish(label)


def _caption(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("ReadoutName")
    return label
