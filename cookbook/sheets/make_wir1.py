#!/usr/bin/env python3
"""SBL-WIR-001 v2.0 - Encoder 1 bench test, top-down NUCLEO-F767ZI.
Encoder 1 TIM3 moved to PB4/PB5 (CN7-19/CN7-13) per Joanne 2026-12-19: JP6 stays ON, Ethernet preserved."""
from common_sheets import *

OUT = f"{LATEST}/SBL-WIR-001_v2.0_{DATE}_encoder-1-bench-test.pdf"
LW = 2.2

fig, ax, f = new_sheet("landscape", "SBL-WIR-001", "v2.0", DATE, SUB,
                       "unnumbered 2026-12-18 PNG",
                       title="Encoder 1 (gate idler) bench test - single-ended into NUCLEO-F767ZI Zio headers")
bb = banner(ax, f)
set_origin(4.30, 1.80, 0.00092)

hi = {("CN7", 19): E1C, ("CN7", 13): E1C, ("CN7", 16): E1C, ("CN7", 8): GNDC, ("CN8", 9): PWRC, ("CN7", 10): WARNC}
for p in (2, 4, 8): hi[("CN10", p)] = RESC
for p in (6, 8): hi[("CN8", p)] = RESC
for p in (25, 27): hi[("CN9", p)] = RESC
pos = draw_board(ax, hi)
def P(h, p): return pos[(h, p)]

# ---------- encoder ----------
pe, ge = encoder(ax, 0.45, 6.86, "CALT encoder 1", "gate idler - TIM3, GHS38", w=2.05, ins_label="below")

# ---------- +5V WAGO splitter (below encoder, left column) ----------
wx0, wy0, ww, wh = 1.55, 3.95, 1.25, 0.56
rect(ax, wx0, wy0, ww, wh, fc="#ffe3c2", ec="#c06000", lw=1.3, z=4, r=0.04)
txt(ax, wx0 + ww / 2, wy0 + wh - 0.15, "+5V WAGO splitter", size=6.6, ha="center", weight="bold", color="#8a3d00", z=6)
txt(ax, wx0 + ww / 2, wy0 + 0.24, "(existing, fed by CN8-9)", size=5.2, ha="center", color="#8a3d00", z=6)
txt(ax, wx0 + ww / 2, wy0 + 0.10, "2 branches: motor + encoder", size=5.0, ha="center", color="#8a3d00", z=6)

# ---------- motor box ----------
mx0, my0, mw, mh = 0.45, 2.72, 2.95, 0.86
rect(ax, mx0, my0, mw, mh, fc="#f4f4f4", ec="#222", lw=1.2, z=2, r=0.05)
txt(ax, mx0 + 0.1, my0 + mh - 0.15, "iSV57T-180S servo drive", size=7.4, weight="bold")
txt(ax, mx0 + 0.1, my0 + mh - 0.32, "stays connected - do NOT unhook", size=6.0, color="#0a6b0a", weight="bold")
txt(ax, mx0 + 0.1, my0 + 0.31, "PUL+ / DIR+ : +5V common anode (~20 mA)", size=5.8)
txt(ax, mx0 + 0.1, my0 + 0.12, "PUL- CN10-4, DIR- CN10-2, ALM- CN10-8, ALM+ CN10-5", size=5.2, color="#444")

# red +5V: encoder -> down -> WAGO top
sx, sy = pe["+5V"]
wire(ax, [(sx, sy), (3.14, sy), (3.14, wy0 + wh / 2), (wx0 + ww, wy0 + wh / 2)], "red", lw=LW)
# WAGO -> motor PUL+/DIR+
wire(ax, [(1.80, wy0), (1.80, my0 + mh)], "red", lw=LW)
txt(ax, 1.86, (wy0 + my0 + mh) / 2, "branch 1", size=5.0, va="center", color="#8a3d00", z=6)
# WAGO -> CN8-9 (branch 2): right, down, right into CN8-9
tx, ty = P("CN8", 9)
wire(ax, [(wx0 + ww, wy0 + wh / 2), (3.98, wy0 + wh / 2), (3.98, ty), (tx - 0.05, ty)], "red", lw=LW)
txt(ax, 3.50, wy0 + wh / 2 + 0.09, "branch 2: CN8-9", size=5.0, ha="center", color="#8a3d00", z=6)

# black GND: encoder -> over the top -> right side -> CN7-8
sx, sy = pe["0V"]
tx, ty = P("CN7", 8)
xr = PX(BX1) + 0.62
wire(ax, [(sx, sy), (2.96, sy), (2.96, 6.46), (xr, 6.46), (xr, ty), (tx + 0.05, ty)], "black", lw=LW)

# Z yellow -> CN7-16 (right column) from the right
sx, sy = pe["Z"]
tx, ty = P("CN7", 16)
xr2 = PX(BX1) + 0.48
wire(ax, [(sx, sy), (3.06, sy), (3.06, 6.37), (xr2, 6.37), (xr2, ty), (tx + 0.05, ty)], "yellow", lw=LW)

