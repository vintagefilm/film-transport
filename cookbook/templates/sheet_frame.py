#!/usr/bin/env python3
"""Scanner Cookbook - reusable US Letter engineering sheet frame.

Portrait  8.5 x 11 in : 0.85 in LEFT binding margin (3-hole punch on the 11 in edge).
Landscape 11 x 8.5 in: 0.85 in TOP  binding margin (3-hole punch on the 11 in edge).
Other margins 0.35 in. Uniform engineering title block in the bottom-right corner.

All coordinates are inches from the lower-left corner of the page.
"""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle

matplotlib.rcParams["pdf.fonttype"] = 42   # embed TrueType -> crisp, selectable text
matplotlib.rcParams["ps.fonttype"] = 42
matplotlib.rcParams["font.family"] = "DejaVu Sans"

PROJECT = "OPEN FILM SCANNER"
BIND = 0.85
MARGIN = 0.35
PUNCH = (1.25, 5.5, 9.75)          # hole centres along the 11 in binding edge
TB_W, TB_H = 3.70, 1.32            # title block size
GREY = "#b8b8b8"
NAVY = "#1d3f72"


def new_sheet(orientation, doc_id, rev, date, subsystem, supersedes, sheet="1 of 1",
              title=None, project=PROJECT):
    """Create a framed sheet. Returns (fig, ax, frame) where frame is a dict with
    the usable drawing area: x0, y0, x1, y1 and the title block rect tb=(x, y, w, h)."""
    assert orientation in ("portrait", "landscape")
    W, H = (8.5, 11.0) if orientation == "portrait" else (11.0, 8.5)
    fig = plt.figure(figsize=(W, H))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(0, W); ax.set_ylim(0, H); ax.axis("off")
    fig.patch.set_facecolor("white")

    if orientation == "portrait":
        x0, y0, x1, y1 = BIND, MARGIN, W - MARGIN, H - MARGIN
        # punch marks in the left binding strip
        for d in PUNCH:
            ax.add_patch(Circle((BIND / 2 - 0.08, H - d), 0.13, fc="none", ec=GREY, lw=0.7, ls=(0, (2, 2)), zorder=1))
        ax.text(0.17, H / 2, "3-HOLE PUNCH BINDING EDGE", rotation=90, fontsize=5.5, color=GREY,
                ha="center", va="center", zorder=1)
    else:
        x0, y0, x1, y1 = MARGIN, MARGIN, W - MARGIN, H - BIND
        for d in PUNCH:
            ax.add_patch(Circle((d, H - BIND / 2 + 0.06), 0.13, fc="none", ec=GREY, lw=0.7, ls=(0, (2, 2)), zorder=1))
        ax.text(W / 2, H - 0.14, "3-HOLE PUNCH BINDING EDGE", fontsize=5.5, color=GREY,
                ha="center", va="center", zorder=1)

    # sheet border
    ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fc="none", ec="black", lw=1.2, zorder=1))

    # title block, bottom-right inside the border
    tbx, tby = x1 - TB_W, y0
    _title_block(ax, tbx, tby, project, doc_id, rev, date, subsystem, supersedes, sheet)

    frame = dict(orientation=orientation, W=W, H=H, x0=x0, y0=y0, x1=x1, y1=y1,
                 tb=(tbx, tby, TB_W, TB_H), tb_top=tby + TB_H, tb_left=tbx)
    if title:
        ax.text(x0 + 0.12, y1 - 0.26, title, fontsize=12.5, fontweight="bold", va="center", ha="left", zorder=5)
        frame["title_bottom"] = y1 - 0.46
    return fig, ax, frame


def _cell(ax, x, y, w, h, label, value, vsize=7.4, bold_value=False):
    ax.add_patch(Rectangle((x, y), w, h, fc="white", ec="black", lw=0.6, zorder=3))
    ax.text(x + 0.05, y + h - 0.035, label, fontsize=4.8, color="#444", va="top", ha="left", zorder=4)
    ax.text(x + 0.05, y + h * 0.36, value, fontsize=vsize, va="center", ha="left", zorder=4,
            fontweight="bold" if bold_value else "normal")


def _title_block(ax, x, y, project, doc_id, rev, date, subsystem, supersedes, sheet):
    w, h = TB_W, TB_H
    rows = [0.24, 0.28, 0.26, 0.26, 0.28]   # top -> bottom
    assert abs(sum(rows) - h) < 1e-6
    ys = [y + h]
    for r in rows:
        ys.append(ys[-1] - r)
    # row 0: project
    _cell(ax, x, ys[1], w, rows[0], "PROJECT", project, vsize=8.0, bold_value=True)
    # row 1: DOC ID | REV
    _cell(ax, x, ys[2], w * 0.66, rows[1], "DOC ID", doc_id, vsize=9.0, bold_value=True)
    _cell(ax, x + w * 0.66, ys[2], w * 0.34, rows[1], "REV", rev, vsize=9.0, bold_value=True)
    # row 2: DATE | SHEET
    _cell(ax, x, ys[3], w * 0.66, rows[2], "DATE", date, vsize=7.6)
    _cell(ax, x + w * 0.66, ys[3], w * 0.34, rows[2], "SHEET", sheet, vsize=7.6)
    # row 3: subsystem
    _cell(ax, x, ys[4], w, rows[3], "SUBSYSTEM", subsystem, vsize=7.2)
    # row 4: supersedes
    _cell(ax, x, ys[5], w, rows[4], "SUPERSEDES", supersedes, vsize=7.0)
    ax.add_patch(Rectangle((x, y), w, h, fc="none", ec="black", lw=1.3, zorder=5))


def save_pdf(fig, path):
    fig.savefig(path, format="pdf")
    plt.close(fig)
    return path
