"""U575 panel actions and the strings Screen1View puts on the 480x320 display.

Sources, read directly from this repo:

* ``panel/TouchGFX/gui/src/model/Model.cpp`` — ``KEY_MAP`` and the transport rules
* ``panel/TouchGFX/gui/src/screen1_screen/Screen1View.cpp`` — screen text, lamps, buttons
* ``panel/README`` in the repository root — key order and screen layout
* ``common/link_protocol.h`` — transport values and ``LINK_FPS_CHOICES``
"""

from __future__ import annotations

from dataclasses import dataclass

# Physical NeoKey order, left to right. Spare keys stay dark.
KEY_LABELS = (
    "spare",
    "FAST REV",
    "STEP BACK",
    "PLAY REV",
    "PLAY",
    "STEP FWD",
    "FAST FWD",
    "spare",
)
KEY_ACTIONS = (
    None,
    "fast_rev",
    "step_rev",
    "play_rev",
    "play",
    "step_fwd",
    "fast_fwd",
    None,
)

# Six touch buttons across the bottom of the screen. The designer's seventh is unused.
SCREEN_BUTTONS = (
    ("<<", "fast_rev"),
    ("<|", "step_rev"),
    ("<", "play_rev"),
    (">", "play"),
    ("|>", "step_fwd"),
    (">>", "fast_fwd"),
)

FPS_CHOICES = (6, 12, 16, 18, 24)
LAMP_NAMES = ("MOTOR", "PREVIEW", "TENSION", "LIMIT")

STATE_NAMES = {
    "STOP": "STOP",
    "PAUSE": "PAUSE",
    "PLAY": "PLAY >",
    "PLAY_REV": "< PLAY REVERSE",
    "FAST_FWD": "FAST FORWARD >>",
    "FAST_REV": "<< FAST REVERSE",
}

# Keyboard shortcuts for the physical keys and the screen-only controls.
KEY_SHORTCUTS = {
    "fast_rev": "Ctrl+Left",
    "step_rev": "Left",
    "play_rev": "J",
    "play": "Space",
    "step_fwd": "Right",
    "fast_fwd": "Ctrl+Right",
    "tension": "T",
    "lamp": "L",
    "fps": "F",
}


def frame_text(frame: int) -> str:
    """Screen1View::showTelemetry frame format."""
    if frame >= 0:
        return f"{frame:07d}"
    return f"-{-frame:06d}"


def info_text(frame: int, fps_x100: int) -> str:
    """fps and timecode line under the frame counter."""
    fps = (fps_x100 + 50) // 100
    if fps <= 0:
        return "0.00 FPS"
    magnitude = -frame if frame < 0 else frame
    ff = magnitude % fps
    secs = magnitude // fps
    sign = "-" if frame < 0 else ""
    return (
        f"{fps_x100 // 100}.{fps_x100 % 100:02d} FPS   "
        f"TC {sign}{secs // 3600:02d}:{secs // 60 % 60:02d}:{secs % 60:02d}:{ff:02d}"
    )


def state_text(transport: str, step: int = 0, blocked: str = "") -> str:
    if blocked == "no_tension":
        return "NO TENSION"
    if blocked == "lamp_on":
        return "PREVIEW LAMP ON"
    if blocked == "no_link":
        return "LINK LOST"
    if step > 0:
        return f"STEP +{step}"
    if step < 0:
        return f"STEP {step}"
    return STATE_NAMES.get(transport, "?")


def tension_text(wanted: bool, taut: bool) -> str:
    if not wanted:
        return "NO TENSION"
    if taut:
        return "TENSION ON"
    return "TENSIONING"


def lamp_text(on: bool) -> str:
    return "LAMP ON" if on else "LAMP OFF"


def look_for(action: str | None, transport: str, stopped_from: str) -> str:
    """white rest, green while that function runs, red after it was stopped."""
    if not action:
        return "off"
    running = {
        "play": "PLAY",
        "play_rev": "PLAY_REV",
        "fast_fwd": "FAST_FWD",
        "fast_rev": "FAST_REV",
    }.get(action)
    if running is None:
        return "rest"
    if running == transport:
        return "run"
    if running == stopped_from:
        return "stopped"
    return "rest"


@dataclass
class PanelSnapshot:
    """Everything the virtual U575 screen and keypad draw."""

    link_text: str = "NO MACHINE"
    link_tone: str = "bad"  # good, warn, bad
    fps_set: int = 24
    frame: int = 0
    fps_x100: int = 0
    transport: str = "STOP"
    stopped_from: str = "STOP"
    step: int = 0
    blocked: str = ""
    tension_wanted: bool = False
    tension_taut: bool = False
    lamp_wanted: bool = False
    lamp_on: bool = False
    motor: bool = False
    limit: bool = False
    framing: int = 0
    exposure: int = 500
    keys_text: str = "KEYS 2  DIALS 2"
    hz: int = 0
    rpm: float = 0.0
    direction: str = "FWD"
    alarm: int = 0
    alm1: int = 0
    alm2: int = 0
    feed_wind: str = "A"
    takeup_wind: str = "A"
    fault: int = 0
    drop: int | None = None
    err: int | None = None
    live_serial: bool = False

    @property
    def state(self) -> str:
        return state_text(self.transport, self.step, self.blocked)

    @property
    def frame_label(self) -> str:
        return frame_text(self.frame)

    @property
    def info(self) -> str:
        if self.link_tone == "bad" and self.frame == 0 and self.fps_x100 == 0 and not self.motor:
            if self.link_text in ("NO MACHINE", "LINK LOST"):
                return "WAITING FOR THE MACHINE"
        return info_text(self.frame, self.fps_x100)

    @property
    def tension_label(self) -> str:
        return tension_text(self.tension_wanted, self.tension_taut)

    @property
    def lamp_label(self) -> str:
        return lamp_text(self.lamp_wanted)