# A / B -> CN7-19 (PB4) / CN7-13 (PB5), left column of CN7, entered from the left
for lab, c, pin, xl in (("A", "green", 19, 3.30), ("B", "white", 13, 3.42)):
    sx, sy = pe[lab]
    tx, ty = P("CN7", pin)
    wire(ax, [(sx, sy), (xl, sy), (xl, ty), (tx - 0.05, ty)], c, lw=LW)


# ---------- tables / notes ----------
rows = [
    ["CALT wire", "Signal", "Zio pin", "STM32", "Function"],
    ["Green", "A", "CN7 pin 19", "PB4", "TIM3_CH1 (AF2)"],
    ["White", "B", "CN7 pin 13", "PB5", "TIM3_CH2 (AF2)"],
    ["Yellow", "Z", "CN7 pin 16", "PD14", "index, EXTI14"],
    ["Black", "0V", "CN7 pin 8", "GND", "ground"],
    ["Red", "+5V", "+5V WAGO", "+5V", "from CN8-9 splitter"],
    ["Brown/Grey/Orange", "A-/B-/Z-", "-", "-", "insulated, not connected"],
]
draw_table(fig, ax, 11, 8.5, 0.45, 2.58, 3.45, 1.25, rows, [0.25, 0.12, 0.17, 0.13, 0.33], fontsize=6.0,
           row_colors=["#f2f8fd"] * 3 + ["#eeeeee", "#fdf0e0", "#f7f7f7"])

lx, ly, lw, lh = 0.45, 0.43, 3.45, 0.84
rect(ax, lx, ly, lw, lh, fc="white", ec="#555", lw=0.8)
txt(ax, lx + 0.08, ly + lh - 0.12, "Pin colours", size=7, weight="bold")
for i, (c, s_) in enumerate([(E1C, "encoder 1 signal"), (GNDC, "GND"), (PWRC, "+5 V"), (RESC, "in use / reserved"), (WARNC, "PA5 3.3 V-only")]):
    yy = ly + lh - 0.30 - i * 0.115
    rect(ax, lx + 0.10, yy - 0.04, 0.18, 0.08, fc=c, ec="#555", lw=0.5)
    txt(ax, lx + 0.34, yy, s_, size=5.6)
txt(ax, lx + 1.75, ly + lh - 0.12, "CALT wire colours", size=7, weight="bold")
for i, (c, s_) in enumerate([("red", "Red +5V"), ("black", "Black 0V"), ("green", "Green A"), ("white", "White B")]):
    yy = ly + lh - 0.30 - i * 0.13
    wire(ax, [(lx + 1.77, yy), (lx + 2.00, yy)], c, lw=2.4)
    txt(ax, lx + 2.06, yy, s_, size=5.6)
for i, (c, s_) in enumerate([("yellow", "Yellow Z"), ("brown", "Brown A-"), ("grey", "Grey B-"), ("orange", "Orange Z-")]):
    yy = ly + lh - 0.30 - i * 0.13
    wire(ax, [(lx + 2.62, yy), (lx + 2.82, yy)], c, lw=2.4)
    txt(ax, lx + 2.87, yy, s_, size=5.6)

rx, rw = 7.46, 3.11
box_text(ax, rx, 4.62, rw, 1.70, [
    "Encoder 1 change (2026-12-19)",
    "A and B moved off PA6/PA7 to PB4/PB5 so",
    "Ethernet stays intact:",
    ("JP6 stays ON - Ethernet preserved", "#0a6b0a"),
    ("(zero jumper changes).", "#0a6b0a"),
    "PB4 = TIM3_CH1 AF2, PB5 = TIM3_CH2 AF2,",
    "both FT (5 V-tolerant), DS11532 Tables 11, 13.",
    "CN7-12 (PA6) and CN7-14 (PA7) stay free.",
    "A/B land on the INNER (left) column of CN7;",
    "Z and GND land on the OUTER (right) column.",
], lh=0.15, size=6.0)

box_text(ax, rx, 1.78, rw, 2.72, [
    "Notes",
    ("JP6 stays ON - Ethernet preserved", "#0a6b0a"),
    ("(zero jumper changes).", "#0a6b0a"),
    ("PA5 (CN7-10, red outline): DO NOT USE,", "#c00000"),
    ("3.3 V-only (TTa).", "#c00000"),
    "+5V: CN8-9 feeds the existing WAGO splitter.",
    "Branch 1 -> iSV57T PUL+/DIR+. Branch 2 ->",
    "Encoder 1 red. Do not unhook the motor.",
    "Load ~20 mA + <=150 mA, within 300 mA USB.",
    "Morpho CN11/CN12 are unpopulated pads.",
    "Insulate A-, B-, Z- separately.",
    "Leave CN10 2/4/8 (motor), CN8 6/8 (UART4),",
    "CN9 25/27 (CAN1) as they are.",
    "Pin 1/2 = top end of each header; odd pins left",
    "column, even pins right column.",
], lh=0.165, size=6.0)

save_pdf(fig, OUT)
print("saved", OUT)
