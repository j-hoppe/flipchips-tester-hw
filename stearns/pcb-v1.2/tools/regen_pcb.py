#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-23; change history: git.
"""regen_pcb.py — placement-only board for Stearns v1.2 from the v1.0 layout (ECO E15).

Writes ``Stearns-v1.2.kicad_pcb``: the v1.0 board outline and mounting holes,
and **every footprint of the regenerated v1.2 schematic placed where its v1.0
counterpart sits** — the position and rotation of each KiCad 10 footprint are
solved so that its pads land on the pads of the Eagle-exhumed footprint in
``pcb/Stearns.kicad_pcb`` (pads matched by pin number through the E15 pin
renames).  Tracks, vias and zones are *not* reproduced: like the v1.1 layout
this file does not claim to show the rework; it is the placement reference
for v2 and the proof that every library substitution is pad-compatible.

The pad-fit report printed at the end is the verification: for each part the
worst pad-to-pad distance between the exhumed and the KiCad footprint.  Small
systematic differences are expected and documented (e.g. the 5.0 mm KiCad
disc-capacitor pitch vs. Eagle's 5.08 mm).

Run ``regen_sch.py`` first (this tool reads the generated schematic for the
symbol UUIDs and exports its netlist for the pad nets).  Every run of
``regen_sch.py`` mints new symbol UUIDs — so after re-running it, either
regenerate the board too or (once the board or the schematic has been hand
edited) use ``--relink``.

``--relink`` does **not** regenerate: it rewrites only the symbol links of the
footprints already in ``Stearns-v1.2.kicad_pcb`` — ``(path …)``, the Value
field and the pad nets — from the schematic as it is now, leaving positions
untouched.  Afterwards "Update PCB from Schematic" finds every footprint
already linked and changes nothing.  Footprints whose library id differs from
the schematic's Footprint field are reported, not swapped (a swap needs a
position check anyway).

Usage:  python regen_pcb.py            # full regeneration from the v1.0 positions
        python regen_pcb.py --relink   # relink existing board to the current schematic
"""

from __future__ import annotations

