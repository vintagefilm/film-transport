"""Parsers for the F767 USART3 text console.

The 4 Hz line is ``motor_hw_log`` in ``motor-767/Core/Src/motor_hw.c``::

    "%-4s %-8s dir=%s hz=%5lu rpm=%3lu.%02lu frame=%ld "
    "tension=%u lamp=%u alm=%u fault=%u drop=%lu err=%lu\\r\\n"

``LINK`` / ``WAIT`` is the panel link. Transport names come from
``panel_motor_transport_name`` (``STOP``, ``PAUSE``, ``PLAY``,
``PLAY_REV``, ``FAST_FWD``, ``FAST_REV``). ``drop`` and ``err`` are
always printed by current firmware; the parser also accepts the shorter
form shown in ``motor-767/README.md``.

Encoder lines are ``console_print_one`` in ``motor-767/Core/Src/console.c``.
"""

from __future__ import annotations

import re
from dataclasses import dataclass

_TRANSPORT = r"STOP|PAUSE|PLAY_REV|PLAY|FAST_FWD|FAST_REV|UNKNOWN"

_STATUS_RE = re.compile(
    rf"^(?P<link>LINK|WAIT)\s+"
    rf"(?P<transport>{_TRANSPORT})\s+"
    rf"dir=(?P<direction>FWD|REV)\s+"
    rf"hz=\s*(?P<hz>\d+)\s+"
    rf"rpm=\s*(?P<rpm>\d+\.\d+)\s+"
    rf"frame=\s*(?P<frame>-?\d+)\s+"
    rf"tension=\s*(?P<tension>\d+)\s+"
    rf"lamp=\s*(?P<lamp>\d+)\s+"
    rf"alm=\s*(?P<alarm>\d+)\s+"
    rf"fault=\s*(?P<fault>\d+)"
    rf"(?P<tail>(?:\s+\S+)*)\s*$"
)

_TAIL_RE = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=(\S+)")

_ENCODER_RE = re.compile(
    r"^(?P<label>ENC[123] \([^)]+\))\s+"
    r"pos=(?P<pos>-?\d+)\s+"
    r"raw_cnt=(?P<raw_cnt>\d+)\s+"
    r"z_count=(?P<z_count>\d+)\s+"
    r"last_z_pos=(?P<last_z_pos>-?\d+)\s+"
    r"counts_per_rev=(?P<counts_per_rev>-?\d+)\s+"
    r"rpm=(?P<rpm>-?\d+\.\d+)\s*$"
)


@dataclass(frozen=True)
class ScannerStatus:
    link: str
    transport: str
    direction: str
    hz: int
    rpm: float
    frame: int
    tension: int
    lamp: int
    alarm: int
    fault: int
    drop: int | None = None
    err: int | None = None
    wind: str = "AA"
    alm1: int = 0
    alm2: int = 0
    lat1: int = 0
    lat2: int = 0
    acfg: str = ""
    raw: str = ""

    @property
    def link_up(self) -> bool:
        return self.link == "LINK"

    @property
    def rpm_x100(self) -> int:
        return int(round(self.rpm * 100))


@dataclass(frozen=True)
class EncoderReading:
    label: str
    pos: int
    raw_cnt: int
    z_count: int
    last_z_pos: int
    counts_per_rev: int
    rpm: float
    raw: str = ""

    @property
    def index(self) -> int:
        if self.label.startswith("ENC1"):
            return 1
        if self.label.startswith("ENC2"):
            return 2
        if self.label.startswith("ENC3"):
            return 3
        return 0

    @property
    def turns(self) -> float:
        return self.pos / 10000.0


