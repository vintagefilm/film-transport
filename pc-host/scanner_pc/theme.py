"""Dark engineering theme and the taskbar icon."""

from __future__ import annotations

from PySide6.QtCore import Qt
from PySide6.QtGui import QColor, QFont, QIcon, QPainter, QPixmap

STYLESHEET = """
QWidget {
    background: #121418;
    color: #e8edf2;
    font-size: 13px;
}
QMainWindow { background: #121418; }
QLabel { background: transparent; }
QLabel#HeaderTitle {
    font-size: 15px;
    font-weight: 650;
    letter-spacing: 0.12em;
    color: #f4f7fb;
}
QLabel#HeaderMeta { color: #8b97a6; font-size: 12px; }
QLabel#SectionTitle {
    font-size: 11px;
    font-weight: 650;
    letter-spacing: 0.14em;
    color: #8b97a6;
}
QFrame#SidePanel {
    background: #181c22;
    border: 1px solid #2c3440;
    border-radius: 8px;
}
QFrame#PanelReadout {
    background: #10141c;
    border: 1px solid #2c3440;
    border-radius: 6px;
}
QLabel#FrameCounter {
    color: #f4f7fb;
    font-family: "Cascadia Mono", "Consolas", "DejaVu Sans Mono", monospace;
    font-size: 26px;
    font-weight: 650;
}
QLabel#PanelState { color: #e8edf2; font-weight: 650; }
QLabel#PanelInfo, QLabel#PanelLink { color: #c5d0dc; font-size: 11px; }
QFrame#HeaderBar, QFrame#TransportBar {
    background: #181c22;
    border: 1px solid #2c3440;
    border-radius: 8px;
}
QLabel#Notice {
    background: #12161c;
    border: 1px solid #2c3440;
    border-radius: 6px;
    padding: 6px 8px;
    color: #c5d0dc;
}
QLabel#Notice[level="ok"] { color: #9be7c0; border-color: #1f6b45; background: #122018; }
QLabel#Notice[level="warn"] { color: #ffd27a; border-color: #8a6a2a; background: #2a2214; }
QLabel#Notice[level="error"] { color: #ffb4b4; border-color: #8a3030; background: #2a1616; }
QLabel#TransportNotice {
    border-radius: 6px;
    padding: 6px 10px;
    font-size: 12px;
}
QLabel#TransportNotice[mode="serial"] {
    background: #3a2d12;
    color: #ffd27a;
    border: 1px solid #8a6a2a;
}
QLabel#TransportNotice[mode="mock"] {
    background: #13261c;
    color: #9be7c0;
    border: 1px solid #1f6b45;
}
QLabel#TransportNotice[mode="offline"] {
    background: #14181e;
    color: #8b97a6;
    border: 1px solid #2c3440;
}
QLabel#ReadoutName { color: #8b97a6; font-size: 11px; }
QLabel#EncoderValue {
    color: #f4f7fb;
    font-family: "Cascadia Mono", "Consolas", "DejaVu Sans Mono", monospace;
    font-size: 12px;
    background: #101318;
    border: 1px solid #2a3140;
    border-radius: 3px;
    padding: 1px 4px;
}
QLabel#ReadoutValue {
    color: #f4f7fb;
    font-family: "Cascadia Mono", "Consolas", "DejaVu Sans Mono", monospace;
    font-size: 13px;
    background: #101318;
    border: 1px solid #2a3140;
    border-radius: 4px;
    padding: 2px 6px;
}
QLabel#ReadoutValue[state="good"] { color: #9be7c0; }
QLabel#ReadoutValue[state="warn"] { color: #ffd27a; }
QLabel#ReadoutValue[state="bad"] { color: #ff8d8d; }
QPushButton {
    background: #242b34;
    color: #e8edf2;
    border: 1px solid #3a4452;
    border-radius: 5px;
    padding: 5px 10px;
    min-height: 22px;
}
QPushButton:hover { background: #2d3642; border-color: #5b8ec9; }
QPushButton:pressed { background: #1b2836; }
QPushButton:disabled { color: #66717f; background: #1a1e24; border-color: #2a3140; }
QPushButton#Primary {
    background: #1d4e86;
    border-color: #3d8fd4;
}
QPushButton#Primary:hover { background: #2564a8; }
QPushButton#SafeStop {
    background: #7a2430;
    border-color: #d4656e;
    font-weight: 650;
}
QPushButton#SafeStop:hover { background: #943040; }
QPlainTextEdit#CanReply {
    background: #101318;
    color: #d5dde6;
    border: 1px solid #2a3140;
    border-radius: 4px;
    font-family: "Cascadia Mono", "Consolas", "DejaVu Sans Mono", monospace;
    font-size: 11px;
    padding: 2px 4px;
}
QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit {
    background: #101318;
    color: #e8edf2;
    border: 1px solid #3a4452;
    border-radius: 5px;
    padding: 4px 8px;
    min-height: 22px;
    selection-background-color: #1d4e86;
}
QComboBox::drop-down { border: none; width: 18px; }
QComboBox QAbstractItemView {
    background: #1c2128;
    color: #e8edf2;
    border: 1px solid #3a4452;
    selection-background-color: #1d4e86;
}
QPlainTextEdit {
    background: #0c0e12;
    color: #d5dde6;
    border: 1px solid #2c3440;
    border-radius: 6px;
    font-family: "Cascadia Mono", "Consolas", "DejaVu Sans Mono", monospace;
    font-size: 12px;
}
QSlider::groove:horizontal {
    height: 4px;
    background: #2c3440;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    width: 14px;
    margin: -6px 0;
    background: #d7e2ee;
    border-radius: 7px;
}
QSlider::handle:horizontal:hover { background: #8ec5ff; }
QSplitter::handle { background: #121418; }
QScrollBar:vertical {
    background: #121418;
    width: 10px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #3a4452;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
"""


def apply_theme(app) -> None:
    app.setStyle("Fusion")
    app.setStyleSheet(STYLESHEET)
    font = QFont("Segoe UI", 10)
    if not font.exactMatch():
        font = QFont()
        font.setPointSize(10)
    app.setFont(font)


def build_app_icon() -> QIcon:
    """A small film-gate mark so the window is not the Python logo."""
    icon = QIcon()
    for size in (16, 24, 32, 48, 256):
        pixmap = QPixmap(size, size)
        pixmap.fill(Qt.transparent)
        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.Antialiasing, True)
        margin = max(1, size // 16)
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor("#1c2128"))
        painter.drawRoundedRect(0, 0, size, size, size * 0.18, size * 0.18)
        painter.setBrush(QColor("#c8a15a"))
        body = size - 2 * margin
        painter.drawRoundedRect(margin, margin * 2, body, size - 4 * margin, 2, 2)
        painter.setBrush(QColor("#121418"))
        hole_w = max(2, size // 8)
        hole_h = max(2, size // 6)
        gap = max(hole_h + 2, size // 5)
        x = margin + max(1, size // 18)
        y = margin * 2 + max(1, size // 16)
        while y + hole_h < size - margin * 2:
            painter.drawRoundedRect(x, y, hole_w, hole_h, 1, 1)
            y += gap
        painter.end()
        icon.addPixmap(pixmap)
    return icon
