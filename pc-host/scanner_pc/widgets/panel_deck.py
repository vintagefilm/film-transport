"""Compact U575 control-panel card.

The previous screen was a 480x320 painting. The bottom bar then grew to the
window width and ``paintEvent`` scaled X and Y separately, so the panel was
stretched sideways. This card is native Qt widgets at a fixed width. It does
not take leftover horizontal space.

Functions follow ``Screen1View.cpp`` and ``KEY_MAP`` in ``Model.cpp``.
"""

from __future__ import annotations

from PySide6.QtCore import Qt, QTimer, Signal
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSizePolicy,
    QVBoxLayout,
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

CARD_WIDTH = 700


class _HoldLabel(QLabel):
    """Frame counter. Hold for one second to zero it, same as the U575 screen."""

    held = Signal()

    def __init__(self, parent=None) -> None:
        super().__init__("0000000", parent)
        self.setObjectName("FrameCounter")
        self.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
        self._timer = QTimer(self)
        self._timer.setSingleShot(True)
        self._timer.setInterval(1000)
        self._timer.timeout.connect(self._fire)
        self._holding = False

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.LeftButton:
            self._holding = True
            self.setStyleSheet("color: #f0aa1e;")
            self._timer.start()
        super().mousePressEvent(event)

    def mouseReleaseEvent(self, event) -> None:
        self._cancel()
        super().mouseReleaseEvent(event)

    def _fire(self) -> None:
        self._holding = False
        self.setStyleSheet("")
        self.held.emit()

    def _cancel(self) -> None:
        if self._holding:
            self._holding = False
            self._timer.stop()
            self.setStyleSheet("")


