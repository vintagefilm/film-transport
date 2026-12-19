# Scanner Cookbook

Shared binder sheets for the film scanner. Grok (NUCLEO-F767ZI motor
controller, `motor-767/`) and Claude (NUCLEO-U575ZI-Q front panel, `panel/`)
generate matching pages from the same frame so both sides of the project
print as one 3-hole-punched binder.

The local print-queue mirror lives at `Y:\OpenScannerDesign\cookbook\` on
DDR5X. Copy a finished PDF there when it is ready to print.

## Shared sheet frame

Every sheet is drawn with `cookbook/templates/sheet_frame.py`:

- US Letter, portrait or landscape
- 0.85 in binding margin for a 3-hole punch on the 11 in edge (left in
  portrait, top in landscape). Other margins are 0.35 in.
- Uniform engineering title block in the bottom-right: PROJECT, DOC ID, REV,
  DATE, SHEET, SUBSYSTEM, SUPERSEDES

Call `new_sheet(...)` from that module, draw in the returned frame, then
`save_pdf(...)`. `cookbook/templates/nucleo_f767_topview.py` is the verified
top-down NUCLEO-F767ZI drawing used by the wiring sheets. Starter generators
are in `cookbook/sheets/`; current vector PDFs are in `cookbook/latest/`.

Grok numbers motor-controller sheets `SBL-<TYPE>-<NNN>` (for example
`SBL-WIR-001`). Claude numbers front-panel sheets `PNL-<TYPE>-<NNN>`, or
`SBL-*` when a panel sheet belongs in the same shared binder sequence.
Both prefixes use the same frame, the same title block, and the same
filename pattern:

`SBL-WIR-001_v2.0_2026-12-19_encoder-1-bench-test.pdf`

## Document index and revisions

`cookbook/DOC-INDEX.md` is the master list. After adding or revising a
sheet, update that table (Doc ID, title, rev, date, status, orientation,
pages, filename) so it matches the PDF in `latest/` and the title block.

Bump the revision on the sheet, in the filename, and in the index:

- **Minor** (`v1.0` -> `v1.1`): layout, label, or typo fix. No electrical
  or mechanical change.
- **Major** (`v1.x` -> `v2.0`): any pin, wire, power connection, jumper, or
  dimension change.

Set SUPERSEDES in the title block to the revision the new sheet replaces.
Keep only the current PDF of each Doc ID in `latest/`.

## Print

On the Windows box, from the local mirror:

    powershell -File Y:\OpenScannerDesign\cookbook\print-cookbook.ps1

or double-click `PRINT-TO-PRINT-FOLDER.bat`. The helper prints PDFs from
`to-print/` (preferring `SBL-PRINT-PACKET*.pdf`) on the Brother HL-L8360CDW
and then moves them to `printed/`. Those queue folders and `print-log.txt`
stay local; they are gitignored here.
