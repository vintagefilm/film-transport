#!/usr/bin/env python3
"""Reusable true top-down (component side) NUCLEO-F767ZI board drawing for cookbook sheets.

Refactored from the verified /workspace/sbl_encoder_wiring/topview_common.py.
Board geometry from MB1137 Altium PcbDoc pad positions (mil); Zio header pin order
cross-checked with UM1974 Rev 11 Fig. 4 (top layout) and Fig. 11 (Zio pinout, top view).
Orientation: ST-LINK USB at top, Ethernet RJ45 and User USB at bottom.

Usage:
    from sheet_frame import new_sheet, save_pdf
    from nucleo_f767_topview import *
    fig, ax, frame = new_sheet("landscape", ...)
    set_origin(ox, oy)
    pos = draw_board(ax, hi)
"""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle, Polygon

# ---------- PCB coordinates (mil) ----------
BX0, BX1 = 49893.0, 52493.0      # board left/right edges (morpho centres -/+100)
BY0, BY1 = 35724.0, 40974.0      # board bottom/top edges
S = 0.00110                       # inch per mil -> board 2.86 x 5.78 in
OX, OY = 4.35, 0.55               # page position of board bottom-left corner (inch)
def PX(x): return OX + (x - BX0) * S
def PY(y): return OY + (y - BY0) * S

def set_origin(ox, oy, s=None):
    """Place the board: (ox, oy) = page position (inch) of the PCB bottom-left corner."""
    global OX, OY, S
    OX, OY = ox, oy
    if s is not None:
        S = s

def board_size():
    return (BX1 - BX0) * S, (BY1 - BY0) * S

def board_extent():
    """Approx. drawn extent incl. USB plug on top and connectors at bottom: (x0, y0, x1, y1)."""
    return PX(BX0), PY(BY0) - 0.06, PX(BX1), PY(BY1) + 0.07

HDR = {  # pin 1 position, rows
    "CN7":  (52093.3, 39634.1, 10),
    "CN8":  (50293.3, 39274.1, 8),
    "CN9":  (50293.3, 38374.1, 15),
    "CN10": (52093.3, 38574.1, 17),
}
PITCH = 100.0
COLX = 100.0

PIN = {
 "CN7": {1:"PC6",2:"PB8",3:"PB15",4:"PB9",5:"PB13",6:"AVDD",7:"PB12",8:"GND",9:"PA15",10:"PA5",
         11:"PC7",12:"PA6",13:"PB5",14:"PA7",15:"PB3",16:"PD14",17:"PA4",18:"PD15",19:"PB4",20:"PF12"},
 "CN8": {1:"NC",2:"PC8",3:"IOREF",4:"PC9",5:"NRST",6:"PC10",7:"+3V3",8:"PC11",9:"+5V",10:"PC12",
         11:"GND",12:"PD2",13:"GND",14:"PG2",15:"VIN",16:"PG3"},
 "CN9": {1:"PA3",2:"PD7",3:"PC0",4:"PD6",5:"PC3",6:"PD5",7:"PF3",8:"PD4",9:"PF5",10:"PD3",11:"PF10",12:"GND",
         13:"NC",14:"PE2",15:"PA7*",16:"PE4",17:"PF2",18:"PE5",19:"PF1",20:"PE6",21:"PF0",22:"PE3",23:"GND",
         24:"PF8",25:"PD0",26:"PF7",27:"PD1",28:"PF9",29:"PG0",30:"PG1"},
 "CN10":{1:"AVDD",2:"PF13",3:"AGND",4:"PE9",5:"GND",6:"PE11",7:"PB1",8:"PF14",9:"PC2",10:"PE13",11:"PF4",12:"PF15",
         13:"PB6",14:"PG14",15:"PB2",16:"PG9",17:"GND",18:"PE8",19:"PD13",20:"PE7",21:"PD12",22:"GND",23:"PD11",
         24:"PE10",25:"PE2",26:"PE12",27:"GND",28:"PE14",29:"PA0",30:"PE15",31:"PB0",32:"PB10",33:"PE0",34:"PB11"},
}

WIRE = {"red":"#d62728","black":"#111111","green":"#1a9c3a","white":"#ffffff","yellow":"#f2c200",
        "brown":"#8b5a2b","grey":"#9a9a9a","orange":"#f28c1a"}
