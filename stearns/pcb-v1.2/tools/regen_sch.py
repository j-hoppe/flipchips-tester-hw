#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-23; change history: git.
"""regen_sch.py — regenerate the Stearns schematic with KiCad 10 library parts (ECO E15).

Purpose
-------
The v1.1 schematic (``pcb-v1.1/Stearns-v1.1.kicad_sch``) is built from
Eagle-exhumer symbols.  Swapping them one by one in Eeschema would mean
re-wiring ~500 pin ends by hand, because the KiCad symbols have different
pin geometry.  This tool instead **re-draws the schematic from the v1.1
netlist**: every component is placed with its KiCad 10 standard-library
symbol (or an own part from ``tester-hw/stearns/kicad-lib``), every pin gets a short
stub wire and a net label (power nets get power symbols), unconnected pins
get no-connect flags.  Connectivity is carried by labels, so the drawing can
be tidied by hand afterwards without breaking anything.

Verification is built in: after writing the schematic the tool exports its
netlist with ``kicad-cli`` and compares every net's node set with the v1.1
netlist (after applying the same reference/pin renames).  The only allowed
differences are the documented import defects of eco.md E15.

The mapping tables below *are* the E15 mapping of ``tester-hw/stearns/pcb/eco.md``;
keep both in sync.

Usage
-----
    python regen_sch.py            # writes ../Stearns-v1.2.kicad_sch (+ .kicad_pro, lib tables) and verifies
    python regen_sch.py --no-verify
    python regen_sch.py --verify-only   # after hand edits: netlist diff of the existing v1.2 schematic vs. v1.1

Requires KiCad 10.x installed (``kicad-cli`` and the standard symbol libraries).
"""

from __future__ import annotations

