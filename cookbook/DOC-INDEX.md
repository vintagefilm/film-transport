# Scanner Cookbook - Document Index (SBL-IDX-000)

Master index for the Scanner Cookbook binder. Mirrors sheet **SBL-IDX-000 v1.0 (2026-12-19)**.

## Documents

| Doc ID | Title | Rev | Date | Status | Orientation | Pages | Filename |
|---|---|---|---|---|---|---|---|
| SBL-IDX-000 | Master Binder Index | v1.0 | 2026-12-19 | Latest | Portrait | 1 | latest/SBL-IDX-000_v1.0_2026-12-19_binder-index.pdf |
| SBL-PIN-001 | NUCLEO-F767ZI master pinout | v1.0 | 2026-12-19 | Latest | Portrait | 2 | latest/SBL-PIN-001_v1.0_2026-12-19_f767-master-pinout.pdf |
| SBL-WIR-001 | Encoder 1 bench test wiring (top view) | v2.0 | 2026-12-19 | Latest | Landscape | 1 | latest/SBL-WIR-001_v2.0_2026-12-19_encoder-1-bench-test.pdf |
| SBL-WIR-002 | 3-encoder full Zio wiring (top view) | v2.0 | 2026-12-19 | Latest | Landscape | 1 | latest/SBL-WIR-002_v2.0_2026-12-19_encoder-3-full-zio.pdf |

Starter print packet: to-print/SBL-PRINT-PACKET_2026-12-19.pdf (IDX-000, PIN-001, WIR-001, WIR-002 in that order).

## Encoder 1 pin change (Joanne, 2026-12-19)

Encoder 1 (TIM3) A/B moved from PA6/PA7 (CN7-12/CN7-14) to **PB4/PB5 (CN7-19/CN7-13)** so **JP6 stays ON and Ethernet is preserved**. Z stays CN7-16 (PD14). SBL-PIN-001, SBL-WIR-001 and SBL-WIR-002 show the new pins.
Y:\OpenScannerDesign\PINOUT.md was updated at 10:56 AM PT on 2026-12-19 and now lists the same PB4/PB5 pins with JP6 staying ON (checked directly).

## Numbering convention

SBL-<TYPE>-<NNN>_v<major>.<minor>_<YYYY-MM-DD>_<slug>

Example: SBL-WIR-001_v2.0_2026-12-19_encoder-1-bench-test.pdf

Every printed sheet carries the same Doc ID, REV and DATE in the title block (bottom right), plus SUBSYSTEM, SUPERSEDES and SHEET.

## Version bump rules

- **Minor** (v1.0 -> v1.1): layout, label or typo fix; no electrical or mechanical change.
- **Major** (v1.x -> v2.0): any pin, wire, power connection, jumper or dimension change.
- **Supersedes**: the title block names the revision the sheet replaces.

## Section codes

| Code | Section |
|---|---|
| IDX | Binder index |
| SYS | System block diagrams, power and ground, safety |
| PIN | Master pinout, jumpers, splitters |
| WIR | Point-to-point wiring and bench test diagrams |
| SCH | Schematics, PCB and breakout sheets |
| MEC | Transport geometry, film path, mechanical part specs |
| BOM | Parts lists with exact part numbers |
| TST | Bench test and calibration sheets |

## Folders

- templates/ - sheet_frame.py (US Letter frame, binding margin, title block), nucleo_f767_topview.py (verified top-down NUCLEO-F767ZI)
- sheets/ - generator scripts (make_idx.py, make_pin1.py, make_wir1.py, make_wir2.py, common_sheets.py)
- latest/ - current revision of every sheet (vector PDF)
- to-print/ - queue for print-cookbook.ps1
- printed/ - files moved here after printing
- print-cookbook.ps1, PRINT-TO-PRINT-FOLDER.bat, print-log.txt

Regenerate on the box: cd /workspace/sbl_cookbook/sheets && python3 make_idx.py && python3 make_pin1.py && pdfunite /tmp/pin_p1.pdf /tmp/pin_p2.pdf ../latest/SBL-PIN-001_v1.0_2026-12-19_f767-master-pinout.pdf && python3 make_wir1.py && python3 make_wir2.py
