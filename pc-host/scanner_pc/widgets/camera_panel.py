"""Camera panel: connection, curated Blackfly controls, and a GenICam tree."""

from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QCheckBox,
    QComboBox,
    QDoubleSpinBox,
    QFormLayout,
    QFrame,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QScrollArea,
    QTabWidget,
    QTreeWidget,
    QTreeWidgetItem,
    QVBoxLayout,
    QWidget,
)

from scanner_pc.camera.backend import CameraDevice
from scanner_pc.camera.features import CURATED_GROUPS, FeatureNode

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
    feature_changed = Signal(str, object)
    feature_executed = Signal(str)
    features_refresh_requested = Signal()

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("SidePanel")
        self.setMinimumWidth(340)
        self._nodes: dict[str, FeatureNode] = {}
        self._exposure_us = 8000
        self._gain_db = 0.0
        self._trigger_mode = "free_run"
        self._editors: dict[str, QWidget] = {}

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
        self._notice = QLabel("Idle.")
        self._notice.setObjectName("Notice")
        self._notice.setWordWrap(True)
        self._notice.setProperty("level", "info")

        self._backend.currentIndexChanged.connect(self._on_backend)
        self._refresh.clicked.connect(lambda: self.refresh_requested.emit(self.backend_kind()))
        self._connect.clicked.connect(
            lambda: self.connect_requested.emit(self.backend_kind(), self.selected_serial())
        )
        self._disconnect.clicked.connect(self.disconnect_requested.emit)

        buttons = QHBoxLayout()
        buttons.addWidget(self._refresh)
        buttons.addWidget(self._connect)
        buttons.addWidget(self._disconnect)

        self._tabs = QTabWidget()
        self._curated_host = QWidget()
        self._curated_layout = QVBoxLayout(self._curated_host)
        self._curated_layout.setContentsMargins(4, 4, 4, 4)
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setWidget(self._curated_host)
        self._tabs.addTab(scroll, "Controls")

        tree_page = QWidget()
        tree_layout = QVBoxLayout(tree_page)
        tree_layout.setContentsMargins(4, 4, 4, 4)
        filter_row = QHBoxLayout()
        self._filter = QLineEdit()
        self._filter.setPlaceholderText("Filter nodes")
        self._filter.textChanged.connect(self._apply_filter)
        refresh_features = QPushButton("Read")
        refresh_features.clicked.connect(self.features_refresh_requested.emit)
        filter_row.addWidget(self._filter, 1)
        filter_row.addWidget(refresh_features)
        self._tree = QTreeWidget()
        self._tree.setObjectName("FeatureTree")
        self._tree.setHeaderLabels(["Node", "Value", "Access"])
        self._tree.setColumnWidth(0, 160)
        self._tree.itemSelectionChanged.connect(self._show_selected)
        self._editor_host = QWidget()
        self._editor_layout = QHBoxLayout(self._editor_host)
        self._editor_layout.setContentsMargins(0, 0, 0, 0)
        self._apply = QPushButton("Apply")
        self._apply.clicked.connect(self._apply_selected)
        self._editor_layout.addWidget(self._apply)
        tree_layout.addLayout(filter_row)
        tree_layout.addWidget(self._tree, 1)
        tree_layout.addWidget(self._editor_host)
        self._tabs.addTab(tree_page, "Feature tree")

        layout = QVBoxLayout(self)
        layout.setContentsMargins(10, 10, 10, 10)
        layout.setSpacing(6)
        layout.addWidget(title)
        layout.addWidget(QLabel("Backend"))
        layout.addWidget(self._backend)
        layout.addWidget(QLabel("Device"))
        layout.addWidget(self._device)
        layout.addLayout(buttons)
        layout.addWidget(self._notice)
        layout.addWidget(self._tabs, 1)
        self._rebuild_curated()

    def backend_kind(self) -> str:
        return str(self._backend.currentData())

    def selected_serial(self) -> str:
        return str(self._device.currentData() or "")

    def exposure_us(self) -> int:
        return int(self._exposure_us)

    def gain_db(self) -> float:
        return float(self._gain_db)

    def trigger_mode(self) -> str:
        return self._trigger_mode

    def notice_text(self) -> str:
        return self._notice.text()

    def apply_settings(self, *, backend: str, exposure_us: int, gain_db: float, trigger_mode: str) -> None:
        self._backend.blockSignals(True)
        index = self._backend.findData(backend)
        if index >= 0:
            self._backend.setCurrentIndex(index)
        self._backend.blockSignals(False)
        self._exposure_us = exposure_us
        self._gain_db = gain_db
        self._trigger_mode = trigger_mode

    def set_devices(self, devices: list[CameraDevice]) -> None:
        current = self.selected_serial()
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
        if not connected:
            self.set_features([])

    def set_notice(self, text: str, level: str = "info") -> None:
        self._notice.setText(text)
        self._notice.setProperty("level", level)
        style = self._notice.style()
        style.unpolish(self._notice)
        style.polish(self._notice)

    def set_features(self, nodes: list[FeatureNode]) -> None:
        self._nodes = {node.name: node for node in nodes}
        exposure = self._nodes.get("ExposureTime")
        if exposure is not None and exposure.value is not None:
            self._exposure_us = int(float(exposure.value))
        gain = self._nodes.get("Gain")
        if gain is not None and gain.value is not None:
            self._gain_db = float(gain.value)
        trigger = self._nodes.get("TriggerMode")
        if trigger is not None:
            self._trigger_mode = "hardware_line0" if str(trigger.value) == "On" else "free_run"
        self._rebuild_curated()
        self._rebuild_tree()

    def feature_names(self) -> list[str]:
        return list(self._nodes)

    def _on_backend(self) -> None:
        self.backend_changed.emit(self.backend_kind())
        self.refresh_requested.emit(self.backend_kind())

    def _rebuild_curated(self) -> None:
        while self._curated_layout.count():
            item = self._curated_layout.takeAt(0)
            widget = item.widget()
            if widget is not None:
                widget.deleteLater()
        self._editors.clear()
        if not self._nodes:
            empty = QLabel("Connect a camera to read its controls.")
            empty.setWordWrap(True)
            self._curated_layout.addWidget(empty)
            self._curated_layout.addStretch(1)
            return
        for title, names in CURATED_GROUPS:
            box = QGroupBox(title)
            box.setCheckable(True)
            box.setChecked(True)
            form = QFormLayout(box)
            shown = 0
            for name in names:
                node = self._nodes.get(name)
                if node is None:
                    continue
                editor = self._editor_for(node)
                self._editors[name] = editor
                form.addRow(name, editor)
                shown += 1
            if shown == 0:
                box.deleteLater()
                continue
            box.toggled.connect(lambda on, group=box: group.setFlat(not on))
            self._curated_layout.addWidget(box)
        apply_all = QPushButton("Apply visible controls")
        apply_all.clicked.connect(self._apply_curated)
        self._curated_layout.addWidget(apply_all)
        self._curated_layout.addStretch(1)

    def _editor_for(self, node: FeatureNode) -> QWidget:
        if node.kind == "command":
            button = QPushButton(node.name)
            button.setEnabled(node.writable)
            button.clicked.connect(lambda _checked=False, name=node.name: self.feature_executed.emit(name))
            return button
        if node.kind == "bool":
            box = QCheckBox()
            box.setChecked(bool(node.value))
            box.setEnabled(node.writable)
            return box
        if node.kind == "enum":
            combo = QComboBox()
            for entry in node.entries:
                combo.addItem(entry)
            index = combo.findText(str(node.value))
            if index >= 0:
                combo.setCurrentIndex(index)
            combo.setEnabled(node.writable)
            return combo
        if node.kind in ("float", "int"):
            spin = QDoubleSpinBox()
            spin.setDecimals(2 if node.kind == "float" else 0)
            if node.minimum is not None:
                spin.setMinimum(float(node.minimum))
            if node.maximum is not None:
                spin.setMaximum(float(node.maximum))
            if node.value is not None:
                spin.setValue(float(node.value))
            spin.setEnabled(node.writable)
            if node.unit:
                spin.setSuffix(f" {node.unit}")
            return spin
        line = QLineEdit("" if node.value is None else str(node.value))
        line.setReadOnly(not node.writable)
        line.setToolTip(node.description)
        return line

    def _value_of(self, node: FeatureNode, editor: QWidget):
        if isinstance(editor, QCheckBox):
            return editor.isChecked()
        if isinstance(editor, QComboBox):
            return editor.currentText()
        if isinstance(editor, QDoubleSpinBox):
            return int(editor.value()) if node.kind == "int" else float(editor.value())
        if isinstance(editor, QLineEdit):
            return editor.text()
        return node.value

    def _apply_curated(self) -> None:
        for name, editor in self._editors.items():
            node = self._nodes.get(name)
            if node is None or not node.writable or node.kind == "command":
                continue
            value = self._value_of(node, editor)
            if value == node.value:
                continue
            self._emit_feature(name, value)

    def _emit_feature(self, name: str, value) -> None:
        if name == "ExposureTime":
            self._exposure_us = int(float(value))
            self.exposure_changed.emit(self._exposure_us)
        elif name == "Gain":
            self._gain_db = float(value)
            self.gain_changed.emit(self._gain_db)
        elif name == "TriggerMode":
            self._trigger_mode = "hardware_line0" if str(value) == "On" else "free_run"
            self.trigger_changed.emit(self._trigger_mode)
        self.feature_changed.emit(name, value)

    def _rebuild_tree(self) -> None:
        self._tree.clear()
        for node in self._nodes.values():
            if node.kind == "category":
                continue
            item = QTreeWidgetItem(
                [node.name, "" if node.value is None else str(node.value), node.access]
            )
            tip = node.description or node.name
            if node.minimum is not None and node.maximum is not None:
                tip += f"\n{node.minimum} .. {node.maximum}"
            item.setToolTip(0, tip)
            item.setData(0, Qt.UserRole, node.name)
            self._tree.addTopLevelItem(item)
        self._apply_filter(self._filter.text())

    def _apply_filter(self, text: str) -> None:
        needle = text.strip().lower()
        for index in range(self._tree.topLevelItemCount()):
            item = self._tree.topLevelItem(index)
            item.setHidden(bool(needle) and needle not in item.text(0).lower())

    def _show_selected(self) -> None:
        items = self._tree.selectedItems()
        if not items:
            return
        name = items[0].data(0, Qt.UserRole)
        node = self._nodes.get(name)
        if node is None:
            return
        # Replace the previous editor, keeping the Apply button.
        while self._editor_layout.count() > 1:
            item = self._editor_layout.takeAt(0)
            widget = item.widget()
            if widget is not None:
                widget.deleteLater()
        editor = self._editor_for(node)
        editor.setObjectName("FeatureEditor")
        self._editor_layout.insertWidget(0, editor, 1)
        self._apply.setEnabled(node.writable and node.kind != "command")

    def _apply_selected(self) -> None:
        items = self._tree.selectedItems()
        if not items:
            return
        name = str(items[0].data(0, Qt.UserRole))
        node = self._nodes.get(name)
        editor = self._editor_layout.itemAt(0).widget() if self._editor_layout.count() else None
        if node is None or editor is None or editor.objectName() != "FeatureEditor":
            return
        self._emit_feature(name, self._value_of(node, editor))