import argparse
import datetime as _dt
import json
import re
import subprocess
import sys
import tempfile
import uuid
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent                                   # tester-hw/stearns/pcb-v1.2
STEARNS26 = PROJECT.parent
SRC_SCH = STEARNS26 / "pcb-v1.1" / "Stearns-v1.1.kicad_sch"
SRC_PRO = STEARNS26 / "pcb-v1.1" / "Stearns-v1.1.kicad_pro"
OWN_LIB = STEARNS26 / "kicad-lib" / "stearns26.kicad_sym"
KICAD_BIN = Path(r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe")
KICAD_SYMBOLS = Path(r"C:\Program Files\KiCad\10.0\share\kicad\symbols")
PROJECT_NAME = "Stearns-v1.2"
TODAY = _dt.date.today().isoformat()

# KiCad 10.0 schematic file format (read from the 10.0.8 demo files)
SCH_VERSION = 20260306

# ----------------------------------------------------------------------------
# E15 mapping: exhumed part name -> (KiCad symbol, footprint, old-pin -> new-pin)
# ----------------------------------------------------------------------------

IDENT = {}
PART_MAP: dict[str, tuple[str, str, dict[str, str]]] = {
    "R-US_0207/10":     ("Device:R", "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal", IDENT),
    "R":                ("Device:R", "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal", IDENT),
    "C-US050-025X075":  ("Device:C", "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm", IDENT),
    "C":                ("Device:C", "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm", IDENT),
    "CPOL-USE5-8.5":    ("Device:C_Polarized", "Capacitor_THT:CP_Radial_D8.0mm_P5.00mm", {"+": "1", "-": "2"}),
    "1N4004":           ("Diode:1N4001", "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal", {"C": "1", "A": "2"}),
    "LED5MM":           ("Device:LED", "LED_THT:LED_D5.0mm", {"K": "1", "A": "2"}),
    "MCP23S17SP":       ("Interface_Expansion:MCP23S17x-x-SP", "Package_DIP:DIP-28_W7.62mm", IDENT),
    "PINHD-1X1":        ("Connector_Generic:Conn_01x01", "Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical", IDENT),
    "PINHD-2X18":       ("Connector_Generic:Conn_02x18_Odd_Even", "Connector_PinHeader_2.54mm:PinHeader_2x18_P2.54mm_Vertical", IDENT),
    "MA13-2":           ("Connector_Generic:Conn_02x13_Odd_Even", "Connector_PinHeader_2.54mm:PinHeader_2x13_P2.54mm_Vertical", IDENT),
    "MTA06-156":        ("Connector_Generic:Conn_01x06", "stearns26:TE_MTA-156_1x06_P3.96mm", IDENT),
    "710X":             ("stearns26:SW_SPDT_Bracket", "stearns26:SW_Toggle_CK_7101_V3_Bracket", IDENT),
    "W971":             ("stearns26:DEC_FlipChip_2x36", "stearns26:DEC_FlipChip_2x36_H807-ECS-EDAC", IDENT),
}
# the three stacked connector alternatives become one part
CONNECTOR_REFS = {"DEC0": "W971", "ECS0": "W971ECS", "EDAC0": "W971EDAC"}
CONNECTOR_NEW_REF = "J1"

POWER_NETS = ("GND", "VCC", "VDD", "VPP")

# names for nets the v1.1 schematic left unnamed (KiCad auto names)
AUTO_NET_NAMES = {
    "Net-(D1-PadC)": "D1D2",
    "Net-(IC3-GPA2)": "VPP_SENSE_B",            # eco.md E1 (not a finger channel; was wrongly "BA2J" until 2026-11-24)
    "Net-(GREEN0-C)": "GREEN0_K", "Net-(PWR0-C)": "PWR0_K", "Net-(RED1-C)": "RED1_K",
    "Net-(RED2-C)": "RED2_K", "Net-(UUT_PWR0-C)": "UUT_PWR0_K", "Net-(YELLOW0-C)": "YELLOW0_K",
    "Net-(LOADHI1-Pad1)": "LOADHI1_R", "Net-(LOADHI3-Pad1)": "LOADHI3_R",
    "Net-(LOADL1-Pad1)": "LOADL1_R", "Net-(LOADL3-Pad1)": "LOADL3_R",
}

# labelled v1.1 nets that get a new name (eco.md E1 § Net names: the VPP-sense nets are no finger channels)
NET_RENAMES = {"AA2J": "VPP_SENSE_A"}

# documented import defects (eco.md E15) applied on top of the v1.1 netlist
FIXES = [
    ("R24", "1", "SO-E"),        # E4 divider top end: label read SO-D in v1.1
    ("UUT0", "MP", "GND"),       # switch bracket pads, grounded on Vince's board
]

# ----------------------------------------------------------------------------
# helpers
# ----------------------------------------------------------------------------


def U() -> str:
    return str(uuid.uuid4())


def f(x: float) -> str:
    s = f"{x:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("", "-0") else s


def sexpr_blocks(text: str, key: str, indent: str) -> list[tuple[int, int]]:
    """(start, end) of each ``(key …)`` block beginning a line at *indent*."""
    out, i, pat = [], 0, "\n" + indent + "(" + key
    while True:
        i = text.find(pat, i)
        if i < 0:
            return out
        start, depth, j, in_str = i + 1 + len(indent), 0, i + 1 + len(indent), False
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


def run_kicad_cli(*args: str) -> None:
    subprocess.run([str(KICAD_BIN), *args], check=True, capture_output=True, text=True)


def export_netlist(sch: Path) -> Path:
    out = Path(tempfile.mkdtemp()) / (sch.stem + ".xml")
    run_kicad_cli("sch", "export", "netlist", "--format", "kicadxml", "--output", str(out), str(sch))
    return out


# ----------------------------------------------------------------------------
# netlist model
# ----------------------------------------------------------------------------

class Netlist:
    """Components and nets of a kicadxml netlist export.

    DNP symbols (``<property name="dnp"/>``) are dropped together with their
    nodes: they are not on the board, and the v1.1 schematic marks removed
    rework parts DNP instead of deleting them (its README rule)."""

    def __init__(self, xml_path: Path):
        root = ET.parse(xml_path).getroot()
        self.comps: dict[str, dict] = {}
        self.dnp: set[str] = set()
        for c in root.find("components"):
            if c.find("property[@name='dnp']") is not None:
                self.dnp.add(c.get("ref"))
                continue
            self.comps[c.get("ref")] = {
                "value": c.findtext("value") or "",
                "part": c.find("libsource").get("part"),
                "lib": c.find("libsource").get("lib"),
                "footprint": c.findtext("footprint") or "",
            }
        self.nets: dict[str, list[tuple[str, str]]] = {}
        for n in root.find("nets"):
            nodes = [(nd.get("ref"), nd.get("pin")) for nd in n if nd.get("ref") not in self.dnp]
            if nodes:
                self.nets[n.get("name")] = nodes

    def node_sets(self) -> dict[frozenset, str]:
        return {frozenset(nodes): name for name, nodes in self.nets.items() if len(nodes) > 1}


# ----------------------------------------------------------------------------
# library symbols
# ----------------------------------------------------------------------------

class LibSymbol:
    """A flattened KiCad 10 library symbol and its pin geometry."""

    def __init__(self, lib_id: str, text: str):
        self.lib_id = lib_id
        self.text = text                                   # block renamed to "Lib:Name"
        self.pins: list[tuple[int, str, float, float, int, float]] = []   # unit, number, x, y, rot, length
        for m in re.finditer(r'\(symbol "[^"]*_(\d+)_\d+"', text):
            unit = int(m.group(1))
            end = text.find('\n\t\t(symbol "', m.end())
            body = text[m.end():end if end > 0 else len(text)]
            for p in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) ([-\d.]+)\)\s*\(length ([-\d.]+)\)'
                                 r'[\s\S]*?\(number "([^"]*)"', body):
                self.pins.append((unit, p.group(5), float(p.group(1)), float(p.group(2)),
                                  int(float(p.group(3))), float(p.group(4))))
        # graphic extent (rectangles/polylines/pins) per unit, for placement cells
        xs = [p[2] for p in self.pins] or [0.0]
        ys = [p[3] for p in self.pins] or [0.0]
        for m in re.finditer(r"\(xy ([-\d.]+) ([-\d.]+)\)", text):
            xs.append(float(m.group(1)))
            ys.append(float(m.group(2)))
        for m in re.finditer(r"\((?:start|end) ([-\d.]+) ([-\d.]+)\)", text):
            xs.append(float(m.group(1)))
            ys.append(float(m.group(2)))
        self.bbox = (min(xs), min(ys), max(xs), max(ys))

    def unit_pins(self, unit: int):
        return [p for p in self.pins if p[0] in (0, unit)]


