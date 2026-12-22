"""Transport bar. Icons are painted; they are not a font glyph set."""

from __future__ import annotations

from PySide6.QtCore import QRectF, Qt, Signal
from PySide6.QtGui import QColor, QPainter, QPainterPath, QPen
from PySide6.QtWidgets import (
    QAbstractButton,
    QButtonGroup,
    QFrame,
    QHBoxLayout,
    QLabel,
    QVBoxLayout,
)

from scanner_pc.transport.backend import TransportAction

_NAMES = {
    "transportStop": TransportAction.STOP,
    "transportPause": TransportAction.PAUSE,
    "transportPlay": TransportAction.PLAY,
    "transportRev": TransportAction.REV,
    "transportStepBack": TransportAction.STEP_BACK,
    "transportStepFwd": TransportAction.STEP_FWD,
    "transportReset": TransportAction.RESET_COUNTER,
}

_CAPTION = {
    TransportAction.STOP: "STOP",
    TransportAction.PAUSE: "PAUSE",
    TransportAction.PLAY: "PLAY",
    TransportAction.REV: "REV",
    TransportAction.STEP_BACK: "−1",
    TransportAction.STEP_FWD: "+1",
    TransportAction.RESET_COUNTER: "ZERO",
}

_ACTIVE = {
    "STOP": TransportAction.STOP,
    "PAUSE": TransportAction.PAUSE,
    "PLAY": TransportAction.PLAY,
    "PLAY_REV": TransportAction.REV,
}


class TransportButton(QAbstractButton):
    def __init__(self, action: TransportAction, object_name: str, parent=None) -> None:
        super().__init__(parent)
        self.action = action
        self.setObjectName(object_name)
        self.setCursor(Qt.PointingHandCursor)
        self.setFixedSize(78, 58)
        self.setCheckable(action in (
            TransportAction.STOP,
            TransportAction.PAUSE,
            TransportAction.PLAY,
            TransportAction.REV,
        ))
        self.setFocusPolicy(Qt.NoFocus)

    def paintEvent(self, event) -> None:
        del event
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing, True)
        rect = QRectF(1.5, 1.5, self.width() - 3, self.height() - 3)
        if not self.isEnabled():
            fill, border, ink = QColor("#171b21"), QColor("#2a3140"), QColor("#5c6773")
        elif self.isChecked():
            fill, border, ink = _checked_colors(self.action)
        elif self.isDown():
            fill, border, ink = QColor("#152033"), QColor("#3d8fd4"), QColor("#f4f7fb")
        elif self.underMouse():
            fill, border, ink = QColor("#2a3340"), QColor("#5b8ec9"), QColor("#f4f7fb")
        else:
            fill, border, ink = QColor("#222831"), QColor("#3a4452"), QColor("#e8edf2")
        painter.setPen(QPen(border, 1.4))
        painter.setBrush(fill)
        painter.drawRoundedRect(rect, 7, 7)
        _paint_glyph(painter, self.action, QRectF(0, 2, self.width(), 34), ink)
        painter.setPen(ink)
        font = painter.font()
        font.setPointSize(8)
        font.setBold(True)
        painter.setFont(font)
        painter.drawText(QRectF(0, 36, self.width(), 18), Qt.AlignHCenter | Qt.AlignVCenter, _CAPTION[self.action])
        painter.end()