E1C = "#bcd9f5"; E2C = "#c9ecc0"; E3C = "#e2d0f3"; RESC = "#fde3a0"; WARNC = "#f6b3b3"; GNDC = "#d0d0d0"; PWRC = "#f7c6c6"

def txt(ax, x, y, s, size=8, ha="left", va="center", weight="normal", color="black", rot=0, z=10, style="normal"):
    return ax.text(x, y, s, fontsize=size, ha=ha, va=va, fontweight=weight, color=color, rotation=rot, zorder=z, style=style)

def rect(ax, x, y, w, h, fc="white", ec="black", lw=1.0, z=1, r=None):
    if r:
        p = FancyBboxPatch((x, y), w, h, boxstyle=f"round,pad=0,rounding_size={r}", fc=fc, ec=ec, lw=lw, zorder=z)
    else:
        p = Rectangle((x, y), w, h, fc=fc, ec=ec, lw=lw, zorder=z)
    ax.add_patch(p); return p

def wire(ax, pts, color, lw=2.6, z=21):
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
    ax.plot(xs, ys, color="black", lw=lw + 1.1, solid_capstyle="round", solid_joinstyle="round", zorder=z)
    ax.plot(xs, ys, color=WIRE[color], lw=lw, solid_capstyle="round", solid_joinstyle="round", zorder=z + 0.1)

def dot(ax, x, y, z=23):
    ax.add_patch(Circle((x, y), 0.035, fc="black", ec="black", zorder=z))

def pin_xy(hdr, pin):
    x1, y1, rows = HDR[hdr]
    row = (pin - 1) // 2
    x = x1 if pin % 2 == 1 else x1 + COLX
    y = y1 - row * PITCH
    return PX(x), PY(y)