_lib_cache: dict[str, str] = {}


def _lib_text(lib: str) -> str:
    if lib not in _lib_cache:
        path = OWN_LIB if lib == "stearns26" else KICAD_SYMBOLS / f"{lib}.kicad_sym"
        _lib_cache[lib] = path.read_text(encoding="utf-8")
    return _lib_cache[lib]


def _raw_symbol(lib: str, name: str) -> str:
    text = _lib_text(lib)
    i = text.find(f'\n\t(symbol "{name}"')
    if i < 0:
        sys.exit(f"symbol {lib}:{name} not found")
    j = text.find('\n\t(symbol "', i + 5)
    return text[i + 1:j if j > 0 else text.rfind("\n)")]


def load_symbol(lib_id: str) -> LibSymbol:
    """Load ``Lib:Name``; derived symbols (``extends``) are flattened like KiCad does when
    it embeds them: parent body + the derived symbol's own properties."""
    lib, name = lib_id.split(":", 1)
    block = _raw_symbol(lib, name)
    m = re.search(r'\(extends "([^"]*)"\)', block)
    if m:
        parent = _raw_symbol(lib, m.group(1))
        parent_props = {pm.group(1): pm for pm in re.finditer(r'\n\t\t\(property "(\w[^"]*)"[\s\S]*?\n\t\t\)', parent)}
        derived_props = {pm.group(1): pm.group(0) for pm in re.finditer(r'\n\t\t\(property "(\w[^"]*)"[\s\S]*?\n\t\t\)', block)}
        text = parent
        for pname, pblock in derived_props.items():
            if pname in parent_props:
                text = text.replace(parent_props[pname].group(0), pblock)
            else:
                k = text.rfind("\n\t\t(property")
                k = text.find("\n\t\t)", k) + 4
                text = text[:k] + pblock + text[k:]
        text = text.replace(f'(symbol "{m.group(1)}"', f'(symbol "{name}"').replace(f'"{m.group(1)}_', f'"{name}_')
        block = text
    block = block.replace(f'(symbol "{name}"', f'(symbol "{lib_id}"', 1)
    return LibSymbol(lib_id, block)


# ----------------------------------------------------------------------------
# schematic emitter
# ----------------------------------------------------------------------------

