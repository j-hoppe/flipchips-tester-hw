#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-06; change history: git.
"""Generate paper labels for the DEC 2x18 FlipChip socket fingers.

Spec: socket-labels.md (same folder). Output: socket-labels.pdf, A4.

Eight vertical strips, to be cut out and glued onto the black DEC 2x18
sockets of the Stearns tester:

  * one strip per socket side A*1, A*2, B*1, B*2, pins listed top-down
    AA1 .. AV1 (DEC letters A-V, skipping G, I, O, Q = 18 fingers);
  * the same four strips again in reversed order (AV1 at top) -- pick the
    variant matching the physical orientation of the socket side.

Geometry: label pitch 0.125 inch (= 9 pt) equals the FlipChip contact
pitch, so each printed line sits exactly on one finger. Font Liberation
Mono 7 pt (loaded from the OS font directory); the leading/trailing
dashes of each "- AA1 -" line act as alignment marks on the finger.

Usage: python socket_labels.py   (writes socket-labels.pdf next to it)
"""

import datetime
import sys
from pathlib import Path

from reportlab.lib.pagesizes import A4
from reportlab.lib.units import inch
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas

# --- fixed geometry (from socket-labels.md) --------------------------------
PITCH = 0.125 * inch        # vertical label pitch = FlipChip contact pitch
FONT_SIZE = 7               # pt, chosen to fit the 9 pt pitch (Q&A 2026-11-06)
FONT_NAME = "LiberationMono"
STRIP_GAP = 18              # pt, horizontal gap between strips
PAD_X = 4                   # pt, padding between text and cut border

# DEC FlipChip pin letters: A-V without G, I, O, Q -> 18 fingers per side.
PIN_LETTERS = "ABCDEFHJKLMNPRSTUV"

# Strip definitions: (heading, connector block, side, reversed?).
# Normal strips read AA1 at top; "rev" strips read AV1 at top.
STRIPS = [(f"{block}*{side}{' rev' if rev else ''}", block, side, rev)
          for rev in (False, True)
          for block in "AB"
          for side in "12"]

# Candidate locations of the Liberation Mono TTF (Windows / Debian).
FONT_PATHS = [
    Path(r"C:\Windows\Fonts\LiberationMono-Regular.ttf"),
    Path("/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf"),
    Path("/usr/share/fonts/truetype/liberation2/LiberationMono-Regular.ttf"),
]


def register_font() -> None:
    """Register Liberation Mono with ReportLab from the first path found."""
    for p in FONT_PATHS:
        if p.is_file():
            pdfmetrics.registerFont(TTFont(FONT_NAME, str(p)))
            return
    sys.exit("LiberationMono-Regular.ttf not found - install the "
             "Liberation fonts or extend FONT_PATHS.")


def draw_strip(c: canvas.Canvas, x: float, top_y: float,
               heading: str, block: str, side: str, rev: bool) -> float:
    """Draw one 18-label strip with cut border; left edge at x, border top
    at top_y. Returns the strip (border) width in pt."""
    labels = [f"- {block}{letter}{side} -" for letter in PIN_LETTERS]
    if rev:
        labels.reverse()

    text_w = pdfmetrics.stringWidth(labels[0], FONT_NAME, FONT_SIZE)
    strip_w = text_w + 2 * PAD_X
    strip_h = len(labels) * PITCH          # 18 x 0.125" = 2.25"

    # Heading above the strip, outside the cut border (cut off when gluing).
    c.setFont(FONT_NAME, FONT_SIZE)
    c.drawCentredString(x + strip_w / 2, top_y + 4, heading)

    # Cut border around the 18 label cells.
    c.rect(x, top_y - strip_h, strip_w, strip_h)

    # One label per 9 pt cell; baseline placed so the dashes (at roughly
    # half cap height, ~0.36 * font size above baseline) sit on the cell
    # center = finger center.
    for i, label in enumerate(labels):
        cell_center = top_y - (i + 0.5) * PITCH
        baseline = cell_center - 0.36 * FONT_SIZE
        c.drawCentredString(x + strip_w / 2, baseline, label)

    return strip_w


def main() -> None:
    register_font()
    out = Path(__file__).with_name("socket-labels.pdf")
    c = canvas.Canvas(str(out), pagesize=A4)
    page_w, page_h = A4

    c.setTitle("DEC 2x18 FlipChip socket finger labels")
    c.setLineWidth(0.4)                    # thin, easy-to-follow cut lines

    # Center the row of 8 strips horizontally; strips share one top edge.
    strip_w = pdfmetrics.stringWidth("- AA1 -", FONT_NAME, FONT_SIZE) + 2 * PAD_X
    total_w = len(STRIPS) * strip_w + (len(STRIPS) - 1) * STRIP_GAP
    x = (page_w - total_w) / 2
    top_y = page_h - 1.5 * inch

    for heading, block, side, rev in STRIPS:
        x += draw_strip(c, x, top_y, heading, block, side, rev) + STRIP_GAP

    # Emitted-artifact header (project rule): generator, source, date.
    c.setFont(FONT_NAME, 8)
    c.drawCentredString(
        page_w / 2, page_h - 0.8 * inch,
        "DEC 2x18 FlipChip socket finger labels - pitch 0.125\", "
        "Liberation Mono 7 pt")
    c.setFont(FONT_NAME, 6)
    c.drawCentredString(
        page_w / 2, 0.8 * inch,
        f"generated {datetime.date.today().isoformat()} by "
        "tester-hw/stearns/pcb-v2/doc/socket_labels.py, spec: socket-labels.md")
    c.drawCentredString(
        page_w / 2, 0.69 * inch,
        "(C) Joerg Hoppe, generated with AI assistance (GitHub Copilot, Claude Fable 5).")
    c.drawCentredString(
        page_w / 2, 0.58 * inch,
        "License: see LICENSE in the flipchiptester repo root.")

    c.save()
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
