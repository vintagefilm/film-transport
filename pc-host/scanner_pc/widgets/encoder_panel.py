"""Live F767 encoder panel.

Polls ``enc`` on the shared Nucleo worker. It does not start ``enc stream``:
on the F767 any later key stops that stream and the rest of the line is
discarded, which would swallow a Zero command.
"""

from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QComboBox,
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSizePolicy,
    QVBoxLayout,
)

from scanner_pc.hardware import ENCODER_COUNTS_PER_REV, NUCLEO_PORT, PANEL_PORT
from scanner_pc.transport.backend import SerialPortInfo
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

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self.setFixedWidth(460)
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
        self._link.setWordWrap(True)

        encoders = QVBoxLayout()
        encoders.setSpacing(4)
        for index in (1, 2, 3):
            name = QLabel(_LABELS[index])
            name.setObjectName("ReadoutName")
            pos = _mono("—")
            turns = _mono("—")
            rpm = _mono("—")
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

            head = QHBoxLayout()
            head.setSpacing(6)
            head.addWidget(name, 1)
            head.addWidget(zero)
            values = QHBoxLayout()
            values.setSpacing(8)
            values.addWidget(pos, 1)
            values.addWidget(turns, 1)
            values.addWidget(rpm, 1)
            block = QVBoxLayout()
            block.setSpacing(0)
            block.addLayout(head)
            block.addLayout(values)
            block.addWidget(detail)
            encoders.addLayout(block)

        note = QLabel(
            f"{ENCODER_COUNTS_PER_REV:,} counts/rev. "
            "ENC3 Z is unwired; its z_count is not a fault."
        )
        note.setObjectName("HeaderMeta")
        note.setWordWrap(True)

        self._notice = QLabel("Not connected.")
        self._notice.setObjectName("Notice")
        self._notice.setWordWrap(True)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(6)
        layout.addWidget(title)
        layout.addLayout(port_row)
        layout.addLayout(buttons)
        layout.addWidget(self._link)
        layout.addLayout(encoders)
        layout.addWidget(note)
        layout.addWidget(self._notice)
        self.set_connected(False)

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
            f"alm {status.alarm}  fault {status.fault}"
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


def _mono(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("ReadoutValue")
    label.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
    return label
