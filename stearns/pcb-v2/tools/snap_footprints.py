#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-25; change history: git.
"""snap_footprints.py -- snap off-grid footprints to a grid, dragging attached track ends along.

Why: KiCad's Specctra (DSN) export writes wire coordinates with 6 significant
digits but footprint positions at full precision.  On a board wider than
100 mm, wire ends right of x = 100 mm are rounded to 1 um while pad centres
keep sub-um positions (Eagle-import legacy such as 159.763612 mm).
Freerouting connects a trace to a pad only if a trace corner *equals* the pad
centre, so every hand-routed trace ending on such a pad is treated as
unconnected and gets routed a second time.

Fix: move every footprint whose position is not on the grid (default 0.01 mm)
to the nearest grid point, and move every track/via endpoint that sat exactly
on one of its pad centres to the new centre, so KiCad connectivity and the
DSN export agree again.  Maximum shift is half a grid step (5 um) -- invisible
on the board, DRC-neutral in practice.

Run with KiCad's bundled interpreter (it carries the `pcbnew` module):

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" snap_footprints.py <board.kicad_pcb> [--grid-mm 0.01] [--dry-run] [--out FILE]

The board must be closed in KiCad while this runs (or revert afterwards).
"""
import argparse
import sys
from pathlib import Path

import pcbnew

NM_PER_MM = 1_000_000


def snap(value_nm: int, grid_nm: int) -> int:
    """Nearest grid point for one coordinate (round half away from zero)."""
    q, r = divmod(abs(value_nm), grid_nm)
    if 2 * r >= grid_nm:
        q += 1
    return q * grid_nm if value_nm >= 0 else -q * grid_nm


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("board", type=Path)
    ap.add_argument("--grid-mm", type=float, default=0.01, help="grid step in mm (default 0.01)")
    ap.add_argument("--dry-run", action="store_true", help="report only, write nothing")
    ap.add_argument("--out", type=Path, help="write to this file instead of overwriting the board")
    args = ap.parse_args()

    grid_nm = int(round(args.grid_mm * NM_PER_MM))
    board = pcbnew.LoadBoard(str(args.board))

    # Index every track/via endpoint by position so pad-centre lookups are O(1).
    # A via has only Start (== End); segments and arcs have both plus arc mid.
    endpoints: dict[tuple[int, int], list[tuple[pcbnew.PCB_TRACK, str]]] = {}
    for t in board.GetTracks():
        endpoints.setdefault((t.GetStart().x, t.GetStart().y), []).append((t, "start"))
        if t.GetClass() != "PCB_VIA":
            endpoints.setdefault((t.GetEnd().x, t.GetEnd().y), []).append((t, "end"))

    moved_fp = moved_ends = 0
    max_shift_nm = 0
    for fp in board.GetFootprints():
        pos = fp.GetPosition()
        new_pos = pcbnew.VECTOR2I(snap(pos.x, grid_nm), snap(pos.y, grid_nm))
        if new_pos == pos:
            continue
        delta = new_pos - pos
        max_shift_nm = max(max_shift_nm, abs(delta.x), abs(delta.y))
        old_centres = [p.GetPosition() for p in fp.Pads()]
        print(f"{fp.GetReference():>12}: ({pos.x / NM_PER_MM:.6f}, {pos.y / NM_PER_MM:.6f}) -> "
              f"({new_pos.x / NM_PER_MM:.3f}, {new_pos.y / NM_PER_MM:.3f})  "
              f"d=({delta.x / 1000:+.1f}, {delta.y / 1000:+.1f}) um")
        if not args.dry_run:
            fp.SetPosition(new_pos)
        moved_fp += 1
        # Pads rotate with the footprint, but a pure translation keeps the
        # offset pad->footprint origin, so new centre == old centre + delta.
        for old in old_centres:
            for track, which in endpoints.get((old.x, old.y), []):
                new = old + delta
                print(f"              {track.GetClass():>11} {which} {track.GetNetname()} "
                      f"on {track.GetLayerName()} -> ({new.x / NM_PER_MM:.3f}, {new.y / NM_PER_MM:.3f})")
                if not args.dry_run:
                    if which == "start":
                        track.SetStart(new)
                    else:
                        track.SetEnd(new)
                moved_ends += 1

    print(f"\n{moved_fp} footprints snapped to {args.grid_mm} mm grid, "
          f"{moved_ends} track/via endpoints moved, max shift {max_shift_nm / 1000:.1f} um")
    if args.dry_run:
        print("dry run -- nothing written")
        return 0
    out = args.out or args.board
    pcbnew.SaveBoard(str(out), board)
    print(f"written: {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
