<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-08; change history: git. -->

# Stearns PCB v1.1 — "hacked original" (JH's reworked board)

KiCad project documenting **JH's physical board**: the original `Stearns`
PCB (fabricated from Vince's Gerbers) **after implementing ECOs as
rework** (bodge wires, trace cuts, added/removed parts). Copied
2026-11-08 from [../pcb/](../pcb/) at its v1.0 (as-fabricated) state;
the fork point is the git commit introducing this directory.

## Board lines

| Line | Project | Meaning |
|---|---|---|
| **v1.0** | [../pcb/](../pcb/) `Stearns` | as fabricated from Vince's Gerbers — pristine reference, never edited |
| **v1.1** | this dir, `Stearns-v1.1` | original board + ECOs implemented as physical rework (Eagle-exhumer libraries) |
| **v1.2** | [../pcb-v1.2/](../pcb-v1.2/doc.md) `Stearns-v1.2` | the same board in KiCad-native libraries (ECO E15, 2026-11-23); netlist verified identical to v1.1 |
| **v2.x** | [../pcb-v2/](../pcb-v2/doc/doc.md) `Stearns-v2` | full re-layout, next-gen PCB — forks from v1.2, tracking in its `doc/doc.md` |

## Rules for this project

- **The schematic is the deliverable.** It reflects the board's actual
  post-rework netlist. Tag every change with a text note
  **`E<n> YYYY-MM-DD`** next to the changed net; prefer DNP-marking
  removed parts (e.g. IC6) over deleting them where it keeps the diff
  readable — real net changes (e.g. E4 dividers) need real edits.
- **The layout file is deliberately stale**: `Stearns-v1.1.kicad_pcb`
  stays at the v1.0 copy — bodge wires are not drawn. The physical
  implementation is documented in [../pcb/assembly.md](../pcb/assembly.md)
  (instructions, photos) and tracked per erratum in
  [../pcb/eco.md](../pcb/eco.md).
- **Shared documentation stays in [../pcb/](../pcb/)** (circuits.md,
  eco.md, assembly.md, the threshold analysis) — do not fork `*.md`
  into this directory; contradictions breed in copies.
- Libraries are self-contained copies (`Stearns.pretty/`,
  `Stearns-eagle-import.kicad_sym`, lib tables with `${KIPRJMOD}` URIs).

## Status

**E1–E4 and E9 drawn into the schematic and soldered on the board
(2026-11-08)** — implementation state per erratum lives in the status
column of [../pcb/eco.md](../pcb/eco.md). 2026-11-23: the `SO-E` label
of the R24/R25 divider corrected (was `SO-D`, drawing error only — see
eco.md E4). 2026-11-24: **E16** drawn in (R12 `470`, R13 DNP, R14 `100`
— JH's pilot-LED rework, previously undocumented) and **E17** (POWER0 value
`AKL 059-06`; footprint stays the fabricated MTA hole pattern).
