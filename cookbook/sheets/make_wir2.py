#!/usr/bin/env python3
"""SBL-WIR-002 v2.0 - all 3 CALT encoders, external 5 V, top-down NUCLEO-F767ZI.
Encoder 1 TIM3 on PB4/PB5 (CN7-19/CN7-13) per Joanne 2026-12-19: JP6 stays ON, Ethernet preserved."""
from common_sheets import *

OUT = f"{LATEST}/SBL-WIR-002_v2.0_{DATE}_encoder-3-full-zio.pdf"
LW = 1.9

fig, ax, f = new_sheet("landscape", "SBL-WIR-002", "v2.0", DATE, SUB,
                       "unnumbered 2026-12-18 PNG",
                       title="All 3 CALT encoders - single-ended into NUCLEO-F767ZI Zio headers, external 5 V supply")
banner(ax, f)
set_origin(4.30, 1.80, 0.00092)

hi = {("CN7", 19): E1C, ("CN7", 13): E1C, ("CN7", 16): E1C,
      ("CN10", 21): E2C, ("CN10", 19): E2C, ("CN10", 23): E2C,
      ("CN7", 1): E3C, ("CN7", 11): E3C, ("CN7", 3): E3C,
      ("CN10", 5): GNDC, ("CN7", 10): WARNC, ("CN8", 9): PWRC}
for p in (2, 4, 8): hi[("CN10", p)] = RESC
for p in (6, 8): hi[("CN8", p)] = RESC
for p in (25, 27): hi[("CN9", p)] = RESC
pos = draw_board(ax, hi)
def P(h, p): return pos[(h, p)]

EX, EW = 0.45, 1.55
p1, g1 = encoder(ax, EX, 6.86, "CALT encoder 1", "gate idler - TIM3", w=EW, row=0.15)
p2, g2 = encoder(ax, EX, 5.00, "CALT encoder 2", "dancer - TIM4", w=EW, row=0.15)
p3, g3 = encoder(ax, EX, 3.14, "CALT encoder 3", "dancer - TIM8", w=EW, row=0.15)

# external supply
sx0, sy0, sw, sh = 0.45, 0.50, 2.05, 0.62
rect(ax, sx0, sy0, sw, sh, fc="#fff4f4", ec="#a01010", lw=1.2, z=2, r=0.05)
txt(ax, sx0 + sw / 2, sy0 + sh - 0.14, "External regulated 5 V supply", size=6.8, ha="center", weight="bold", color="#a01010")
txt(ax, sx0 + sw / 2, sy0 + 0.27, "5.0 V +/-0.25 V, >= 0.6 A", size=6.0, ha="center")
txt(ax, sx0 + sw / 2, sy0 + 0.11, "NOT connected to CN8-9 WAGO", size=5.6, ha="center", color="#a01010", weight="bold")
t_plus = (sx0 + sw, sy0 + 0.42)
t_gnd = (sx0 + sw, sy0 + 0.17)

RAIL_P, RAIL_G = 2.72, 2.88
wire(ax, [t_plus, (RAIL_P, t_plus[1]), (RAIL_P, p1["+5V"][1])], "red", lw=LW)
wire(ax, [t_gnd, (RAIL_G, t_gnd[1]), (RAIL_G, p1["0V"][1])], "black", lw=LW)
for pe in (p1, p2, p3):
    x, yy = pe["+5V"]; wire(ax, [(x, yy), (RAIL_P, yy)], "red", lw=LW); dot(ax, RAIL_P, yy)
    x, yy = pe["0V"]; wire(ax, [(x, yy), (RAIL_G, yy)], "black", lw=LW); dot(ax, RAIL_G, yy)
txt(ax, RAIL_P - 0.04, p1["+5V"][1] + 0.13, "+5 V rail", size=5.4, ha="right", color="#a01010", weight="bold")
txt(ax, RAIL_G + 0.05, p1["0V"][1] + 0.13, "GND rail", size=5.4, ha="left", weight="bold")

# common GND to CN10-5: down, along bottom, up left side of board... CN10-5 is left column of CN10 (inner)
gx, gy = P("CN10", 5)
wire(ax, [(RAIL_G, t_gnd[1]), (RAIL_G, 0.42), (4.96, 0.42), (4.96, gy), (gx - 0.05, gy)], "black", lw=LW)
dot(ax, RAIL_G, t_gnd[1])
txt(ax, 4.3, 0.52, "Common GND to CN10 pin 5 (GND)", size=6.0, ha="center", weight="bold")

# Encoder 1: A -> CN7-19, B -> CN7-13 (left column, from left); Z -> CN7-16 from right over top
for lab, c, pin, xl in (("A", "green", 19, 3.30), ("B", "white", 13, 3.42)):
    sx, sy = p1[lab]; tx, ty = P("CN7", pin)
    wire(ax, [(sx, sy), (xl, sy), (xl, ty), (tx - 0.05, ty)], c, lw=LW)
sx, sy = p1["Z"]; tx, ty = P("CN7", 16)
xr2 = PX(BX1) + 0.48
wire(ax, [(sx, sy), (3.06, sy), (3.06, 6.40), (xr2, 6.40), (xr2, ty), (tx + 0.05, ty)], "yellow", lw=LW)

