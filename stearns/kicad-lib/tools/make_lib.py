#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-23; change history: git.
"""make_lib.py — emit the own KiCad-native parts of the stearns26 library (ECO E15).

The Stearns tester needs three parts that KiCad 10's standard library does
not have (tester-hw/stearns/pcb/eco.md E15, mapping table):

* the DEC flipchip module connector — two 18-position dual-sided card-edge
  connectors ("A" and "B", 72 fingers ``AA1``…``BV2``), with **three
  alternative hole patterns** (DEC H807, ECS 2418, EDAC 346-36) that Vince
  placed as three stacked footprints; here they become *one* footprint with
  up to three same-numbered pads per finger (KiCad connects pads of equal
  number);
* the TE MTA-156 6-position power connector (3.96 mm pitch) — the as-built
  POWER connector of v1.0/v1.1; since 2026-11-24 unused (POWER0 is a Reichelt
  AKL 059-06 screw terminal from the KiCad library), kept as geometry record;
* the C&K 7101/7109 toggle switch with the V3 mounting bracket — three
  switch pins plus eight bracket pads, which Vince's Eagle board grounds.
  The same three pads (4.699 mm pitch) take an MTS-102-class miniature
  toggle with solder lugs (4.7 mm), e.g. Reichelt GOOBAY 10020 "KNX-1"
  (JH 2026-11-24); the bracket pads then stay empty.

The *geometry* (pad positions, drills, silkscreen outlines) is taken from
the Eagle-exhumed footprints in ``pcb-v1.1/Stearns.pretty`` — they are the
measured truth of the fabricated board; everything else (file format,
layers, line widths, courtyards, symbol drawing, pin types) is written
fresh by KiCad 10 conventions.  The symbols are own drawings; the SPDT
switch symbol copies KiCad's ``Switch:SW_SPDT`` and adds the bracket pin.

Outputs (overwritten on every run — never edit them by hand, edit this
tool):

    tester-hw/stearns/kicad-lib/stearns26.kicad_sym
    tester-hw/stearns/kicad-lib/stearns26.pretty/DEC_FlipChip_2x36_H807-ECS-EDAC.kicad_mod
    tester-hw/stearns/kicad-lib/stearns26.pretty/TE_MTA-156_1x06_P3.96mm.kicad_mod
    tester-hw/stearns/kicad-lib/stearns26.pretty/SW_Toggle_CK_7101_V3_Bracket.kicad_mod

``pcb-v1.2`` references this directory directly (``${KIPRJMOD}/../kicad-lib/``).
``pcb-v2`` is published stand-alone and carries a frozen copy in
``tester-hw/stearns/pcb-v2/stearns26-lib/`` (the .kicad_sym and the two
footprints it uses, not the MTA) — after re-running this tool, copy the
changed outputs there as well (see ``pcb-v2/README.md``).

Usage:  python make_lib.py   (no arguments; paths are relative to this file)
"""

from __future__ import annotations

import datetime as _dt
import re
import uuid
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIB_DIR = HERE.parent                                   # tester-hw/stearns/kicad-lib
STEARNS26 = LIB_DIR.parent                              # tester-hw/stearns/
EXHUMED = STEARNS26 / "pcb-v1.1" / "Stearns.pretty"     # geometry source
KICAD_SYMBOLS = Path(r"C:\Program Files\KiCad\10.0\share\kicad\symbols")

TODAY = _dt.date.today().isoformat()
PROVENANCE = (f"Generated {TODAY} by tester-hw/stearns/kicad-lib/tools/make_lib.py; geometry from "
              "Vince Slyngstad's Eagle footprints (so-much-stuff.com), redrawn by KiCad 10 "
              "conventions. (C) Joerg Hoppe, generated with AI assistance (GitHub Copilot, "
              "Claude Fable 5.1). License: see LICENSE in the flipchiptester repo root.")

# KiCad 10.0 file format versions (read from the 10.0.8 installation's own files)
SYM_LIB_VERSION = 20251024
FP_VERSION = 20260206


def U() -> str:
    return str(uuid.uuid4())


def f(x: float) -> str:
    """KiCad-style number: no trailing zeros, no '-0'."""
    s = f"{x:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("", "-0") else s


# ----------------------------------------------------------------------------
# S-expression helpers (string level — enough for footprints and symbols)
# ----------------------------------------------------------------------------

