<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-26; change history: git. -->

# Stearns v2 BOM — task prompt and tool notes

The v2 parts list is **generated**: [tools/make_bom.py](../tools/make_bom.py) →
[bom.ods](../bom.ods). This file keeps the *task* that produced the tool, so it
can be refined and re-run (e.g. after a schematic change or for a price
refresh). Status of the v2 board itself: [doc.md](doc.md); the ECOs built into v2:
[circuits.md](circuits.md) § Changes against the v1 board.

## 1. Prompt (reconstructed 2026-11-26)

The chat session that wrote `make_bom.py` was deleted before it was saved;
the prompt below was reconstructed from the script and its docstring the
same morning. Wording is the AI's, the requirements are read from the code.
Edit freely — this is the version to reuse.

> Generate a BOM for the Stearns v2 board as `tester-hw/stearns/pcb-v2/bom.ods`,
> written by a Python tool `tools/make_bom.py`. **File format: LibreOffice
> Calc** (`.ods`, via odfpy); **price cells are currency-formatted (EUR)**,
> quantities plain numbers, derived values formulas. It succeeds Vince's 2024
> sheet (`../pcb/bom-stearns.xls`, JH's working copy `../pcb/bom.ods`).
>
> - **Source of truth is the schematic** `Stearns-v2.kicad_sch`: export the
>   netlist with `kicad-cli` (KiCad 10) and take value, symbol and footprint
>   from there. Do not type the parts list by hand.
> - **Keep Vince's columns** — Qty | Value | Device | Package | Mouser |
>   Description | Parts | Reichelt | Info — one row per value/type, not per
>   reference; extend them as listed next (layout in § 2).
> - **Add**: a "boards to build" cell at the top; Qty total = Qty/board ×
>   boards; an *In stock* column typed by hand (must survive re-generation)
>   and *To order* = Qty total − In stock, clipped at 0; Mouser *and*
>   Reichelt article numbers (Reichelt as links into the shop), single-piece
>   prices (EUR incl. VAT), per-line order cost and a sum per supplier — as
>   spreadsheet formulas so the sheet recalculates in LibreOffice. State the
>   lookup date and "re-check before ordering"; unknown prices show as `?`,
>   never as 0.
> - **Pin headers**: do not list every header as a part. Sum the pins of all
>   2.54 mm headers (lamp 4 × 1×20, probe 4 × 1×22, 19 single posts, straps
>   `AA2-JP1 … BT1-JP1` + `JP1` as 7 × 1×2, `PL1` 1×6, farm 4 × 2×18) and
>   convert into 1×40 / 2×40 strips to buy (`CEILING`). Count the shunts:
>   72 farm + 6 straps + JP1.
> - Include the **off-schematic items**: 5 DIP-28 sockets, 4 female 1×20 for
>   the lamp boards plus 1×6 sockets for the probe lamp board cut from a 1×20
>   strip (3 per strip), 2 DEC module connectors (M916 type, part number
>   open), `J3` as shrouded right-angle 2×20 box header, `J2` cut from a
>   right-angle 1×40 strip.
> - Reflect the **current ECO state**: C9 = 1000 µF (E10, was 220 µF),
>   R2 = 220 Ω (E18), R12 = 470 Ω / R14 = 100 Ω (E16), straps as 1×2 headers
>   with shunts (E12), POWER0 = AKL 059-06 (E17), UUT0 = Goobay 10020.
> - **Consistency check**: every schematic reference must be covered by
>   exactly one BOM line (mounting holes `H1–H6` excepted); abort with an
>   error on missing / double / unknown references, so a changed schematic
>   breaks the BOM instead of silently dropping a part.
> - Header per decision 004; docstring and comments for inspection.

## 2. The sheet and how to run the tool

```text
cd tester-hw/stearns/pcb-v2
python tools/make_bom.py        # needs odfpy; kicad-cli path is set in the script
```

`bom.ods` has one sheet `BOM`:

| Rows | Content |
|---|---|
| 1 | `boards to build` — the one input cell (**B1**); every total scales with it |
| 3 | column heads: Qty/board · Qty total · **In stock** · **To order** · Value · Device (KiCad symbol) · Package (footprint) · Mouser · Mouser EUR 1 pc · Mouser EUR order · Description · Parts · Reichelt (link) · Reichelt EUR 1 pc · Reichelt EUR order · Info |
| 4 … | one line per purchasable item; Qty/board of the strip/shunt lines comes from the pin block below; `?` = price not found |
| totals | `Totals (order)` per supplier — price of the *To order* quantity |
| pin block | pieces × pins × rows per header family → single-/double-row pins per board → 1×40 / 2×40 strips (`CEILING`) and shunt count (72 + 6 + 1) |

Prices and article numbers live in the `LINES` table of the script
(`LOOKUP_DATE` says when they were last checked); Reichelt names are
hyperlinks to `reichelt.de/…/shop/suche/<article>`. After a schematic
change: run, fix the "BOM/schematic mismatch" error by editing
`LINES`/`HEADERS`, run again.

**Inventory**: type what you already have into the sheet's *In stock*
column — the script reads it back from the existing `bom.ods` on every run
(matched by the *Value* text) and warns on stderr if a count belongs to a
Value that no longer exists. *To order* = `MAX(0; Qty total − In stock)`;
the *EUR order* columns and the totals price the to-order quantity, so with
an empty stock column they show the full cost.

## 3. Status

- 2026-11-26 — script and sheet exist; part mapping and pin arithmetic
  done. **Reichelt column filled** (article names and 1-pc prices read from
  reichelt.de search listings the same day; each article name links to its
  Reichelt search page). Availability notes for the LEDs in the Info
  column. **Mouser column open**: the shop blocks automated lookups
  (CAPTCHA); fill by hand before ordering. DEC module connector part
  number: open (Vince: 2 × M916 ≈ $8.67 each).
- 2026-11-26, later — JH: the 1×6 lamp-board socket is **cut from a 1×20
  strip** (6+1+6+1+6 = 3 pieces per strip; Qty total = `CEILING(boards/3)`),
  no separate article. **C1 open**: the footprint is 8 mm / RM 5, which
  Reichelt serves only with `RAD FC 47/63` (listed RM 5,0; the Panasonic FC
  datasheet says 3.5 mm for 8 mm cans — verify before ordering). A 100 µF in
  8 mm / RM 5 does not exist there: 100 µF is 10 mm / RM 5 (`RAD 100/63`) or
  8 mm / RM 3.5 (`RAD 100/35`, like C9's footprint) — JH to decide value and
  footprint.
- 2026-11-26, morning — JH's additions: **In stock / To order columns**
  (stock survives re-generation, order quantity clipped at 0, supplier
  totals price the order quantity), **EUR currency format** on all price
  cells, spec fixed to LibreOffice Calc. Verified with a headless
  LibreOffice conversion: formulas evaluate, Reichelt order total for one
  board = 24,41 € (DEC connectors and Mouser items still unpriced).

## 4. Open

- Mouser column (hand lookup or API key).
- C1 value/footprint (above).
- DEC module connector article (2 per board, M916/EDAC type).
- Whether C1's `RAD FC 47/63` really is RM 5 (Reichelt listing vs. Panasonic
  datasheet) — check the part in hand before soldering.