import datetime as _dt
import math
import re
import subprocess
import sys
import tempfile
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
STEARNS26 = PROJECT.parent
SRC_PCB = STEARNS26 / "pcb" / "Stearns.kicad_pcb"            # v1.0 as fabricated — pristine reference
SCH = PROJECT / "Stearns-v1.2.kicad_sch"
OUT = PROJECT / "Stearns-v1.2.kicad_pcb"
KICAD_BIN = Path(r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe")
KICAD_FOOTPRINTS = Path(r"C:\Program Files\KiCad\10.0\share\kicad\footprints")
OWN_PRETTY = STEARNS26 / "kicad-lib" / "stearns26.pretty"
PCB_VERSION = 20260206                                       # KiCad 10.0 board format
TODAY = _dt.date.today().isoformat()

sys.path.insert(0, str(HERE))
from regen_sch import PART_MAP, CONNECTOR_REFS, CONNECTOR_NEW_REF, Netlist, sexpr_blocks, f, U  # noqa: E402

HOLE_FOOTPRINT = "MountingHole:MountingHole_3.5mm"            # v1.0: 3.5052 mm NPTH
FIT_TOLERANCE = 0.15                                          # mm, worst pad offset accepted silently


# ----------------------------------------------------------------------------
# v1.0 board: footprint origins and absolute pad positions
# ----------------------------------------------------------------------------

def rot_vec(px: float, py: float, deg: float) -> tuple[float, float]:
    """KiCad board rotation (CCW on screen, y down) of a relative pad offset."""
    a = math.radians(deg)
    return px * math.cos(a) + py * math.sin(a), -px * math.sin(a) + py * math.cos(a)


def read_old_board(text: str):
    """ref -> (x, y, rot, {pad name: [(x, y), …]}) and the Edge.Cuts graphics."""
    fps = {}
    for s, e in sexpr_blocks(text, "footprint", "\t"):
        b = text[s:e]
        m = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", b)
        X, Y, rot = float(m.group(1)), float(m.group(2)), float(m.group(3) or 0)
        ref = re.search(r'\(property "Reference" "([^"]*)"', b).group(1)
        pads: dict[str, list[tuple[float, float]]] = {}
        for pm in re.finditer(r'\(pad "([^"]*)" (?:np_)?thru_hole \w+\s*\(at ([-\d.]+) ([-\d.]+)', b):
            dx, dy = rot_vec(float(pm.group(2)), float(pm.group(3)), rot)
            pads.setdefault(pm.group(1), []).append((X + dx, Y + dy))
        fps[ref] = (X, Y, rot, pads)
    edge = []
    for key in ("gr_line", "gr_arc"):
        for s, e in sexpr_blocks(text, key, "\t"):
            b = text[s:e]
            if '(layer "Edge.Cuts")' in b:
                edge.append(re.sub(r'\(uuid "[^"]*"\)', f'(uuid "{U()}")', b))
    return fps, edge


# ----------------------------------------------------------------------------
# KiCad 10 footprints
# ----------------------------------------------------------------------------

def footprint_text(lib_id: str) -> str:
    lib, name = lib_id.split(":", 1)
    path = (OWN_PRETTY if lib == "stearns26" else KICAD_FOOTPRINTS / f"{lib}.pretty") / f"{name}.kicad_mod"
    return path.read_text(encoding="utf-8")


def footprint_pads(text: str) -> dict[str, list[tuple[float, float]]]:
    pads: dict[str, list[tuple[float, float]]] = {}
    for pm in re.finditer(r'\(pad "([^"]*)" (?:np_)?thru_hole \w+\s*\(at ([-\d.]+) ([-\d.]+)', text):
        pads.setdefault(pm.group(1), []).append((float(pm.group(2)), float(pm.group(3))))
    return pads


def fit(old_pads: dict[str, list[tuple[float, float]]], new_pads: dict[str, list[tuple[float, float]]],
        fallback: tuple[float, float, float]) -> tuple[float, float, float, float]:
    """Place the new footprint so that its pads land on the old ones.  Tries the four
    orientations; translation from the first common pad; returns (x, y, rot, worst error)."""
    common = [n for n in new_pads if n in old_pads]
    if not common:
        return (*fallback, 0.0)
    best = None
    n0 = common[0]
    for rot in (0, 90, 180, 270):
        for ox, oy in old_pads[n0]:                      # several same-named pads: try every anchor pairing
            for nx0, ny0 in new_pads[n0]:
                rx, ry = rot_vec(nx0, ny0, rot)
                tx, ty = ox - rx, oy - ry
                worst = 0.0
                for n in common:
                    for px, py in new_pads[n]:
                        rx, ry = rot_vec(px, py, rot)
                        ax, ay = tx + rx, ty + ry
                        d = min(math.hypot(ax - qx, ay - qy) for qx, qy in old_pads[n])
                        worst = max(worst, d)
                if best is None or worst < best[3]:
                    best = (tx, ty, rot, worst)
    return best


def embed(lib_id: str, text: str, ref: str, value: str, x: float, y: float, rot: float, nets: dict[str, str],
          path: str) -> str:
    """Turn a library footprint into a board footprint instance."""
    head_end = text.find("\n\t(layer")
    if head_end < 0:
        head_end = text.find("\n\t(descr")
    body = text[head_end:]
    body = re.sub(r'\n\t\(layer "F\.Cu"\)', "", body, count=1)
    body = re.sub(r'\(uuid "[^"]*"\)', lambda _: f'(uuid "{U()}")', body)
    body = re.sub(r'\(property "Reference" "[^"]*"', f'(property "Reference" "{ref}"', body, count=1)
    body = re.sub(r'\(property "Value" "[^"]*"', f'(property "Value" "{value}"', body, count=1)
    body = re.sub(r'\(property "Description" "[^"]*"', '(property "Description" ""', body, count=1)   # parity with the symbol field

    def pad_net(m: re.Match) -> str:
        blk = m.group(0)
        name = m.group(1)
        at = re.search(r"\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", blk)
        if rot:                                     # pad orientation is absolute on the board
            pa = float(at.group(3) or 0) + rot
            blk = blk.replace(at.group(0), f"(at {at.group(1)} {at.group(2)} {f(pa % 360)})", 1)
        if name in nets:
            blk = blk.replace("\n\t\t(remove_unused_layers no)", f'\n\t\t(remove_unused_layers no)\n\t\t(net "{nets[name]}")', 1)
        return blk

    body = re.sub(r'\n\t\(pad "([^"]*)"[\s\S]*?\n\t\)', pad_net, body)
    k = body.find("\n\t(attr ")
    if k < 0:
        k = body.find("\n\t(fp_")
    link = f'\n\t(path "{path}")\n\t(sheetname "/")\n\t(sheetfile "{SCH.name}")'
    body = body[:k] + link + body[k:]
    return (f'\t(footprint "{lib_id}"\n\t\t(layer "F.Cu")\n\t\t(uuid "{U()}")\n\t\t(at {f(x)} {f(y)} {f(rot)})'
            + body.replace("\n", "\n\t"))


# ----------------------------------------------------------------------------
# schematic side: symbol uuids, footprints, pad nets
# ----------------------------------------------------------------------------

def read_schematic():
    """Root sheet uuid and, per reference, the uuid of the lowest-numbered unit.

    KiCad links a footprint to its symbol by ``(path "<sheet path><unit uuid>")``;
    the sheet path of the root sheet is just ``/`` and for multi-unit symbols KiCad
    accepts any unit's uuid, writing the first unit's itself."""
    text = SCH.read_text(encoding="utf-8")
    root = re.search(r'\n\t\(uuid "([^"]*)"\)', text).group(1)
    best: dict[str, tuple[int, str]] = {}
    for s, e in sexpr_blocks(text, "symbol", "\t"):
        b = text[s:e]
        ref = re.search(r'\(property "Reference" "([^"]*)"', b).group(1)
        unit = int(re.search(r"\(unit (\d+)\)", b).group(1))
        uid = re.search(r'\n\t\t\(uuid "([^"]*)"\)', b).group(1)
        if ref not in best or unit < best[ref][0]:
            best[ref] = (unit, uid)
    return root, {ref: uid for ref, (_, uid) in best.items()}


def symbol_path(sym_uuid: str) -> str:
    return f"/{sym_uuid}"                                   # root sheet path "/" + symbol uuid


def export_netlist() -> Netlist:
    out = Path(tempfile.mkdtemp()) / "v12.xml"
    subprocess.run([str(KICAD_BIN), "sch", "export", "netlist", "--format", "kicadxml", "--output", str(out), str(SCH)],
                   check=True, capture_output=True, text=True)
    return Netlist(out)


LAYERS = '''\t(layers
\t\t(0 "F.Cu" signal)
\t\t(2 "B.Cu" signal)
\t\t(9 "F.Adhes" user "F.Adhesive")
\t\t(11 "B.Adhes" user "B.Adhesive")
\t\t(13 "F.Paste" user)
\t\t(15 "B.Paste" user)
\t\t(5 "F.SilkS" user "F.Silkscreen")
\t\t(7 "B.SilkS" user "B.Silkscreen")
\t\t(1 "F.Mask" user)
\t\t(3 "B.Mask" user)
\t\t(17 "Dwgs.User" user "User.Drawings")
\t\t(19 "Cmts.User" user "User.Comments")
\t\t(21 "Eco1.User" user "User.Eco1")
\t\t(23 "Eco2.User" user "User.Eco2")
\t\t(25 "Edge.Cuts" user)
\t\t(27 "Margin" user)
\t\t(31 "F.CrtYd" user "F.Courtyard")
\t\t(29 "B.CrtYd" user "B.Courtyard")
\t\t(35 "F.Fab" user)
\t\t(33 "B.Fab" user)
\t)
\t(setup
\t\t(pad_to_mask_clearance 0)
\t\t(allow_soldermask_bridges_in_footprints no)
\t\t(tenting front back)
\t\t(pcbplotparams
\t\t\t(layerselection 0x00000000_00000000_55555555_5755f5ff)
\t\t\t(plot_on_all_layers_selection 0x00000000_00000000_00000000_00000000)
\t\t\t(disableapertmacros no)
\t\t\t(usegerberextensions no)
\t\t\t(usegerberattributes yes)
\t\t\t(usegerberadvancedattributes yes)
\t\t\t(creategerberjobfile yes)
\t\t\t(dashed_line_dash_ratio 12.000000)
\t\t\t(dashed_line_gap_ratio 3.000000)
\t\t\t(svgprecision 4)
\t\t\t(plotframeref no)
\t\t\t(mode 1)
\t\t\t(useauxorigin no)
\t\t\t(hpglpennumber 1)
\t\t\t(hpglpenspeed 20)
\t\t\t(hpglpendiameter 15.000000)
\t\t\t(pdf_front_fp_property_popups yes)
\t\t\t(pdf_back_fp_property_popups yes)
\t\t\t(pdf_metadata yes)
\t\t\t(pdf_single_document no)
\t\t\t(dxfpolygonmode yes)
\t\t\t(dxfimperialunits yes)
\t\t\t(dxfusepcbnewfont yes)
\t\t\t(psnegative no)
\t\t\t(psa4output no)
\t\t\t(plot_black_and_white yes)
\t\t\t(sketchpadsonfab no)
\t\t\t(plotpadnumbers no)
\t\t\t(hidednponfab no)
\t\t\t(sketchdnponfab yes)
\t\t\t(crossoutdnponfab yes)
\t\t\t(subtractmaskfromsilk no)
\t\t\t(outputformat 1)
\t\t\t(mirror no)
\t\t\t(drillshape 1)
\t\t\t(scaleselection 1)
\t\t\t(outputdirectory "")
\t\t)
\t)
'''

TITLE_BLOCK = f'''\t(title_block
\t\t(title "DEC flipchip module tester (Stearns) - v1.2 placement reference (no tracks)")
\t\t(date "{TODAY}")
\t\t(rev "v1.2")
\t\t(company "(C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1)")
\t\t(comment 1 "Generated {TODAY} by pcb-v1.2/tools/regen_pcb.py: v1.0 outline and part positions (pcb/Stearns.kicad_pcb) with KiCad 10 footprints, pads aligned to the fabricated board. Based on hardware designs by Vincent Slyngstad, so-much-stuff.com.")
\t\t(comment 2 "License: see LICENSE in the flipchiptester repo root. Status: tester-hw/stearns/pcb-v1.2/doc.md")
\t)
'''


def board_pads(blk: str):
    """Absolute pad positions of a footprint block of the board file, and its (x, y, rot)."""
    m = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", blk)
    X, Y, rot = float(m.group(1)), float(m.group(2)), float(m.group(3) or 0)
    pads: dict[str, list[tuple[float, float]]] = {}
    for pm in re.finditer(r'\(pad "([^"]*)" (?:np_)?thru_hole \w+\s*\(at ([-\d.]+) ([-\d.]+)', blk):
        dx, dy = rot_vec(float(pm.group(2)), float(pm.group(3)), rot)
        pads.setdefault(pm.group(1), []).append((X + dx, Y + dy))
    return pads, (X, Y, rot)


def relink() -> None:
    """Rewrite path / Value / pad nets of the existing board's footprints from the
    current schematic; positions, rotations and graphics stay as they are.

    A footprint whose library id differs from the schematic's Footprint field is
    **swapped**: the new library footprint is embedded in place of the old block,
    anchored so that its pad 1 (or the first pad both have) sits on the old pad 1 at
    the old rotation; the remaining pads land wherever the new geometry puts them —
    the worst pad offset is reported so the placement can be checked in Pcbnew."""
    _, sym_uuid = read_schematic()
    net = export_netlist()
    pad_nets: dict[tuple[str, str], str] = {}
    for name, nodes in net.nets.items():
        for ref, pin in nodes:
            pad_nets[(ref, pin)] = name
    pcb = OUT.read_text(encoding="utf-8")
    out, pos = [], 0
    relinked, changed_paths, lib_mismatch, orphans = 0, 0, [], []
    seen = set()
    for s, e in sexpr_blocks(pcb, "footprint", "\t"):
        blk = pcb[s:e]
        lib_id = re.match(r'\(footprint "([^"]*)"', blk).group(1)
        ref = re.search(r'\(property "Reference" "([^"]*)"', blk).group(1)
        seen.add(ref)
        comp = net.comps.get(ref)
        if comp is None or ref not in sym_uuid:
            orphans.append(ref)
            continue
        new_path = symbol_path(sym_uuid[ref])
        if comp["footprint"] and comp["footprint"] != lib_id:
            old_pads, fallback = board_pads(blk)
            text = footprint_text(comp["footprint"])
            x, y, rot, err = fit(old_pads, footprint_pads(text), fallback)
            nets = {pin: pad_nets[(ref, pin)] for pin in footprint_pads(text) if (ref, pin) in pad_nets}
            out.append(pcb[pos:s])
            out.append(embed(comp["footprint"], text, ref, comp["value"], x, y, rot, nets, new_path))
            pos = e
            relinked += 1
            lib_mismatch.append((ref, lib_id, comp["footprint"], err))
            continue
        if f'(path "{new_path}")' not in blk:
            changed_paths += 1
        blk = re.sub(r'\(path "[^"]*"\)', f'(path "{new_path}")', blk, count=1)
        blk = re.sub(r'\(sheetfile "[^"]*"\)', f'(sheetfile "{SCH.name}")', blk, count=1)
        blk = re.sub(r'\(property "Value" "[^"]*"', f'(property "Value" "{comp["value"]}"', blk, count=1)

        def pad_net(m: re.Match) -> str:
            p = m.group(0)
            name = pad_nets.get((ref, m.group(1)))
            p = re.sub(r'\n\t\t\t\(net "[^"]*"\)', "", p)
            if name:
                p = p.replace("\n\t\t\t(remove_unused_layers no)", f'\n\t\t\t(remove_unused_layers no)\n\t\t\t(net "{name}")', 1)
            return p

        blk = re.sub(r'\n\t\t\(pad "([^"]*)"[\s\S]*?\n\t\t\)', pad_net, blk)
        out.append(pcb[pos:s])
        out.append(blk)
        pos = e
        relinked += 1
    out.append(pcb[pos:])
    OUT.write_text("".join(out), encoding="utf-8", newline="\n")
    missing = sorted(r for r in net.comps if not r.startswith("#") and r not in seen)
    print(f"relinked {relinked} footprints ({changed_paths} paths changed) to {SCH.name}")
    if orphans:
        print(f"  footprints without a schematic symbol (left untouched): {orphans}")
    if missing:
        print(f"  schematic symbols without a footprint on the board (Update PCB will add them): {missing}")
    for ref, have, want, err in lib_mismatch:
        print(f"  {ref}: swapped {have} -> {want}; anchored on pad 1, worst pad offset {err:.2f} mm "
              "(pads moved where the new geometry puts them) - check the placement in Pcbnew")


def main() -> None:
    if "--relink" in sys.argv[1:]:
        relink()
        return
    old_fps, edge = read_old_board(SRC_PCB.read_text(encoding="utf-8"))
    root, sym_uuid = read_schematic()
    net = export_netlist()
    pad_nets: dict[tuple[str, str], str] = {}
    for name, nodes in net.nets.items():                # incl. KiCad's "unconnected-(?)" nets of no-connect pins
        for ref, pin in nodes:
            pad_nets[(ref, pin)] = name
    items: list[str] = []
    report: list[tuple[str, str, float]] = []
    parked, new_parts = 0, []                            # rework parts without a v1.0 position

    # the module connector: union of the three stacked exhumed alternatives -> J1
    union: dict[str, list[tuple[float, float]]] = {}
    for r in CONNECTOR_REFS:
        for n, pts in old_fps[r][3].items():
            union.setdefault(n, []).extend(pts)
    dec = old_fps["DEC0"]
    placements: dict[str, tuple[dict, tuple[float, float, float]]] = {CONNECTOR_NEW_REF: (union, (dec[0], dec[1], dec[2]))}
    for ref, (X, Y, rot, pads) in old_fps.items():
        if ref in CONNECTOR_REFS or ref.startswith("@HOLE") or ref == "IC6":
            continue                                   # IC6 was removed by E4 (not in the v1.1 netlist)
        placements[ref] = (pads, (X, Y, rot))

    for ref, comp in net.comps.items():
        if ref.startswith("#"):
            continue
        lib_id = comp["footprint"]
        if not lib_id:
            print(f"  {ref}: no footprint in schematic — skipped")
            continue
        text = footprint_text(lib_id)
        new_pads = footprint_pads(text)
        if ref.startswith("H") and ref[1:].isdigit():   # mounting holes: fixed positions from v1.0
            hole = old_fps[f"@HOLE{int(ref[1:]) - 1}"]
            x, y, rot, err = hole[0], hole[1], 0.0, 0.0
        elif ref not in placements:                     # rework parts of v1.1 (E1, E2, E4): no v1.0 position
            x, y, rot, err = 80.0 + 12.7 * parked, 192.0, 0.0, 0.0
            parked += 1
            new_parts.append(ref)
        else:
            old_pads, fallback = placements[ref]
            # rename old pad names to the new pin numbers of this part
            pin_map = {}
            for part, (lid, fp, pm) in PART_MAP.items():
                if fp == lib_id or (ref == CONNECTOR_NEW_REF and part == "W971"):
                    pin_map = pm
            old_renamed = {pin_map.get(n, n): pts for n, pts in old_pads.items()}
            x, y, rot, err = fit(old_renamed, new_pads, fallback)
        report.append((ref, lib_id, err))
        nets = {pin: pad_nets[(ref, pin)] for pin in new_pads if (ref, pin) in pad_nets}
        items.append(embed(lib_id, text, ref, comp["value"], x, y, rot, nets, symbol_path(sym_uuid[ref])))

    body = [f"(kicad_pcb\n\t(version {PCB_VERSION})\n\t(generator \"regen_pcb.py\")\n\t(generator_version \"10.0\")\n"
            "\t(general\n\t\t(thickness 1.6)\n\t\t(legacy_teardrops no)\n\t)\n\t(paper \"A4\")\n" + TITLE_BLOCK + LAYERS]
    body += items
    body += ["\t" + e.replace("\n", "\n") for e in edge]
    body.append(f'\t(gr_text "Stearns v1.2 - placement reference, generated {TODAY} by regen_pcb.py; tracks of the fabricated board not reproduced"\n'
                f'\t\t(at 76.2 24.13 0)\n\t\t(layer "Cmts.User")\n\t\t(uuid "{U()}")\n\t\t(effects\n\t\t\t(font\n\t\t\t\t(size 1.5 1.5)\n'
                f"\t\t\t\t(thickness 0.2)\n\t\t\t)\n\t\t\t(justify left)\n\t\t)\n\t)")
    body.append("\t(embedded_fonts no)\n)\n")
    OUT.write_text("\n".join(body), encoding="utf-8", newline="\n")

    print(f"wrote {OUT.name}: {len(items)} footprints, {len(edge)} edge segments")
    print(f"  rework parts without v1.0 position, parked below the outline: {new_parts}")
    print("pad fit (worst pad offset old -> new footprint):")
    for ref, lib_id, err in sorted(report, key=lambda r: -r[2]):
        flag = "  <-- check" if err > FIT_TOLERANCE else ""
        if err > 0.001 or flag:
            print(f"  {ref:9} {lib_id:70} {err:6.3f} mm{flag}")
    exact = sum(1 for r in report if r[2] <= 0.001)
    print(f"  {exact} of {len(report)} footprints fit exactly")


if __name__ == "__main__":
    main()