def sexpr_blocks(text: str, key: str, indent: str) -> list[tuple[int, int]]:
    """(start, end) of every ``(key …)`` block that starts a line at *indent*."""
    out = []
    i = 0
    pat = "\n" + indent + "(" + key
    while True:
        i = text.find(pat, i)
        if i < 0:
            return out
        start = i + 1 + len(indent)
        depth = 0
        j = start
        in_str = False
        while True:
            c = text[j]
            if c == '"' and text[j - 1] != "\\":
                in_str = not in_str
            elif not in_str:
                if c == "(":
                    depth += 1
                elif c == ")":
                    depth -= 1
                    if depth == 0:
                        break
            j += 1
        out.append((start, j + 1))
        i = j


def exhumed_pads(name: str) -> list[tuple[str, float, float, float, float]]:
    """(pad name, x, y, size, drill) of every pad of an exhumed footprint."""
    text = (EXHUMED / f"{name}.kicad_mod").read_text(encoding="utf-8")
    pads = re.findall(
        r'\(pad "([^"]*)" thru_hole \w+\s*\(at ([-\d.]+) ([-\d.]+)[^)]*\)\s*'
        r"\(size ([-\d.]+) [-\d.]+\)\s*\(drill ([-\d.]+)\)", text)
    return [(n, float(x), float(y), float(s), float(d)) for n, x, y, s, d in pads]


def exhumed_graphics(name: str, layers: tuple[str, ...]) -> list[str]:
    """fp_line / fp_arc items of an exhumed footprint on *layers*, re-emitted
    with KiCad 10 line widths and fresh UUIDs (geometry unchanged)."""
    text = (EXHUMED / f"{name}.kicad_mod").read_text(encoding="utf-8")
    width = {"F.SilkS": 0.12, "B.SilkS": 0.12, "F.Fab": 0.1, "B.Fab": 0.1}
    out = []
    for kind in ("fp_line", "fp_arc"):
        for s, e in sexpr_blocks(text, kind, "\t"):
            b = text[s:e]
            layer = re.search(r'\(layer "([^"]+)"', b).group(1)
            if layer not in layers:
                continue
            start = re.search(r"\(start ([-\d.]+) ([-\d.]+)\)", b).groups()
            end = re.search(r"\(end ([-\d.]+) ([-\d.]+)\)", b).groups()
            mid = re.search(r"\(mid ([-\d.]+) ([-\d.]+)\)", b)
            geo = f"\t\t(start {start[0]} {start[1]})\n"
            if mid:
                geo += f"\t\t(mid {mid.group(1)} {mid.group(2)})\n"
            geo += f"\t\t(end {end[0]} {end[1]})\n"
            out.append(f"\t({kind}\n{geo}\t\t(stroke\n\t\t\t(width {width[layer]})\n\t\t\t(type solid)\n\t\t)\n"
                       f"\t\t(layer \"{layer}\")\n\t\t(uuid \"{U()}\")\n\t)")
    return out


def exhumed_texts(name: str, layer: str) -> list[str]:
    """User texts (e.g. finger names on the solder side) of an exhumed footprint."""
    text = (EXHUMED / f"{name}.kicad_mod").read_text(encoding="utf-8")
    out = []
    for s, e in sexpr_blocks(text, "fp_text", "\t"):
        b = text[s:e]
        if f'(layer "{layer}")' not in b:
            continue
        m = re.match(r'\(fp_text user "([^"]*)"\s*\(at ([-\d.]+) ([-\d.]+) ([-\d.]+)\)', b)
        mirror = " mirror" if "mirror" in b else ""
        just = re.search(r"\(justify ([a-z ]+?)(?: mirror)?\)", b)
        just = f"\n\t\t\t(justify {just.group(1)}{mirror})" if just else (f"\n\t\t\t(justify{mirror})" if mirror else "")
        out.append(f'\t(fp_text user "{m.group(1)}"\n\t\t(at {m.group(2)} {m.group(3)} {m.group(4)})\n\t\t(unlocked yes)\n'
                   f'\t\t(layer "{layer}")\n\t\t(uuid "{U()}")\n\t\t(effects\n\t\t\t(font\n\t\t\t\t(size 1 1)\n'
                   f'\t\t\t\t(thickness 0.15)\n\t\t\t){just}\n\t\t)\n\t)')
    return out


# ----------------------------------------------------------------------------
# Footprint emitter
# ----------------------------------------------------------------------------

def fp_property(name: str, value: str, x: float, y: float, layer: str, hide: bool = False) -> str:
    h = "\n\t\t(hide yes)" if hide else ""
    return (f'\t(property "{name}" "{value}"\n\t\t(at {f(x)} {f(y)} 0)\n\t\t(layer "{layer}"){h}\n'
            f'\t\t(uuid "{U()}")\n\t\t(effects\n\t\t\t(font\n\t\t\t\t(size 1 1)\n\t\t\t\t(thickness 0.15)\n\t\t\t)\n\t\t)\n\t)')


