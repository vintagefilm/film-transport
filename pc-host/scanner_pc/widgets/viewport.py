"""Live camera view: aspect-correct fit, 1:1 pixels, FPS overlay, PNG snapshot."""

from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QColor, QFont, QImage, QPainter, QPen, QPixmap
from PySide6.QtWidgets import QHBoxLayout, QLabel, QPushButton, QVBoxLayout, QWidget

from scanner_pc.camera.backend import FramePacket, TriggerMode


class _Stage(QWidget):
    """Paints the current frame. The toolbar lives outside this widget."""

    def __init__(self, owner: "LiveViewport") -> None:
        super().__init__(owner)
        self._owner = owner
        self.setMinimumSize(320, 240)
        self.setAutoFillBackground(False)

    def paintEvent(self, event) -> None:
        del event
        painter = QPainter(self)
        painter.setRenderHint(QPainter.SmoothPixmapTransform, self._owner.fit_mode == "fit")
        painter.fillRect(self.rect(), QColor("#090b0e"))
        pixmap = self._owner.pixmap
        if pixmap is None or pixmap.isNull():
            painter.setPen(QColor("#8b97a6"))
            font = QFont(self.font())
            font.setPointSize(12)
            painter.setFont(font)
            painter.drawText(
                self.rect(),
                Qt.AlignCenter,
                "No video\nConnect Spinnaker, or leave the backend on Auto / Mock.",
            )
            painter.end()
            return
        target = self._owner.target_rect(self.rect(), pixmap)
        painter.drawPixmap(target, pixmap)
        self._paint_overlay(painter)
        painter.end()

    def _paint_overlay(self, painter: QPainter) -> None:
        lines = self._owner.overlay_lines()
        if not lines:
            return
        font = QFont("Cascadia Mono", 9)
        if not font.exactMatch():
            font = QFont("Consolas", 9)
        painter.setFont(font)
        metrics = painter.fontMetrics()
        width = max(metrics.horizontalAdvance(line) for line in lines) + 16
        height = metrics.height() * len(lines) + 10
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor(8, 10, 14, 190))
        painter.drawRoundedRect(10, 10, width, height, 5, 5)
        painter.setPen(QPen(QColor("#f4f7fb")))
        y = 10 + metrics.ascent() + 4
        for line in lines:
            painter.drawText(18, y, line)
            y += metrics.height()


class LiveViewport(QWidget):
    snapshot_requested = Signal()
    fit_changed = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._packet: FramePacket | None = None
        self._image: QImage | None = None
        self._pixmap: QPixmap | None = None
        self._fit = "fit"

        self._fit_button = QPushButton("Fit")
        self._fit_button.setCheckable(True)
        self._fit_button.setChecked(True)
        self._one_button = QPushButton("1:1")
        self._one_button.setCheckable(True)
        self._snap = QPushButton("Snapshot PNG")
        self._snap.setObjectName("Primary")
        self._snap.setEnabled(False)
        self._meta = QLabel("No frame yet")
        self._meta.setObjectName("HeaderMeta")

        self._fit_button.clicked.connect(lambda: self.set_fit_mode("fit"))
        self._one_button.clicked.connect(lambda: self.set_fit_mode("one_to_one"))
        self._snap.clicked.connect(self.snapshot_requested.emit)

        bar = QHBoxLayout()
        bar.setContentsMargins(0, 0, 0, 0)
        bar.setSpacing(6)
        bar.addWidget(self._fit_button)
        bar.addWidget(self._one_button)
        bar.addWidget(self._meta, 1)
        bar.addWidget(self._snap)

        self._stage = _Stage(self)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(6)
        layout.addLayout(bar)
        layout.addWidget(self._stage, 1)

    @property
    def pixmap(self) -> QPixmap | None:
        return self._pixmap

    @property
    def fit_mode(self) -> str:
        return self._fit

    @property
    def has_frame(self) -> bool:
        return self._image is not None and not self._image.isNull()

    def set_fit_mode(self, mode: str) -> None:
        mode = mode if mode in ("fit", "one_to_one") else "fit"
        if mode == self._fit and self._fit_button.isChecked() == (mode == "fit"):
            self._stage.update()
            return
        self._fit = mode
        self._fit_button.setChecked(mode == "fit")
        self._one_button.setChecked(mode == "one_to_one")
        self._stage.update()
        self.fit_changed.emit(mode)

    def set_frame(self, packet: FramePacket) -> None:
        stride = packet.width * 3
        if len(packet.rgb) < stride * packet.height:
            return
        image = QImage(packet.rgb, packet.width, packet.height, stride, QImage.Format_RGB888)
        self._image = image.copy()
        self._pixmap = QPixmap.fromImage(self._image)
        self._packet = packet
        self._snap.setEnabled(True)
        trigger = TriggerMode(packet.trigger_mode).label if packet.trigger_mode in ("free_run", "hardware_line0") else packet.trigger_mode
        self._meta.setText(f"{packet.source}   frame {packet.frame_id}   {packet.exposure_us:.0f} µs   {packet.gain_db:.1f} dB   {trigger}")
        self._stage.update()

    def overlay_lines(self) -> list[str]:
        packet = self._packet
        if packet is None:
            return []
        try:
            trigger = TriggerMode(packet.trigger_mode).label
        except ValueError:
            trigger = packet.trigger_mode
        return [
            f"{packet.fps:4.1f} fps    {packet.width}×{packet.height}    {trigger}",
            packet.device_label,
        ]

    def target_rect(self, bounds, pixmap: QPixmap):
        from PySide6.QtCore import QRect

        if self._fit == "one_to_one":
            width = pixmap.width()
            height = pixmap.height()
        else:
            scaled = pixmap.size()
            scaled.scale(bounds.size(), Qt.KeepAspectRatio)
            width = scaled.width()
            height = scaled.height()
        x = bounds.x() + (bounds.width() - width) // 2
        y = bounds.y() + (bounds.height() - height) // 2
        return QRect(x, y, width, height)

    def save_png(self, path: str) -> bool:
        if self._image is None or self._image.isNull():
            return False
        return bool(self._image.save(path, "PNG"))
