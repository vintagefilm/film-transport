"""Format and clamp the F767 USART3 ``can`` bench commands.

Syntax matches the CAN1 CLI on ``cursor/can1-cubemars-bench-6376``:
``can status``, ``can scan``, ``can enable|disable|zero <id>``,
``can pulse <id> <nm> <ms>``. The host clamps the optional pulse
fields to 0.01..0.15 N·m and 10..200 ms before sending.
"""

from __future__ import annotations

CAN_ID_MIN = 0x01
CAN_ID_MAX = 0x7F
PULSE_NM_MIN = 0.01
PULSE_NM_MAX = 0.15
PULSE_MS_MIN = 10
PULSE_MS_MAX = 200
STAGE4_NM = 0.03
STAGE4_MS = 50


def clamp_can_id(value: int) -> int:
    return max(CAN_ID_MIN, min(CAN_ID_MAX, int(value)))


def format_can_id(value: int) -> str:
    return f"0x{clamp_can_id(value):02X}"


def clamp_pulse_nm(value: float) -> float:
    magnitude = abs(float(value))
    magnitude = max(PULSE_NM_MIN, min(PULSE_NM_MAX, magnitude))
    # Two decimals matches the Stage 4 command ``0.03``.
    magnitude = round(magnitude, 2)
    magnitude = max(PULSE_NM_MIN, min(PULSE_NM_MAX, magnitude))
    return magnitude if float(value) >= 0 else -magnitude


def clamp_pulse_ms(value: int) -> int:
    return max(PULSE_MS_MIN, min(PULSE_MS_MAX, int(value)))


def can_status() -> str:
    return "can status"


def can_scan() -> str:
    return "can scan"


def can_enable(motor_id: int) -> str:
    return f"can enable {format_can_id(motor_id)}"


def can_disable(motor_id: int) -> str:
    return f"can disable {format_can_id(motor_id)}"


def can_zero(motor_id: int) -> str:
    return f"can zero {format_can_id(motor_id)}"


def can_pulse(motor_id: int, nm: float, ms: int) -> str:
    torque = clamp_pulse_nm(nm)
    duration = clamp_pulse_ms(ms)
    return f"can pulse {format_can_id(motor_id)} {torque:.2f} {duration}"


def can_hold_seconds(command: str) -> tuple[float, float]:
    """Return ``(minimum_hold, timeout)`` for one ``can`` command.

    Scan waits up to 15 ms on each of 16 ids. A pulse is silent for its
    duration, so the hold must outlast that gap or encoder polling would
    resume in the middle of the reply.
    """
    parts = command.split()
    if len(parts) >= 2 and parts[1] == "scan":
        return 0.35, 3.0
    if len(parts) >= 2 and parts[1] == "pulse":
        ms = STAGE4_MS
        if parts[-1].isdigit():
            ms = clamp_pulse_ms(int(parts[-1]))
        return (ms / 1000.0) + 0.25, (ms / 1000.0) + 1.2
    return 0.12, 1.0


def is_can_reply(text: str) -> bool:
    """True for a CAN CLI reply. Encoder poll lines and LINK lines are not."""
    stripped = text.strip()
    if not stripped:
        return False
    prefixes = (
        "CAN1 ",
        "last_rx",
        "can scan",
        "can pulse",
        "reply to id=",
        "id=0x",
        "tx id=",
        "tx fail",
        "tx torque",
        "tx zero",
        "rx ",
        "rx none",
        "mit motor_id=",
        "ENC3 before=",
        "usage: can",
    )
    return stripped.startswith(prefixes)