def draw_board(ax, hi, warn_pins=(("CN7", 10),)):
    """hi: dict (hdr,pin) -> (fill, label_suffix)"""
    # PCB
    rect(ax, PX(BX0), PY(BY0), PX(BX1) - PX(BX0), PY(BY1) - PY(BY0), fc="#e8f0fb", ec="#1d3f72", lw=1.6, z=1, r=0.08)
    # ST-LINK USB CN1 at top
    cx = PX(51793)
    rect(ax, cx - 0.19, PY(BY1) - 0.16, 0.38, 0.22, fc="#b8b8b8", ec="#333", lw=0.8, z=2)
    txt(ax, cx, PY(BY1) - 0.26, "ST-LINK USB\n(CN1)", size=6.2, ha="center", va="top", z=3)
    # ST-LINK area separator
    ax.plot([PX(BX0), PX(BX1)], [PY(40100)] * 2, color="#8aa", lw=0.8, ls=(0, (4, 3)), zorder=2)
    txt(ax, PX(BX0) + 0.06, PY(40100) + 0.05, "ST-LINK section", size=5.5, color="#557", z=3)
    # MCU
    mx, my = PX(51247), PY(38474)
    rect(ax, mx - 0.42, my - 0.42, 0.84, 0.84, fc="#3a3a3a", ec="#111", lw=0.8, z=2)
    ax.add_patch(Circle((mx - 0.32, my + 0.32), 0.035, fc="#aaa", zorder=3))
    txt(ax, mx, my, "STM32\nF767ZI\n(U8)", size=7, ha="center", color="white", weight="bold", z=3)
    # User LEDs
    txt(ax, PX(51170), PY(39834) + 0.12, "LD1 LD2 LD3", size=5.5, ha="center", color="#335", z=3)
    for i, c in enumerate(["#2ca02c", "#1f77b4", "#d62728"]):
        rect(ax, PX(51044 + i * 125) - 0.035, PY(39834) - 0.025, 0.07, 0.05, fc=c, ec="#333", lw=0.4, z=3)
    # Ethernet PHY U9
    ux, uy = PX(51243), PY(37199)
    rect(ax, ux - 0.25, uy - 0.17, 0.5, 0.34, fc="#555", ec="#111", lw=0.6, z=2)
    txt(ax, ux, uy, "Eth PHY\n(U9)", size=5.5, ha="center", color="white", z=3)
    # JP6
    jx1, jy = PX(51628.3), PY(37997.4); jx2 = PX(51728.3)
    rect(ax, jx1 - 0.07, jy - 0.06, (jx2 - jx1) + 0.14, 0.12, fc="#ffe680", ec="#b00000", lw=1.2, z=3)
    for jx in (jx1, jx2):
        rect(ax, jx - 0.03, jy - 0.03, 0.06, 0.06, fc="#c8a000", ec="#333", lw=0.4, z=4)
    t = txt(ax, jx1 - 0.10, jy, "JP6", size=7, ha="right", weight="bold", color="#b00000", z=9)
    t.set_bbox(dict(zorder=20, fc="#e8f0fb", ec="none", pad=0.3))
    # JP7 (PB13 Ethernet jumper) for reference
    k1, ky = PX(51628.3), PY(37597.2); k2 = PX(51728.3)
    rect(ax, k1 - 0.07, ky - 0.05, (k2 - k1) + 0.14, 0.10, fc="#eeeeee", ec="#777", lw=0.6, z=3)
    txt(ax, (k1 + k2) / 2 + 0.2, ky, "JP7", size=5.5, ha="left", color="#555", z=4)
    # bottom connectors
    rect(ax, PX(50685) - 0.17, PY(BY0) - 0.05, 0.34, 0.17, fc="#b8b8b8", ec="#333", lw=0.8, z=2)
    txt(ax, PX(50685), PY(BY0) + 0.2, "User USB\n(CN13)", size=6, ha="center", z=3)
    rect(ax, PX(51612) - 0.32, PY(BY0) - 0.05, 0.64, 0.36, fc="#c0c0c0", ec="#333", lw=0.8, z=2)
    txt(ax, PX(51612), PY(BY0) + 0.45, "Ethernet RJ45\n(CN14)", size=6, ha="center", z=12).set_bbox(dict(zorder=20, fc="#e8f0fb", ec="none", pad=0.3))
    # buttons
    ax.add_patch(Circle((PX(50171), PY(35921)), 0.11, fc="#1f77d0", ec="#111", lw=0.7, zorder=3))
    txt(ax, PX(50171), PY(35921) + 0.19, "B1 USER", size=5.5, ha="center", z=3)
    ax.add_patch(Circle((PX(52322), PY(35921)), 0.11, fc="#111111", ec="#111", lw=0.7, zorder=3))
    txt(ax, PX(52322), PY(35921) + 0.19, "B2 RESET", size=5.5, ha="center", z=3)
    # Morpho headers (outer rows of gold pins)
    for name, xm in (("CN11", 49993.0), ("CN12", 52393.0)):
        for col in (0, 100):
            for r in range(35):
                yy = 39674 - r * 100
                if yy < 36274: break
                ax.add_patch(Circle((PX(xm + col), PY(yy)), 0.018, fc="#e0b830", ec="#8a6d10", lw=0.3, zorder=2))
    # Zio headers
    pos = {}
    for hdr, (x1, y1, rows) in HDR.items():
        left = hdr in ("CN8", "CN9")
        w = 2 * 100 * S + 0.07
        h = rows * 100 * S + 0.06
        hx = PX(x1) - 0.035 - 0.0
        hy = PY(y1 - (rows - 1) * 100) - 0.03 - 0.032
        rect(ax, PX(x1) - 0.062, PY(y1 - (rows - 1) * PITCH) - 0.062, 2 * 0.062 + COLX * S, rows * PITCH * S + 0.124,
             fc="#2b2b2b", ec="#000", lw=0.8, z=3)
        txt(ax, PX(x1) + COLX * S / 2, PY(y1) + 0.11, hdr, size=8.5, ha="center", weight="bold", z=5)
        for pin in range(1, 2 * rows + 1):
            px, py = pin_xy(hdr, pin)
            fill = "#f4f4f4"
            key = (hdr, pin)
            if key in hi: fill = hi[key]
            name = PIN[hdr][pin]
            # square pad
            s = 0.105
            rect(ax, px - s / 2, py - s / 2, s, s, fc=fill, ec="#111", lw=0.6, z=4)
            ax.add_patch(Circle((px, py), 0.022, fc="#333", ec="#333", zorder=5))
            odd = pin % 2 == 1
            # pin number in a small column just outside the header body; signal name beyond it
            if odd:
                txt(ax, PX(x1) - 0.075, py, str(pin), size=5.0, ha="right", color="#1d3f72", weight="bold", z=9).set_bbox(dict(zorder=20, fc="white", ec="none", pad=0.2))
                if left:
                    t = txt(ax, PX(BX0) - 0.06, py, name, size=5.4, ha="right", z=9)
                else:
                    t = txt(ax, PX(x1) - 0.20, py, name, size=5.4, ha="right", z=9)
                t.set_bbox(dict(zorder=20, fc="white", ec="none", pad=0.3))
            else:
                txt(ax, PX(x1 + COLX) + 0.075, py, str(pin), size=5.0, ha="left", color="#1d3f72", weight="bold", z=9).set_bbox(dict(zorder=20, fc="white", ec="none", pad=0.2))
                if left:
                    t = txt(ax, PX(x1 + COLX) + 0.20, py, name, size=5.4, ha="left", z=9)
                else:
                    t = txt(ax, PX(BX1) + 0.06, py, name, size=5.4, ha="left", z=9)
                t.set_bbox(dict(zorder=20, fc="white", ec="none", pad=0.3))
            pos[key] = (px, py)
    # warning marks on PA5
    for key in warn_pins:
        px, py = pos[key]
        s = 0.105
        rect(ax, px - s / 2 - 0.012, py - s / 2 - 0.012, s + 0.024, s + 0.024, fc="none", ec="#d00000", lw=1.4, z=7)
    return pos