class PanelDeck(QFrame):
    """Fixed-width U575 card: readout, screen buttons, and the NeoKey row."""

    action = Signal(str, object)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setObjectName("TransportBar")
        self.setFixedWidth(CARD_WIDTH)
        self.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Maximum)
        self._mode = "offline"
        self._snap = PanelSnapshot()

        title = QLabel("U575 PANEL")
        title.setObjectName("SectionTitle")

        self._link = QLabel("NO MACHINE")
        self._link.setObjectName("PanelLink")
        self._link.setAlignment(Qt.AlignRight | Qt.AlignVCenter)

        self._fps = QPushButton("24")
        self._fps.setObjectName("FpsSet")
        self._fps.setFixedSize(72, 52)
        self._fps.setToolTip("FPS SET — each press steps 6, 12, 16, 18, 24")
        self._fps.clicked.connect(lambda: self.action.emit("fps", None))
        fps_caption = QLabel("FPS SET")
        fps_caption.setObjectName("ReadoutName")
        fps_caption.setAlignment(Qt.AlignCenter)
        fps_box = QVBoxLayout()
        fps_box.setSpacing(0)
        fps_box.addWidget(self._fps)
        fps_box.addWidget(fps_caption)

        self._frame = _HoldLabel()
        self._frame.held.connect(lambda: self.action.emit("counter_reset", None))
        self._frame.setToolTip("Hold for one second to zero the frame counter")
        self._info = QLabel("WAITING FOR THE MACHINE")
        self._info.setObjectName("PanelInfo")
        self._info.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
        counter = QVBoxLayout()
        counter.setSpacing(0)
        counter.addWidget(self._frame)
        counter.addWidget(self._info)

        top = QHBoxLayout()
        top.setSpacing(10)
        top.addLayout(fps_box)
        top.addLayout(counter, 1)

        self._tension = QPushButton("NO TENSION")
        self._tension.setObjectName("screenTension")
        self._tension.setFixedHeight(28)
        self._tension.clicked.connect(lambda: self.action.emit("tension", None))
        self._lamp = QPushButton("LAMP OFF")
        self._lamp.setObjectName("screenLamp")
        self._lamp.setFixedHeight(28)
        self._lamp.clicked.connect(lambda: self.action.emit("lamp", None))
        self._state = QLabel("STOP")
        self._state.setObjectName("PanelState")
        self._state.setAlignment(Qt.AlignCenter)
        mid = QHBoxLayout()
        mid.setSpacing(6)
        mid.addWidget(self._tension, 1)
        mid.addWidget(self._state, 1)
        mid.addWidget(self._lamp, 1)

        leds = QHBoxLayout()
        leds.setSpacing(6)
        self._leds: list[QLabel] = []
        for name in LAMP_NAMES:
            led = QLabel(name)
            led.setAlignment(Qt.AlignCenter)
            led.setFixedHeight(22)
            led.setObjectName("PanelLed")
            self._leds.append(led)
            leds.addWidget(led, 1)

        self._framing = QLabel("0")
        self._exposure = QLabel("50.0%")
        dials = QHBoxLayout()
        dials.setSpacing(8)
        dials.addLayout(self._stepper("FRAMING", self._framing, "framing", -1, 1, 0))
        dials.addLayout(self._stepper("EXPOSURE", self._exposure, "exposure", -10, 10, 500))

        transport = QHBoxLayout()
        transport.setSpacing(4)
        self._screen_buttons: list[QPushButton] = []
        for label, action in SCREEN_BUTTONS:
            button = QPushButton(label)
            button.setObjectName(f"screen_{action}")
            button.setFixedHeight(36)
            button.setToolTip(action.replace("_", " "))
            button.clicked.connect(lambda _checked=False, act=action: self.action.emit(act, None))
            self._screen_buttons.append(button)
            transport.addWidget(button, 1)

        keys = QHBoxLayout()
        keys.setSpacing(4)
        self._keys: list[QPushButton] = []
        for index, (label, action) in enumerate(zip(KEY_LABELS, KEY_ACTIONS)):
            button = QPushButton("·" if action is None else label)
            button.setObjectName(f"key{index}")
            button.setEnabled(False)
            button.setFixedHeight(32)
            button.setStyleSheet("QPushButton { padding: 2px 4px; font-size: 11px; }")
            if action:
                tip = KEY_SHORTCUTS.get(action, "")
                button.setToolTip(f"{label}    {tip}".strip())
                button.clicked.connect(lambda _checked=False, act=action: self.action.emit(act, None))
            else:
                button.setToolTip("Spare key. Dark on the real NeoKey.")
                button.setFixedWidth(28)
            self._keys.append(button)
            keys.addWidget(button, 0 if action is None else 1)

        self._strip = QLabel("Hz —   RPM —   dir —   alm —   fault —")
        self._strip.setObjectName("HeaderMeta")
        self._notice = QLabel()
        self._notice.setObjectName("TransportNotice")
        self._notice.setWordWrap(True)

        wind_row = QHBoxLayout()
        wind_row.setSpacing(6)
        self._feed_wind = QPushButton("Feed: A-wind")
        self._feed_wind.setObjectName("FeedWind")
        self._feed_wind.setFixedHeight(28)
        self._takeup_wind = QPushButton("Take-up: A-wind")
        self._takeup_wind.setObjectName("TakeupWind")
        self._takeup_wind.setFixedHeight(28)
        self._feed_wind.clicked.connect(lambda: self.action.emit("feed_wind", None))
        self._takeup_wind.clicked.connect(lambda: self.action.emit("takeup_wind", None))
        wind_row.addWidget(self._feed_wind, 1)
        wind_row.addWidget(self._takeup_wind, 1)

        readout = QFrame()
        readout.setObjectName("PanelReadout")
        readout_layout = QVBoxLayout(readout)
        readout_layout.setContentsMargins(8, 8, 8, 8)
        readout_layout.setSpacing(6)
        readout_layout.addWidget(self._link)
        readout_layout.addLayout(top)
        readout_layout.addLayout(mid)
        readout_layout.addLayout(leds)
        readout_layout.addLayout(dials)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(6)
        layout.addWidget(title)
        layout.addWidget(readout)
        layout.addLayout(transport)
        layout.addLayout(keys)
        layout.addLayout(wind_row)
        layout.addWidget(self._strip)
        layout.addWidget(self._notice)
        self.set_link_mode("offline", "")
        self.set_snapshot(self._snap)

    def _stepper(self, caption: str, value: QLabel, action: str, down: int, up: int, reset: int) -> QHBoxLayout:
        row = QHBoxLayout()
        row.setSpacing(4)
        name = QLabel(caption)
        name.setObjectName("ReadoutName")
        minus = QPushButton("−")
        plus = QPushButton("+")
        minus.setFixedSize(28, 26)
        plus.setFixedSize(28, 26)
        value.setAlignment(Qt.AlignCenter)
        value.setMinimumWidth(52)
        value.setObjectName("PanelDialValue")
        minus.clicked.connect(lambda: self._nudge(action, down))
        plus.clicked.connect(lambda: self._nudge(action, up))
        value.setToolTip("Double-click the value to centre framing or set exposure to 50%")
        row.addWidget(name)
        row.addWidget(minus)
        row.addWidget(value, 1)
        row.addWidget(plus)
        # Double-click reset is handled by the deck.
        value.mouseDoubleClickEvent = lambda _event, act=action, val=reset: self.action.emit(act, val)
        return row

    def _nudge(self, action: str, delta: int) -> None:
        if action == "framing":
            self.action.emit("framing", max(-500, min(500, self._snap.framing + delta)))
        else:
            self.action.emit("exposure", max(0, min(1000, self._snap.exposure + delta)))

    def set_snapshot(self, snap: PanelSnapshot) -> None:
        self._snap = snap
        self._link.setText(snap.link_text)
        tone = {"good": "#3cc864", "warn": "#f0aa1e", "bad": "#dc3232"}.get(snap.link_tone, "#dc3232")
        self._link.setStyleSheet(f"color: {tone}; font-weight: 650;")
        self._fps.setText(str(snap.fps_set))
        self._frame.setText(snap.frame_label)
        self._info.setText(snap.info)
        self._state.setText(snap.state)
        self._tension.setText(snap.tension_label)
        self._lamp.setText(snap.lamp_label)
        self._tension.setStyleSheet(_chip_style(_tension_color(snap)))
        self._lamp.setStyleSheet(_chip_style(_lamp_color(snap)))
        lamps = (snap.motor, snap.lamp_on, snap.tension_taut, snap.limit)
        for led, on in zip(self._leds, lamps):
            if on:
                led.setStyleSheet("background: #ffb020; color: #141414; border-radius: 3px; font-weight: 650;")
            else:
                led.setStyleSheet("background: #283042; color: #788090; border-radius: 3px;")
        self._framing.setText(f"{snap.framing:+d}" if snap.framing else "0")
        exposure = snap.exposure
        self._exposure.setText(f"{exposure // 10}.{exposure % 10}%")
        drop = "—" if snap.drop is None else str(snap.drop)
        err = "—" if snap.err is None else str(snap.err)
        self._strip.setText(
            f"Hz {snap.hz}   RPM {snap.rpm:.2f}   dir {snap.direction}   "
            f"alm {snap.alarm}   alm1 {snap.alm1}   alm2 {snap.alm2}   "
            f"fault {snap.fault}   drop {drop}   err {err}"
        )
        self._feed_wind.setText(f"Feed: {snap.feed_wind}-wind")
        self._takeup_wind.setText(f"Take-up: {snap.takeup_wind}-wind")
        moving = snap.hz > 0 or snap.transport not in ("STOP", "PAUSE")
        wind_ok = self._mode in ("mock", "serial") and not moving
        self._feed_wind.setEnabled(wind_ok)
        self._takeup_wind.setEnabled(wind_ok)
        self._paint_buttons(snap)

    def set_link_mode(self, mode: str, port: str) -> None:
        self._mode = mode
        enabled = mode in ("mock", "serial")
        for index, action in enumerate(KEY_ACTIONS):
            self._keys[index].setEnabled(enabled and action is not None)
        for button in self._screen_buttons:
            button.setEnabled(enabled)
        self._fps.setEnabled(enabled)
        self._tension.setEnabled(enabled)
        self._lamp.setEnabled(enabled)
        moving = self._snap.hz > 0 or self._snap.transport not in ("STOP", "PAUSE")
        self._feed_wind.setEnabled(enabled and not moving)
        self._takeup_wind.setEnabled(enabled and not moving)
        if mode == "mock":
            text = "Mock panel. Keys follow the U575 rules."
        elif mode == "serial":
            text = (
                f"{port} shows the 4 Hz line. Keypad motion is not sent — "
                "Phase 2 firmware. help and enc still work."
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

    def _paint_buttons(self, snap: PanelSnapshot) -> None:
        for button, (_label, action) in zip(self._screen_buttons, SCREEN_BUTTONS):
            look = look_for(action, snap.transport, snap.stopped_from)
            button.setStyleSheet(_look_style(look))
        for index, action in enumerate(KEY_ACTIONS):
            look = look_for(action, snap.transport, snap.stopped_from)
            self._keys[index].setStyleSheet(_look_style(look))


def _look_style(look: str) -> str:
    pad = "padding: 2px 4px; font-size: 11px;"
    if look == "run":
        return f"QPushButton {{ background: #28be50; color: #ffffff; border: 1px solid #1f8a3c; {pad} }}"
    if look == "stopped":
        return f"QPushButton {{ background: #dc3232; color: #ffffff; border: 1px solid #8a2020; {pad} }}"
    if look == "off":
        return f"QPushButton {{ background: #1a1e24; color: #5c6773; border: 1px solid #2a3140; {pad} }}"
    return f"QPushButton {{ background: #e6eaf0; color: #141820; border: 1px solid #8b97a6; {pad} }}"


def _chip_style(color: str) -> str:
    ink = "#141414" if color in ("#28aa5a", "#f0aa1e", "#fadc6e") else "#e8edf2"
    return f"QPushButton {{ background: {color}; color: {ink}; border: 1px solid #3a4452; }}"


def _tension_color(snap: PanelSnapshot) -> str:
    if not snap.tension_wanted:
        return "#283042"
    if snap.tension_taut:
        return "#28aa5a"
    return "#f0aa1e"


def _lamp_color(snap: PanelSnapshot) -> str:
    if not snap.lamp_wanted:
        return "#283042"
    if snap.lamp_on:
        return "#fadc6e"
    return "#f0aa1e"
