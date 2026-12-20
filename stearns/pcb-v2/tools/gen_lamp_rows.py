#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-25; change history: git.
"""gen_lamp_rows.py -- generate the plug-on lamp boards of the Stearns v2 tester (ECOs E12 / E14, doc/circuits.md).

What it makes
-------------
Four complete KiCad 10 projects next to ``Stearns-v2`` in ``tester-hw/stearns/pcb-v2/``:

* ``lamp_rows``        -- 1x20 socket, 19 LEDs: plugs on the lamp headers AL1/AL2/BL1/BL2
                          (pin 1 VDD pilot lamp, pins 2-19 the 18 module fingers A..V, pin 20 GND)
* ``lamp_rows_probe``  -- 1x6 socket, 5 LEDs: plugs on the probe lamp header PL1
                          (pin 1 VDD pilot, pins 2-5 PROBE1..4, pin 6 GND)
* ``lamp_rows_v2_flipchip`` and ``lamp_rows_v2_flipchip_probe`` -- revised 1x20 and 1x6
                          variants with 15k signal LED resistors, 4.7k VDD pull-ups,
                          and an 8.2k yellow VDD pilot

Each project = ``<name>.kicad_sch`` + ``<name>.kicad_pcb`` + ``<name>.kicad_pro``.  All come
from the same parametrised description (``VARIANTS``); the board is fully placed and routed
(the structure is regular, nothing to do by hand), the schematic is drawn row by row.
Design rationale, part choice and the brightness calculation: ``../doc/lamp_rows_doc.md``.

Circuit per channel (binding spec, ECO E12 in doc/circuits.md: ON = logic HIGH -- a positive voltage on
the header pin lights the lamp, return is the common GND pin):

    header pin --> LED anode  LED cathode --> R --> GND
    (original boards use 6.8k; v2 signals use 15k and a 4.7k pull-up to VDD)

Board geometry (mm, board frame: x along the row, y across; pin 1 at the right so that the
board reads correctly when plugged on the v2 headers, whose pin 1 is at the right end):

    y 0.0            farm-side edge
    y 1.4 / 2.85     finger letters 1.5 mm / "VDD" "GND" 0.8 mm (silkscreen)   <- visible legend
    y 4.3            socket pad row (socket body on the back)
    y 6.6            LED 0603, rotated 90 deg (anode toward the pads)
    y 8.6            R 0402, along x
    y 9.45           GND rail (0.5 mm trace)
    y 10.16          probe-side edge (JLCPCB economic PCBA needs >= 10 x 10 mm)

Why these numbers: a 0603 courtyard (2.96 mm) does not fit the 2.54 mm pitch unrotated, so the
LED stands along y; a 0603 R would then push the width past 10.16 mm (0402 courtyard 0.94 mm
fits), and 10.16 mm is what leaves >= 4 mm to the probe-header pins (AP1/BP1) next to AL2/BL2.

Usage (KiCad's bundled interpreter -- it carries the ``pcbnew`` module):

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" gen_lamp_rows.py            # write + verify both
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" gen_lamp_rows.py --only lamp_rows
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" gen_lamp_rows.py --verify-only

Verification (always run unless ``--no-verify``): ``kicad-cli sch erc``, ``kicad-cli pcb drc``
(with schematic parity) and an own pad-level netlist comparison schematic <-> board.
Close the projects in KiCad before regenerating -- an open editor overwrites the files on save.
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

try:
    import pcbnew                                           # KiCad's bundled interpreter only
except ImportError:                                         # plain python: --help still works
    pcbnew = None

HERE = Path(__file__).resolve().parent
PROJECT_DIR = HERE.parent                                   # tester-hw/stearns/pcb-v2
KICAD_ROOT = Path(r"C:\Program Files\KiCad\10.0")
KICAD_CLI = KICAD_ROOT / "bin" / "kicad-cli.exe"
KICAD_SYMBOLS = KICAD_ROOT / "share" / "kicad" / "symbols"
KICAD_FOOTPRINTS = KICAD_ROOT / "share" / "kicad" / "footprints"
TODAY = _dt.date.today().isoformat()
LLM = "Copilot Fusion"
COPYRIGHT = f"(C) 2026 Joerg Hoppe, generated with AI assistance (GitHub Copilot, {LLM})"
LICENSE = "License: see LICENSE in the flipchiptester repo root."
SCH_VERSION = 20260306                                      # KiCad 10.0 schematic file format
GENERATOR = "gen_lamp_rows.py"

# ----------------------------------------------------------------------------
# parts (JLCPCB part numbers verified 2026-11-25, see doc/lamp_rows_doc.md)
# ----------------------------------------------------------------------------

LED = dict(lib_id="Device:LED", value="RED", footprint="LED_SMD:LED_0603_1608Metric",
           fields={"LCSC": "C2286", "MPN": "KT-0603R", "Manufacturer": "Hubei KENTO",
                   "Description": "LED red 615-630nm 0603 water clear, 145-300mcd@20mA, Vf 1.8-2.4V (JLCPCB basic)"})
LED_PILOT_V2 = dict(lib_id="Device:LED", value="YELLOW", footprint="LED_SMD:LED_0603_1608Metric",
                    fields={"LCSC": "C2287", "MPN": "KT-0603Y", "Manufacturer": "Hubei KENTO",
                            "Description": "LED yellow 584-594nm 0603 water clear, 70-175mcd@20mA (JLCPCB extended)"})
RES = dict(lib_id="Device:R", value="6.8k", footprint="Resistor_SMD:R_0402_1005Metric",
           fields={"LCSC": "C25917", "MPN": "0402WGF6801TCE", "Manufacturer": "UNI-ROYAL",
                   "Description": "6.8k 1% 0402 (JLCPCB extended; basic alternatives 10k C25744, 5.1k C25905)"})
RES_V2 = dict(lib_id="Device:R", value="15k", footprint="Resistor_SMD:R_0402_1005Metric",
              fields={"LCSC": "C25756", "MPN": "0402WGF1502TCE", "Manufacturer": "UNI-ROYAL",
                      "Description": "15k 1% 0402 (JLCPCB basic); confirm stock before ordering"})
RES_PILOT_V2 = dict(lib_id="Device:R", value="8.2k", footprint="Resistor_SMD:R_0402_1005Metric",
                    fields={"LCSC": "C25924", "MPN": "0402WGF8201TCE", "Manufacturer": "UNI-ROYAL",
                            "Description": "8.2k 1% 0402 (JLCPCB extended); confirm stock before ordering"})
PULLUP_V2 = dict(lib_id="Device:R", value="4.7k", footprint="Resistor_SMD:R_0402_1005Metric",
                 fields={"LCSC": "C25900", "MPN": "0402WGF4701TCE", "Manufacturer": "UNI-ROYAL",
                         "Description": "4.7k 1% 0402 (JLCPCB basic); confirm stock before ordering"})
# the socket is a THT part on the back; soldered by hand or by JLCPCB standard PCBA (doc)
SOCKET = dict(lib_id="Connector:Conn_01x{n:02d}_Socket", footprint="Connector_PinSocket_2.54mm:PinSocket_1x{n:02d}_P2.54mm_Vertical",
              fields={"LCSC": "", "Description": "female header 1x{n} 2.54mm, on the back side, mates with the v2 pin header"})

# DEC flip-chip finger letters: A..V without G, I, O, Q (doc/socket-labels.md)
FINGER_LETTERS = list("ABCDEFHJKLMNPRSTUV")

VARIANTS = {
    "lamp_rows": dict(
        pins=20,
        # (silkscreen text, net name) for pins 2 .. pins-1
        channels=[(c, f"L_{c}") for c in FINGER_LETTERS],
        headers="AL1 / AL2 / BL1 / BL2 (E12)",
        title="Stearns v2 lamp row - 18 finger LEDs + VDD pilot",
    ),
    "lamp_rows_probe": dict(
        pins=6,
        channels=[(f"P{i}", f"L_P{i}") for i in range(1, 5)],
        headers="PL1 (E14)",
        title="Stearns v2 probe lamp board - 4 probe LEDs + VDD pilot",
    ),
    "lamp_rows_v2_flipchip": dict(
        pins=20,
        channels=[(c, f"L_{c}") for c in FINGER_LETTERS],
        headers="AL1 / AL2 / BL1 / BL2 (E12)",
        title="Stearns v2 flip-chip lamp row - 18 finger LEDs + VDD pilot",
        revision="v2.0",
        series_resistor=RES_V2,
        pilot_led=LED_PILOT_V2,
        pilot_resistor=RES_PILOT_V2,
        pullup_resistor=PULLUP_V2,
    ),
    "lamp_rows_v2_flipchip_probe": dict(
        pins=6,
        channels=[(f"P{i}", f"L_P{i}") for i in range(1, 5)],
        headers="PL1 (E14)",
        title="Stearns v2 flip-chip probe lamp board - 4 probe LEDs + VDD pilot",
        revision="v2.0",
        silk_name="v2 probe lamps",
        series_resistor=RES_V2,
        pilot_led=LED_PILOT_V2,
        pilot_resistor=RES_PILOT_V2,
        pullup_resistor=PULLUP_V2,
    ),
}

# ----------------------------------------------------------------------------
# board geometry (mm)
# ----------------------------------------------------------------------------

PITCH = 2.54
BOARD_W = 10.16                 # across the row (4 x 2.54; JLCPCB minimum 10 mm)
END_MARGIN = PITCH              # board end to the outermost pin centre
Y_PADS = 4.3                    # socket pad row
Y_LED = 6.6                     # LED centre (pads 5.375..6.25 anode, 6.95..7.825 cathode)
Y_RES = 8.6                     # R centre (pads 8.28..8.92; courtyard clears the LED's 8.08)
Y_RAIL = 9.45                   # GND rail centre (0.5 wide -> 9.2..9.7, edge clearance 0.46)
Y_LETTERS = 1.4                 # finger letters, 1.5 mm high
Y_END_LABELS = 2.85             # "VDD"/"GND" at the end pins, 0.8 mm, second line (3 letters exceed the pitch)
W_SIGNAL, W_THIN, W_RAIL = 0.3, 0.25, 0.5
LED_PAD_DY = 0.7875             # LED_0603 pad offset from centre (KiCad library)
RES_PAD_DX = 0.51               # R_0402 pad offset from centre (KiCad library)


def board_length(pins: int) -> float:
    return (pins + 1) * PITCH


def pin_x(pins: int, n: int) -> float:
    """x of header pin *n*; pin 1 at the right end (as on the v2 headers)."""
    return board_length(pins) - END_MARGIN - (n - 1) * PITCH


def channel_list(v: dict) -> list[tuple[int, str, str]]:
    """(pin, silk text, net) for every lamp channel: pin 1 = VDD pilot, then the signals."""
    return [(1, "VDD", "VDD")] + [(i + 2, text, net) for i, (text, net) in enumerate(v["channels"])]


def socket_value(pins: int) -> str:
    return f"1x{pins} socket, 2.54 mm, back side"


def board_net_name(label: str) -> str:
    """KiCad names a root-sheet local-label net ``/<label>``; power nets keep their bare name."""
    return label if label in ("VDD", "GND") else "/" + label


# ----------------------------------------------------------------------------
# helpers
# ----------------------------------------------------------------------------


def U() -> str:
    return str(uuid.uuid4())


def f(x: float) -> str:
    s = f"{x:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("", "-0") else s


def run_kicad_cli(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([str(KICAD_CLI), *args], capture_output=True, text=True)


# ----------------------------------------------------------------------------
# library symbols (flattened copy embedded into the schematic, as KiCad does)
# ----------------------------------------------------------------------------

class LibSymbol:
    """A KiCad 10 library symbol block renamed to ``Lib:Name`` plus its pin geometry."""

    def __init__(self, lib_id: str, text: str):
        self.lib_id = lib_id
        self.text = text
        self.pins: list[tuple[int, str, float, float, int, float]] = []   # unit, number, x, y, rot, length
        for m in re.finditer(r'\(symbol "[^"]*_(\d+)_\d+"', text):
            unit = int(m.group(1))
            end = text.find('\n\t\t(symbol "', m.end())
            body = text[m.end():end if end > 0 else len(text)]
            for p in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) ([-\d.]+)\)\s*\(length ([-\d.]+)\)'
                                 r'[\s\S]*?\(number "([^"]*)"', body):
                self.pins.append((unit, p.group(5), float(p.group(1)), float(p.group(2)),
                                  int(float(p.group(3))), float(p.group(4))))

    def pin(self, number: str) -> tuple[float, float, int]:
        for _, num, x, y, rot, _ in self.pins:
            if num == number:
                return x, y, rot
        raise KeyError(f"{self.lib_id} has no pin {number}")


_lib_cache: dict[str, str] = {}


def _raw_symbol(lib: str, name: str) -> str:
    if lib not in _lib_cache:
        _lib_cache[lib] = (KICAD_SYMBOLS / f"{lib}.kicad_sym").read_text(encoding="utf-8")
    text = _lib_cache[lib]
    i = text.find(f'\n\t(symbol "{name}"')
    if i < 0:
        sys.exit(f"symbol {lib}:{name} not found in the KiCad 10 library")
    j = text.find('\n\t(symbol "', i + 5)
    return text[i + 1:j if j > 0 else text.rfind("\n)")]


def load_symbol(lib_id: str) -> LibSymbol:
    """``Lib:Name``; derived symbols (``extends``) are flattened: parent body + own properties."""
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


def pin_end(sym: LibSymbol, number: str, X: float, Y: float, rot: int) -> tuple[float, float, tuple[int, int]]:
    """Screen position of a pin's connection point and the outward unit vector, for the symbol
    at (X, Y) rotated *rot* CCW.  Library coordinates are y-up; a library pin points toward the
    body, so outward is the opposite direction."""
    px, py, prot = sym.pin(number)
    vx, vy = px, -py
    ox, oy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[prot]
    for _ in range(rot // 90):                      # CCW on screen (y down): (x, y) -> (y, -x)
        vx, vy = vy, -vx
        ox, oy = oy, -ox
    return X + vx, Y + vy, (ox, oy)


# ----------------------------------------------------------------------------
# schematic emitter
# ----------------------------------------------------------------------------

class Sheet:
    def __init__(self, project: str):
        self.project = project
        self.items: list[str] = []
        self.lib_symbols: dict[str, LibSymbol] = {}
        self.root_uuid = U()
        self.pwr_count = 0
        self.symbol_uuids: dict[str, str] = {}          # reference -> symbol uuid (footprint path on the board)

    def lib(self, lib_id: str) -> LibSymbol:
        if lib_id not in self.lib_symbols:
            self.lib_symbols[lib_id] = load_symbol(lib_id)
        return self.lib_symbols[lib_id]

    def wire(self, x1, y1, x2, y2) -> None:
        self.items.append(f"\t(wire\n\t\t(pts\n\t\t\t(xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y2)})\n\t\t)\n"
                          f"\t\t(stroke\n\t\t\t(width 0)\n\t\t\t(type default)\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")

    def junction(self, x: float, y: float) -> None:
        self.items.append(f"\t(junction\n\t\t(at {f(x)} {f(y)})\n\t\t(diameter 0)\n"
                          f"\t\t(color 0 0 0 0)\n\t\t(uuid \"{U()}\")\n\t)")

    def label(self, name: str, x: float, y: float, rot: int) -> None:
        just = "left bottom" if rot in (0, 90) else "right bottom"
        self.items.append(f'\t(label "{name}"\n\t\t(at {f(x)} {f(y)} {rot})\n\t\t(effects\n\t\t\t(font\n'
                          f"\t\t\t\t(size 1.27 1.27)\n\t\t\t)\n\t\t\t(justify {just})\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")

    def text(self, s: str, x: float, y: float, size: float = 1.27) -> None:
        s = s.replace('"', "'")
        self.items.append(f'\t(text "{s}"\n\t\t(exclude_from_sim no)\n\t\t(at {f(x)} {f(y)} 0)\n\t\t(effects\n\t\t\t(font\n'
                          f"\t\t\t\t(size {f(size)} {f(size)})\n\t\t\t)\n\t\t\t(justify left bottom)\n\t\t)\n\t\t(uuid \"{U()}\")\n\t)")

    @staticmethod
    def _prop(name: str, value: str, x: float, y: float, hide: bool, rot: int = 0, size: float = 1.27) -> str:
        h = "\n\t\t\t(hide yes)" if hide else ""
        return (f'\t\t(property "{name}" "{value}"\n\t\t\t(at {f(x)} {f(y)} {rot})\n\t\t\t(show_name no)\n'
                f'\t\t\t(do_not_autoplace no){h}\n\t\t\t(effects\n\t\t\t\t(font\n\t\t\t\t\t(size {f(size)} {f(size)})\n\t\t\t\t)\n\t\t\t)\n\t\t)')

    def symbol(self, lib_id: str, ref: str, value: str, footprint: str, x: float, y: float, rot: int,
               pins: list[str], ref_pos: tuple[float, float], val_pos: tuple[float, float],
               fields: dict[str, str] | None = None, hide_ref: bool = False, in_bom: bool = True) -> str:
        # field angles are symbol-relative; KiCad draws a 180-rotated symbol's fields at their own angle
        prot = 0 if rot in (0, 180) else (360 - rot) % 360
        fields = dict(fields or {})
        props = [self._prop("Reference", ref, *ref_pos, hide_ref, prot), self._prop("Value", value, *val_pos, False, prot),
                 self._prop("Footprint", footprint, x, y, True), self._prop("Datasheet", "", x, y, True),
                 self._prop("Description", fields.pop("Description", ""), x, y, True)]
        for k, v in fields.items():
            props.append(self._prop(k, v, x, y, True))
        sym_uuid = U()
        body = [f'\t(symbol\n\t\t(lib_id "{lib_id}")\n\t\t(at {f(x)} {f(y)} {rot})\n\t\t(unit 1)\n\t\t(body_style 1)\n'
                f'\t\t(exclude_from_sim no)\n\t\t(in_bom {"yes" if in_bom else "no"})\n\t\t(on_board yes)\n\t\t(in_pos_files yes)\n\t\t(dnp no)\n\t\t(uuid "{sym_uuid}")']
        body += props
        body += [f'\t\t(pin "{p}"\n\t\t\t(uuid "{U()}")\n\t\t)' for p in pins]
        body.append(f'\t\t(instances\n\t\t\t(project "{self.project}"\n\t\t\t\t(path "/{self.root_uuid}"\n'
                    f'\t\t\t\t\t(reference "{ref}")\n\t\t\t\t\t(unit 1)\n\t\t\t\t)\n\t\t\t)\n\t\t)\n\t)')
        self.items.append("\n".join(body))
        self.symbol_uuids[ref] = sym_uuid
        return sym_uuid

    def power(self, net: str, x: float, y: float, direction: tuple[int, int]) -> None:
        """Power symbol with its pin at (x, y); *direction* = where the graphic points (screen vector)."""
        self.lib(f"power:{net}")
        base = (0, 1) if net == "GND" else (0, -1)
        rot = {((0, -1), (0, -1)): 0, ((0, -1), (-1, 0)): 90, ((0, -1), (0, 1)): 180, ((0, -1), (1, 0)): 270,
               ((0, 1), (0, 1)): 0, ((0, 1), (1, 0)): 90, ((0, 1), (0, -1)): 180, ((0, 1), (-1, 0)): 270}[(base, direction)]
        self.pwr_count += 1
        vx, vy = direction
        self.symbol(f"power:{net}", f"#PWR{self.pwr_count:03d}", net, "", x, y, rot, ["1"], (x, y),
                    (x + vx * 4.8, y + vy * 4.8), hide_ref=True, in_bom=False)

    def pwr_flag(self, x: float, y: float) -> None:
        self.lib("power:PWR_FLAG")
        self.pwr_count += 1
        self.symbol("power:PWR_FLAG", f"#FLG{self.pwr_count:03d}", "PWR_FLAG", "", x, y, 0, ["1"],
                    (x, y - 1.905), (x, y - 3.81), hide_ref=True, in_bom=False)

    def write(self, path: Path, title_block: str) -> None:
        libs = "\n".join("\t" + s.text.replace("\n", "\n\t") for s in sorted(self.lib_symbols.values(), key=lambda s: s.lib_id))
        out = [f"(kicad_sch\n\t(version {SCH_VERSION})\n\t(generator \"{GENERATOR}\")\n\t(generator_version \"10.0\")\n"
               f'\t(uuid "{self.root_uuid}")\n\t(paper "A4")\n{title_block}\t(lib_symbols\n{libs}\n\t)']
        out += self.items
        out.append("\t(sheet_instances\n\t\t(path \"/\"\n\t\t\t(page \"1\")\n\t\t)\n\t)\n\t(embedded_fonts no)\n)\n")
        path.write_text("\n".join(out), encoding="utf-8", newline="\n")


def title_block(name: str, v: dict) -> str:
    return (f'\t(title_block\n\t\t(title "{v["title"]}")\n\t\t(date "{TODAY}")\n\t\t(rev "{v.get("revision", "v1.0")}")\n'
            f'\t\t(company "{COPYRIGHT}")\n'
            f'\t\t(comment 1 "Generated {TODAY} by pcb-v2/tools/{GENERATOR}; spec E12/E14 in doc/circuits.md; doc pcb-v2/doc/lamp_rows_doc.md")\n'
            f'\t\t(comment 2 "{LICENSE}")\n'
            f'\t\t(comment 3 "Plugs on {v["headers"]}; pin 1 VDD, last pin GND")\n\t)\n')


def draw_schematic(name: str, v: dict) -> Sheet:
    """A4 landscape: the socket J1 at the left with net labels, one LED+R row per channel at the right."""
    sheet = Sheet(name)
    pins = v["pins"]
    channels = channel_list(v)
    socket_lib = SOCKET["lib_id"].format(n=pins)
    socket_fp = SOCKET["footprint"].format(n=pins)
    sym = sheet.lib(socket_lib)

    # --- J1: pins point left; VDD on pin 1 (top), GND on the last pin (bottom), labels in between
    jx, jy_top = 45.72, 40.64
    y_pin1 = pin_end(sym, "1", 0, 0, 0)[1]
    JY = jy_top - y_pin1                                        # place so that pin 1 sits at jy_top
    fields = dict(SOCKET["fields"])
    fields["Description"] = fields["Description"].format(n=pins)
    sheet.symbol(socket_lib, "J1", socket_value(pins), socket_fp, jx, JY, 0, [str(n) for n in range(1, pins + 1)],
                 (jx + 1.27, jy_top - 5.08), (jx + 1.27, jy_top + pins * PITCH + 1.27), fields)
    nets_of_pin = {1: "VDD", pins: "GND"} | {p: net for p, _, net in channels if p != 1}
    for n in range(1, pins + 1):
        sx, sy, (dx, dy) = pin_end(sym, str(n), jx, JY, 0)
        ex = sx + dx * 5.08
        sheet.wire(sx, sy, ex, sy)
        if n == 1:
            sheet.wire(ex, sy, ex, sy - 5.08)
            sheet.power("VDD", ex, sy - 5.08, (0, -1))
        elif n == pins:
            sheet.wire(ex, sy, ex, sy + 5.08)
            sheet.power("GND", ex, sy + 5.08, (0, 1))
        else:
            sheet.label(nets_of_pin[n], ex, sy, 180)

    # --- channel rows: net --> D (anode left) --> R --> GND; two columns of <= 10 rows (grid 1.27 mm)
    X0, Y0, DY, DX_COL, PER_COL = 96.52, 33.02, 8.89, 95.25, 10
    series_resistor = v.get("series_resistor", RES)
    pullup_resistor = v.get("pullup_resistor")
    led_sym = sheet.lib(LED["lib_id"])
    res_sym = sheet.lib(series_resistor["lib_id"])
    for i, (pin, _text, net) in enumerate(channels):
        led_part = v.get("pilot_led", LED) if pin == 1 else LED
        resistor = v.get("pilot_resistor", series_resistor) if pin == 1 else series_resistor
        col, row = divmod(i, PER_COL)
        x0, y = X0 + col * DX_COL, Y0 + row * DY
        if net == "VDD":
            sheet.power("VDD", x0, y, (0, -1))
        else:
            sheet.label(net, x0, y, 0)
        if pullup_resistor and net != "VDD":
            rx, pullup_y = x0 + 5.08, y + 3.81
            p1x, p1y, _ = pin_end(res_sym, "1", rx, pullup_y, 90)
            p2x, p2y, _ = pin_end(res_sym, "2", rx, pullup_y, 90)
            sheet.symbol(pullup_resistor["lib_id"], f"RPU{pin}", pullup_resistor["value"],
                         pullup_resistor["footprint"], rx, pullup_y, 90, ["1", "2"],
                         (rx, y + 1.0), (rx, y + 2.4), pullup_resistor["fields"])
            sheet.wire(rx, y, rx, pullup_y)
            sheet.junction(rx, y)
            sheet.wire(rx, pullup_y, p1x, p1y)
            sheet.power("VDD", p2x, p2y, (1, 0))
        # LED rotated 180: anode at the left, cathode at the right
        lx = x0 + 12.7
        ax, ay, _ = pin_end(led_sym, "2", lx, y, 180)
        kx, ky, _ = pin_end(led_sym, "1", lx, y, 180)
        sheet.symbol(led_part["lib_id"], f"D{pin}", led_part["value"], led_part["footprint"], lx, y, 180, ["1", "2"],
                     (lx, y - 3.0), (lx, y + 3.0), led_part["fields"])
        sheet.wire(x0, y, ax, ay)
        # R rotated 90: pin 1 at the left
        rx = lx + 12.7
        r1x, r1y, _ = pin_end(res_sym, "1", rx, y, 90)
        r2x, r2y, _ = pin_end(res_sym, "2", rx, y, 90)
        sheet.symbol(resistor["lib_id"], f"R{pin}", resistor["value"],
                     resistor["footprint"], rx, y, 90, ["1", "2"],
                     (rx, y - 2.8), (rx, y + 2.8), resistor["fields"])
        sheet.wire(kx, ky, r1x, r1y)
        gx = r2x + 5.08
        sheet.wire(r2x, r2y, gx, y)
        sheet.power("GND", gx, y, (0, 1))

    # --- PWR_FLAGs: VDD and GND arrive on passive socket pins (below J1)
    fx, fy = 45.72, jy_top + pins * PITCH + 25.4
    for i, net in enumerate(("VDD", "GND")):
        x = fx + i * 20.32
        sheet.power(net, x, fy, (0, 1) if net == "GND" else (0, -1))
        sheet.wire(x, fy, x + 7.62, fy)
        sheet.pwr_flag(x + 7.62, fy)

    # --- notes (below J1 and the flags, clear of the rows and the title block)
    nx, ny = 20.32, fy + 15.24
    notes = [
        f"Plug-on lamp board for the Stearns v2 header(s) {v['headers']}:",
        f"pin 1 VDD, pins 2..{pins - 1} signals, pin {pins} GND.",
        "",
        (f"Lit = HIGH: signal LEDs use {series_resistor['value']} to GND."
         if pullup_resistor else "Lit = HIGH: the signal source drives its LED through 6.8k (E12)."),
        (f"{pullup_resistor['value']} pull-up from each signal net to VDD; assumed LED Vf >= 1.2V."
         if pullup_resistor else "~0.27 mA at a 3.5 V high, ~0.11 mA at a TTL worst-case 2.4 V high,"),
        ("Check low-current LED Vf and VPP back-powering; see pcb-v2/doc/lamp_rows_doc.md."
         if pullup_resistor else "~0.5 mA on the 5 V VPP power fingers -- << the 400 uA TTL I_OH budget."),
        "D1/R1 = VDD pilot lamp (board plugged and seated).",
        ("Pull-ups are on removable boards; unplugged, tester nets are untouched."
         if pullup_resistor else "No buffers, no pull-ups: unplugged, the tester nets are untouched."),
        "",
        f"Generated {TODAY} by pcb-v2/tools/{GENERATOR};",
        "the board is placed and routed by the same script.",
        "Brightness calculation, JLCPCB ordering: pcb-v2/doc/lamp_rows_doc.md.",
    ]
    for i, line in enumerate(notes):
        if line:
            sheet.text(line, nx, ny + i * 4.0, 1.5)
    return sheet


# ----------------------------------------------------------------------------
# project file
# ----------------------------------------------------------------------------


def write_project(name: str, sheet: Sheet) -> None:
    default_class = {
        "bus_width": 12, "clearance": 0.2, "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
        "line_style": 0, "microvia_diameter": 0.3, "microvia_drill": 0.1, "name": "Default",
        "pcb_color": "rgba(0, 0, 0, 0.000)", "priority": 2147483647, "schematic_color": "rgba(0, 0, 0, 0.000)",
        "track_width": 0.25, "tuning_profile": "", "via_diameter": 0.6, "via_drill": 0.3, "wire_width": 6,
    }
    rules = {   # JLCPCB 2-layer capabilities with margin: 0.2 mm clearance/track, 0.3 mm copper-to-edge
        "max_error": 0.005, "min_clearance": 0.2, "min_connection": 0.0, "min_copper_edge_clearance": 0.3,
        "min_groove_width": 0.0, "min_hole_clearance": 0.25, "min_hole_to_hole": 0.25, "min_microvia_diameter": 0.2,
        "min_microvia_drill": 0.1, "min_resolved_spokes": 2, "min_silk_clearance": 0.0, "min_text_height": 0.8,
        "min_text_thickness": 0.08, "min_through_hole_diameter": 0.3, "min_track_width": 0.2,
        "min_via_annular_width": 0.1, "min_via_diameter": 0.5, "solder_mask_to_copper_clearance": 0.0,
        "use_height_for_length_calcs": True,
    }
    pro = {
        "board": {"design_settings": {"rules": rules}, "layer_presets": [], "viewports": []},
        "boards": [],
        "cvpcb": {"equivalence_files": []},
        "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": f"{name}.kicad_pro", "version": 3},
        "net_settings": {"classes": [default_class], "meta": {"version": 5}, "net_colors": None,
                         "netclass_assignments": None, "netclass_patterns": []},
        "pcbnew": {"last_paths": {"gencad": "", "idf": "", "netlist": "", "plot": "", "pos_files": "",
                                  "specctra_dsn": "", "step": "", "svg": "", "vrml": ""}, "page_layout_descr_file": ""},
        "schematic": {"legacy_lib_dir": "", "legacy_lib_list": []},
        "sheets": [[sheet.root_uuid, "Root"]],
        "text_variables": {},
    }
    (PROJECT_DIR / f"{name}.kicad_pro").write_text(json.dumps(pro, indent=2) + "\n", encoding="utf-8", newline="\n")


# ----------------------------------------------------------------------------
# board (pcbnew API)
# ----------------------------------------------------------------------------


def build_board(name: str, v: dict, sheet: Sheet) -> Path:
    mm = pcbnew.FromMM
    V = lambda x, y: pcbnew.VECTOR2I(mm(x), mm(y))          # noqa: E731

    pins = v["pins"]
    L = board_length(pins)
    channels = channel_list(v)
    board = pcbnew.CreateEmptyBoard()
    board.SetFileName(str(PROJECT_DIR / f"{name}.kicad_pcb"))

    nets: dict[str, "pcbnew.NETINFO_ITEM"] = {}

    def net(n: str):
        if n not in nets:
            item = pcbnew.NETINFO_ITEM(board, n)
            board.Add(item)
            nets[n] = item
        return nets[n]

    def footprint(lib_fp: str, ref: str, value: str, x: float, y: float, rot: float, fields: dict[str, str],
                  back: bool = False):
        lib, fpname = lib_fp.split(":", 1)
        fp = pcbnew.FootprintLoad(str(KICAD_FOOTPRINTS / f"{lib}.pretty"), fpname)
        if fp is None:
            sys.exit(f"footprint {lib_fp} not found in the KiCad 10 library")
        fp.SetFPID(pcbnew.LIB_ID(lib, fpname))
        board.Add(fp)
        fp.SetPosition(V(x, y))
        if back:
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        fp.SetOrientationDegrees(rot)
        fp.SetReference(ref)
        fp.SetValue(value)
        fp.Reference().SetLayer(pcbnew.B_Fab if back else pcbnew.F_Fab)   # no room on the silkscreen
        fp.Reference().SetTextSize(V(0.6, 0.6))
        fp.Reference().SetTextThickness(mm(0.1))
        # the symbol's fields travel to the footprint (schematic parity checks them; JLC BOM reads LCSC)
        for k, val in {"Datasheet": "", **fields}.items():
            fp.SetField(k, val)
            fld = fp.GetField(k)
            fld.SetVisible(False)
            fld.SetLayer(pcbnew.B_Fab if back else pcbnew.F_Fab)
        fp.SetPath(pcbnew.KIID_PATH("/" + sheet.symbol_uuids[ref]))
        fp.SetSheetfile(f"{name}.kicad_sch")
        fp.SetSheetname("/")
        return fp

    def track(x1, y1, x2, y2, width, netname, layer=None):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(V(x1, y1))
        t.SetEnd(V(x2, y2))
        t.SetWidth(mm(width))
        t.SetLayer(pcbnew.F_Cu if layer is None else layer)
        t.SetNet(net(netname))
        board.Add(t)

    def via(x, y, netname):
        item = pcbnew.PCB_VIA(board)
        item.SetPosition(V(x, y))
        item.SetWidth(mm(0.6))
        item.SetDrill(mm(0.3))
        item.SetViaType(pcbnew.VIATYPE_THROUGH)
        item.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        item.SetNet(net(netname))
        board.Add(item)

    def text(s, x, y, layer, size, thickness, mirrored=False):
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(V(x, y))
        t.SetLayer(layer)
        t.SetTextSize(V(size, size))
        t.SetTextThickness(mm(thickness))
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER)
        t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        t.SetMirrored(mirrored)
        board.Add(t)

    def legend(s, x):
        """Channel label on the farm-side band: 1 letter 1.5 mm, 2 chars 1.0 mm, 3 chars 0.8 mm on a second line."""
        if len(s) == 1:
            text(s, x, Y_LETTERS, pcbnew.F_SilkS, 1.5, 0.2)
        elif len(s) == 2:
            text(s, x, Y_LETTERS, pcbnew.F_SilkS, 1.0, 0.15)
        else:
            text(s, x, Y_END_LABELS, pcbnew.F_SilkS, 0.8, 0.12)

    # --- outline
    edge = pcbnew.PCB_SHAPE(board)
    edge.SetShape(pcbnew.SHAPE_T_RECT)
    edge.SetStart(V(0, 0))
    edge.SetEnd(V(L, BOARD_W))
    edge.SetLayer(pcbnew.Edge_Cuts)
    edge.SetWidth(mm(0.1))
    board.Add(edge)

    # --- socket on the back: pin 1 at the right, rotation 90 runs the pins toward -x
    sock_fields = dict(SOCKET["fields"])
    sock_fields["Description"] = sock_fields["Description"].format(n=pins)
    sock = footprint(SOCKET["footprint"].format(n=pins), "J1", socket_value(pins), pin_x(pins, 1), Y_PADS, 90,
                     sock_fields, back=True)
    nets_of_pin = {1: "VDD", pins: "GND"} | {p: board_net_name(n) for p, _, n in channels if p != 1}
    for n in range(1, pins + 1):
        pad = sock.FindPadByNumber(str(n))
        px, py = pad.GetPosition().x / 1e6, pad.GetPosition().y / 1e6
        want = (pin_x(pins, n), Y_PADS)
        if abs(px - want[0]) > 1e-3 or abs(py - want[1]) > 1e-3:
            sys.exit(f"socket pad {n} at ({px:.3f}, {py:.3f}), expected {want}")
        pad.SetNet(net(nets_of_pin[n]))

    series_resistor = v.get("series_resistor", RES)
    pullup_resistor = v.get("pullup_resistor")
    pullup_via_xs = []
    # --- one LED + series R chain per channel; v2 also adds a signal-to-VDD pull-up
    for pin, silk, label in channels:
        led_part = v.get("pilot_led", LED) if pin == 1 else LED
        resistor = v.get("pilot_resistor", series_resistor) if pin == 1 else series_resistor
        x = pin_x(pins, pin)
        netname = board_net_name(label)
        knet = f"Net-(D{pin}-K)"                             # KiCad's auto name for the unlabelled LED-R net
        led = footprint(led_part["footprint"], f"D{pin}", led_part["value"], x, Y_LED, 90, led_part["fields"])
        a, k = led.FindPadByNumber("2"), led.FindPadByNumber("1")
        if abs(a.GetPosition().y / 1e6 - (Y_LED - LED_PAD_DY)) > 1e-3:
            sys.exit("LED orientation: anode must face the socket row")
        a.SetNet(net(netname))
        k.SetNet(net(knet))
        res = footprint(resistor["footprint"], f"R{pin}", resistor["value"],
                        x, Y_RES, 0, resistor["fields"])
        res.FindPadByNumber("1").SetNet(net(knet))
        res.FindPadByNumber("2").SetNet(net("GND"))
        track(x, Y_PADS, x, Y_LED - LED_PAD_DY, W_SIGNAL, netname)
        track(x, Y_LED + LED_PAD_DY, x - RES_PAD_DX, Y_RES, W_THIN, knet)
        track(x + RES_PAD_DX, Y_RES, x + RES_PAD_DX, Y_RAIL, W_THIN, "GND")
        if pullup_resistor and label != "VDD":
            pullup_x, pullup_y = x + 1.1, 3.2
            pu = footprint(pullup_resistor["footprint"], f"RPU{pin}", pullup_resistor["value"],
                           pullup_x, pullup_y, 90, pullup_resistor["fields"])
            signal_pad, vdd_pad = pu.FindPadByNumber("1"), pu.FindPadByNumber("2")
            signal_pad.SetNet(net(netname))
            vdd_pad.SetNet(net("VDD"))
            sx, sy = signal_pad.GetPosition().x / 1e6, signal_pad.GetPosition().y / 1e6
            vx, vy = vdd_pad.GetPosition().x / 1e6, vdd_pad.GetPosition().y / 1e6
            track(x, sy, sx, sy, W_THIN, netname)
            pullup_via_xs.append(pullup_x)
            track(vx, vy, pullup_x, 1.8, W_THIN, "VDD")
            via(pullup_x, 1.8, "VDD")
        legend(silk, x)

    if pullup_resistor:
        # A bottom-layer rail avoids crossing the independent signal traces on the top layer.
        x_first = pin_x(pins, 1)
        track(x_first, Y_PADS, x_first, 1.8, W_THIN, "VDD", pcbnew.B_Cu)
        track(x_first, 1.8, min(pullup_via_xs), 1.8, W_THIN, "VDD", pcbnew.B_Cu)

    # --- GND: rail along the probe-side edge, fed from the last pin
    x_gnd, x_first = pin_x(pins, pins), pin_x(pins, 1)
    track(x_gnd, Y_PADS, x_gnd, Y_RAIL, W_RAIL, "GND")
    track(x_gnd, Y_RAIL, x_first + RES_PAD_DX, Y_RAIL, W_RAIL, "GND")
    legend("GND", x_gnd)

    # --- back-side legend (mirrored, readable when the board is held socket-up for plugging)
    text("1", x_first, Y_LETTERS, pcbnew.B_SilkS, 1.2, 0.2, mirrored=True)
    text(str(pins), x_gnd, Y_LETTERS, pcbnew.B_SilkS, 1.2, 0.2, mirrored=True)
    if pullup_resistor:
        text(f"{pullup_resistor['value'].replace('k', 'K')} pullup",
             L / 2, Y_LETTERS, pcbnew.B_SilkS, 0.8, 0.12, mirrored=True)
    # two lines of 1.0 mm text (~0.9 mm per character) must stay inside the board length
    if pins >= 10:
        lines = [f"{name} {v.get('revision', 'v1.0')} {TODAY}",
                 f"(C) 2026 J. Hoppe - pin 1 = VDD, pin {pins} = GND"]
    else:
        lines = [v.get("silk_name", name), f"{v.get('revision', 'v1.0')} (C) J.Hoppe"]
    for i, line in enumerate(lines):
        text(line, L / 2, 7.4 + i * 1.7, pcbnew.B_SilkS, 1.0, 0.15, mirrored=True)

    # --- title block (decision 004: header lives in the title block of KiCad files)
    tb = board.GetTitleBlock()
    tb.SetTitle(v["title"])
    tb.SetDate(TODAY)
    tb.SetRevision(v.get("revision", "v1.0"))
    tb.SetCompany(COPYRIGHT)
    tb.SetComment(0, f"Generated {TODAY} by tester-hw/stearns/pcb-v2/tools/{GENERATOR} (placed + routed by script); spec E12/E14 in doc/circuits.md")
    tb.SetComment(1, f"{LICENSE} Doc: pcb-v2/doc/lamp_rows_doc.md")
    board.SetTitleBlock(tb)

    out = PROJECT_DIR / f"{name}.kicad_pcb"
    pcbnew.SaveBoard(str(out), board)
    return out


# ----------------------------------------------------------------------------
# verification
# ----------------------------------------------------------------------------


def sch_netlist(sch: Path) -> dict[str, set[tuple[str, str]]]:
    out = Path(tempfile.mkdtemp()) / (sch.stem + ".xml")
    r = run_kicad_cli("sch", "export", "netlist", "--format", "kicadxml", "--output", str(out), str(sch))
    if r.returncode != 0:
        sys.exit(f"netlist export failed:\n{r.stdout}\n{r.stderr}")
    root = ET.parse(out).getroot()
    nets: dict[str, set[tuple[str, str]]] = {}
    for n in root.find("nets"):
        nodes = {(nd.get("ref"), nd.get("pin")) for nd in n}
        if len(nodes) > 1:
            nets[n.get("name")] = nodes                     # names as KiCad gives them (local labels: "/L_A")
    return nets


def pcb_netlist(pcb: Path) -> dict[str, set[tuple[str, str]]]:
    board = pcbnew.LoadBoard(str(pcb))
    nets: dict[str, set[tuple[str, str]]] = defaultdict(set)
    for fp in board.GetFootprints():
        for pad in fp.Pads():
            if pad.GetNetname():
                nets[pad.GetNetname()].add((fp.GetReference(), pad.GetNumber()))
    return {n: s for n, s in nets.items() if len(s) > 1}


def report_count(path: Path, key: str) -> tuple[int, list[str]]:
    data = json.loads(path.read_text(encoding="utf-8"))
    items = []
    for sheet_or_board in data.get("sheets", [data]):
        for vio in sheet_or_board.get(key, []):
            items.append(f"{vio.get('severity')}: {vio.get('type')} - {vio.get('description')}")
    return len(items), items


def verify(name: str) -> bool:
    ok = True
    sch, pcb = PROJECT_DIR / f"{name}.kicad_sch", PROJECT_DIR / f"{name}.kicad_pcb"
    tmp = Path(tempfile.mkdtemp())

    erc = tmp / "erc.json"
    r = run_kicad_cli("sch", "erc", "--format", "json", "--severity-all", "--output", str(erc), str(sch))
    if erc.exists():
        n, items = report_count(erc, "violations")
        print(f"  ERC: {n} finding(s)")
        for it in items:
            print("    " + it)
        ok &= n == 0
    else:
        ok = False
        print(f"  ERC did not run: {r.stdout} {r.stderr}")

    drc = tmp / "drc.json"
    r = run_kicad_cli("pcb", "drc", "--format", "json", "--severity-all", "--schematic-parity", "--output", str(drc), str(pcb))
    if drc.exists():
        n_v, items = report_count(drc, "violations")
        n_u, unconnected = report_count(drc, "unconnected_items")
        n_p, parity = report_count(drc, "schematic_parity")
        print(f"  DRC: {n_v} violation(s), {n_u} unconnected, {n_p} schematic-parity finding(s)")
        for it in items + unconnected + parity:
            print("    " + it)
        ok &= n_v == 0 and n_u == 0 and n_p == 0
    else:
        ok = False
        print(f"  DRC did not run: {r.stdout} {r.stderr}")

    # pad-level connectivity: every schematic net must be the same node set on the board
    s_nets, p_nets = sch_netlist(sch), pcb_netlist(pcb)
    by_nodes_pcb = {frozenset(v): k for k, v in p_nets.items()}
    for sname, nodes in s_nets.items():
        pname = by_nodes_pcb.get(frozenset(nodes))
        if pname is None:
            ok = False
            print(f"  NET {sname} {sorted(nodes)} not found on the board")
        elif pname != sname:
            ok = False
            print(f"  NET {sname} is called {pname} on the board")
    extra = set(p_nets) - set(s_nets)
    if extra:
        ok = False
        print(f"  board-only nets: {sorted(extra)}")
    print(f"  netlist: {len(s_nets)} nets in the schematic, {len(p_nets)} on the board")
    print(f"verify {name}: {'OK' if ok else 'FAILED'}")
    return ok


# ----------------------------------------------------------------------------
# main
# ----------------------------------------------------------------------------


def generate(name: str) -> None:
    v = VARIANTS[name]
    sheet = draw_schematic(name, v)
    sheet.write(PROJECT_DIR / f"{name}.kicad_sch", title_block(name, v))
    write_project(name, sheet)
    build_board(name, v, sheet)
    print(f"wrote {name}.kicad_sch / .kicad_pro / .kicad_pcb  ({board_length(v['pins']):.2f} x {BOARD_W} mm, "
          f"{len(channel_list(v))} LEDs)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--only", choices=sorted(VARIANTS), help="generate one variant only")
    ap.add_argument("--no-verify", action="store_true")
    ap.add_argument("--verify-only", action="store_true", help="run ERC/DRC/netlist checks on the existing files")
    args = ap.parse_args()
    if pcbnew is None:
        sys.exit("run this with KiCad's python.exe (needs the pcbnew module), see the module docstring")
    names = [args.only] if args.only else sorted(VARIANTS)
    ok = True
    for name in names:
        if not args.verify_only:
            generate(name)
        if not args.no_verify:
            ok &= verify(name)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