def encoder(ax, x, ytop, title, sub, w=2.55, ins_label="side", row=0.19):
    wires = [("red", "+5V"), ("black", "0V"), ("green", "A"), ("white", "B"), ("yellow", "Z"),
             ("brown", "A-"), ("grey", "B-"), ("orange", "Z-")]
    h = 0.46 + len(wires) * row + 0.08
    y0 = ytop - h
    rect(ax, x, y0, w, h, fc="#f3f3f3", ec="#222", lw=1.3, z=2, r=0.06)
    ax.add_patch(Circle((x + 0.17, ytop - 0.22), 0.08, fc="#bbb", ec="#333", lw=0.7, zorder=3))
    txt(ax, x + 0.32, ytop - 0.15, title, size=8.5, weight="bold")
    txt(ax, x + 0.32, ytop - 0.33, sub, size=6.5, color="#333")
    pos = {}
    for i, (c, lab) in enumerate(wires):
        yc = ytop - 0.46 - row / 2 - i * row
        wire(ax, [(x + w - 0.22, yc), (x + w + 0.18, yc)], c, lw=3.0)
        txt(ax, x + w - 0.28, yc, lab, size=7.2, ha="right", weight="bold")
        pos[lab] = (x + w + 0.18, yc)
    for lab, c in [("A-", "brown"), ("B-", "grey"), ("orange", "orange")]:
        pass
    for lab in ("A-", "B-", "Z-"):
        sx, sy = pos[lab]
        rect(ax, sx + 0.02, sy - 0.055, 0.26, 0.11, fc="#1a1a1a", ec="black", lw=0.6, z=7, r=0.03)
    if ins_label == "side":
        txt(ax, sx + 0.32, pos["B-"][1], "insulate\neach", size=6, va="center")
    elif ins_label == "below":
        txt(ax, sx + 0.15, pos["Z-"][1] - 0.15, "insulate each", size=5.6, ha="center", va="center")
    return pos, (x, y0, w, h)

def banner(ax, frame, text="TOP VIEW  -  component side, looking straight down  -  ST-LINK USB at top, Ethernet RJ45 and User USB at bottom"):
    """Yellow orientation banner just under the sheet title. Returns banner bottom y."""
    top = frame["title_bottom"] + 0.02
    h = 0.26
    rect(ax, frame["x0"] + 0.08, top - h, frame["x1"] - frame["x0"] - 0.16, h, fc="#fff3bf", ec="#b08900", lw=1.0, z=1)
    txt(ax, (frame["x0"] + frame["x1"]) / 2, top - h / 2, text, size=8.6, ha="center", weight="bold", color="#5a4500")
    return top - h
