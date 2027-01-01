"""Live F767 encoder panel.

Polls ``enc`` on the shared Nucleo worker. It does not start ``enc stream``:
on the F767 any later key stops that stream and the rest of the line is
discarded, which would swallow a Zero command.
"""

from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QComboBox,
    QDoubleSpinBox,
    QFrame,
    QHBoxLayout,
    QLabel,
    QPlainTextEdit,
    QPushButton,
    QSizePolicy,
    QSpinBox,
    QVBoxLayout,
)

from scanner_pc.hardware import NUCLEO_PORT, PANEL_PORT
from scanner_pc.transport.backend import SerialPortInfo
from scanner_pc.transport.can_cli import (
    CAN_ID_MAX,
    CAN_ID_MIN,
    PULSE_MS_MAX,
    PULSE_MS_MIN,
    PULSE_NM_MAX,
    PULSE_NM_MIN,
    STAGE4_MS,
    STAGE4_NM,
    can_disable,
    can_enable,
    can_pulse,
    can_scan,
    can_status,
)
from scanner_pc.transport.status_line import EncoderReading, ScannerStatus

_LABELS = {
    1: "ENC1 — Gate",
    2: "ENC2 — Supply / Dancer 1",
    3: "ENC3 — Take-Up / Dancer 2",
}


