#!/usr/bin/env python3
"""SBL-PIN-001 v1.0 - NUCLEO-F767ZI master pinout, portrait, from Y:\OpenScannerDesign\PINOUT.md
with Joanne's 2026-12-19 Encoder 1 change (PB4/PB5, JP6 stays ON)."""
from common_sheets import *

BASE = "SBL-PIN-001_v1.0_{DATE}_f767-master-pinout"
SUBP = "Pinout - NUCLEO-F767ZI"

def footer_note(ax, f, s):
    txt(ax, f["x0"] + 0.1, f["y0"] + 0.12, s, size=6.0, color="#444")

# ---------------- page 1 ----------------
fig, ax, f = new_sheet("portrait", "SBL-PIN-001", "v1.0", DATE, SUBP, "None (Initial)", sheet="1 of 2",
                       title="NUCLEO-F767ZI master pinout - identity, constraints, live wiring")
L, R = f["x0"] + 0.1, f["x1"] - 0.1
W = R - L
y = f["title_bottom"] - 0.05
txt(ax, L, y, "Source: Y:\\OpenScannerDesign\\PINOUT.md (Section 1), read 2026-12-19. Encoder 1 pins updated per Joanne, 2026-12-19:", size=6.6)
y -= 0.17
txt(ax, L, y, "A/B moved from PA6/PA7 (CN7-12/14) to PB4/PB5 (CN7-19/13); JP6 stays ON, Ethernet preserved. PINOUT.md (updated 10:56 AM PT today) lists the same pins.", size=6.6, color="#8a3d00")

# identity
y -= 0.26
txt(ax, L, y, "Board and flashing identity", size=9, weight="bold", color=NAVY)
rows = [["Item", "Value"],
        ["Board", "NUCLEO-F767ZI, MB1137, STM32F767ZIT6 (motor controller)"],
        ["Owner", "Grok / Scanner Build Lab"],
        ["ST-LINK serial", "066EFF485753667187252835"],
        ["Device ID", "0x451"],
        ["Virtual COM port", "COM3, 115200 8N1 (USART3 on PD8 TX / PD9 RX)"],
        ["Firmware", "STM32 HAL + STM32CubeIDE / CubeMX only. No bare-metal register code."],
        ["Project", "motor-767/ (motor-767.ioc)"]]
h = 0.225 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.22, 0.78], fontsize=7.2)

# constraints banner
y = y - 0.1 - h - 0.26
txt(ax, L, y, "Hardware constraints - read before wiring", size=9, weight="bold", color="#a01010")
bh = 1.66
rect(ax, L, y - 0.12 - bh, W, bh, fc="#fff1f1", ec="#a01010", lw=1.2)
lines = [
    "1. Morpho CN11 / CN12 are UNPOPULATED pads (no header pins soldered). All bench wiring uses Zio CN7, CN8, CN9, CN10 only.",
    "2. JP6 stays ON - Ethernet preserved (zero jumper changes). Joanne, 2026-12-19. PA7 (CN7-14) stays tied to the Ethernet PHY;",
    "    do not use PA7 or PA6 for encoders. Encoder 1 uses PB4 / PB5 instead.",
    "3. CN7-10 (PA5, D13) is TTa - 3.3 V only. DO NOT USE for 5 V signals.",
    "4. CN8-9 (+5V) is OCCUPIED: it feeds the existing WAGO splitter -> iSV57T-180S PUL+/DIR+ (~20 mA) and, for the",
    "    single-encoder bench test, Encoder 1 +5V (<=150 mA). USB budget 300 mA max (UM1974 Table 6, JP1 OFF).",
    "5. CN10-9 is PC2 (A7), not ground. Signal ground on CN10 is CN10-5 (also CN10-17, 22, 27).",
    "6. 3 encoders (<=450 mA) need an external regulated 5.0 V supply >= 0.6 A, common ground on CN10-5.",
    "    Never connect external +5 V to CN8-9 (it would back-power the USB rail).",
]
for i, s in enumerate(lines):
    txt(ax, L + 0.1, y - 0.28 - i * 0.165, s, size=6.7, weight="bold" if i in (0, 2, 3) else "normal")

