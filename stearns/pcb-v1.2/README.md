<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-23; change history: git. -->

# Stearns PCB v1.2 — "v1.1 in pure KiCad" (library migration, ECO E15)

KiCad project `Stearns-v1.2`: **the same physical board as
[../pcb-v1.1/](../pcb-v1.1/README.md)** (JH's reworked original, netlist
identical), but with **every Eagle-exhumer symbol and footprint replaced**
by KiCad 10 standard-library parts or own KiCad-native parts — the
prerequisite [E15](../pcb/eco.md#e15--library-migration-no-eagle-exhumer-symbols-or-footprints-prerequisite-of-v2)
of the v2 re-layout. Decided 2026-11-23 (JH: keep v1.1 as the record of
the current PCB fixes, run the conversion in parallel as v1.2).

## Board lines

| Line | Project | Meaning |
|---|---|---|
| **v1.0** | [../pcb/](../pcb/) `Stearns` | as fabricated from Vince's Gerbers — pristine reference, never edited |
| **v1.1** | [../pcb-v1.1/](../pcb-v1.1/) `Stearns-v1.1` | original board + ECOs implemented as physical rework (exhumer libraries) |
| **v1.2** | this dir, `Stearns-v1.2` | v1.1 netlist, KiCad-native libraries (E15); v2 forked from here 2026-11-24 |
| **v2.x** | [../pcb-v2/](../pcb-v2/doc/doc.md) `Stearns-v2` | full re-layout, next-gen PCB |

## Rules for this project

- **Netlist = v1.1.** Any difference to the v1.1 netlist must be one of
  the documented import defects in eco.md E15 (bracket pads on `GND`,
  `SO-E` label) — verified by netlist diff, never by eye.
- **No exhumed parts.** Standard parts are referenced from the KiCad 10
  installation (`Device`, `Interface_Expansion`, `Connector_Generic`,
  `power`, `Resistor_THT`, …); own parts live in
  [../kicad-lib/](../kicad-lib/) (`stearns26.kicad_sym`, `stearns26.pretty/`),
  referenced as `${KIPRJMOD}/../kicad-lib/…` (v2 carries its own frozen
  copy since 2026-12-19, see [../pcb-v2/README.md](../pcb-v2/README.md)).
- **The schematic is generated, then tidied by hand.** First version
  comes from the regeneration tool (see [doc.md](doc.md)); manual
  edits in Eeschema afterwards are fine — the tool is not re-run over
  a hand-edited schematic.
- **Layout file is placement-only**: board outline, holes and the
  module connector at the v1.0 position (serves as the pad-geometry
  check of the own connector footprint); no tracks — the physical
  rework is documented in [../pcb/assembly.md](../pcb/assembly.md).
- **Shared documentation stays in [../pcb/](../pcb/)**; status of this
  project lives in [doc.md](doc.md).