def parse_status_line(text: str) -> ScannerStatus | None:
    """Parse one 4 Hz status line. Return ``None`` if it is not one."""
    match = _STATUS_RE.match(text.strip())
    if match is None:
        return None
    tail = dict(_TAIL_RE.findall(match.group("tail") or ""))
    drop = tail.get("drop")
    err = tail.get("err")
    alarm = int(match.group("alarm"))
    alm1 = tail.get("alm1")
    alm2 = tail.get("alm2")
    lat1 = tail.get("lat1")
    lat2 = tail.get("lat2")
    wind = tail.get("wind") or "AA"
    if wind not in ("AA", "AB", "BA", "BB"):
        wind = "AA"
    return ScannerStatus(
        link=match.group("link"),
        transport=match.group("transport"),
        direction=match.group("direction"),
        hz=int(match.group("hz")),
        rpm=float(match.group("rpm")),
        frame=int(match.group("frame")),
        tension=int(match.group("tension")),
        lamp=int(match.group("lamp")),
        alarm=alarm,
        fault=int(match.group("fault")),
        drop=int(drop) if drop is not None and drop.isdigit() else None,
        err=int(err) if err is not None and err.isdigit() else None,
        wind=wind,
        alm1=int(alm1) if alm1 is not None and alm1.isdigit() else alarm,
        alm2=int(alm2) if alm2 is not None and alm2.isdigit() else 0,
        lat1=int(lat1) if lat1 is not None and lat1.isdigit() else 0,
        lat2=int(lat2) if lat2 is not None and lat2.isdigit() else 0,
        acfg=tail.get("acfg", ""),
        raw=text.strip(),
    )


def parse_encoder_line(text: str) -> EncoderReading | None:
    match = _ENCODER_RE.match(text.strip())
    if match is None:
        return None
    return EncoderReading(
        label=match.group("label"),
        pos=int(match.group("pos")),
        raw_cnt=int(match.group("raw_cnt")),
        z_count=int(match.group("z_count")),
        last_z_pos=int(match.group("last_z_pos")),
        counts_per_rev=int(match.group("counts_per_rev")),
        rpm=float(match.group("rpm")),
        raw=text.strip(),
    )


def format_status_line(
    *,
    link: str,
    transport: str,
    direction: str,
    hz: int,
    rpm_x100: int,
    frame: int,
    tension: int,
    lamp: int,
    alarm: int,
    fault: int,
    drop: int = 0,
    err: int = 0,
    wind: str = "AA",
    alm1: int | None = None,
    alm2: int = 0,
    lat1: int = 0,
    lat2: int = 0,
    acfg: str = "1N2N",
) -> str:
    """Reproduce ``motor_hw_log``'s ``snprintf``, including padding.

    ``rpm_x100`` is the unsigned fixed-point value the firmware prints
    (``rpm / 100`` and ``rpm % 100``), so 9000 becomes ``rpm= 90.00``.
    """
    whole = rpm_x100 // 100
    frac = rpm_x100 % 100
    return (
        f"{link:<4} {transport:<8} dir={direction} hz={hz:5d} "
        f"rpm={whole:3d}.{frac:02d} frame={frame} "
        f"tension={tension} lamp={lamp} alm={alarm} fault={fault} "
        f"drop={drop} err={err} wind={wind} "
        f"alm1={alarm if alm1 is None else alm1} alm2={alm2} "
        f"lat1={lat1} lat2={lat2} acfg={acfg}\r\n"
    )


def format_encoder_line(
    *,
    label: str,
    pos: int,
    raw_cnt: int,
    z_count: int,
    last_z_pos: int,
    counts_per_rev: int,
    rpm_x100: int,
) -> str:
    """Reproduce ``console_print_one``'s ``snprintf``."""
    sign = "-" if rpm_x100 < 0 else ""
    magnitude = abs(rpm_x100)
    return (
        f"{label} pos={pos} raw_cnt={raw_cnt} z_count={z_count} "
        f"last_z_pos={last_z_pos} counts_per_rev={counts_per_rev} "
        f"rpm={sign}{magnitude // 100}.{magnitude % 100:02d}\r\n"
    )
