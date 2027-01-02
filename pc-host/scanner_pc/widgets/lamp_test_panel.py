"""Bench lamp test: one COB at a time over the existing Nucleo console."""

from __future__ import annotations

from PySide6.QtCore import Signal
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QVBoxLayout,
)


class LampTestPanel(QFrame):
    command_requested = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self._connected = False

        title = QLabel("LAMP TEST")
        title.setObjectName("SectionTitle")
        note = QLabel(
            "One lamp at a time. 20 µs pulses at 500 Hz for 2 seconds. "
            "The firmware stops the test on its own. This reports pulses sent, "
            "not that the lamp lit."
        )
        note.setWordWrap(True)

        row = QHBoxLayout()
        self._buttons: list[QPushButton] = []
        for channel in (1, 2, 3, 4):
            button = QPushButton(f"Lamp {channel}")
            button.setObjectName(f"LampTest{channel}")
            button.setEnabled(False)
            button.clicked.connect(
                lambda _checked=False, n=channel: self.command_requested.emit(
                    f"lamp test {n}"
                )
            )
            self._buttons.append(button)
            row.addWidget(button)

        self._stop = QPushButton("Stop")
        self._stop.setObjectName("LampTestStop")
        self._stop.setEnabled(False)
        self._stop.clicked.connect(lambda: self.command_requested.emit("lamp stop"))
        row.addWidget(self._stop)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(12, 12, 12, 12)
        layout.setSpacing(8)
        layout.addWidget(title)
        layout.addWidget(note)
        layout.addLayout(row)

    def set_connected(self, connected: bool) -> None:
        self._connected = connected
        for button in self._buttons:
            button.setEnabled(connected)
        # Stop stays available whenever the console is connected so a
        # running test can always be cut, even if a start is in flight.
        self._stop.setEnabled(connected)