def fp_pad(number: str, x: float, y: float, size: float, drill: float, square: bool = False) -> str:
    shape = "rect" if square else "circle"
    return (f'\t(pad "{number}" thru_hole {shape}\n\t\t(at {f(x)} {f(y)})\n\t\t(size {f(size)} {f(size)})\n'
            f'\t\t(drill {f(drill)})\n\t\t(layers "*.Cu" "*.Mask")\n\t\t(remove_unused_layers no)\n\t\t(uuid "{U()}")\n\t)')


def fp_rect(x1: float, y1: float, x2: float, y2: float, layer: str, width: float) -> str:
    return (f"\t(fp_rect\n\t\t(start {f(x1)} {f(y1)})\n\t\t(end {f(x2)} {f(y2)})\n\t\t(stroke\n\t\t\t(width {width})\n"
            f"\t\t\t(type solid)\n\t\t)\n\t\t(fill no)\n\t\t(layer \"{layer}\")\n\t\t(uuid \"{U()}\")\n\t)")


def footprint(name: str, descr: str, tags: str, items: list[str], bbox: tuple[float, float, float, float],
              ref_y: float) -> str:
    """Assemble a KiCad 10 THT footprint: properties, graphics/pads, courtyard
    (bbox + 0.25 mm) and the Value text on F.Fab."""
    x1, y1, x2, y2 = bbox
    body = [f'(footprint "{name}"', f"\t(version {FP_VERSION})", '\t(generator "make_lib.py")',
            '\t(generator_version "10.0")', '\t(layer "F.Cu")', f'\t(descr "{descr} {PROVENANCE}")',
            f'\t(tags "{tags}")',
            fp_property("Reference", "REF**", 0, ref_y, "F.SilkS"),
            fp_property("Value", name, 0, -ref_y, "F.Fab"),
            fp_property("Datasheet", "", 0, 0, "F.Fab", hide=True),
            fp_property("Description", descr, 0, 0, "F.Fab", hide=True),
            "\t(attr through_hole)", "\t(duplicate_pad_numbers_are_jumpers no)",
            fp_rect(x1 - 0.25, y1 - 0.25, x2 + 0.25, y2 + 0.25, "F.CrtYd", 0.05)]
    body += items
    body.append("\t(embedded_fonts no)")
    body.append(")")
    return "\n".join(body) + "\n"


def make_dec_connector() -> str:
    """Union of the three exhumed connector footprints (same-named pads, deduplicated)."""
    pads: dict[tuple[str, float, float], tuple[float, float]] = {}
    for src in ("H807-2", "ECS2418-2", "EDAC346-36-2"):
        for n, x, y, s, d in exhumed_pads(src):
            pads[(n, round(x, 4), round(y, 4))] = (s, d)
    items = [fp_pad(n, x, y, s, d) for (n, x, y), (s, d) in sorted(pads.items(), key=lambda k: (k[0][2], k[0][1]))]
    # silkscreen body outline + the finger names Vince printed on the solder side
    items += exhumed_graphics("H807-2", ("F.SilkS",))
    items += exhumed_texts("H807-2", "B.SilkS")
    ys = [k[2] for k in pads]
    bbox = (-6.35, min(ys) - 6.35, 6.35, max(ys) + 6.35)
    return footprint(
        "DEC_FlipChip_2x36_H807-ECS-EDAC",
        "DEC flipchip module connector: two 18-position dual-sided card-edge connectors A and B, "
        "72 fingers AA1..BV2, pitch 3.175 mm; three alternative hole patterns (DEC H807, ECS 2418, "
        "EDAC 346-36) as same-numbered pads.",
        "DEC flipchip card edge connector H807 ECS2418 EDAC346", items, bbox, ref_y=min(ys) - 3.5)


def make_mta156() -> str:
    """TE MTA-156 1x06: pad 1 at the origin, pads along +x (KiCad convention; the exhumed
    footprint had pin 1 at +x and the row centred — same pitch, drill and pad size)."""
    src = sorted(exhumed_pads("1X6MTA"), key=lambda p: int(p[0]))
    pitch = abs(src[0][1] - src[1][1])
    size, drill = src[0][3], src[0][4]
    items = [fp_pad(str(i + 1), i * pitch, 0, size, drill, square=(i == 0)) for i in range(6)]
    half_w = 2.9
    x1, x2 = -half_w, 5 * pitch + half_w
    items.append(fp_rect(x1, -3.2, x2, 3.2, "F.SilkS", 0.12))
    items.append(fp_rect(x1 + 0.1, -3.1, x2 - 0.1, 3.1, "F.Fab", 0.1))
    return footprint(
        "TE_MTA-156_1x06_P3.96mm", f"TE Connectivity MTA-156 header, 1x06, pitch {f(pitch)} mm, through hole; "
        "POWER connector of the Stearns tester.", "TE MTA-156 connector 3.96mm 1x06", items,
        (x1, -3.2, x2, 3.2), ref_y=-4.5)