class Sheet:
    """Collects schematic items and writes the .kicad_sch file."""

    def __init__(self):
        self.items: list[str] = []
        self.lib_symbols: dict[str, LibSymbol] = {}
        self.root_uuid = U()
        self.pwr_count = 0
        self.bbox = [1e9, 1e9, -1e9, -1e9]

    def touch(self, x: float, y: float) -> None:
        b = self.bbox
        b[0], b[1], b[2], b[3] = min(b[0], x), min(b[1], y), max(b[2], x), max(b[3], y)

    def lib(self, lib_id: str) -> LibSymbol:
        if lib_id not in self.lib_symbols:
            self.lib_symbols[lib_id] = load_symbol(lib_id)
        return self.lib_symbols[lib_id]

    # -- primitives ----------------------------------------------------------
    def wire(self, x1, y1, x2, y2) -> None:
        self.items.append(f"\t(wire\n\t\t(pts\n\t\t\t(xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y2)})\n\t\t)\n"
                          f"\t\t(stroke\n\t\t\t(width 0)\n\t\t\t(type default)\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")
        self.touch(x1, y1)
        self.touch(x2, y2)

    def label(self, name: str, x: float, y: float, rot: int) -> None:
        just = "left bottom" if rot in (0, 90) else "right bottom"
        self.items.append(f'\t(label "{name}"\n\t\t(at {f(x)} {f(y)} {rot})\n\t\t(effects\n\t\t\t(font\n'
                          f"\t\t\t\t(size 1.27 1.27)\n\t\t\t)\n\t\t\t(justify {just})\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")
        self.touch(x + (10 if rot == 0 else -10 if rot == 180 else 0), y + (-10 if rot == 90 else 10 if rot == 270 else 0))

    def no_connect(self, x: float, y: float) -> None:
        self.items.append(f"\t(no_connect\n\t\t(at {f(x)} {f(y)})\n\t\t(uuid \"{U()}\")\n\t)")

    def text(self, s: str, x: float, y: float, size: float = 1.27) -> None:
        self.items.append(f'\t(text "{s}"\n\t\t(exclude_from_sim no)\n\t\t(at {f(x)} {f(y)} 0)\n\t\t(effects\n\t\t\t(font\n'
                          f"\t\t\t\t(size {f(size)} {f(size)})\n\t\t\t)\n\t\t\t(justify left bottom)\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")

    @staticmethod
    def _prop(name: str, value: str, x: float, y: float, hide: bool, rot: int = 0, size: float = 1.27) -> str:
        h = "\n\t\t\t(hide yes)" if hide else ""
        return (f'\t\t(property "{name}" "{value}"\n\t\t\t(at {f(x)} {f(y)} {rot})\n\t\t\t(show_name no)\n'
                f'\t\t\t(do_not_autoplace no){h}\n\t\t\t(effects\n\t\t\t\t(font\n\t\t\t\t\t(size {f(size)} {f(size)})\n\t\t\t\t)\n\t\t\t)\n\t\t)')

    def symbol(self, lib_id: str, ref: str, value: str, footprint: str, x: float, y: float, rot: int, unit: int,
               pins: list[str], ref_pos: tuple[float, float], val_pos: tuple[float, float],
               extra_props: dict[str, str] | None = None, hide_value: bool = False, hide_ref: bool = False) -> None:
        # field angles are relative to the symbol: compensate so that texts stay horizontal
        prot = (360 - rot) % 360
        props = [self._prop("Reference", ref, *ref_pos, hide_ref, prot), self._prop("Value", value, *val_pos, hide_value, prot),
                 self._prop("Footprint", footprint, x, y, True), self._prop("Datasheet", "", x, y, True),
                 self._prop("Description", "", x, y, True)]
        for k, v in (extra_props or {}).items():
            props.append(self._prop(k, v, x, y, True))
        body = [f'\t(symbol\n\t\t(lib_id "{lib_id}")\n\t\t(at {f(x)} {f(y)} {rot})\n\t\t(unit {unit})\n\t\t(body_style 1)\n'
                f'\t\t(exclude_from_sim no)\n\t\t(in_bom yes)\n\t\t(on_board yes)\n\t\t(in_pos_files yes)\n\t\t(dnp no)\n\t\t(uuid "{U()}")']
        body += props
        body += [f'\t\t(pin "{p}"\n\t\t\t(uuid "{U()}")\n\t\t)' for p in pins]
        body.append(f'\t\t(instances\n\t\t\t(project "{PROJECT_NAME}"\n\t\t\t\t(path "/{self.root_uuid}"\n'
                    f'\t\t\t\t\t(reference "{ref}")\n\t\t\t\t\t(unit {unit})\n\t\t\t\t)\n\t\t\t)\n\t\t)\n\t)')
        self.items.append("\n".join(body))
        self.touch(x, y)

    # -- power symbols -------------------------------------------------------
    def power(self, net: str, x: float, y: float, direction: tuple[int, int]) -> None:
        """Power symbol with its pin at (x, y), graphic pointing in *direction* (screen vector)."""
        self.lib(f"power:{net}")
        base = (0, 1) if net == "GND" else (0, -1)          # GND hangs down, supplies point up
        rot = {((0, -1), (0, -1)): 0, ((0, -1), (-1, 0)): 90, ((0, -1), (0, 1)): 180, ((0, -1), (1, 0)): 270,
               ((0, 1), (0, 1)): 0, ((0, 1), (1, 0)): 90, ((0, 1), (0, -1)): 180, ((0, 1), (-1, 0)): 270}[(base, direction)]
        self.pwr_count += 1
        ref = f"#PWR{self.pwr_count:03d}"
        off = 3.0
        vx, vy = direction
        self.symbol(f"power:{net}", ref, net, "", x, y, rot, 1, ["1"], (x, y), (x + vx * off * 1.6, y + vy * off * 1.6),
                    hide_ref=True)

    def pwr_flag(self, x: float, y: float) -> None:
        self.lib("power:PWR_FLAG")
        self.pwr_count += 1
        ref = f"#FLG{self.pwr_count:03d}"
        self.symbol("power:PWR_FLAG", ref, "PWR_FLAG", "", x, y, 0, 1, ["1"], (x, y - 1.905), (x, y - 3.81), hide_ref=True)

    # -- output --------------------------------------------------------------
    def write(self, path: Path, paper: str, title_block: str) -> None:
        # library symbols sit one level deeper inside (lib_symbols ?) than in a library file
        libs = "\n".join("\t" + s.text.replace("\n", "\n\t") for s in sorted(self.lib_symbols.values(), key=lambda s: s.lib_id))
        out = [f"(kicad_sch\n\t(version {SCH_VERSION})\n\t(generator \"regen_sch.py\")\n\t(generator_version \"10.0\")\n"
               f'\t(uuid "{self.root_uuid}")\n\t(paper "{paper}")\n{title_block}\t(lib_symbols\n{libs}\n\t)']
        out += self.items
        out.append("\t(sheet_instances\n\t\t(path \"/\"\n\t\t\t(page \"1\")\n\t\t)\n\t)\n\t(embedded_fonts no)\n)\n")
        path.write_text("\n".join(out), encoding="utf-8", newline="\n")


