#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-26; change history: git.
"""make_bom.py — writes ``pcb-v2/bom.ods`` (the successor of Vince's 2024 BOM sheet).

File format: LibreOffice Calc (OpenDocument spreadsheet, written with odfpy); price cells
carry the EUR currency format, quantities are plain numbers, everything derived is a
formula so the sheet recalculates in Calc.

The part list comes from the schematic: ``kicad-cli sch export netlist`` gives every
component with value, KiCad symbol and footprint; the LINES table below maps those
groups onto purchasable items (one row per value/type, Vince's layout: Qty | Value |
Device | Package | Mouser | Description | Parts | Reichelt | Info) and adds the
supplier data: Reichelt article name, Mouser part number, single-piece prices (looked
up on the date given in LOOKUP_DATE — re-check before ordering).

Added over Vince's sheet: one top-level cell "boards to build"; Qty total = Qty/board
× that cell; "In stock" (typed by hand, carried over from the previous sheet on every
re-run, matched by Value) and "To order" = max(0, Qty total − In stock); price columns
and order totals per supplier (formulas, so the sheet recalculates in LibreOffice); a
pin-header block that sums the pins of all 2.54 mm headers and turns them into
1×40 / 2×40 strips (``=CEILING(pins*boards/40)``), and the shunt count
(72 farm + 6 straps + JP1).

The script checks that every schematic reference is covered exactly once (mounting
holes excepted) so a changed schematic shows up as an error here, not as a missing part.

Usage:  python tools/make_bom.py            (from pcb-v2/; needs odfpy)
"""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import urllib.parse
import xml.etree.ElementTree as ET
from pathlib import Path