def make_toggle_switch() -> str:
    """C&K 7101/7109 toggle, V3 bracket: switch pins 1-3 at the exhumed positions, the eight
    bracket holes as pads numbered MP (one symbol pin, grounded on the board)."""
    src = exhumed_pads("7109MD9V3")
    items = []
    for n, x, y, s, d in src:
        number = "MP" if n.startswith("NC@") else n
        items.append(fp_pad(number, x, y, s, d, square=(n == "1")))
    items += exhumed_graphics("7109MD9V3", ("F.SilkS", "F.Fab"))
    return footprint(
        "SW_Toggle_CK_7101_V3_Bracket", "C&K 7101/7109 series toggle switch, PCB pins, with V3 right-angle "
        "mounting bracket (8 bracket pads = pad MP). UUT power switch of the Stearns tester.",
        "toggle switch C&K 7101 7109 bracket", items, (-4.7625, -10.9, 4.7625, 10.9), ref_y=-12.5)


# ----------------------------------------------------------------------------
# Symbol library
# ----------------------------------------------------------------------------

def sym_property(name: str, value: str, x: float, y: float, hide: bool = False, size: float = 1.27) -> str:
    h = "\n\t\t\t(hide yes)" if hide else ""
    return (f'\t\t(property "{name}" "{value}"\n\t\t\t(at {f(x)} {f(y)} 0)\n\t\t\t(show_name no)\n'
            f'\t\t\t(do_not_autoplace no){h}\n\t\t\t(effects\n\t\t\t\t(font\n\t\t\t\t\t(size {f(size)} {f(size)})\n\t\t\t\t)\n\t\t\t)\n\t\t)')


def sym_pin(ptype: str, x: float, y: float, rot: int, length: float, name: str, number: str) -> str:
    return (f'\t\t\t(pin {ptype} line\n\t\t\t\t(at {f(x)} {f(y)} {rot})\n\t\t\t\t(length {f(length)})\n'
            f'\t\t\t\t(name "{name}"\n\t\t\t\t\t(effects\n\t\t\t\t\t\t(font\n\t\t\t\t\t\t\t(size 1.27 1.27)\n\t\t\t\t\t\t)\n\t\t\t\t\t)\n\t\t\t\t)\n'
            f'\t\t\t\t(number "{number}"\n\t\t\t\t\t(effects\n\t\t\t\t\t\t(font\n\t\t\t\t\t\t\t(size 1.27 1.27)\n\t\t\t\t\t\t)\n\t\t\t\t\t)\n\t\t\t\t)\n\t\t\t)')


def sym_rect(x1: float, y1: float, x2: float, y2: float) -> str:
    return (f"\t\t\t(rectangle\n\t\t\t\t(start {f(x1)} {f(y1)})\n\t\t\t\t(end {f(x2)} {f(y2)})\n\t\t\t\t(stroke\n"
            f"\t\t\t\t\t(width 0.254)\n\t\t\t\t\t(type default)\n\t\t\t\t)\n\t\t\t\t(fill\n\t\t\t\t\t(type background)\n\t\t\t\t)\n\t\t\t)")


def sym_text(text: str, x: float, y: float) -> str:
    return (f'\t\t\t(text "{text}"\n\t\t\t\t(at {f(x)} {f(y)} 0)\n\t\t\t\t(effects\n\t\t\t\t\t(font\n'
            f"\t\t\t\t\t\t(size 1.27 1.27)\n\t\t\t\t\t)\n\t\t\t\t)\n\t\t\t)")


DEC_ROWS = "ABCDEFHJKLMNPRSTUV"          # 18 DEC row letters (no G, I, O, Q)