# Encoder 3: A CN7-1, Z CN7-3, B CN7-11 (left column) from left
for lab, c, pin, xl in (("A", "green", 1, 3.54), ("Z", "yellow", 3, 3.66), ("B", "white", 11, 3.78)):
    sx, sy = p3[lab]; tx, ty = P("CN7", pin)
    wire(ax, [(sx, sy), (xl, sy), (xl, ty), (tx - 0.05, ty)], c, lw=LW)

# Encoder 2 -> CN10 left column (odd pins): down left of board, across below the board,
# up in lanes LEFT of the Ethernet RJ45, then right into the pins
for lab, c, pin, xl, yb, xu in (("Z", "yellow", 23, 3.02, 1.30, 5.08),
                               ("A", "green", 21, 3.14, 1.40, 5.20),
                               ("B", "white", 19, 3.26, 1.50, 5.32)):
    sx, sy = p2[lab]; tx, ty = P("CN10", pin)
    wire(ax, [(sx, sy), (xl, sy), (xl, yb), (xu, yb), (xu, ty), (tx - 0.05, ty)], c, lw=LW)

print("gnd", gx, gy, P("CN9",29))
rows = [
    ["Encoder", "Wire", "Sig", "Zio pin", "STM32", "Function"],
    ["1 idler", "Green", "A", "CN7 pin 19", "PB4", "TIM3_CH1"],
    ["1 idler", "White", "B", "CN7 pin 13", "PB5", "TIM3_CH2"],
    ["1 idler", "Yellow", "Z", "CN7 pin 16", "PD14", "EXTI14"],
    ["2 dancer", "Green", "A", "CN10 pin 21", "PD12", "TIM4_CH1"],
    ["2 dancer", "White", "B", "CN10 pin 19", "PD13", "TIM4_CH2"],
    ["2 dancer", "Yellow", "Z", "CN10 pin 23", "PD11", "EXTI11 opt."],
    ["3 dancer", "Green", "A", "CN7 pin 1", "PC6", "TIM8_CH1"],
    ["3 dancer", "White", "B", "CN7 pin 11", "PC7", "TIM8_CH2"],
    ["3 dancer", "Yellow", "Z", "CN7 pin 3", "PB15", "EXTI15 opt."],
    ["all", "Red", "+5V", "ext. supply", "-", "<=450 mA total"],
    ["all", "Black", "0V", "CN10 pin 5", "GND", "common GND"],
]
rx, rw = 7.46, 3.11
draw_table(fig, ax, 11, 8.5, rx, 6.62, rw, 1.62, rows, [0.15, 0.13, 0.08, 0.20, 0.12, 0.32], fontsize=5.4,
           row_colors=["#f2f8fd"] * 3 + ["#f3faf0"] * 3 + ["#f8f3fc"] * 3 + ["#fdf0e0", "#eeeeee"])

lx, ly, lw, lh = rx, 3.72, rw, 1.18
rect(ax, lx, ly, lw, lh, fc="white", ec="#555", lw=0.8)
txt(ax, lx + 0.1, ly + lh - 0.13, "Pin colours", size=7, weight="bold")
for i, (c, s_) in enumerate([(E1C, "encoder 1 (TIM3)"), (E2C, "encoder 2 (TIM4)"), (E3C, "encoder 3 (TIM8)"),
                             (GNDC, "GND"), (PWRC, "CN8-9 +5V WAGO (motor only)"), (RESC, "in use / reserved"),
                             (WARNC, "PA5 3.3 V-only")]):
    yy = ly + lh - 0.30 - i * 0.128
    rect(ax, lx + 0.12, yy - 0.055, 0.20, 0.11, fc=c, ec="#555", lw=0.5)
    txt(ax, lx + 0.40, yy, s_, size=5.8)

box_text(ax, rx, 1.78, rw, 1.86, [
    "Notes",
    ("JP6 stays ON - Ethernet preserved", "#0a6b0a"),
    ("(zero jumper changes).", "#0a6b0a"),
    "Encoder 1 A/B on PB4/PB5 (CN7-19/13),",
    "not PA6/PA7. Both FT, TIM3 AF2.",
    ("Encoder 5 V only from the external supply.", "#a01010"),
    ("Never tie external +5 V to CN8-9.", "#a01010"),
    "CN8-9 keeps its WAGO feeding the iSV57T.",
    "Join grounds only: supply 0V to CN10-5.",
    ("PA5 (CN7-10, red outline): DO NOT USE,", "#c00000"),
    ("3.3 V-only (TTa).", "#c00000"),
    "Power up: Nucleo USB first, then ext. 5 V; reverse to power down.",
    "Reserved: CN10 2/4/8 motor, CN8 6/8 UART4,",
    "CN9 25/27 CAN1. Morpho CN11/CN12 unpopulated.",
    "Insulate A-/B-/Z- separately. Signals FT.",
], lh=0.106, size=5.6)
save_pdf(fig, OUT)
print("saved", OUT)
