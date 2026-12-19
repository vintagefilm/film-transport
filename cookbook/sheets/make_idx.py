#!/usr/bin/env python3
"""SBL-IDX-000 v1.0 - Scanner Cookbook master binder index (portrait)."""
from common_sheets import *

OUT = f"{LATEST}/SBL-IDX-000_v1.0_{DATE}_binder-index.pdf"
fig, ax, f = new_sheet("portrait", "SBL-IDX-000", "v1.0", DATE, "Documentation - Binder index", "None (Initial)",
                       title="Scanner Cookbook - Master Binder Index")
L, R = f["x0"] + 0.1, f["x1"] - 0.1
W = R - L
y = f["title_bottom"] - 0.1
txt(ax, L, y, "Documents in this binder", size=9.5, weight="bold", color=NAVY)
rows = [["Doc ID", "Title", "Rev", "Date", "Status", "Orient.", "Pages"],
        ["SBL-IDX-000", "Master Binder Index", "v1.0", DATE, "Latest", "Portrait", "1"],
        ["SBL-PIN-001", "NUCLEO-F767ZI master pinout", "v1.0", DATE, "Latest", "Portrait", "2"],
        ["SBL-WIR-001", "Encoder 1 bench test wiring (top view)", "v2.0", DATE, "Latest", "Landscape", "1"],
        ["SBL-WIR-002", "3-encoder full Zio wiring (top view)", "v2.0", DATE, "Latest", "Landscape", "1"]]
h = 0.27 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.15, 0.36, 0.08, 0.13, 0.09, 0.12, 0.07], fontsize=7.0)
y = y - 0.1 - h - 0.16
txt(ax, L, y, "File names:", size=7.2, weight="bold")
for s in ["SBL-IDX-000_v1.0_2026-12-19_binder-index.pdf",
          "SBL-PIN-001_v1.0_2026-12-19_f767-master-pinout.pdf",
          "SBL-WIR-001_v2.0_2026-12-19_encoder-1-bench-test.pdf   (supersedes unnumbered 2026-12-18 PNG)",
          "SBL-WIR-002_v2.0_2026-12-19_encoder-3-full-zio.pdf    (supersedes unnumbered 2026-12-18 PNG)"]:
    y -= 0.17
    txt(ax, L + 0.15, y, s, size=6.8)
y -= 0.17
txt(ax, L + 0.15, y, "Folder: Y:\\OpenScannerDesign\\cookbook\\latest\\    Print packet: cookbook\\to-print\\SBL-PRINT-PACKET_2026-12-19.pdf", size=6.8)

y -= 0.42
txt(ax, L, y, "Document numbering convention", size=9.5, weight="bold", color=NAVY)
y -= 0.24
txt(ax, L + 0.15, y, "SBL-<TYPE>-<NNN>_v<major>.<minor>_<YYYY-MM-DD>_<slug>", size=9, weight="bold")
y -= 0.22
txt(ax, L + 0.15, y, "Example: SBL-WIR-001_v2.0_2026-12-19_encoder-1-bench-test.pdf", size=7.2)
y -= 0.18
txt(ax, L + 0.15, y, "Every printed sheet carries the same Doc ID, REV and DATE in the title block (bottom right).", size=7.2)

y -= 0.40
txt(ax, L, y, "Version bump rules", size=9.5, weight="bold", color=NAVY)
rows = [["Bump", "When", "Example"],
        ["Minor (v1.0 -> v1.1)", "Layout, label or typo fix; no electrical or mechanical change", "moved note, fixed spelling"],
        ["Major (v1.x -> v2.0)", "Any pin, wire, power connection, jumper or dimension changes", "Encoder 1 A/B moved to PB4/PB5"],
        ["Supersedes", "Title block names the revision this sheet replaces", "unnumbered 2026-12-18 PNG"]]
h = 0.27 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.22, 0.50, 0.28], fontsize=7.0)

y = y - 0.1 - h - 0.40
txt(ax, L, y, "Section codes", size=9.5, weight="bold", color=NAVY)
rows = [["Code", "Section", "Code", "Section"],
        ["IDX", "Binder index", "WIR", "Point-to-point wiring and bench test diagrams"],
        ["SYS", "System block, power and ground, safety", "SCH", "Schematics, PCB and breakout sheets"],
        ["PIN", "Master pinout, jumpers, splitters", "MEC", "Transport geometry, film path, part specs"],
        ["BOM", "Parts lists with exact part numbers", "TST", "Bench test and calibration sheets"]]
h = 0.27 * len(rows)
draw_table(fig, ax, 8.5, 11, L, y - 0.1, W, h, rows, [0.08, 0.40, 0.08, 0.44], fontsize=7.0)

y = y - 0.1 - h - 0.40
txt(ax, L, y, "Binder rules", size=9.5, weight="bold", color=NAVY)
for s in ["1. Check the REV in the title block of a printed sheet against this index before using it on the bench.",
          "2. Replace superseded sheets in the binder; keep one older revision behind a divider only if marked SUPERSEDED.",
          "3. PINOUT.md (Y:\\OpenScannerDesign\\PINOUT.md) is the pin source of truth; pin sheets are generated from it.",
          "4. Binding: 3-hole punch on the left edge (portrait) or top edge (landscape); keep that 0.85 in margin clear.",
          "5. Print: powershell -File Y:\\OpenScannerDesign\\cookbook\\print-cookbook.ps1  (prints cookbook\\to-print\\)."]:
    y -= 0.19
    txt(ax, L + 0.1, y, s, size=7.0)
save_pdf(fig, OUT)
print("saved", OUT)