def make_dec_symbol() -> str:
    """Two units (A and B connector), each 18 rows: ``xN1`` pins on the left, ``xN2`` on the
    right, top row = A.  Pin numbers are the DEC finger names, so the netlist reads
    ``AA1``…``BV2`` directly (matches the footprint pad names)."""
    name = "DEC_FlipChip_2x36"
    rows = len(DEC_ROWS)
    top = (rows - 1) * 2.54 / 2                  # centre the pin column on y = 0
    half_w = 10.16
    units = []
    for unit, side in ((1, "A"), (2, "B")):
        pins = []
        for r, letter in enumerate(DEC_ROWS):
            y = top - r * 2.54
            pins.append(sym_pin("passive", -half_w - 2.54, y, 0, 2.54, f"{side}{letter}1", f"{side}{letter}1"))
            pins.append(sym_pin("passive", half_w + 2.54, y, 180, 2.54, f"{side}{letter}2", f"{side}{letter}2"))
        units.append(f'\t\t(symbol "{name}_{unit}_1"\n' + sym_rect(-half_w, top + 2.54, half_w, -top - 2.54) + "\n"
                     + sym_text(f"connector {side}", 0, top + 1.27) + "\n" + "\n".join(pins) + "\n\t\t)")
    props = [sym_property("Reference", "J", 0, top + 5.08), sym_property("Value", name, 0, -top - 5.08),
             sym_property("Footprint", "stearns26:DEC_FlipChip_2x36_H807-ECS-EDAC", 0, 0, hide=True),
             sym_property("Datasheet", "", 0, 0, hide=True),
             sym_property("Description", "DEC flipchip module connector, 2 x 18 positions dual-sided "
                          "(72 fingers AA1..BV2); unit A = connector A, unit B = connector B", 0, 0, hide=True),
             sym_property("ki_keywords", "DEC flipchip card edge connector", 0, 0, hide=True),
             sym_property("ki_fp_filters", "DEC_FlipChip*", 0, 0, hide=True)]
    return (f'\t(symbol "{name}"\n\t\t(pin_numbers\n\t\t\t(hide yes)\n\t\t)\n\t\t(pin_names\n\t\t\t(offset 1.016)\n\t\t)\n\t\t(exclude_from_sim yes)\n'
            "\t\t(in_bom yes)\n\t\t(on_board yes)\n\t\t(in_pos_files yes)\n\t\t(duplicate_pin_numbers_are_jumpers no)\n"
            + "\n".join(props) + "\n" + "\n".join(units) + "\n\t\t(embedded_fonts no)\n\t)")


def make_spdt_bracket_symbol() -> str:
    """``Switch:SW_SPDT`` from the KiCad 10 library, renamed, plus a bracket pin ``MP``
    (passive, bottom) so that the eight bracket pads can be put on a net (GND)."""
    text = (KICAD_SYMBOLS / "Switch.kicad_sym").read_text(encoding="utf-8")
    i = text.find('\n\t(symbol "SW_SPDT"')
    j = text.find('\n\t(symbol "', i + 10)
    b = text[i + 1:j]
    b = b.replace('(symbol "SW_SPDT"', '(symbol "SW_SPDT_Bracket"').replace('"SW_SPDT_0_1"', '"SW_SPDT_Bracket_0_1"') \
         .replace('"SW_SPDT_1_1"', '"SW_SPDT_Bracket_1_1"').replace('(property "Value" "SW_SPDT"', '(property "Value" "SW_SPDT_Bracket"')
    b = re.sub(r'\(property "Description" "[^"]*"', '(property "Description" "Switch, single pole double throw, '
               'with metal mounting bracket on pin MP (C&K 7101/7109 + V3 bracket)"', b)
    b = re.sub(r'\(property "Footprint" ""', '(property "Footprint" "stearns26:SW_Toggle_CK_7101_V3_Bracket"', b)
    mp = sym_pin("passive", 0, -7.62, 90, 2.54, "MP", "MP")
    k = b.rfind("\t\t)")                                     # close of the last unit block (…_1_1)
    b = b[:k] + mp + "\n" + b[k:]
    return b


def make_symbol_lib() -> str:
    return (f"(kicad_symbol_lib\n\t(version {SYM_LIB_VERSION})\n\t(generator \"make_lib.py\")\n"
            f'\t(generator_version "10.0")\n'
            + make_dec_symbol() + "\n" + make_spdt_bracket_symbol() + "\n)\n")


def main() -> None:
    pretty = LIB_DIR / "stearns26.pretty"
    pretty.mkdir(exist_ok=True)
    outputs = {
        pretty / "DEC_FlipChip_2x36_H807-ECS-EDAC.kicad_mod": make_dec_connector(),
        pretty / "TE_MTA-156_1x06_P3.96mm.kicad_mod": make_mta156(),
        pretty / "SW_Toggle_CK_7101_V3_Bracket.kicad_mod": make_toggle_switch(),
        LIB_DIR / "stearns26.kicad_sym": make_symbol_lib(),
    }
    for path, text in outputs.items():
        path.write_text(text, encoding="utf-8", newline="\n")
        print(f"wrote {path.relative_to(STEARNS26)}  ({len(text)} bytes)")


if __name__ == "__main__":
    main()