# grounds
y = y - 0.12 - bh - 0.26
txt(ax, L, y, "Verified grounds in use", size=9, weight="bold", color=NAVY)
rows = [["Zio pin", "In use for"],
        ["CN10-5", "iSV57T ALM+ plug pin 5, and the external 5 V common ground"],
        ["CN8-11", "3-wire UART4 panel-link ground (CN8-13 is also GND; the wire in use is pin 11)"],
        ["CN7-8", "Encoder 1 bench-test ground"]]
h = 0.225 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.14, 0.86], fontsize=7.0)

y = y - 0.1 - h - 0.26
txt(ax, L, y, "Live verified bench wiring", size=9, weight="bold", color=NAVY)
rows = [["Zio pin", "MCU pin", "Peripheral / mode", "Connected to", "Status"],
        ["CN10-4", "PE9 (FT)", "TIM1_CH1 AF1, open-drain", "iSV57T-180S PUL- (anode PUL+ = CN8-9 WAGO)", "Live"],
        ["CN10-2", "PF13 (FT)", "GPIO out, open-drain", "iSV57T-180S DIR- (anode DIR+ = CN8-9 WAGO)", "Live"],
        ["CN10-8", "PF14 (FT)", "GPIO in, pull-up", "iSV57T-180S ALM-, plug pin 6 (low = healthy)", "Live"],
        ["CN10-5", "GND", "Ground", "iSV57T-180S ALM+, plug pin 5, signal ground", "Live"],
        ["CN8-9", "+5V", "5 V output from Nucleo", "WAGO splitter -> PUL+, DIR+, Encoder 1 +5V (1-enc bench)", "Live, occupied"],
        ["CN8-6", "PC10 (FT)", "UART4_TX AF8, 115200", "Panel PC11 RX (USART3 on U575), crossed", "Live"],
        ["CN8-8", "PC11 (FT)", "UART4_RX AF8, 115200", "Panel PC10 TX (USART3 on U575), crossed", "Live"],
        ["CN8-11", "GND", "Ground", "Panel CN8-11 (third wire of panel link)", "Live"]]
h = 0.23 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.11, 0.12, 0.25, 0.39, 0.13], fontsize=6.6,
           row_colors=[None, None, None, "#eeeeee", "#fdf0e0", None, None, "#eeeeee"])
y = y - 0.1 - h - 0.2
txt(ax, L, y, "USART3 (PD8 TX, PD9 RX, AF7) is the ST-LINK virtual COM port on COM3. It is not the panel link.", size=6.6)

txt(ax, L, f["y0"] + 0.55, "SBL-PIN-001 v1.0 - continued on sheet 2 of 2", size=6.0, color="#444")
pdf1 = "/tmp/pin_p1.pdf"
save_pdf(fig, pdf1)

# ---------------- page 2 ----------------
fig, ax, f = new_sheet("portrait", "SBL-PIN-001", "v1.0", DATE, SUBP, "None (Initial)", sheet="2 of 2",
                       title="NUCLEO-F767ZI master pinout - planned encoders, CAN1, on-board pins")
L, R = f["x0"] + 0.1, f["x1"] - 0.1
W = R - L
# live wiring
y = f["title_bottom"] - 0.1
y = y - 0.05
txt(ax, L, y, "Assigned / planned bench wiring (verified 5 V-tolerant FT pins, not yet in motor-767.ioc)", size=9, weight="bold", color=NAVY)
rows = [["Zio pin", "MCU pin", "Peripheral / mode", "Connected to", "Wire", "Status"],
        ["CN7-19", "PB4 (FT)", "TIM3_CH1 AF2", "Encoder 1 A, gate idler", "Green", "Planned"],
        ["CN7-13", "PB5 (FT)", "TIM3_CH2 AF2", "Encoder 1 B, gate idler", "White", "Planned"],
        ["CN7-16", "PD14 (FT)", "GPIO EXTI14", "Encoder 1 Z, index", "Yellow", "Planned"],
        ["CN8-9", "+5V", "5 V via WAGO splitter", "Encoder 1 +5V (1-enc bench only)", "Red", "Planned"],
        ["CN7-8", "GND", "Ground", "Encoder 1 GND", "Black", "In use"],
        ["CN10-21", "PD12 (FT)", "TIM4_CH1 AF2", "Encoder 2 A, dancer", "Green", "Planned"],
        ["CN10-19", "PD13 (FT)", "TIM4_CH2 AF2", "Encoder 2 B, dancer", "White", "Planned"],
        ["CN10-23", "PD11 (FT)", "GPIO EXTI11 (optional Z)", "Encoder 2 Z, dancer", "Yellow", "Planned, opt."],
        ["CN7-1", "PC6 (FT)", "TIM8_CH1 AF3", "Encoder 3 A, dancer", "Green", "Planned"],
        ["CN7-11", "PC7 (FT)", "TIM8_CH2 AF3", "Encoder 3 B, dancer", "White", "Planned"],
        ["CN7-3", "PB15 (FT)", "GPIO EXTI15 (optional Z)", "Encoder 3 Z, dancer", "Yellow", "Planned, opt."],
        ["ext. 5 V", "-", "External regulated 5.0 V >= 0.6 A", "Encoders 1-3 +5V (3-encoder setup)", "Red", "Planned"],
        ["CN10-5", "GND", "Common ground", "External 5 V 0V (3-encoder setup)", "Black", "Planned"],
        ["CN9-25", "PD0 (FT)", "CAN1_RX AF9", "SN65HVD230 RX -> CubeMars GL60 II", "-", "Planned"],
        ["CN9-27", "PD1 (FT)", "CAN1_TX AF9", "SN65HVD230 TX -> CubeMars GL60 II", "-", "Planned"]]