from odf.number import CurrencyStyle, CurrencySymbol, Number
from odf.number import Text as NumberText
from odf.opendocument import OpenDocumentSpreadsheet
from odf.style import Style, TableColumnProperties, TextProperties
from odf.table import Table, TableColumn, TableRow, TableCell
from odf.text import A, P

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
SCH = PROJECT / "Stearns-v2.kicad_sch"
OUT = PROJECT / "bom.ods"
KICAD_CLI = Path(r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe")

LOOKUP_DATE = "2026-11-26"
BOARDS_DEFAULT = 1
# Reichelt's search URL; an exact article name as the term lands on a one-hit list.
REICHELT_SEARCH = "https://www.reichelt.de/de/de/shop/suche/"

# ----------------------------------------------------------------------------
# BOM lines. refs: schematic references covered by the line (checked against the
# netlist).  qty: pieces per board; None = computed in the header block (see HEADERS).
# total: optional formula for the "Qty total" cell (default qty x boards) - used for
# items cut from a longer strip, where the piece count is not a multiple of the boards.
# Prices: EUR incl. VAT for one piece, None = not found / not verified.
# Reichelt: article names and 1-pc prices read from reichelt.de search listings on
# LOOKUP_DATE; the sheet links each article name to its search page. Mouser: the shop
# blocks automated access (CAPTCHA) - columns left open, fill by hand before ordering.
# ----------------------------------------------------------------------------
LINES = [
    # value, refs, mouser part, mouser EUR, description, reichelt article, reichelt EUR, info
    dict(value="100nF", refs="C2 C3 C4 C5 C6 C7", mouser=None, m_eur=None,
         desc="ceramic capacitor, 5 mm pitch", reichelt="X7R-5 100N", r_eur=0.05,
         info="expander decoupling; Vince: Z5U-5 100N (same price)"),
    dict(value="47uF", refs="C1", mouser=None, m_eur=None,
         desc="electrolytic radial, D8 P5, >= 16 V", reichelt="RAD FC 47/63", r_eur=0.32,
         info="VPP bulk; only 8 mm part Reichelt lists as RM 5,0 (Panasonic FC datasheet says 3.5 mm - verify); "
              "no 100 uF in 8 mm/RM 5 exists: 100 uF is 10 mm/RM 5 (RAD 100/63 0.15) or 8 mm/RM 3.5 (RAD 100/35 0.10)"),
    dict(value="3.3nF", refs="C8", mouser=None, m_eur=None,
         desc="ceramic capacitor, 5 mm pitch", reichelt="X7R-5 3,3N MUR", r_eur=0.04, info="E2 RESET-N filter"),
    dict(value="1000uF", refs="C9", mouser=None, m_eur=None,
         desc="electrolytic radial, D8 P3.5, >= 10 V, low ESR", reichelt="FC-A 1000U 10B", r_eur=0.53,
         info="E10 VCC_PI hold-up (was 220 uF); Panasonic FC 8 mm (RM 3.5 per series data)"),
    dict(value="1N4001", refs="D1 D2", mouser=None, m_eur=None,
         desc="diode DO-41", reichelt="1N 4001", r_eur=0.03, info="VDD = VCC - 2 diode drops"),
    dict(value="LED 5 mm green", refs="GREEN0 PWR0", mouser=None, m_eur=None,
         desc="LED 5 mm, diffused", reichelt="5003G6D-EHB-S", r_eur=0.09,
         info="LED0 indicator, PWR pilot; 11-26: backordered, alt. 5003G6D-EPB-P 0.05"),
    dict(value="LED 5 mm yellow", refs="YELLOW0 UUT_PWR0", mouser=None, m_eur=None,
         desc="LED 5 mm, diffused", reichelt="5003Y1D-EHC-B", r_eur=0.07,
         info="LED1 indicator, UUT_PWR pilot; 11-26: sold out, alt. 5003Y1D-EHB-A 0.06"),
    dict(value="LED 5 mm red", refs="RED1 RED2", mouser=None, m_eur=None,
         desc="LED 5 mm, diffused", reichelt="5003R2D-EHA-S", r_eur=0.06, info="LED2/LED3 indicators"),
    dict(value="MCP23S17-E/SP", refs="IC1 IC2 IC3 IC4 IC5", mouser=None, m_eur=None,
         desc="16-bit SPI I/O expander, DIP-28", reichelt="MCP 23S17-E/SP", r_eur=1.99, info=""),
    dict(value="DIP-28 socket, narrow", refs="", qty=5, mouser=None, m_eur=None,
         desc="IC socket 28-pin 7.62 mm, precision", reichelt="GS 28P-S", r_eur=0.45,
         info="one per MCP23S17; cheap spring-contact alt. GS 28-S 0.14 (Vince)", device="-", package="DIP-28_W7.62mm"),
    # resistors, 0207 metal film 1 %
    dict(value="100K", refs="R1 R15", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 100K", r_eur=0.09,
         info="VPP sense (E1)"),
    dict(value="220", refs="R2", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 220", r_eur=0.08,
         info="E18 green LED0 (was 300)"),
    dict(value="330", refs="R3 R4 R5", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 330", r_eur=0.07,
         info="indicator LEDs"),
    dict(value="180", refs="R6 R7", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 180", r_eur=0.11,
         info="LOADL1/3"),
    dict(value="560", refs="R8 R9", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 560", r_eur=0.07,
         info="LOADL pull-ups (E3)"),
    dict(value="2K", refs="R10", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 2,00K", r_eur=0.09,
         info="LOADHI3"),
    dict(value="5.6K", refs="R11", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 5,60K", r_eur=0.07,
         info="LOADHI1"),
    dict(value="470", refs="R12", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 470", r_eur=0.07,
         info="E16 UUT_PWR LED (was 1k||1k)"),
    dict(value="100", refs="R14", mouser=None, m_eur=None, desc="resistor 0207 1 %", reichelt="METALL 100", r_eur=0.09,
         info="E16 PWR LED (was 300)"),
    dict(value="2.2K", refs="R16 R18 R20 R22 R24", mouser=None, m_eur=None, desc="resistor 0207 1 %, vertical",
         reichelt="METALL 2,20K", r_eur=0.14, info="E4 MISO divider, series"),
    dict(value="3.3K", refs="R17 R19 R21 R23 R25", mouser=None, m_eur=None, desc="resistor 0207 1 %, vertical",
         reichelt="METALL 3,30K", r_eur=0.15, info="E4 MISO divider, shunt"),
    dict(value="0R", refs="R28", mouser=None, m_eur=None, desc="resistor 0207 (0 Ohm / wire link)", reichelt="METALL 0,00",
         r_eur=0.11, info="E10 inrush position"),
    # connectors / mechanics
    dict(value="pin header 1x40 straight", refs="", qty=None, key="1x40", mouser=None, m_eur=None,
         desc="2.54 mm male strip, cut to length", reichelt="SL 1X40G 2,54", r_eur=0.30,
         info="see header block: lamp 4x20, probe 4x22, posts 19x1, straps/JP1 7x2, PL1 1x6",
         device="Conn_01xNN", package="PinHeader_1xNN_P2.54mm_Vertical"),
    dict(value="pin header 2x40 straight", refs="", qty=None, key="2x40", mouser=None, m_eur=None,
         desc="2.54 mm male strip, double row, cut to 2x18", reichelt="SL 2X40G 2,54", r_eur=0.36,
         info="jumper farm AX1 AX2 BX1 BX2 (two 2x18 per strip)",
         device="Conn_02x18_Odd_Even", package="PinHeader_2x18_P2.54mm_Vertical"),
    dict(value="pin header 1x40 right-angle", refs="J2", qty=1, mouser=None, m_eur=None,
         desc="2.54 mm male strip, angled; 2 pins used", reichelt="SL 1X40W 2,54", r_eur=0.30,
         info="E5 external VDD header J2 (1x2 angled)"),
    dict(value="box header 2x20 right-angle", refs="J3", mouser=None, m_eur=None,
         desc="shrouded IDC header 40-pin, angled, THT", reichelt="WSL 40W", r_eur=0.33,
         info="E10 RPi ribbon cable"),
    dict(value="jumper shunt 2.54 mm", refs="", qty=None, key="shunts", mouser=None, m_eur=None,
         desc="closed shunt, 2.54 mm", reichelt="JUMPER 2,54 SW", r_eur=0.02,
         info="72 farm + 6 straps (AA2-JP1 ..) + JP1; red with grip tab: JUMPER 2,54GL RT 0.03 (Vince)",
         device="-", package="-"),
    dict(value="female header 1x20", refs="", qty=4, mouser=None, m_eur=None,
         desc="2.54 mm pin socket, straight, THT", reichelt="BL 1X20G8 2,54", r_eur=0.30,
         info="lamp boards lamp_rows J1 (soldered on the lamp board, back side)",
         device="Conn_01x20_Socket", package="PinSocket_1x20_P2.54mm_Vertical"),
    dict(value="female header 1x6 (cut from 1x20)", refs="", qty=1, total="CEILING([.$B$1]/3;1)",
         mouser=None, m_eur=None,
         desc="2.54 mm pin socket, straight, THT; one 1x20 strip cut 6+1+6+1+6 = 3 pieces",
         reichelt="BL 1X20G8 2,54", r_eur=0.30,
         info="probe lamp board lamp_rows_probe J1; Qty total = strips to buy (3 sockets per strip, JH 2026-11-26)",
         device="Conn_01x06_Socket", package="PinSocket_1x06_P2.54mm_Vertical"),
    dict(value="AKL 059-06", refs="POWER0", mouser=None, m_eur=None,
         desc="screw terminal 6-pole 3.5 mm, Metz Connect type 059", reichelt="AKL 059-06", r_eur=0.92,
         info="E17 +5 V input"),
    dict(value="Goobay 10020", refs="UUT0", mouser=None, m_eur=None,
         desc="sub-mini toggle SPDT on-on, solder lugs (MTS-102 type)", reichelt="GOOBAY 10020", r_eur=0.66,
         info="UUT power switch; fits the 7101 footprint"),
    dict(value="DEC module connector", refs="J1", qty=2, mouser=None, m_eur=None,
         desc="2 x 36-pin flipchip socket (EDAC / M916 type)", reichelt=None, r_eur=None,
         info="part numbers: to be decided (Vince: 2 x M916 ~ $8.67 each)"),
]

# header groups for the pin-count block: label, refs, rows x pins per piece
HEADERS = [
    ("lamp headers AL1 AL2 BL1 BL2", "AL1 AL2 BL1 BL2", 1, 20),
    ("probe headers AP1 AP2 BP1 BP2", "AP1 AP2 BP1 BP2", 1, 22),
    ("single posts (GND, LED, LOAD, PROBE, VPP)", "GND0 GNDL0 GNDL1 GNDL2 GNDL3 GNDPROBE0 LED0 LED1 LED2 LED3 "
     "LOADHI1 LOADHI3 LOADL1 LOADL3 PROBE1 PROBE2 PROBE3 PROBE4 VPP0", 1, 1),
    ("straps AA2-JP1 .. BT1-JP1 + JP1", "AA2-JP1 AC2-JP1 AT1-JP1 BA2-JP1 BC2-JP1 BT1-JP1 JP1", 1, 2),
    ("probe lamp header PL1", "PL1", 1, 6),
    ("jumper farm AX1 AX2 BX1 BX2", "AX1 AX2 BX1 BX2", 2, 18),
]
IGNORED_REFS = {"H1", "H2", "H3", "H4", "H5", "H6"}


def netlist() -> dict[str, dict]:
    out = Path(tempfile.mkdtemp()) / "v2.xml"
    subprocess.run([str(KICAD_CLI), "sch", "export", "netlist", "--format", "kicadxml", "--output", str(out), str(SCH)],
                   check=True, capture_output=True)
    comps = {}
    for c in ET.parse(out).getroot().find("components"):
        fp = c.find("footprint")
        comps[c.get("ref")] = dict(value=c.find("value").text or "",
                                   symbol=c.find("libsource").get("part"),
                                   footprint=(fp.text or "").split(":")[-1] if fp is not None else "")
    out.unlink()
    return comps


def read_stock(path: Path) -> dict[str, float]:
    """Hand-entered 'In stock' counts from the previous bom.ods, keyed by the Value column.

    The sheet is regenerated on every run, so this is what keeps JH's inventory numbers
    alive. Lines whose Value text changed in LINES lose their count (reported on stderr).
    """
    if not path.exists():
        return {}
    ns = {"table": "urn:oasis:names:tc:opendocument:xmlns:table:1.0",
          "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0"}
    import zipfile
    root = ET.fromstring(zipfile.ZipFile(path).read("content.xml"))
    rows = []
    for tr in next(root.iter(f"{{{ns['table']}}}table")).iter(f"{{{ns['table']}}}table-row"):
        cells = []
        for tc in tr.findall(f"{{{ns['table']}}}table-cell"):
            rep = int(tc.get(f"{{{ns['table']}}}number-columns-repeated") or 1)
            val = tc.get(f"{{{ns['office']}}}value")
            text = "".join(tc.itertext())
            cells += [(val, text)] * min(rep, 32)
        rows.append(cells)
    try:
        head = [t for _, t in rows[2]]
        iv, istock = head.index("Value"), head.index("In stock")
    except (IndexError, ValueError):
        return {}                                         # older sheet without the column
    stock = {}
    for cells in rows[3:]:
        if len(cells) > max(iv, istock) and cells[iv][1] and cells[istock][0] not in (None, ""):
            stock[cells[iv][1]] = float(cells[istock][0])
    known = {ln["value"] for ln in LINES}
    for v in sorted(set(stock) - known):
        if stock[v]:
            print(f"warning: stock count {stock[v]:g} for '{v}' dropped - no such Value in LINES any more",
                  file=sys.stderr)
    return stock


def main() -> None:
    comps = netlist()
    covered = []
    for ln in LINES:
        covered += ln["refs"].split()
    for _, refs, _, _ in HEADERS:
        covered += refs.split()
    missing = sorted(set(comps) - set(covered) - IGNORED_REFS)
    double = sorted({r for r in covered if covered.count(r) > 1})
    unknown = sorted(set(covered) - set(comps))
    if missing or double or unknown:
        sys.exit(f"BOM/schematic mismatch - missing: {missing}, double: {double}, unknown: {unknown}")

    doc = OpenDocumentSpreadsheet()
    bold = Style(name="bold", family="table-cell")
    bold.addElement(TextProperties(fontweight="bold"))
    doc.automaticstyles.addElement(bold)
    wide = Style(name="wide", family="table-column")
    wide.addElement(TableColumnProperties(columnwidth="4.5cm"))
    narrow = Style(name="narrow", family="table-column")
    narrow.addElement(TableColumnProperties(columnwidth="1.6cm"))
    doc.automaticstyles.addElement(wide)
    doc.automaticstyles.addElement(narrow)
    # price cells: currency format "1,99 €" (German locale), so Calc shows and sums them as money
    eur_fmt = CurrencyStyle(name="EUR-de", language="de", country="DE")
    eur_fmt.addElement(Number(decimalplaces=2, minintegerdigits=1, grouping="true"))
    eur_fmt.addElement(NumberText(text=" "))
    eur_fmt.addElement(CurrencySymbol(language="de", country="DE", text="€"))
    doc.automaticstyles.addElement(eur_fmt)
    eur = Style(name="eur", family="table-cell", datastylename="EUR-de")
    doc.automaticstyles.addElement(eur)
    eur_bold = Style(name="eur_bold", family="table-cell", datastylename="EUR-de")
    eur_bold.addElement(TextProperties(fontweight="bold"))
    doc.automaticstyles.addElement(eur_bold)

    sheet = Table(name="BOM")
    # column layout - formulas are built from this map, so inserting a column is safe
    COLS = ["Qty/board", "Qty total", "In stock", "To order", "Value", "Device (KiCad symbol)",
            "Package (footprint)", "Mouser", "Mouser EUR 1 pc", "Mouser EUR order", "Description", "Parts",
            "Reichelt", "Reichelt EUR 1 pc", "Reichelt EUR order", "Info"]
    C = {name: chr(ord("A") + i) for i, name in enumerate(COLS)}
    widths = {"Qty/board": narrow, "Qty total": narrow, "In stock": narrow, "To order": narrow,
              "Mouser EUR 1 pc": narrow, "Mouser EUR order": narrow, "Reichelt EUR 1 pc": narrow,
              "Reichelt EUR order": narrow}
    for name in COLS:
        sheet.addElement(TableColumn(stylename=widths.get(name, wide)))
    stock = read_stock(OUT)                                    # hand-entered counts from the previous sheet

    def cells(**by_name):
        """Row as a list, cells addressed by column name (missing = empty)."""
        return [by_name.get(name, "") for name in COLS]

    def row(cells, style=None):
        tr = TableRow()
        st = {"stylename": style} if style is not None else {}
        for c in cells:
            if isinstance(c, tuple):
                # ("formula", "..."), ("float", 1.0), ("link", text, url), ("eur", 1.99), ("eurf", "formula")
                kind, *v = c
                money = eur_bold if style is bold else eur
                if kind == "formula":
                    tc = TableCell(formula="of:=" + v[0], valuetype="float")
                elif kind == "eurf":
                    tc = TableCell(formula="of:=" + v[0], valuetype="currency", currency="EUR", stylename=money)
                elif kind == "eur":
                    tc = TableCell(valuetype="currency", currency="EUR", value=str(v[0]), stylename=money)
                elif kind == "link":
                    tc = TableCell(valuetype="string", **st)
                    p = P()
                    p.addElement(A(href=v[1], text=v[0]))
                    tc.addElement(p)
                else:
                    tc = TableCell(valuetype="float", value=str(v[0]), **st)
            elif c is None or c == "":
                tc = TableCell()
            else:
                tc = TableCell(valuetype="string", **st)
                tc.addElement(P(text=str(c)))
            tr.addElement(tc)
        sheet.addElement(tr)

    def reichelt_cell(article):
        if not article:
            return ""
        return ("link", article, REICHELT_SEARCH + urllib.parse.quote(article, safe=""))

    row(["boards to build", ("float", BOARDS_DEFAULT), "", "", "Stearns v2 BOM - generated by tools/make_bom.py from "
         "Stearns-v2.kicad_sch; prices: single piece, EUR incl. VAT, looked up " + LOOKUP_DATE +
         " - re-check before ordering. 'In stock' is typed by hand and survives a re-run (matched by Value); "
         "'To order' = Qty total - In stock, not below 0; EUR order columns price the To-order quantity"], bold)
    row([])
    row(COLS, bold)
    first_line = 4
    r = first_line
    header_block_start = first_line + len(LINES) + 3          # lines, blank, totals, blank
    # header block: F pieces, G pins/piece, H rows, I pins/board, J pins total; strip/shunt rows at +10..+12
    HB = dict(pieces="F", pins="G", rows="H", board="I", total="J")
    carried = 0
    for i, ln in enumerate(LINES):
        refs = ln["refs"].split()
        ex = comps.get(refs[0]) if refs else None
        device = ln.get("device", ex["symbol"] if ex else "-")
        package = ln.get("package", ex["footprint"] if ex else "-")
        key = ln.get("key")
        if key:
            krow = header_block_start + 10 + ["1x40", "2x40", "shunts"].index(key)
            qty_board = ("formula", f"[.{HB['pieces']}{krow}]")
            qty_total = ("formula", f"[.{HB['pins']}{krow}]")
        else:
            q = ln.get("qty", len(refs))
            qty_board = ("float", q)
            qty_total = ("formula", ln["total"]) if "total" in ln else ("formula", f"[.{C['Qty/board']}{r}]*[.$B$1]")
        in_stock = stock.get(ln["value"], 0)
        carried += in_stock != 0
        to_order = ("formula", f"MAX(0;[.{C['Qty total']}{r}]-[.{C['In stock']}{r}])")
        row(cells(**{
            "Qty/board": qty_board, "Qty total": qty_total, "In stock": ("float", in_stock), "To order": to_order,
            "Value": ln["value"], "Device (KiCad symbol)": device, "Package (footprint)": package,
            "Mouser": ln["mouser"] or "",
            "Mouser EUR 1 pc": ("eur", ln["m_eur"]) if ln["m_eur"] is not None else "?",
            "Mouser EUR order": ("eurf", f"[.{C['To order']}{r}]*[.{C['Mouser EUR 1 pc']}{r}]")
            if ln["m_eur"] is not None else "",
            "Description": ln["desc"], "Parts": " ".join(refs) if refs else "",
            "Reichelt": reichelt_cell(ln["reichelt"]),
            "Reichelt EUR 1 pc": ("eur", ln["r_eur"]) if ln["r_eur"] is not None else "?",
            "Reichelt EUR order": ("eurf", f"[.{C['To order']}{r}]*[.{C['Reichelt EUR 1 pc']}{r}]")
            if ln["r_eur"] is not None else "",
            "Info": ln["info"]}))
        r += 1
    last_line = r - 1
    row([])
    mo, ro = C["Mouser EUR order"], C["Reichelt EUR order"]
    row(cells(**{"Value": "Totals (order)",
                 "Mouser EUR order": ("eurf", f"SUM([.{mo}{first_line}:.{mo}{last_line}])"),
                 "Reichelt EUR order": ("eurf", f"SUM([.{ro}{first_line}:.{ro}{last_line}])"),
                 "Info": "'?' = price not found/verified - add by hand"}), bold)
    r += 2
    row([])
    r += 1
    assert r == header_block_start, (r, header_block_start)
    # ---- pin header block -------------------------------------------------
    row(["Pin headers 2.54 mm - pin arithmetic", "", "", "", "", "pieces", "pins/piece", "rows", "pins/board",
         "pins total (x boards)"], bold)
    r += 1
    hb_first = r
    for label, refs, rows_, pins in HEADERS:
        n = len(refs.split())
        row(["", "", "", "", label, ("float", n), ("float", pins), ("float", rows_),
             ("formula", f"[.F{r}]*[.G{r}]*[.H{r}]"), ("formula", f"[.I{r}]*[.$B$1]")])
        r += 1
    hb_last = r - 1
    row([])
    r += 1
    # single-row pins = all rows with rows == 1 ; double-row = rows == 2
    sr = f"SUMIF([.H{hb_first}:.H{hb_last}];1;[.I{hb_first}:.I{hb_last}])"
    dr = f"SUMIF([.H{hb_first}:.H{hb_last}];2;[.I{hb_first}:.I{hb_last}])"
    row(["", "", "", "", "single-row pins per board", "", "", "", ("formula", sr), ("formula", f"[.I{r}]*[.$B$1]")])
    sr_row = r; r += 1
    row(["", "", "", "", "double-row pins per board (2x18 x 4 = 144)", "", "", "", ("formula", dr),
         ("formula", f"[.I{r}]*[.$B$1]")])
    dr_row = r; r += 1
    assert r == header_block_start + 10, (r, header_block_start)
    # these three rows feed the key lines above: F = pieces per board, G = pieces total
    row(["", "", "", "", "-> 1x40 strips (CEILING(pins/40))", ("formula", f"CEILING([.I{sr_row}]/40;1)"),
         ("formula", f"CEILING([.J{sr_row}]/40;1)"), "", "", "", "per board / total; 207 pins -> 6 strips per board"])
    r += 1
    row(["", "", "", "", "-> 2x40 strips (two 2x18 per strip)", ("formula", f"CEILING([.I{dr_row}]/72;1)"),
         ("formula", f"CEILING([.J{dr_row}]/72;1)"), "", "", "", "a 2x40 yields two 2x18 (36+36 of 40 positions)"])
    r += 1
    row(["", "", "", "", "-> shunts (72 farm + 6 straps + JP1)", ("formula", "72+6+1"),
         ("formula", "(72+6+1)*[.$B$1]"), "", "", "", "farm 4x18 all populated; straps AA2-JP1.. and JP1 closed by default"])
    r += 1
    doc.spreadsheet.addElement(sheet)
    doc.save(str(OUT))
    print(f"wrote {OUT} ({len(LINES)} lines, {len(comps)} schematic parts covered, "
          f"{carried} stock counts carried over)")


if __name__ == "__main__":
    main()
