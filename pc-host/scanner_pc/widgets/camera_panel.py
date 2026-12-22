"""Camera controls: backend, device, exposure, gain, trigger."""

from __future__ import annotations

from PySide6.QtCore import Qt, QTimer, Signal
from PySide6.QtWidgets import (
    QComboBox,
    QDoubleSpinBox,
    QFrame,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSlider,
    QSpinBox,
    QVBoxLayout,
)

from scanner_pc.camera.backend import CameraDevice, TriggerMode

_BACKENDS = (
    ("auto", "Auto (Spinnaker -> Mock)"),
    ("spinnaker", "Spinnaker (PySpin)"),
    ("mock", "Mock Camera"),
)


class CameraPanel(QFrame):
    refresh_requested = Signal(str)
    connect_requested = Signal(str, str)
    disconnect_requested = Signal()
    exposure_changed = Signal(int)
    gain_changed = Signal(float)
    trigger_changed = Signal(str)
    backend_changed = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self.setMinimumWidth(280)
        self._devices: list[CameraDevice] = []

        title = QLabel("CAMERA")
        title.setObjectName("SectionTitle")

        self._backend = QComboBox()
        for key, label in _BACKENDS:
            self._backend.addItem(label, key)
        self._device = QComboBox()
        self._device.addItem("No device listed", "")

        self._refresh = QPushButton("Refresh")
        self._connect = QPushButton("Connect")
        self._connect.setObjectName("Primary")
        self._disconnect = QPushButton("Disconnect")
        self._disconnect.setEnabled(False)

        self._exposure = QSpinBox()
        self._exposure.setRange(100, 50_000)
        self._exposure.setSingleStep(100)
        self._exposure.setSuffix(" µs")
        self._exposure_slider = QSlider(Qt.Horizontal)
        self._exposure_slider.setRange(100, 50_000)
        self._exposure_slider.setValue(8000)

        self._gain = QDoubleSpinBox()
        self._gain.setRange(0.0, 24.0)
        self._gain.setSingleStep(0.1)
        self._gain.setDecimals(1)
        self._gain.setSuffix(" dB")
        self._gain_slider = QSlider(Qt.Horizontal)
        self._gain_slider.setRange(0, 240)
        self._gain_slider.setValue(0)

        self._trigger = QComboBox()
        for mode in TriggerMode:
            self._trigger.addItem(mode.label, mode.value)

        self._notice = QLabel("Idle.")
        self._notice.setObjectName("Notice")
        self._notice.setWordWrap(True)
        self._notice.setProperty("level", "info")

        self._exposure_timer = QTimer(self)
        self._exposure_timer.setSingleShot(True)
        self._exposure_timer.setInterval(40)
        self._exposure_timer.timeout.connect(self._emit_exposure)
        self._gain_timer = QTimer(self)
        self._gain_timer.setSingleShot(True)
        self._gain_timer.setInterval(40)
        self._gain_timer.timeout.connect(self._emit_gain)

        self._backend.currentIndexChanged.connect(self._on_backend)
        self._refresh.clicked.connect(lambda: self.refresh_requested.emit(self.backend_kind()))
        self._connect.clicked.connect(lambda: self.connect_requested.emit(self.backend_kind(), self.selected_serial()))
        self._disconnect.clicked.connect(self.disconnect_requested.emit)
        self._exposure.valueChanged.connect(self._on_exposure_spin)
        self._exposure_slider.valueChanged.connect(self._on_exposure_slider)
        self._gain.valueChanged.connect(self._on_gain_spin)
        self._gain_slider.valueChanged.connect(self._on_gain_slider)
        self._trigger.currentIndexChanged.connect(self._on_trigger)

        buttons = QHBoxLayout()
        buttons.setSpacing(6)
        buttons.addWidget(self._refresh)
        buttons.addWidget(self._connect)
        buttons.addWidget(self._disconnect)

        form = QGridLayout()
        form.setHorizontalSpacing(8)
        form.setVerticalSpacing(6)
        form.addWidget(_field("Backend"), 0, 0)
        form.addWidget(self._backend, 0, 1)
        form.addWidget(_field("Device"), 1, 0)
        form.addWidget(self._device, 1, 1)
        form.addWidget(_field("Exposure"), 2, 0)
        form.addWidget(self._exposure, 2, 1)
        form.addWidget(self._exposure_slider, 3, 0, 1, 2)
        form.addWidget(_field("Gain"), 4, 0)
        form.addWidget(self._gain, 4, 1)
        form.addWidget(self._gain_slider, 5, 0, 1, 2)
        form.addWidget(_field("Trigger"), 6, 0)
        form.addWidget(self._trigger, 6, 1)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(12, 12, 12, 12)
        layout.setSpacing(8)
        layout.addWidget(title)
        layout.addLayout(form)
        layout.addLayout(buttons)
        layout.addWidget(self._notice)
        layout.addStretch(1)

    def backend_kind(self) -> str:
        return str(self._backend.currentData())

    def selected_serial(self) -> str:
        return str(self._device.currentData() or "")

    def exposure_us(self) -> int:
        return int(self._exposure.value())

    def gain_db(self) -> float:
        return float(self._gain.value())

    def trigger_mode(self) -> str:
        return str(self._trigger.currentData())

    def apply_settings(self, *, backend: str, exposure_us: int, gain_db: float, trigger_mode: str) -> None:
        self._set_combo(self._backend, backend)
        self._exposure.blockSignals(True)
        self._exposure_slider.blockSignals(True)
        self._exposure.setValue(exposure_us)
        self._exposure_slider.setValue(exposure_us)
        self._exposure.blockSignals(False)
        self._exposure_slider.blockSignals(False)
        self._gain.blockSignals(True)
        self._gain_slider.blockSignals(True)
        self._gain.setValue(gain_db)
        self._gain_slider.setValue(int(round(gain_db * 10)))
        self._gain.blockSignals(False)
        self._gain_slider.blockSignals(False)
        self._set_combo(self._trigger, trigger_mode)

    def set_devices(self, devices: list[CameraDevice]) -> None:
        current = self.selected_serial()
        self._devices = list(devices)
        self._device.blockSignals(True)
        self._device.clear()
        if not devices:
            self._device.addItem("No device listed", "")
        for device in devices:
            self._device.addItem(device.label, device.serial)
        index = self._device.findData(current)
        if index >= 0:
            self._device.setCurrentIndex(index)
        self._device.blockSignals(False)

    def set_connected(self, connected: bool) -> None:
        self._connect.setEnabled(not connected)
        self._disconnect.setEnabled(connected)
        self._backend.setEnabled(not connected)

    def notice_text(self) -> str:
        return self._notice.text()

    def set_notice(self, text: str, level: str = "info") -> None:
        self._notice.setText(text)
        self._notice.setProperty("level", level)
        style = self._notice.style()
        style.unpolish(self._notice)
        style.polish(self._notice)

    def _on_backend(self) -> None:
        self.backend_changed.emit(self.backend_kind())
        self.refresh_requested.emit(self.backend_kind())

    def _on_trigger(self) -> None:
        self.trigger_changed.emit(self.trigger_mode())

    def _on_exposure_spin(self, value: int) -> None:
        self._exposure_slider.blockSignals(True)
        self._exposure_slider.setValue(value)
        self._exposure_slider.blockSignals(False)
        self._exposure_timer.start()

    def _on_exposure_slider(self, value: int) -> None:
        self._exposure.blockSignals(True)
        self._exposure.setValue(value)
        self._exposure.blockSignals(False)
        self._exposure_timer.start()

    def _emit_exposure(self) -> None:
        self.exposure_changed.emit(self._exposure.value())

    def _on_gain_spin(self, value: float) -> None:
        self._gain_slider.blockSignals(True)
        self._gain_slider.setValue(int(round(value * 10)))
        self._gain_slider.blockSignals(False)
        self._gain_timer.start()

    def _on_gain_slider(self, value: int) -> None:
        self._gain.blockSignals(True)
        self._gain.setValue(value / 10.0)
        self._gain.blockSignals(False)
        self._gain_timer.start()

    def _emit_gain(self) -> None:
        self.gain_changed.emit(self._gain.value())

    @staticmethod
    def _set_combo(combo: QComboBox, data: str) -> None:
        combo.blockSignals(True)
        index = combo.findData(data)
        if index >= 0:
            combo.setCurrentIndex(index)
        combo.blockSignals(False)


def _field(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("ReadoutName")
    return label