class TransportBar(QFrame):
    action_triggered = Signal(object)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("TransportBar")
        self._mode = "offline"
        self._port = ""
        self._buttons: dict[TransportAction, TransportButton] = {}
        self._group = QButtonGroup(self)
        self._group.setExclusive(True)

        row = QHBoxLayout()
        row.setSpacing(8)
        title = QLabel("TRANSPORT")
        title.setObjectName("SectionTitle")
        row.addWidget(title)
        for name, action in _NAMES.items():
            button = TransportButton(action, name)
            button.clicked.connect(lambda _checked=False, act=action: self.action_triggered.emit(act))
            self._buttons[action] = button
            if button.isCheckable():
                self._group.addButton(button)
            row.addWidget(button)
        row.addStretch(1)
        self._state = QLabel("Offline")
        self._state.setObjectName("HeaderMeta")
        row.addWidget(self._state)

        self._notice = QLabel()
        self._notice.setObjectName("TransportNotice")
        self._notice.setWordWrap(True)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(12, 8, 12, 8)
        layout.setSpacing(8)
        layout.addLayout(row)
        layout.addWidget(self._notice)
        self.set_link_mode("offline", "")

    def set_link_mode(self, mode: str, port: str) -> None:
        self._mode = mode
        self._port = port
        enabled = mode in ("mock", "serial")
        for button in self._buttons.values():
            button.setEnabled(enabled)
        if mode == "mock":
            text = "Mock Nucleo — these buttons move the simulated gate now."
        elif mode == "serial":
            text = (
                f"{port} is the F767 text console. Play, step and counter reset are not sent — "
                "two-way transport control awaits Phase 2 firmware. help and enc still go to the board."
            )
        else:
            text = "Connect a Nucleo backend to enable the transport bar."
        self._notice.setText(text)
        self._notice.setProperty("mode", mode)
        self._repolish(self._notice)
        self._refresh_tooltips()
        self.update()

    def set_active_transport(self, name: str | None) -> None:
        selected = _ACTIVE.get(name or "")
        self._group.setExclusive(False)
        for action, button in self._buttons.items():
            if button.isCheckable():
                button.setChecked(action is selected)
        self._group.setExclusive(True)
        if name:
            self._state.setText(name)
        else:
            self._state.setText("—")

    def notice_text(self) -> str:
        return self._notice.text()

    def _refresh_tooltips(self) -> None:
        phase2 = " Not sent on the live F767 console. Phase 2 firmware has to accept it."
        for action, button in self._buttons.items():
            tip = action.label
            if self._mode == "serial":
                tip += phase2
            elif self._mode == "mock":
                tip += " Applied to the mock Nucleo immediately."
            button.setToolTip(tip)

    @staticmethod
    def _repolish(widget) -> None:
        style = widget.style()
        style.unpolish(widget)
        style.polish(widget)


def _checked_colors(action: TransportAction) -> tuple[QColor, QColor, QColor]:
    if action is TransportAction.PLAY:
        return QColor("#163828"), QColor("#3dd68c"), QColor("#d8ffe9")
    if action is TransportAction.REV:
        return QColor("#1a2c44"), QColor("#7eb6ff"), QColor("#e7f1ff")
    if action is TransportAction.PAUSE:
        return QColor("#3a3214"), QColor("#f0b429"), QColor("#fff3d2")
    return QColor("#3a1c1c"), QColor("#ff6b6b"), QColor("#ffe4e4")


def _paint_glyph(painter: QPainter, action: TransportAction, rect: QRectF, color: QColor) -> None:
    painter.setPen(Qt.NoPen)
    painter.setBrush(color)
    cx = rect.center().x()
    cy = rect.center().y() + 2
    if action is TransportAction.STOP:
        painter.drawRoundedRect(QRectF(cx - 7, cy - 7, 14, 14), 2, 2)
    elif action is TransportAction.PAUSE:
        painter.drawRoundedRect(QRectF(cx - 7, cy - 8, 4, 16), 1, 1)
        painter.drawRoundedRect(QRectF(cx + 3, cy - 8, 4, 16), 1, 1)
    elif action is TransportAction.PLAY:
        _triangle(painter, cx - 6, cy - 8, cx + 8, cy, cx - 6, cy + 8)
    elif action is TransportAction.REV:
        _triangle(painter, cx + 6, cy - 8, cx - 8, cy, cx + 6, cy + 8)
    elif action is TransportAction.STEP_BACK:
        painter.drawRoundedRect(QRectF(cx - 10, cy - 7, 3, 14), 1, 1)
        _triangle(painter, cx + 6, cy - 7, cx - 4, cy, cx + 6, cy + 7)
    elif action is TransportAction.STEP_FWD:
        painter.drawRoundedRect(QRectF(cx + 7, cy - 7, 3, 14), 1, 1)
        _triangle(painter, cx - 6, cy - 7, cx + 4, cy, cx - 6, cy + 7)
    elif action is TransportAction.RESET_COUNTER:
        pen = QPen(color, 1.8)
        pen.setCapStyle(Qt.RoundCap)
        painter.setPen(pen)
        painter.setBrush(Qt.NoBrush)
        painter.drawArc(QRectF(cx - 8, cy - 8, 16, 16), 40 * 16, 280 * 16)
        painter.setPen(Qt.NoPen)
        painter.setBrush(color)
        _triangle(painter, cx + 6, cy - 9, cx + 12, cy - 5, cx + 4, cy - 3)


def _triangle(painter: QPainter, x1, y1, x2, y2, x3, y3) -> None:
    path = QPainterPath()
    path.moveTo(x1, y1)
    path.lineTo(x2, y2)
    path.lineTo(x3, y3)
    path.closeSubpath()
    painter.fillPath(path, painter.brush())
