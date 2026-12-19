import sys
sys.path.insert(0, "/workspace/sbl_cookbook/templates")
from sheet_frame import *          # noqa
from nucleo_f767_topview import *  # noqa

DATE = "2026-12-19"
SUB = "Motor Controller - NUCLEO-F767ZI"
LATEST = "/workspace/sbl_cookbook/latest"

def table(ax, x, y_top, w, rows, colw, fontsize=6.4, row_colors=None, header=True,
          aligns=None, bold_rows=()):
    """Draw a table whose TOP edge is y_top. colw = fractions. Returns bottom y.
    Row height is automatic from text; use row_h to control."""
    return None

def draw_table(fig, ax, page_w, page_h, x, y_top, w, h, rows, colw, fontsize=6.4,
               row_colors=None, aligns=None, bold_cols=(), wrap=False):
    tbl = ax.table(cellText=rows[1:], colLabels=rows[0], loc="upper left",
                   bbox=[x / page_w, (y_top - h) / page_h, w / page_w, h / page_h],
                   cellLoc="left", colLoc="left")
    tbl.auto_set_font_size(False)
    tbl.set_fontsize(fontsize)
    for (r, c), cell in tbl.get_celld().items():
        cell.set_edgecolor("#777777")
        cell.set_linewidth(0.5)
        cell.set_width(colw[c])
        cell.PAD = 0.03
        if r == 0:
            cell.set_facecolor("#dde6f0")
            cell.set_text_props(fontweight="bold")
        elif row_colors and (r - 1) < len(row_colors) and row_colors[r - 1]:
            cell.set_facecolor(row_colors[r - 1])
        if aligns:
            cell.get_text().set_ha(aligns[c])
    tbl.set_zorder(4)
    return tbl

def box_text(ax, x, y, w, h, lines, fc="#fffbea", ec="#b59b2a", size=6.4, title_size=7.8, lh=0.155, pad=0.1):
    rect(ax, x, y, w, h, fc=fc, ec=ec, lw=0.8, z=2)
    for i, s in enumerate(lines):
        bold = (i == 0)
        col = "black"
        if isinstance(s, tuple):
            s, col = s
        txt(ax, x + pad, y + h - 0.14 - i * lh, s, size=title_size if bold else size,
            weight="bold" if bold else "normal", color=col, z=5)