# ----------------------------------------------------------------------------
# placement of one component: symbol + stubs + labels / power symbols / no-connects
# ----------------------------------------------------------------------------

def pin_end_and_dir(px: float, py: float, prot: int, X: float, Y: float, rot: int):
    """Screen position of a pin's connection point and the outward unit vector for a symbol
    placed at (X, Y) with *rot* (CCW, as KiCad's ``(at x y rot)``).  Lib coordinates are y-up;
    a lib pin's orientation points *toward* the body, so outward is the opposite."""
    vx, vy = px, -py
    ox, oy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[prot]
    for _ in range(rot // 90):                      # CCW on screen (y down): (x, y) -> (y, -x)
        vx, vy = vy, -vx
        ox, oy = oy, -ox
    return X + vx, Y + vy, (ox, oy)


def place(sheet: Sheet, lib_id: str, ref: str, value: str, footprint: str, unit: int, X: float, Y: float,
          net_of_pin: dict[str, str | None], stub: float = 2.54, rot: int = 0) -> None:
    sym = sheet.lib(lib_id)
    pins = sym.unit_pins(unit)
    numbers = [p[1] for p in pins]
    x1, y1, x2, y2 = sym.bbox
    small = (y2 - y1) < 8 and (x2 - x1) < 8
    if small:                                              # R, C, LED, D laid horizontally: texts above/below
        ref_pos = (X, Y - 2.8)
        val_pos = (X, Y + 2.8)
    else:
        ref_pos = (X + (x1 + x2) / 2, Y - y2 - 2.0)
        val_pos = (X + (x1 + x2) / 2, Y - y1 + 2.0)
    sheet.symbol(lib_id, ref, value, footprint, X, Y, rot, unit, numbers, ref_pos, val_pos)
    for _, number, px, py, prot, plen in pins:
        sx, sy, (dx, dy) = pin_end_and_dir(px, py, prot, X, Y, rot)
        net = net_of_pin.get(number)
        if net is None:
            sheet.no_connect(sx, sy)
            continue
        ex, ey = sx + dx * stub, sy + dy * stub
        sheet.wire(sx, sy, ex, ey)
        if net in POWER_NETS:
            sheet.power(net, ex, ey, (dx, dy))
        else:
            lrot = {(1, 0): 0, (-1, 0): 180, (0, -1): 90, (0, 1): 270}[(dx, dy)]
            sheet.label(net, ex, ey, lrot)


# ----------------------------------------------------------------------------
# main flow
# ----------------------------------------------------------------------------

def finger_name(nodes: list[tuple[str, str]]) -> str | None:
    for ref, pin in nodes:
        if ref in CONNECTOR_REFS:
            return pin
    return None


def build_pin_nets(old: Netlist) -> dict[tuple[str, str], str | None]:
    """(new ref, new pin) -> new net name (None = unconnected), with renames and fixes."""
    def new_ref_pin(ref: str, pin: str) -> tuple[str, str] | None:
        if ref.startswith("#"):
            return None
        if ref in CONNECTOR_REFS:
            return CONNECTOR_NEW_REF, pin
        part = old.comps[ref]["part"]
        if part not in PART_MAP:
            sys.exit(f"no E15 mapping for {ref} ({part})")
        return ref, PART_MAP[part][2].get(pin, pin)

    out: dict[tuple[str, str], str | None] = {}
    for name, nodes in old.nets.items():
        if name.startswith("unconnected-"):
            new_name = None                        # KiCad's auto-name for a pin with no connection
        elif name.startswith("Net-("):
            new_name = finger_name(nodes) or AUTO_NET_NAMES.get(name) or re.sub(r"[^\w]+", "_", name[5:-1]).strip("_")
        else:
            new_name = NET_RENAMES.get(name.lstrip("/"), name.lstrip("/"))
        for ref, pin in nodes:
            rp = new_ref_pin(ref, pin)
            if rp:
                out[rp] = new_name
    for ref, pin, net in FIXES:
        out[(ref, pin)] = net
    return out


def layout(sheet: Sheet, old: Netlist, pin_nets: dict[tuple[str, str], str | None]) -> None:
    """Place every component.  Columns left to right: module connector, jumper farm,
    expanders, host/power/switch, dividers + LEDs + posts.  Positions are a first draft
    for hand tidying; connectivity is by label, so moving things is safe."""
    comps = {r: c for r, c in old.comps.items() if not r.startswith("#")}

    def nets_for(ref: str) -> dict[str, str | None]:
        return {pin: net for (r, pin), net in pin_nets.items() if r == ref}

    def part_of(ref: str) -> tuple[str, str]:
        p = PART_MAP[comps[ref]["part"]]
        return p[0], p[1]

    def sort_key(ref: str):
        m = re.match(r"([A-Za-z_]+)(\d*)", ref)
        return m.group(1), int(m.group(2) or 0)

    # column 1: module connector J1 (unit A above unit B)
    j1_nets = nets_for(CONNECTOR_NEW_REF)
    lib, fp = PART_MAP["W971"][0], PART_MAP["W971"][1]
    place(sheet, lib, CONNECTOR_NEW_REF, "DEC module connector", fp, 1, 45.72, 60.96, j1_nets)
    place(sheet, lib, CONNECTOR_NEW_REF, "DEC module connector", fp, 2, 45.72, 134.62, j1_nets)
    sheet.text("Module connector: fingers AA1..BV2 (DEC names). Netlist = pcb-v1.1 (physical board after rework).",
               20.32, 185.42)

    # column 2/3: jumper farm headers
    for ref, (X, Y) in zip(("AX1", "AX2", "BX1", "BX2"), ((104.14, 55.88), (104.14, 134.62), (160.02, 55.88), (160.02, 134.62))):
        lib, fp = part_of(ref)
        place(sheet, lib, ref, comps[ref]["value"], fp, 1, X, Y, nets_for(ref))

    # column 4/5: expanders
    for ref, (X, Y) in zip(("IC1", "IC2", "IC3", "IC4", "IC5"),
                           ((220.98, 48.26), (220.98, 111.76), (220.98, 175.26), (276.86, 48.26), (276.86, 111.76))):
        lib, fp = part_of(ref)
        place(sheet, lib, ref, comps[ref]["value"], fp, 1, X, Y, nets_for(ref))

    # column 6: host header, power connector, switch
    col6 = [("PC1", 335.28, 50.8), ("POWER0", 335.28, 110.49), ("UUT0", 335.28, 140.97)]
    for ref, X, Y in col6:
        lib, fp = part_of(ref)
        place(sheet, lib, ref, comps[ref]["value"], fp, 1, X, Y, nets_for(ref))

    # remaining parts: two-pin parts (R, C, D, LED) laid horizontally in a grid, posts in a column
    done = {CONNECTOR_NEW_REF, "AX1", "AX2", "BX1", "BX2", "IC1", "IC2", "IC3", "IC4", "IC5"} | {r for r, _, _ in col6}
    rest = sorted((r for r in comps if r not in done and r not in CONNECTOR_REFS), key=sort_key)
    twopin = [r for r in rest if part_of(r)[0] != "Connector_Generic:Conn_01x01"]
    posts = [r for r in rest if part_of(r)[0] == "Connector_Generic:Conn_01x01"]
    cols_x, Y0, DY, per_col = (393.7, 444.5, 495.3), 40.64, 11.43, 20
    for i, ref in enumerate(twopin):
        col, row = divmod(i, per_col)
        lib, fp = part_of(ref)
        pins = sheet.lib(lib).unit_pins(1)
        rot = 90 if len({p[2] for p in pins}) == 1 else 0          # vertical lib symbol (R, C) -> lay flat
        place(sheet, lib, ref, comps[ref]["value"], fp, 1, cols_x[col], Y0 + row * DY, nets_for(ref), rot=rot)
    for i, ref in enumerate(posts):
        lib, fp = part_of(ref)
        place(sheet, lib, ref, comps[ref]["value"], fp, 1, 546.1, 40.64 + i * 8.89, nets_for(ref))

    # mounting holes H1..H6 (v1.0 board: six 3.5 mm NPTH) so that the board file can carry them
    for i in range(6):
        x = 393.7 + i * 15.24
        sheet.symbol("Mechanical:MountingHole", f"H{i + 1}", "MountingHole", "MountingHole:MountingHole_3.5mm",
                     x, 275.59, 0, 1, [], (x, 272.0), (x, 279.0))
        sheet.items[-1] = sheet.items[-1].replace("(in_bom yes)", "(in_bom no)", 1)   # like the footprint's attribute
        sheet.lib("Mechanical:MountingHole")
    sheet.text("Mounting holes of the v1.0 board (3.5 mm NPTH).", 388.62, 284.48)

    # power flags: tell ERC where VCC/VDD/VPP/GND come from (connector pins are passive)
    fx, fy = 20.32, 215.9
    for i, net in enumerate(POWER_NETS):
        x = fx + i * 15.24
        sheet.power(net, x, fy, (0, 1) if net == "GND" else (0, -1))
        sheet.wire(x, fy, x + 5.08, fy)
        sheet.pwr_flag(x + 5.08, fy)
    sheet.text("PWR_FLAGs: the supplies enter on passive connector pins (POWER0, PC1).", fx, fy + 10.16)

    # provenance notes on the sheet (the E15 regeneration and the two netlist fixes)
    sheet.text(f"Generated {TODAY} by pcb-v1.2/tools/regen_sch.py from the pcb-v1.1 netlist with KiCad 10 library parts "
               f"(eco.md E15). Drawing to be tidied by hand; connectivity is by net label.", 20.32, 243.84)
    sheet.text("Netlist fixes vs. v1.1 (eco.md E15): R24 top end on SO-E (was mislabelled SO-D); UUT0 bracket pin MP on GND "
               "(as on Vince's board).", 20.32, 248.92)


TITLE_BLOCK = f'''\t(title_block
\t\t(title "DEC flipchip module tester (Stearns) - v1.2: v1.1 board in KiCad-native libraries")
\t\t(date "{TODAY}")
\t\t(rev "v1.2")
\t\t(company "(C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1)")
\t\t(comment 1 "Regenerated {TODAY} by pcb-v1.2/tools/regen_sch.py from pcb-v1.1/Stearns-v1.1 (ECO E15). Based on hardware designs by Vincent Slyngstad, so-much-stuff.com.")
\t\t(comment 2 "License: see LICENSE in the flipchiptester repo root. Status: tester-hw/stearns/pcb-v1.2/doc.md")
\t)
'''


def write_project_files(sheet: Sheet) -> None:
    """.kicad_pro (settings copied from v1.1, sheet uuid + worksheet updated) and the lib tables."""
    pro = json.loads(SRC_PRO.read_text(encoding="utf-8"))
    pro["sheets"] = [[sheet.root_uuid, "Root"]]
    pro["schematic"]["page_layout_descr_file"] = ""
    pro["meta"] = {"filename": f"{PROJECT_NAME}.kicad_pro", "version": 3}
    (PROJECT / f"{PROJECT_NAME}.kicad_pro").write_text(json.dumps(pro, indent=2) + "\n", encoding="utf-8", newline="\n")
    (PROJECT / "sym-lib-table").write_text(
        '(sym_lib_table\n  (version 7)\n  (lib (name "stearns26")(type "KiCad")(uri "${KIPRJMOD}/../kicad-lib/stearns26.kicad_sym")(options "")(descr "own KiCad-native parts of the Stearns tester (kicad-lib/tools/make_lib.py)"))\n)\n',
        encoding="utf-8", newline="\n")
    (PROJECT / "fp-lib-table").write_text(
        '(fp_lib_table\n  (version 7)\n  (lib (name "stearns26")(type "KiCad")(uri "${KIPRJMOD}/../kicad-lib/stearns26.pretty")(options "")(descr "own KiCad-native footprints of the Stearns tester (kicad-lib/tools/make_lib.py)"))\n)\n',
        encoding="utf-8", newline="\n")


def verify(old: Netlist, new_sch: Path) -> bool:
    """Netlist diff old (renamed) vs. new; only the FIXES may differ.

    Connectivity is compared by **node set** — a net is the same net if the same
    (ref, pin) nodes hang on it, whatever it is called.  Name differences are
    reported as information only (hand tidying drops or renames labels; KiCad then
    auto-names the net ``Net-(…)``)."""
    new = Netlist(export_netlist(new_sch))
    pin_nets = build_pin_nets(old)
    expected: dict[str, set[tuple[str, str]]] = defaultdict(set)
    for (ref, pin), net in pin_nets.items():
        if net is not None:
            expected[net].add((ref, pin))
    expected = {n: s for n, s in expected.items() if len(s) > 1}
    got = {name.lstrip("/"): set(nodes) for name, nodes in new.nets.items() if len(nodes) > 1}
    ok = True
    by_nodes_new = {frozenset(s): n for n, s in got.items()}
    by_nodes_old = {frozenset(s): n for n, s in expected.items()}
    renamed = []
    for nodes, name in by_nodes_old.items():
        if nodes in by_nodes_new:
            if by_nodes_new[nodes] != name:
                renamed.append((name, by_nodes_new[nodes]))
            continue
        ok = False
        # find the closest new net for a readable report
        best = max(got.items(), key=lambda kv: len(kv[1] & nodes), default=(None, set()))
        print(f"  NET {name}: nodes {sorted(nodes)} not found; closest new net {best[0]}: "
              f"missing {sorted(nodes - best[1])} extra {sorted(best[1] - nodes)}")
    for nodes, name in by_nodes_new.items():
        if nodes not in by_nodes_old:
            ok = False
            print(f"  NET {name} exists only in the new schematic: {sorted(nodes)}")
    if renamed:
        print(f"  info: {len(renamed)} nets connected identically but named differently (old -> new): "
              + ", ".join(f"{a}->{b}" for a, b in sorted(renamed)))
    old_refs = {CONNECTOR_NEW_REF if r in CONNECTOR_REFS else r for r in old.comps if not r.startswith("#")}
    new_refs = {r for r in new.comps if not r.startswith("#") and not re.match(r"H\d+$", r)}   # H* = mounting holes
    if old_refs != new_refs:
        ok = False
        print(f"  COMPONENTS differ: missing {sorted(old_refs - new_refs)} extra {sorted(new_refs - old_refs)}")
    exhumed = [r for r, c in new.comps.items() if c["lib"] == "Stearns-eagle-import" or c["footprint"].startswith("Stearns:")]
    if exhumed:
        ok = False
        print(f"  exhumed parts left: {exhumed}")
    print(f"verify: {'OK' if ok else 'FAILED'} - {len(got)} nets, {len(new_refs)} components")
    return ok


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--no-verify", action="store_true")
    ap.add_argument("--verify-only", action="store_true",
                    help="do not write anything; compare the existing (hand-edited) v1.2 schematic with the v1.1 netlist")
    args = ap.parse_args()

    old = Netlist(export_netlist(SRC_SCH))
    out = PROJECT / f"{PROJECT_NAME}.kicad_sch"
    if args.verify_only:
        sys.exit(0 if verify(old, out) else 1)
    pin_nets = build_pin_nets(old)
    sheet = Sheet()
    layout(sheet, old, pin_nets)
    x1, y1, x2, y2 = sheet.bbox
    paper = "A3" if x2 < 405 and y2 < 275 else "A2"
    print(f"content bbox x {x1:.1f}..{x2:.1f}  y {y1:.1f}..{y2:.1f}  -> paper {paper}")
    sheet.write(out, paper, TITLE_BLOCK)
    write_project_files(sheet)
    print(f"wrote {out.name}, {PROJECT_NAME}.kicad_pro, sym-lib-table, fp-lib-table")
    if not args.no_verify and not verify(old, out):
        sys.exit(1)


if __name__ == "__main__":
    main()