class EncoderPanel(QFrame):
    refresh_requested = Signal()
    connect_requested = Signal(str)
    disconnect_requested = Signal()
    zero_requested = Signal(object)  # int encoder index, or None for all
    can_requested = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self.setFixedWidth(580)
        self.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Maximum)
        self._pos: dict[int, QLabel] = {}
        self._turns: dict[int, QLabel] = {}
        self._rpm: dict[int, QLabel] = {}
        self._detail: dict[int, QLabel] = {}

        title = QLabel("F767 ENCODERS")
        title.setObjectName("SectionTitle")

        self._port = QComboBox()
        self._port.setObjectName("EncoderPort")
        self._port.setMinimumWidth(160)
        self._refresh = QPushButton("Refresh")
        self._connect = QPushButton("Connect")
        self._connect.setObjectName("Primary")
        self._disconnect = QPushButton("Disconnect")
        self._disconnect.setEnabled(False)
        self._refresh.clicked.connect(self.refresh_requested.emit)
        self._connect.clicked.connect(self._emit_connect)
        self._disconnect.clicked.connect(self.disconnect_requested.emit)

        port_row = QHBoxLayout()
        port_row.setSpacing(4)
        port_row.addWidget(self._port, 1)
        port_row.addWidget(self._refresh)

        buttons = QHBoxLayout()
        buttons.setSpacing(4)
        buttons.addWidget(self._connect)
        buttons.addWidget(self._disconnect)
        zero_all = QPushButton("Zero All")
        zero_all.setObjectName("ZeroAll")
        zero_all.clicked.connect(lambda: self.zero_requested.emit(None))
        buttons.addWidget(zero_all)
        self._zero_all = zero_all

        self._link = QLabel("LINK —")
        self._link.setObjectName("EncoderLink")
        self._link.setWordWrap(False)

        encoders = QVBoxLayout()
        encoders.setSpacing(2)
        for index in (1, 2, 3):
            name = QLabel(_LABELS[index])
            name.setObjectName("ReadoutName")
            pos = _compact("—")
            turns = _compact("—")
            rpm = _compact("—")
            detail = QLabel("raw —   z —")
            detail.setObjectName("HeaderMeta")
            zero = QPushButton("Zero")
            zero.setObjectName(f"ZeroEnc{index}")
            zero.setFixedWidth(64)
            zero.clicked.connect(lambda _checked=False, n=index: self.zero_requested.emit(n))
            self._pos[index] = pos
            self._turns[index] = turns
            self._rpm[index] = rpm
            self._detail[index] = detail

            row = QHBoxLayout()
            row.setSpacing(4)
            name.setMinimumWidth(188)
            row.addWidget(name)
            row.addWidget(pos, 1)
            row.addWidget(turns, 1)
            row.addWidget(rpm, 1)
            row.addWidget(detail)
            row.addWidget(zero)
            encoders.addLayout(row)

        self._notice = QLabel("Not connected.")
        self._notice.setObjectName("Notice")
        self._notice.setWordWrap(True)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(8, 6, 8, 6)
        layout.setSpacing(3)
        layout.addWidget(title)
        layout.addLayout(port_row)
        layout.addLayout(buttons)
        layout.addWidget(self._link)
        layout.addLayout(encoders)
        layout.addLayout(self._build_can())
        layout.addWidget(self._notice)
        self._can_lines: list[str] = []
        self.set_connected(False)

    def _build_can(self) -> QVBoxLayout:
        title = QLabel("GL60 II CAN")
        title.setObjectName("SectionTitle")

        self._can_id = _HexIdSpin()
        self._can_id.setObjectName("CanId")
        self._can_id.setRange(CAN_ID_MIN, CAN_ID_MAX)
        self._can_id.setValue(CAN_ID_MIN)
        self._can_id.setDisplayIntegerBase(16)
        self._can_id.setPrefix("0x")
        self._can_id.setFixedWidth(68)

        self._can_scan = QPushButton("Scan")
        self._can_status = QPushButton("Status")
        self._can_enable = QPushButton("Enable")
        self._can_disable = QPushButton("Disable")
        self._can_disable.setObjectName("SafeStop")
        self._can_scan.clicked.connect(lambda: self.can_requested.emit(can_scan()))
        self._can_status.clicked.connect(lambda: self.can_requested.emit(can_status()))
        self._can_enable.clicked.connect(
            lambda: self.can_requested.emit(can_enable(self._can_id.value()))
        )
        self._can_disable.clicked.connect(
            lambda: self.can_requested.emit(can_disable(self._can_id.value()))
        )

        id_row = QHBoxLayout()
        id_row.setSpacing(4)
        id_label = QLabel("ID")
        id_label.setObjectName("ReadoutName")
        id_row.addWidget(id_label)
        id_row.addWidget(self._can_id)
        id_row.addWidget(self._can_scan)
        id_row.addWidget(self._can_status)
        id_row.addWidget(self._can_enable)
        id_row.addWidget(self._can_disable)

        self._pulse_pos = QPushButton("+0.03 N·m (50 ms)")
        self._pulse_neg = QPushButton("-0.03 N·m (50 ms)")
        self._pulse_pos.setObjectName("CanPulsePos")
        self._pulse_neg.setObjectName("CanPulseNeg")
        self._pulse_pos.clicked.connect(lambda: self._emit_pulse(STAGE4_NM))
        self._pulse_neg.clicked.connect(lambda: self._emit_pulse(-STAGE4_NM))

        self._torque = QDoubleSpinBox()
        self._torque.setObjectName("CanTorque")
        self._torque.setRange(PULSE_NM_MIN, PULSE_NM_MAX)
        self._torque.setDecimals(2)
        self._torque.setSingleStep(0.01)
        self._torque.setValue(STAGE4_NM)
        self._torque.setSuffix(" N·m")
        self._torque.setFixedWidth(88)

        self._duration = QSpinBox()
        self._duration.setObjectName("CanMs")
        self._duration.setRange(PULSE_MS_MIN, PULSE_MS_MAX)
        self._duration.setValue(STAGE4_MS)
        self._duration.setSuffix(" ms")
        self._duration.setFixedWidth(72)

        self._pulse_custom = QPushButton("Pulse")
        self._pulse_custom.setObjectName("CanPulse")
        self._pulse_custom.clicked.connect(lambda: self._emit_pulse(self._torque.value()))

        pulse_row = QHBoxLayout()
        pulse_row.setSpacing(4)
        pulse_row.addWidget(self._pulse_pos)
        pulse_row.addWidget(self._pulse_neg)
        pulse_row.addWidget(self._torque)
        pulse_row.addWidget(self._duration)
        pulse_row.addWidget(self._pulse_custom)

        self._can_reply = QPlainTextEdit()
        self._can_reply.setObjectName("CanReply")
        self._can_reply.setReadOnly(True)
        self._can_reply.setMaximumBlockCount(5)
        self._can_reply.setFixedHeight(62)
        self._can_reply.setLineWrapMode(QPlainTextEdit.WidgetWidth)
        self._can_reply.setPlaceholderText("CAN reply")

        block = QVBoxLayout()
        block.setSpacing(3)
        block.addWidget(title)
        block.addLayout(id_row)
        block.addLayout(pulse_row)
        block.addWidget(self._can_reply)
        self._can_buttons = (
            self._can_scan,
            self._can_status,
            self._can_enable,
            self._can_disable,
            self._pulse_pos,
            self._pulse_neg,
            self._pulse_custom,
        )
        return block

    def _emit_pulse(self, nm: float) -> None:
        ms = STAGE4_MS if abs(nm) == STAGE4_NM and self.sender() in (
            self._pulse_pos,
            self._pulse_neg,
        ) else self._duration.value()
        self.can_requested.emit(can_pulse(self._can_id.value(), nm, ms))

    def append_can_reply(self, text: str) -> None:
        self._can_reply.appendPlainText(text)
        self._can_lines.append(text)
        self._can_lines = self._can_lines[-5:]

    def can_reply_text(self) -> str:
        return self._can_reply.toPlainText()

    def selected_port(self) -> str:
        data = self._port.currentData()
        return str(data) if data else NUCLEO_PORT

    def set_ports(self, ports: list[SerialPortInfo]) -> None:
        """Fill the combo. Prefer COM3. Never default to the U575 port COM5."""
        current = self.selected_port()
        devices = [port.device for port in ports]
        self._port.blockSignals(True)
        self._port.clear()
        for port in ports:
            label = port.label
            if port.device.upper() == PANEL_PORT:
                label = f"{port.device} — U575 panel, not the F767"
            self._port.addItem(label, port.device)
        if self._port.count() == 0:
            self._port.addItem(f"{NUCLEO_PORT} — not present", NUCLEO_PORT)
        choice = ""
        if NUCLEO_PORT in devices:
            choice = NUCLEO_PORT
        elif current in devices and current.upper() != PANEL_PORT:
            choice = current
        else:
            for device in devices:
                if device.upper() != PANEL_PORT:
                    choice = device
                    break
        if not choice:
            choice = NUCLEO_PORT
        index = self._port.findData(choice)
        if index >= 0:
            self._port.setCurrentIndex(index)
        self._port.blockSignals(False)

    def set_connected(self, connected: bool) -> None:
        self._connect.setEnabled(not connected)
        self._disconnect.setEnabled(connected)
        self._port.setEnabled(not connected)
        self._zero_all.setEnabled(connected)
        for index in (1, 2, 3):
            button = self.findChild(QPushButton, f"ZeroEnc{index}")
            if button is not None:
                button.setEnabled(connected)
        self._can_id.setEnabled(connected)
        self._torque.setEnabled(connected)
        self._duration.setEnabled(connected)
        for button in self._can_buttons:
            button.setEnabled(connected)

    def set_reading(self, reading: EncoderReading) -> None:
        index = reading.index
        if index not in self._pos:
            return
        self._pos[index].setText(f"{reading.pos:+d}")
        self._turns[index].setText(f"{reading.turns:+.3f} rev")
        self._rpm[index].setText(f"{reading.rpm:+.2f} rpm")
        z_note = "  Z unwired" if index == 3 else ""
        self._detail[index].setText(f"raw {reading.raw_cnt}   z {reading.z_count}{z_note}")

    def set_link(self, status: ScannerStatus) -> None:
        self._link.setText(
            f"{status.link}  {status.transport}  dir {status.direction}  "
            f"hz {status.hz}  rpm {status.rpm:.2f}  frame {status.frame}  "
            f"tension {status.tension}  lamp {status.lamp}  "
            f"alm {status.alarm}  alm1 {status.alm1}  alm2 {status.alm2}  "
            f"wind {status.wind}  fault {status.fault}"
        )

    def set_notice(self, text: str, level: str = "info") -> None:
        self._notice.setText(text)
        self._notice.setProperty("level", level)
        style = self._notice.style()
        style.unpolish(self._notice)
        style.polish(self._notice)

    def pos_text(self, index: int) -> str:
        return self._pos[index].text()

    def link_text(self) -> str:
        return self._link.text()

    def _emit_connect(self) -> None:
        port = self.selected_port()
        if port.upper() == PANEL_PORT:
            self.set_notice(
                f"{PANEL_PORT} is the U575 panel port. The F767 console is {NUCLEO_PORT}.",
                "warn",
            )
            return
        self.connect_requested.emit(port)


class _HexIdSpin(QSpinBox):
    """Hex motor id shown as 0x01, not 0x1."""

    def textFromValue(self, value: int) -> str:
        return f"{value:02X}"

    def valueFromText(self, text: str) -> int:
        raw = text.strip().lower()
        if raw.startswith("0x"):
            raw = raw[2:]
        try:
            return int(raw, 16)
        except ValueError:
            return CAN_ID_MIN


def _mono(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("ReadoutValue")
    label.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
    return label


def _compact(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("EncoderValue")
    label.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
    return label
