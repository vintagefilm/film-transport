"""Virtual U575 display and the eight-key NeoKey row.

The screen layout follows ``Screen1View``: FPS SET, frame counter, fps and
timecode, link light, TENSION, LAMP, MOTOR/PREVIEW/TENSION/LIMIT, framing
and exposure dials, and the six transport buttons ``<< <| < > |> >>``.
The key row follows ``KEY_MAP``: spare, FAST REV, STEP BACK, PLAY REV,
PLAY, STEP FWD, FAST FWD, spare.
"""

from __future__ import annotations

from PySide6.QtCore import QRect, Qt, QTimer, Signal
from PySide6.QtGui import QColor, QFont, QPainter, QPen
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from scanner_pc.transport.panel import (
    KEY_ACTIONS,
    KEY_LABELS,
    KEY_SHORTCUTS,
    LAMP_NAMES,
    SCREEN_BUTTONS,
    PanelSnapshot,
    look_for,
)

_SCREEN_W = 480
_SCREEN_H = 320


class NucleoScreen(QWidget):
    """Painted 480x320 panel. Clicks map back to panel actions."""

    action = Signal(str, object)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("NucleoScreen")
        self.setMinimumSize(480, 320)
        self._snap = PanelSnapshot()
        self._hold = QTimer(self)
        self._hold.setSingleShot(True)
        self._hold.setInterval(1000)
        self._hold.timeout.connect(self._counter_reset)
        self._holding = False

    def set_snapshot(self, snap: PanelSnapshot) -> None:
        self._snap = snap
        self.update()

    def snapshot(self) -> PanelSnapshot:
        return self._snap

    def paintEvent(self, event) -> None:
        del event
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing, True)
        painter.scale(self.width() / _SCREEN_W, self.height() / _SCREEN_H)
        self._paint(painter)
        painter.end()

    def mousePressEvent(self, event) -> None:
        x, y = self._to_screen(event.position().x(), event.position().y())
        if QRect(150, 28, 322, 68).contains(x, y):
            self._holding = True
            self._hold.start()
            self.update()
            return
        hit = self._hit(x, y)
        if hit is not None:
            self.action.emit(hit[0], hit[1])

    def mouseReleaseEvent(self, event) -> None:
        del event
        if self._holding:
            self._holding = False
            self._hold.stop()
            self.update()

    def wheelEvent(self, event) -> None:
        x, y = self._to_screen(event.position().x(), event.position().y())
        delta = 1 if event.angleDelta().y() > 0 else -1
        if (x - 78) ** 2 + (y - 206) ** 2 <= 46 ** 2:
            self.action.emit("framing", max(-500, min(500, self._snap.framing + delta)))
            return
        if (x - 402) ** 2 + (y - 206) ** 2 <= 46 ** 2:
            self.action.emit("exposure", max(0, min(1000, self._snap.exposure + delta * 10)))

    def mouseDoubleClickEvent(self, event) -> None:
        x, y = self._to_screen(event.position().x(), event.position().y())
        if (x - 78) ** 2 + (y - 206) ** 2 <= 46 ** 2:
            self.action.emit("framing", 0)
        elif (x - 402) ** 2 + (y - 206) ** 2 <= 46 ** 2:
            self.action.emit("exposure", 500)

    def _counter_reset(self) -> None:
        self._holding = False
        self.action.emit("counter_reset", None)
        self.update()

    def _to_screen(self, x: float, y: float) -> tuple[int, int]:
        sx = int(x * _SCREEN_W / max(1, self.width()))
        sy = int(y * _SCREEN_H / max(1, self.height()))
        return sx, sy

    def _hit(self, x: int, y: int) -> tuple[str, object] | None:
        if QRect(8, 32, 130, 86).contains(x, y):
            return ("fps", None)
        if QRect(8, 124, 130, 30).contains(x, y):
            return ("tension", None)
        if QRect(342, 124, 130, 30).contains(x, y):
            return ("lamp", None)
        for index, (_label, action) in enumerate(SCREEN_BUTTONS):
            if QRect(6 + index * 79, 266, 73, 50).contains(x, y):
                return (action, None)
        return None

    def _paint(self, painter: QPainter) -> None:
        snap = self._snap
        painter.fillRect(0, 0, _SCREEN_W, _SCREEN_H, QColor("#10141c"))
        tone = {"good": "#3cc864", "warn": "#f0aa1e", "bad": "#dc3232"}[snap.link_tone]
        painter.setPen(QColor(tone))
        painter.setFont(QFont("Segoe UI", 11, QFont.Bold))
        painter.drawText(QRect(180, 4, 268, 26), Qt.AlignRight | Qt.AlignVCenter, snap.link_text)
        painter.setBrush(QColor(tone))
        painter.setPen(Qt.NoPen)
        painter.drawRoundedRect(454, 8, 18, 18, 3, 3)

        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor("#283042"))
        painter.drawRect(8, 32, 130, 86)
        painter.setPen(QColor("#ffffff"))
        painter.setFont(QFont("Segoe UI", 28, QFont.Bold))
        painter.drawText(QRect(8, 26, 130, 68), Qt.AlignCenter, str(snap.fps_set))
        painter.setPen(QColor("#96a0b4"))
        painter.setFont(QFont("Segoe UI", 9))
        painter.drawText(QRect(8, 90, 130, 26), Qt.AlignCenter, "FPS SET")

        painter.setPen(QColor("#f0aa1e") if self._holding else QColor("#ffffff"))
        painter.setFont(QFont("Consolas", 28, QFont.Bold))
        painter.drawText(QRect(150, 28, 322, 68), Qt.AlignRight | Qt.AlignVCenter, snap.frame_label)
        painter.setPen(QColor("#c5d0dc"))
        painter.setFont(QFont("Segoe UI", 10))
        painter.drawText(QRect(150, 96, 322, 26), Qt.AlignRight | Qt.AlignVCenter, snap.info)

        self._chip(painter, QRect(8, 124, 130, 30), snap.tension_label, _tension_color(snap))
        self._chip(painter, QRect(342, 124, 130, 30), snap.lamp_label, _lamp_color(snap))
        painter.setPen(QColor("#f0aa1e") if snap.blocked else QColor("#dce4ee"))
        painter.setFont(QFont("Segoe UI", 11, QFont.Bold))
        painter.drawText(QRect(140, 124, 200, 30), Qt.AlignCenter, snap.state)

        lamps = (snap.motor, snap.lamp_on, snap.tension_taut, snap.limit)
        for index, name in enumerate(LAMP_NAMES):
            x = 144 + (index % 2) * 98
            y = 178 + (index // 2) * 30
            on = lamps[index]
            painter.fillRect(x, y, 94, 26, QColor("#ffb020") if on else QColor("#283042"))
            painter.setPen(QColor("#141414") if on else QColor("#788090"))
            painter.setFont(QFont("Segoe UI", 8, QFont.Bold))
            painter.drawText(QRect(x, y, 94, 26), Qt.AlignCenter, name)

        self._dial(painter, 78, 206, snap.framing, f"{snap.framing:+d}" if snap.framing else "0", "FRAMING")
        exposure = snap.exposure
        self._dial(painter, 402, 206, exposure - 500, f"{exposure // 10}.{exposure % 10}%", "EXPOSURE")

        painter.setPen(QColor("#8b97a6"))
        painter.setFont(QFont("Segoe UI", 8))
        painter.drawText(QRect(8, 246, 200, 16), Qt.AlignLeft, snap.keys_text)

        for index, (label, action) in enumerate(SCREEN_BUTTONS):
            look = look_for(action, snap.transport, snap.stopped_from)
            fill, ink = _look_colors(look)
            rect = QRect(6 + index * 79, 266, 73, 50)
            painter.fillRect(rect, fill)
            painter.setPen(ink)
            painter.setFont(QFont("Segoe UI", 14, QFont.Bold))
            painter.drawText(rect, Qt.AlignCenter, label)

    def _chip(self, painter: QPainter, rect: QRect, text: str, color: QColor) -> None:
        painter.fillRect(rect, color)
        painter.setPen(QColor("#141414") if color.lightness() > 140 else QColor("#e8edf2"))
        painter.setFont(QFont("Segoe UI", 9, QFont.Bold))
        painter.drawText(rect, Qt.AlignCenter, text)

    def _dial(self, painter: QPainter, cx: int, cy: int, value: int, text: str, caption: str) -> None:
        painter.setPen(QPen(QColor("#2c3650"), 6))
        painter.setBrush(Qt.NoBrush)
        painter.drawEllipse(cx - 32, cy - 32, 64, 64)
        painter.setPen(QColor("#ffffff"))
        painter.setFont(QFont("Segoe UI", 9, QFont.Bold))
        painter.drawText(QRect(cx - 40, cy - 12, 80, 18), Qt.AlignCenter, text)
        painter.setPen(QColor("#96a0b4"))
        painter.setFont(QFont("Segoe UI", 7))
        painter.drawText(QRect(cx - 40, cy + 28, 80, 14), Qt.AlignCenter, caption)
        del value


class PanelDeck(QFrame):
    """Display plus the physical key row, and the Phase 2 notice on COM3."""

    action = Signal(str, object)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("TransportBar")
        self._mode = "offline"
        self.screen = NucleoScreen()
        self.screen.action.connect(self.action.emit)

        keys = QHBoxLayout()
        keys.setSpacing(6)
        self._keys: list[QPushButton] = []
        for index, (label, action) in enumerate(zip(KEY_LABELS, KEY_ACTIONS)):
            button = QPushButton(label if action else "—")
            button.setObjectName(f"key{index}")
            button.setEnabled(False)
            button.setMinimumHeight(36)
            if action:
                tip = KEY_SHORTCUTS.get(action, "")
                button.setToolTip(f"{label}    {tip}".strip())
                button.clicked.connect(lambda _checked=False, act=action: self.action.emit(act, None))
            else:
                button.setToolTip("Spare key. Dark on the real NeoKey.")
            self._keys.append(button)
            keys.addWidget(button)

        self._notice = QLabel()
        self._notice.setObjectName("TransportNotice")
        self._notice.setWordWrap(True)
        self._strip = QLabel("Hz —    RPM —    dir —    alm —    fault —")
        self._strip.setObjectName("HeaderMeta")

        layout = QVBoxLayout(self)
        layout.setContentsMargins(10, 8, 10, 8)
        layout.setSpacing(6)
        title = QLabel("U575 PANEL")
        title.setObjectName("SectionTitle")
        layout.addWidget(title)
        layout.addWidget(self.screen, 1)
        layout.addLayout(keys)
        layout.addWidget(self._strip)
        layout.addWidget(self._notice)
        self.set_link_mode("offline", "")

    def set_snapshot(self, snap: PanelSnapshot) -> None:
        self.screen.set_snapshot(snap)
        drop = "—" if snap.drop is None else str(snap.drop)
        err = "—" if snap.err is None else str(snap.err)
        self._strip.setText(
            f"Hz {snap.hz}    RPM {snap.rpm:.2f}    dir {snap.direction}    "
            f"alm {snap.alarm}    fault {snap.fault}    drop {drop}    err {err}"
        )
        self._paint_keys(snap)

    def set_link_mode(self, mode: str, port: str) -> None:
        self._mode = mode
        enabled = mode in ("mock", "serial")
        for index, action in enumerate(KEY_ACTIONS):
            self._keys[index].setEnabled(enabled and action is not None)
        if mode == "mock":
            text = "Mock panel — keys, tension, lamp, FPS SET and the counter hold follow the U575 rules."
        elif mode == "serial":
            text = (
                f"{port} is the F767 text console. The screen follows the 4 Hz line. "
                "Keypad motion, tension, lamp, FPS SET and counter reset are not sent — "
                "two-way transport control awaits Phase 2 firmware. help and enc still go to the board."
            )
        else:
            text = "Connect a Nucleo backend to use the panel."
        self._notice.setText(text)
        self._notice.setProperty("mode", mode)
        style = self._notice.style()
        style.unpolish(self._notice)
        style.polish(self._notice)

    def notice_text(self) -> str:
        return self._notice.text()

    def handle_shortcut(self, key: int, modifiers) -> bool:
        mapping = {
            Qt.Key_Space: "play",
            Qt.Key_J: "play_rev",
            Qt.Key_Left: "fast_rev" if modifiers & Qt.ControlModifier else "step_rev",
            Qt.Key_Right: "fast_fwd" if modifiers & Qt.ControlModifier else "step_fwd",
            Qt.Key_T: "tension",
            Qt.Key_L: "lamp",
            Qt.Key_F: "fps",
        }
        action = mapping.get(key)
        if action is None or self._mode == "offline":
            return False
        self.action.emit(action, None)
        return True

    def _paint_keys(self, snap: PanelSnapshot) -> None:
        for index, action in enumerate(KEY_ACTIONS):
            look = look_for(action, snap.transport, snap.stopped_from)
            color = {"off": "#1a1e24", "rest": "#d8dde6", "run": "#28be50", "stopped": "#dc3232"}[look]
            ink = "#10141c" if look == "rest" else "#f4f7fb"
            self._keys[index].setStyleSheet(
                f"QPushButton {{ background: {color}; color: {ink}; border: 1px solid #3a4452; }}"
            )


def _look_colors(look: str) -> tuple[QColor, QColor]:
    if look == "run":
        return QColor("#28be50"), QColor("#ffffff")
    if look == "stopped":
        return QColor("#dc3232"), QColor("#ffffff")
    return QColor("#ebebeb"), QColor("#141820")


def _tension_color(snap: PanelSnapshot) -> QColor:
    if not snap.tension_wanted:
        return QColor("#283042")
    if snap.tension_taut:
        return QColor("#28aa5a")
    return QColor("#f0aa1e")


def _lamp_color(snap: PanelSnapshot) -> QColor:
    if not snap.lamp_wanted:
        return QColor("#283042")
    if snap.lamp_on:
        return QColor("#fadc6e")
    return QColor("#f0aa1e")