rc = ["#f2f8fd"] * 5 + ["#f3faf0"] * 3 + ["#f8f3fc"] * 3 + ["#fdf0e0", "#eeeeee", None, None]
h = 0.265 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.11, 0.12, 0.24, 0.31, 0.09, 0.13], fontsize=6.6, row_colors=rc)
y = y - 0.1 - h - 0.22
for s in ["Encoder 1 change (Joanne, 2026-12-19): A = CN7-19 PB4 (TIM3_CH1 AF2), B = CN7-13 PB5 (TIM3_CH2 AF2), Z = CN7-16 PD14 unchanged.",
          "JP6 stays ON - Ethernet preserved (zero jumper changes). Superseded: CN7-12 PA6 / CN7-14 PA7 with JP6 OFF.",
          "PB4 is also NJTRST and PB5 also ETH_PPS_OUT only as alternate functions; neither is used by the Ethernet RMII interface.",
          "PC6/PC7 are also TIM3_CH1/CH2 AF2; Encoder 3 uses AF3 because Encoder 1 owns TIM3.",
          "Encoder A- / B- / Z- leads stay individually heat-shrunk. They are not landed on the Nucleo."]:
    txt(ax, L, y, s, size=6.6); y -= 0.17

y -= 0.2
txt(ax, L, y, "Firmware-owned on-board pins (no bench wire, not free for a new assignment)", size=9, weight="bold", color=NAVY)
rows = [["MCU pin", "Mode", "Where it goes"],
        ["PC13", "GPIO input, no pull", "B1 user button, active high"],
        ["PB0", "GPIO output", "LD1 green. Also CN10-31 (D33), SB120 ON. Do not reuse CN10-31."],
        ["PB7", "GPIO output", "LD2 blue (SB139 ON)"],
        ["PB14", "GPIO output", "LD3 red (SB118 ON)"],
        ["PD8", "USART3_TX AF7", "ST-LINK VCP TX (COM3)"],
        ["PD9", "USART3_RX AF7", "ST-LINK VCP RX (COM3)"],
        ["PH0", "HSE bypass", "8 MHz from ST-LINK MCO"]]
h = 0.26 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.13, 0.22, 0.65], fontsize=6.8)

y = y - 0.1 - h - 0.34
txt(ax, L, y, "Header orientation reference (top view)", size=9, weight="bold", color=NAVY)
for s in ["ST-LINK USB at top; RJ45 + User USB at bottom.",
          "Pin 1 / pin 2 = top end of every Zio header.",
          "Odd pins = left column, even = right column.",
          "CN8/CN9 left side; CN7/CN10 right side.",
          "Sources: UM1974 Rev 11 Tables 6, 11, 19;",
          "DS11532 Rev 9 Tables 11 and 13."]:
    y -= 0.18
    txt(ax, L, y, s, size=6.6)
pdf2 = "/tmp/pin_p2.pdf"
save_pdf(fig, pdf2)
print("ok")
