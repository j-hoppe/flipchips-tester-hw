<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-26; change history: git. -->

# DIP/DIL-16 pin header with turned pins — part identification

Photos: `CM261126-193013001.jpg`, `CM261126-193126002.jpg`,
`CM261126-193232003.jpg` (this folder, taken 2026-11-26).

## What it is

A 16-pin (2×8) **DIL/DIP pin header with turned (machined) gold-plated
contacts**, 2.54 mm pitch, 7.62 mm (0.3") row spacing. Pins protrude on
*both* sides of the black body:

- **bottom** — thicker round pins, plug into an IC socket or solder into a
  PCB (the DIP-16 footprint side);
- **top** — thinner solder tails for a daughter board or wires.

It is **not** an IC socket (no receptacle holes on top). Purpose: make a
small PCB pluggable into a DIP-16 position — the fault-interposer use case.

## Names

| | English | German |
|---|---|---|
| Generic | **DIP/DIL pin header, machined (turned) pins, 16-pin** | **DIL-Stiftleiste gedreht, 16-polig** / **Präzisions-Stiftleiste DIL 16** |
| Alternatives | DIP plug, IC plug, DIP adapter header, IC socket adapter with round pins, DIL header turned-pin | **IC-Adapterleiste** (reichelt's term), IC-Adapter DIL 16 gedreht, DIP-Stecker, Lötadapter DIL16 vergoldet, Präzisionsstiftleiste zweireihig RM 2,54 / 7,62 |
| Spec words | 16 pin · DIP-16 · 2.54 mm · 0.3" · 7.62 mm · machined / turned / round pin · gold | 16-polig · DIL16 · RM 2,54 · Reihenabstand 7,62 · gedreht · Rundstift · vergoldet |

## Manufacturer families (datasheets / footprints)

- Mill-Max **110** series "DIP plugs / headers" (e.g. `110-43-316-41-001000`)
- Preci-dip **150** series "DIP headers"
- Harwin **D01** "DIL turned-pin headers" (e.g. `D01-9922246`)
- Fischer Elektronik "DIL-Präzisionsstiftleisten"
- MPE-Garry "Stiftleiste gedreht, 2-reihig DIL"

## Availability

### reichelt.de — single-row only (verified 2026-11-26)

Reichelt stocks this contact type **only as single-row strips**, no 2×8 /
DIL-layout version:

| Reichelt no. | Title (verbatim) | Manufacturer |
|---|---|---|
| **AW 122/20** | IC-Adapterleiste, 20-polig, einreihig, RM 2,54 | FREI / Assmann |
| **AW 122/32** | IC-Adapterleiste, 32-polig, einreihig, RM 2,54 | FREI / Assmann |
| BKL 10120536 / 538 / 540 | Präzisions-Stiftleiste 20 / 32 / 40 polig, 2,54 mm, 1-reihig | BKL |

Searches `IC-Adapterleiste zweireihig`, `IC-Adapter DIL`, `Stiftleiste
gedreht zweireihig` → 0 hits; `Stiftleiste gedreht` → only CONEC SUB-D
connectors. Workaround for a DIL-16 footprint: break one AW 122 strip into
two 8-pin pieces and solder them at 7.62 mm row spacing.

### ebay.de

Search strings: `DIP16 Stiftleiste gedreht vergoldet Adapter`,
`16 Pin DIP IC Adapter Round Pin Header gold plated`. Not verified live
(bot protection on automated fetches, 2026-11-26); these are the usual
listing titles for the one-piece 2×8 part shown in the photos.

## Open: exact part number and source

This one-piece 2×8 block is the **preferred part for position 6 (socket
strips) of the fault interposer**, see [doc.md](doc.md) § 2/§ 4 — better
than two single-row strips, but type and supplier are still unclear
(reichelt has no two-row variant). To pin the part to one manufacturer
number (and a KiCad footprint), still needed: pin diameter top vs. bottom,
and pin length top / body height / pin length bottom (mm).
