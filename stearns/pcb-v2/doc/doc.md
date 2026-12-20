<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-23; change history: git. -->

# Stearns PCB v2 — full re-layout (`Stearns-v2`)

Single tracking file of the **v2.x board line**: scope, starting point,
decisions, work plan, status, open questions. Since 2026-12-19 the v2
circuit description ([circuits.md](circuits.md)) and the VDD analysis
([mcp23s17-vdd-and-ttl-thresholds.md](mcp23s17-vdd-and-ttl-thresholds.md))
live next to this file in `doc/`; the v2 docs are self-contained — the
ECO codes `E<n>` are defined in circuits.md § Changes against the v1
board, the v1 board itself is not referenced. Since
2026-11-25 the project directory also holds the original plug-on lamp-board projects
`lamp_rows` / `lamp_rows_probe`, and since 2026-12-06 the revised prototypes
`lamp_rows_v2_flipchip` / `lamp_rows_v2_flipchip_probe`. Their tracking file
is [lamp_rows_doc.md](lamp_rows_doc.md); their detailed status lives there,
this file only tracks P9 as a milestone.

## 1. Scope

A newly laid-out tester board that

- builds in **E1–E4** as real parts (the v1.0 errata and the MISO
  dividers that are bodged on the v1.1 board),
- implements the **v2 plans E5, E7, E8, E10–E12, E14** (settable VDD: jumper + external-supply header,
  silkscreen finger names and warnings, direct
  RPi 2×20 header, finger probe headers, pluggable lamp boards, probe
  lamp header; E6 VDD readout via I2C ADC deferred to a later version,
  E13 GND/VCC test pins dropped 2026-11-24 — grounds are
  on the probe/lamp headers),
- keeps the Stearns architecture otherwise unchanged (same expander/SPI
  scheme, jumper farm, load/probe posts — [circuits.md](circuits.md)),
  so the tester firmware runs on v1.1 and v2 alike
  apart from the new ADC (E6).

**Single sources of truth** this doc defers to:

| Topic | Owner |
|---|---|
| ECO codes `E<n>` — what each changed against the v1 board, as built in v2 | [circuits.md](circuits.md) § Changes against the v1 board |
| Circuit description of the v2 board | [circuits.md](circuits.md) |
| VDD / threshold analysis | [mcp23s17-vdd-and-ttl-thresholds.md](mcp23s17-vdd-and-ttl-thresholds.md) |
| Finger naming (`AA1`…`BV2`) and socket geometry | [socket-labels.md](socket-labels.md), [flipchip-dimensions.pdf](flipchip-dimensions.pdf) |
| RPi header pinout | [circuits.md](circuits.md) § Host interface |

## 2. Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-11-23 | ~~Starting point = copy of the v1.1 project~~ **superseded the same day by E15**: starting point = copy of the **v1.2** project (`pcb-v1.2`, v1.1 netlist in KiCad-native libraries) after JH's hand-tidy; the **layout is started from scratch** (v1.2's board is a placement-only reference, no tracks) | JH 2026-11-23: "before all changes: convert all Eagle symbols and footprints to the ones from KiCad 10's library" (E15) |
| 2026-11-23 | KiCad project name **`Stearns-v2`**, files `Stearns-v2.kicad_pro/.kicad_sch/.kicad_pcb`; libraries = KiCad 10 standard library (referenced from the installation) + the shared own library `kicad-lib/` via `${KIPRJMOD}/../kicad-lib/` — **no exhumed parts** (E15). *Superseded 2026-12-19: the own library is now the frozen copy `stearns26-lib/` inside this directory (see below)* | same convention as v1.2; one source for the hand-made parts |
| 2026-11-23 | **Tracking doc = this single `doc.md`**; no README, no forked copies of the ECO list / circuits.md (amended 2026-11-25: the lamp-board sub-projects have their own [lamp_rows_doc.md](lamp_rows_doc.md) in this directory — a second subproject, not a fork of this one; amended 2026-12-19: [README.md](../README.md) added as the stand-alone entry point — file inventory and library note only, no status; and `circuits.md` derived for v2 — see the 2026-12-19 rows) | repo convention (status lives in the owning `doc.md`; topic files are not duplicated) |
| 2026-11-23 | **Division of labour human / AI**: AI edits the schematic as S-expression text (new parts, nets, labels per the ECO specs), writes KiCad IPC-API/`kicad-cli` scripts for regular structures (header rows aligned to the finger rows, ERC/DRC, exports) and reviews netlist vs. spec; interactive placement and routing stay manual in Pcbnew | LLMs are reliable on structured text and review, not on interactive layout |
| 2026-11-23 | **E9 is dropped in v2** (superseded by E10, the direct RPi header) — the `VCC` feed to the host becomes a plain net on the 2×20 header | E9 status "v2: superseded by E10" |
| 2026-11-24 | **Harness rule (JH): board dimensions and mounting holes stay unchanged** — v2 keeps the v1.0 outline 152.4 × 152.4 mm and the six 3.5 mm holes `H1–H6` at their positions (and, by implication, the module connector position the box and card guides depend on). Closes Q1 and Q5: the Pi is not on the board; the v2 additions are placed within the existing area (lamp boards vertical). Any later wish to grow the board is a new decision, not a layout convenience | box, card guides, bench fixtures stay valid |
| 2026-11-24 | **ECO edits on the hand-tidied v2 schematic are made by `tools/apply_eco.py`** (one function per ECO: remove a part with its private wiring, add KiCad-library parts with stubs + labels, print netlist/ERC checks); new blocks are placed right of all existing content (x > 700) for JH to drag into the tidied layout. Refdes chosen here: `J3` RPi header (`Connector:Raspberry_Pi_2_3`), `R28` 0 Ω + `C9` 220 µF (E10's original "R1/C1" are the cable adapter's refdes and collide with the board's R1/C1), `JP1`/`J2` for E5. *Script removed 2026-12-19 (all ECOs applied; it imported helpers from `../pcb-v1.2/tools/regen_sch.py`) — in git history* | reproducible, verifiable text edits; the drawing stays JH's |
| 2026-11-25 | **Q4 closed (JH): the v2 board is 4-layer** — `F.Cu` / `In1.Cu` / `In2.Cu` / `B.Cu`, 1.6 mm (KiCad stackup in `Stearns-v2.kicad_pcb`). Usage as routed so far: inner layers carry the hand-routed supply nets as wide traces, not planes — netclass `SupplyTrace` (`VPP`, `VCC`, `VCC_PI`, `/AA2J`, `/BA2J`; 1.5 mm, clearance 0.3 mm) and `VDD` on `In1.Cu`, `GND` (`SupplyPlane` class, 0.4 mm) on `In2.Cu`; signals on `F.Cu`/`B.Cu` | the header rows (E11/E12) and the RPi header exceed what two layers route cleanly at the v1.0 outline; v1.0/v1.1 stay 2-layer |
| 2026-11-25 | **Footprints stay on the 0.01 mm grid; [tools/snap_footprints.py](../tools/snap_footprints.py) enforces it** (KiCad-bundled Python, `pcbnew` API: snaps every off-grid footprint and drags the track/via ends sitting on its pad centres along). Reason: KiCad 10's Specctra export writes wires with 6 significant digits but footprint positions at full precision — right of x = 100 mm a wire end is rounded to 1 µm while a pad centre such as `159.763612` keeps its sub-µm Eagle-import position; Freerouting connects a trace to a pad only when a corner *equals* the pad centre ([Trace.java](https://github.com/freerouting/freerouting/blob/master/src/main/java/app/freerouting/board/model/items/Trace.java) `getNormalContacts`), so every hand-routed trace ending on such a pad was treated as open and routed a second time (first seen 2026-11-25 on `VPP` `JP-AA2J1.1` ↔ `AP1.1`). Freerouting's own import fix (`connectWireEndsInsidePads`, 2026-10-31) is not in any release (≤ v2.5.0) | hand-routed tracks survive a Freerouting pass; export/import round-trips stay exact |
| 2026-11-25 | **Lamp boards (E12/E14) = two generated KiCad projects `lamp_rows` (1×20) and `lamp_rows_probe` (1×6) in this directory**, written by [tools/gen_lamp_rows.py](../tools/gen_lamp_rows.py) (schematic as text, board via the `pcbnew` API — placed, routed and verified by the script). Design decisions by JH the same day: lit = HIGH / LED to `GND` (confirms E12), **R = 6.8 kΩ 0402**, LED KT-0603R (JLC C2286), **flat board** with the socket on the back (supersedes Q1's "vertically" hedge), JLCPCB assembles the SMT side, pilot LED on pin 1, both boards now. Details and status: [lamp_rows_doc.md](lamp_rows_doc.md) | small regular boards are a generator's job; the row headers were already placed, so the lamp-board geometry could be fitted to the real clearances |
| 2026-11-23 | **Q6 decided (JH): E15 as the separate board line v1.2**, by regeneration from the netlist — see `pcb-v1.2/doc.md` § 3 for the sub-decisions (one connector footprint, shared `kicad-lib/`, standard parts as references) | v1.1 stays the record of the physical fixes, visible side by side with the migration |
| 2026-11-23 | **First fork (from v1.1, commit `1ce4290`) discarded**: its files were removed from this directory the same day when E15 made the exhumer-based copy obsolete; what was learned there (fork by file copy + text edit works; ERC cleanup list; `SO-E` label defect; grounded switch bracket) went into the E4/E15 specs and into the v1.2 generators | no v2 design work had started; a fork of the migrated v1.2 is the same scripted step again |
| 2026-12-19 | **This directory is stand-alone (publishable on its own)**: the own library `stearns26` is a byte-identical **frozen copy** of the `kicad-lib/` generator output in [stearns26-lib/](../stearns26-lib/) (2 symbols, the 2 footprints v2 uses; `TE_MTA-156` not copied), lib tables point at `${KIPRJMOD}/stearns26-lib/`; `tools/apply_eco.py` removed (its only cross-directory import); KiCad `*-backups/` cleared; [README.md](../README.md) added. Re-generating the parts = run `make_lib.py` in `kicad-lib/`, then copy the output here again. Doc links to the sibling directories (`../../pcb-v1.2/` …) stay relative — they describe the repo, not the project files | JH 2026-12-19: "should be published stand alone … remove references to kicad-lib and to other outside directories" |
| 2026-12-19 | **Documentation in `doc/`, README at the project root**: all `*.md` (and `led-labels.odt`) moved from the project root into `doc/`; **`circuits.md` for v2** derived from the v1 description (LPT/IC6 content removed, J3 RPi header table from the netlist, E1–E17 built in, voltage discussion replaced by a link); **`mcp23s17-vdd-and-ttl-thresholds.md` moved in** from `tester/stearns26/` (v2 is the board that implements its E4/E5). `../../pcb/circuits.md` keeps its text for the v1 board plus a forward pointer. Later the same day: all `eco.md`, `assembly.md` and v1-`circuits.md` links removed from the v2 docs (ECO table in circuits.md defines the `E<n>` codes), and `tester/stearns26/socket-labels/` (spec, generator, PDFs) moved into `doc/` | JH 2026-12-19; a stand-alone KiCad publication reads best with project files + README at the root and the prose in one place |
| 2026-12-19 | **Two-project routing workflow, recorded (practice since P6)**: `Stearns-v2.unrouted` is the **editable source** — placement + crude hand-routed supply layers (In1/In2; shape irrelevant, the traces vanish in the copper fills; Freerouting could not autoroute them) with the outer signal layers empty; `Stearns-v2` is **derived** from it by autorouting `F.Cu`/`B.Cu` with **Freerouting 1.3.1** (Specctra DSN/SES round trip) — the ancient release is the slowest but routes this board where later versions fail. **Rules: never edit the routed project; edit `.unrouted` and re-route; manufacture from the routed project.** Explained for users in [../README.md](../README.md) § Routing workflow | JH 2026-12-19; keeps the hand work (placement, supply routing) and the machine work (signal routing) separable and repeatable |

## 3. Work plan

Each phase has a verifiable exit; the status column is the only place
where v2 progress is recorded.

| # | Phase | Exit criterion | Status |
|---|---|---|---|
| P0 | **Project fork from v1.2** — copy `../pcb-v1.2/` → here, rename to `Stearns-v2` (160 project-instance keys in the schematic, 78 `sheetfile` links on the board, `.kicad_pro`/`.kicad_prl` names, title blocks `rev v2.0-draft`); lib tables point at `../kicad-lib/` (since 2026-12-19: at `stearns26-lib/`, decisions table). **Board not stripped** (plan change): the v1.2 board is placement-only anyway, so all 78 footprints stay at their v1.0 positions as the starting point of the re-layout — nothing to delete, and "Update PCB" would re-add them | project opens in KiCad 10 without missing-lib errors; netlist identical to v1.2; git commit = fork point | **done 2026-11-24**: ERC 4 (= v1.2 baseline), DRC parity 0, netlist ≡ v1.2 (181 nets, 72 parts) — verified with kicad-cli |
| P1 | **Schematic: ECOs as parts** — E1 R15, E2 C8, E3 pull-ups R6–R9 from `VPP`, E4 dividers R16–R25, E16 R12/R14, E17 POWER0: all inherited from v1.2 and verified there (netlist ≡ v1.1 incl. ECOs). Remaining v2 items here: label the two VPP-sense nets `VPP_SENSE_A` (IC1.28/R1.1) and `VPP_SENSE_B` (IC3.23/R15.1) — E1 net names, corrected 2026-11-24: they are *not* finger channels `AA2J`/`BA2J`; drop E9 (PC1 pins 1/2 `VCC` — superseded by E10) | ERC: no new findings vs. v1.2; netlist = v1.2 minus E9 | **done 2026-11-24** (labels; E9 removed with PC1 in P2) |
| P2 | **Schematic: v2 additions** — E5 jumper JP1 + header J2 (revised 2026-11-24, Q2 closed), E6 ADC + divider (part choice Q3), E10 RPi 2×20 header + R28/C9, E11 probe headers, E12 lamp headers, ~~E13 GND/VCC test pins + F1~~ (dropped 2026-11-24), E14 probe lamp header | ERC clean; every specified ECO is reflected pin-by-pin (AI review against the ECO specs) | **E5, E10 done 2026-11-24** (`apply_eco.py e9_e10 e5`): PC1 + 52 wiring items removed, J3 with all 13 signal nets per the rpi-cable table, `VCC_PI` = J3.2/4 + R28.2 + C9.1, `VDD_DIODE` = D2.1 + JP1.1 (label later dropped by JH → `Net-(D2-K)`), J2 1 `VDD` / 2 `GND` (JH's order, documented in the E5 spec); **E11, E12, E14 done 2026-11-24** (`apply_eco.py e11 e12 e14 e13`, second run after JH's undo — the first run collided with the open Eeschema session; then JH's revisions `e11_22`, `e12_22`, `e13_drop`, and his own Eeschema pass): AP1/AP2/BP1/BP2 1×22 (pin 1 `VPP`, 2–19 the 72 finger nets, 20–22 `GND`), AL1/AL2/BL1/BL2 1×20 (pin 1 `VDD`, 2–19 `J` nets, 20 `GND`; `VPP`/`GND` at the power/ground fingers via the bridged solder jumpers `JP-AA2J1` … `JP-BT1J1`), PL1 1×6 (pin 1 `VDD`, 6 `GND`); E13's GND1–4, VCC1/2, F1/JP2 removed again; ERC 4 (accepted). **E6 deferred 2026-11-24 (JH): optional, later board version — P2 complete** |
| P3 | **Footprints / libraries** — footprints for the new parts (ADC, polyfuse, header rows, jumper) from the KiCad 10 library, own ones generated by `kicad-lib/tools/make_lib.py` and copied into [stearns26-lib/](../stearns26-lib/); 3D models where available | `kicad-cli sch export netlist` succeeds; no footprint unassigned; no exhumed part (E15) | not started |
| P4 | **Board outline + mechanics** — outline, module connector positions (must match the v1.0 geometry for the 3D-printed box and guides in `3d-print/`, see Q1), mounting holes, RPi position (Pi Zero W in the box — `rpi/flipchiptester`) | mechanical check against the existing box/guides | not started |
| P5 | **Placement** — manual; header rows E11/E12 via script along the finger rows | all parts placed, DRC courtyard clean | not started |
| P6 | **Routing** — **4 layers** (Q4 closed 2026-11-25); supply nets hand-routed on the inner layers (`In1.Cu` `VPP`/`VDD`/`VCC`, `In2.Cu` `GND`), signals with Freerouting via the Specctra DSN/SES round trip (footprints must be on the 0.01 mm grid — decisions table, `tools/snap_footprints.py`) | `kicad-cli pcb drc` clean against `Stearns-v2.kicad_dru` | **in progress 2026-11-25**: supply/ground pre-routing on In1/In2 largely done, DRC 0 violations / 372 unconnected before the Freerouting pass |
| P7 | **Silkscreen** — E7 finger names on both connectors, E8 warnings, designators readable after assembly | visual review of the silkscreen plot | **E7 + E8 drawn 2026-11-24 (JH)**: finger names along the four farm rows and the E11 header pinouts; `extern ~2.5-4V` / `VDD intern ~3.6V` at J2/JP1 (farm-side warning not placed — E8); mounting-hole refs moved to F.Fab; title block text. Remaining: final review of the plot, designators |
| P8 | **Outputs** — schematic PDF, Gerbers/drill, BOM (`bom.ods` successor), pick-and-place if SMD, assembly notes | fab package ordered; files committed | **BOM generated 2026-11-26** by [tools/make_bom.py](../tools/make_bom.py) from the schematic (netlist-checked, pin/shunt arithmetic, per-supplier totals; task prompt and run notes in [bom.md](bom.md)) — Reichelt column filled the same day, Mouser column open (shop blocks automated lookup); rest not started |
| P9 | **Lamp boards** (E12/E14 family) — the generated projects `lamp_rows` / `lamp_rows_probe` and v2 prototypes `lamp_rows_v2_flipchip` / `lamp_rows_v2_flipchip_probe` in this directory ([lamp_rows_doc.md](lamp_rows_doc.md)) | generated projects ERC/DRC clean and netlist-verified; fab package ordered | original pair verified 2026-11-25; v2 prototypes generated and verified 2026-12-06 (ERC 0 / DRC 0 / parity 0); fab exports and order pending — tracked in lamp_rows_doc.md § 6 |

## 4. Status

- **2026-11-23** — directory created, this doc written; **P0 done**:
  `Stearns-v2.kicad_pro/.kicad_sch/.kicad_pcb/.kicad_prl/.kicad_dru`,
  self-contained libraries (`Stearns.pretty/`, `Stearns-eagle-import.kicad_sym`,
  lib tables) copied from v1.1; schematic = v1.1 netlist
  unchanged, board = outline + holes + module connectors only. Files still
  in the KiCad 9 (sch) / 8 (pcb) formats until first saved by KiCad 10.
- **2026-11-23, later** — **P1 executed in the working copy, not committed**:
  ERC 112 → 4 (84 stubs trimmed, 16 no-connects, PWR_FLAGs, 24 power
  labels made global, `#FRAME1` removed, A3 sheet with KiCad title block,
  `SO-E` label fix, UUT0 bracket pins grounded, `BA2J` label); remaining 4
  = Bidirectional↔Power-output warnings on the GND-strapped spare GPIOs
  (IC1.26, IC2.1, IC3.25, IC5.7) — design intent. **Then JH added E15**
  (library migration first — E15) and decided
  Q6 = board line v1.2. The exhumer-based files of the first fork were
  **removed from this directory** (history: commit `1ce4290`); the P1
  findings live on in the ECO specs and in the v1.2 generators.
- **2026-11-23, evening** — **v1.2 exists** (`pcb-v1.2/doc.md`):
  schematic regenerated with KiCad 10 parts, netlist verified identical
  to v1.1, placement-only board pad-aligned to the fabricated v1.0. Next
  for v2: wait for JH's hand-tidy of the v1.2 drawing, then P0 (fork from
  v1.2) — and Q1 before P4.

- **2026-11-24** — **P0 done**: `Stearns-v2.kicad_sch/.kicad_pcb/.kicad_pro/
  .kicad_prl` + lib tables cloned from v1.2 (after JH's tidy and the E16/E17
  reconciliation), keys/title blocks renamed, board kept complete at the
  v1.0 positions. Verified: ERC 4, DRC parity 0, netlist ≡ v1.2. Next: P1
  (labels `VPP_SENSE_A/B`, drop E9), then P2 (E5 JP1/J2, E6, E10–E14) — Q1
  before P4.
- **2026-11-24, later** — JH's harness rule "board dimensions and holes
  unchanged" closes Q1/Q5. **P1 done, P2 started**: E5 and E9/E10 applied by
  `tools/apply_eco.py` (removed 2026-12-19, see decisions); the new blocks (J3/R28/C9, JP1/J2)
  sit right of the existing drawing at x ≈ 720–800 for JH to place; ERC 6
  (4 accepted + `SDA`/`SCL` placeholders). Board: run "Update PCB from
  Schematic" in Pcbnew — removes PC1, adds J3, R28, C9, JP1, J2 for placement.
- **2026-11-24, evening** — JH placed J3/R28/C9 on the board and reworked the
  E5 block in Eeschema (JP1 wired directly to D2.K; J2 pin 1 `VDD`,
  pin 2 `GND` — the reverse of the first E5 spec; **confirmed by JH, the
  E5 spec now documents this order**, supply on pin 1 like all v2 headers).
  E11–E14 applied by `apply_eco.py` (new blocks at x ≈ 850–960); the first
  run was overwritten by the still-open Eeschema session (undone, redone
  with the editor closed). **Rule from now on: `apply_eco.py` only runs
  with the KiCad project closed.** ERC 4. Next: Update PCB from Schematic
  (adds 4+4+1 headers, 6 pins, F1, JP2), then E6 once Q3 is decided. `bom.ods` in this directory is JH's working BOM (started
    2026-11-24; **generated by `tools/make_bom.py` since 2026-11-26**, see [bom.md](bom.md)). JH revised E11 the same evening: probe headers are **1×22**
  (pin 1 `VPP`, 2–19 fingers, 20–22 `GND`); `apply_eco.py e11_22` replaced
  the four 1×18 headers in place (symbol `Conn_01x22`, footprint
  `PinHeader_1x22`), ERC 4, netlist checked (`AA1` → `AP1.2`, `AV2` →
  `AP2.19`, pins 20–22 of all four rows on `GND`). Then the lamp headers
  the same way (`e12_22`: pin 1 `VDD`, 2–19 `J` nets, 20–22 `GND`; JH had
  already swapped PL1 to pin 1 `VDD` / 6 `GND` in Eeschema) and **E13
  dropped** (`e13_drop`: GND1–4, VCC1/2, F1 + JP2 and net `VCC_TAP`
  removed — grounds are on the headers, polyfuse later). ERC 4. The two
  header families now share one pinout scheme: supply on pin 1, 18
  signals, 3 × `GND` at the end. **Annotation glitch** (found by JH): the
  first `apply_eco.py` runs restarted their power-symbol counter at
  `#PWR101` each time → 10 duplicate references; `apply_eco.py
  renumber_power` re-annotated all 97 power symbols (`#PWR001–092`,
  `#FLG001–005`) and the counter now continues from the highest existing
  number. ERC 4.
- **2026-11-24, night** — JH's Eeschema pass (commit `9eb9029`): lamp
  headers **back to 1×20** (pin 1 `VDD`, 2–19 `J`, pin 20 `GND` — one
  return is enough, the instrument grounds stay on the 1×22 probe
  headers); the six hard straps at the power/ground finger positions
  became **bridged solder jumpers** `JP-AA2J1`, `JP-BA2J1` (`VPP`),
  `JP-AC2J1`, `JP-AT1J1`, `JP-BC2J1`, `JP-BT1J1` (`GND`), so nets
  `AA2J`/`BA2J` exist again with R1/R15 on them (E1 addendum, E12
  "six fingers"); `VDD_DIODE` label dropped. ERC 4. Docs follow in
  the E1/E5/E11/E12/E13 specs; the *purpose* of the cuttable bridges is
  written there as the documenter's reading — **Q7**, closed the same
  evening: the bridges are routing anchors (single `VPP`/`GND` injection
  point, finger net routed 1:1 past it), not a user option.
- **2026-11-25** — **Freerouting re-routed hand-routed `VPP`** (`JP-AA2J1.1`
  ↔ `AP1.1`) although KiCad showed the In1.Cu route complete. Root cause
  in the DSN hand-off, not in the routing (decisions table): sub-µm
  footprint positions vs. 1 µm wire rounding. `tools/snap_footprints.py`
  moved **95 footprints** (44 sub-µm, 51 on 5 µm half-grid positions) to
  the 0.01 mm grid, max shift 5 µm, and **177** attached track/via ends
  with them; three Freerouting-routed `GND` In2.Cu traces that hugged
  `PL1.1`/`R20.2` at exactly 0.300 mm were shifted by their footprint's
  delta. `kicad-cli pcb drc` before = after: 0 violations, 372
  unconnected. **Verified by JH 2026-11-25: after the snap and a fresh
  DSN export Freerouting no longer duplicates the hand-routed `VPP`
  trace.** Silkscreen credit text checked the same morning
  (`ioerg.hoppe@gmail.com` — correct, **with "i"**, see the harness rule
  in `.github/copilot-instructions.md`; `www.retrocmp.com/tools/flipchiptester` —
  the web page does not exist yet, alias must be exactly
  `flipchiptester`).
- **2026-11-25, later** — **P9 lamp boards designed**: JH's decisions
  (lit = HIGH to `GND` confirmed, 6.8 kΩ 0402, KT-0603R C2286, flat board,
  JLC assembles, both boards now, flat files with prefix `lamp_rows` in
  this directory) → [tools/gen_lamp_rows.py](../tools/gen_lamp_rows.py)
  generates `lamp_rows` (53.34 × 10.16 mm, 19 LEDs) and `lamp_rows_probe`
  (17.78 × 10.16 mm, 5 LEDs) incl. placement and routing; both verified
  ERC 0, DRC 0 (0 unconnected, 0 schematic-parity findings), 39 / 11 nets
  identical between schematic and board. Docs: new
  [lamp_rows_doc.md](lamp_rows_doc.md); E12/E14 specs updated (R, LED,
  location, mounting); Q1 note and Q8 here. Open: fab exports + JLC order,
  socket by hand vs. Standard PCBA (lamp_rows_doc.md L1), Q8.

## 5. Open questions

| # | Question | Proposal |
|---|---|---|
| Q8 | **Lamp-header position vs. the flat lamp boards** (added 2026-11-25, from the lamp_rows geometry): a plugged lamp board extends 4.3 mm toward the farm and 5.86 mm toward the probe header. As placed, `AL2`/`BL2` leave only **1.5 mm** between the board edge and the `AX2`/`BX2` header insulator (board 2 mm above the jumper caps — caps of the lower farm row are awkward to grip with the lamp board plugged) but 4.4 mm to the `AP1`/`BP1` pins; `AL1`/`BL1` 2.0 mm to the farm, free on the other side | move `AL2`/`BL2` ≈ **1 mm away from the farm** (toward `AP1`/`BP1`) → 2.5 mm farm / 3.4 mm probe-pin clearance; `AL1`/`BL1` optional +0.5 mm. Or accept: unplugging a lamp board for jumper changes is the documented procedure anyway (E12 "removable by design") |
| ~~Q7~~ | **Straps `AA2-JP1` … `BT1-JP1`** (added 2026-11-24 as solder bridges): what are they for? — **closed 2026-11-24 by JH: layout anchors.** The strap forces the router to connect `VPP`/`GND` to the finger net at exactly one point; from there toward the module connector the net is an uninterpreted 1:1 pass-through like every other finger signal. **2026-11-25: drawn as 1×2 pin headers with shunts** (6 more shunts in the BOM); the spare GPIOs moved onto the ground-finger `J` nets, so a pulled shunt makes a ground finger an ordinary channel — E12/E1 specs updated | closed |
| ~~Q1~~ | **closed 2026-11-24 by JH's harness rule: board dimensions and holes unchanged** (decisions table). *Note 2026-11-25: the "lamp boards vertically" idea in the proposal column is superseded — the lamp boards are flat (socket on the back, ≈ 11 mm above the PCB) and fit the unchanged outline, see [lamp_rows_doc.md](lamp_rows_doc.md) § 4.* Original question: Keep the v1.0 board outline (152.4 × 152.4 mm) and connector geometry? The 3D-printed box and card guides (`3d-print/`) fit the v1.0 board. The v2 additions need area: E10 2×20 header (51 × 5 mm, replaces the 2×13 PC1 33 × 5 mm), E11 4 × 1×18 probe headers (46 × 2.5 mm each, beside the farm rows), E12 4 × 1×20 lamp headers (51 × 2.5 mm each) **plus clearance for the plug-on lamp boards**, E13 test pins, E14 1×6, E5 JP1/J2, E6 IC7 + 2 R, F1 — roughly +1 000 mm² of headers plus up to ≈ 3 000 mm² if the lamp boards lie flat (board area 23 200 mm²). Freed: IC6 + socket, PC1, the MTA. Growing the board is **not** a requirement — it was a hedge in case the headers do not fit | **default: keep the v1.0 outline and the connector position** (box + guides stay valid); fit E10–E14 by reclaiming the IC6/PC1 area and by mounting the lamp boards **vertically** (edge-wise on the 1×20 headers); grow only if the P5 placement trial fails — decision in P4 |
| ~~Q2~~ | **E5 regulator part** — **closed 2026-11-24**: JH dropped the LDO; E5 is now a jumper JP1 + 1×2 header J2 for an external bench supply (E5 revised) | closed |
| ~~Q3~~ | **E6 ADC part** — I2C, Pi GPIO 2/3, ≥10 bit — **closed 2026-11-24: E6 deferred by JH to a later board version**; `SDA`/`SCL` stay on J3 for a retrofit | closed |
| ~~Q4~~ | **Layer count** — v1.0 is 2-layer; the header rows and the RPi header add routing density — **closed 2026-11-25 by JH: 4 layers** (`F.Cu`/`In1.Cu`/`In2.Cu`/`B.Cu`; decisions table) | closed |
| ~~Q5~~ | **Pi mounting** — closed with Q1: board unchanged → the Pi is not carried by the board; it connects to J3 by ribbon cable or sits on J3's header inside the box (enclosure decision at P4, no board impact) | closed |
| ~~Q6~~ | **E15 library migration — where and how?** (added 2026-11-23) — **decided 2026-11-23 by JH: (b) new line `pcb-v1.2`** = "v1.1 in pure KiCad" with `pcb-v1.1` kept as the record of the physical fixes, done by **(1) regeneration** from the v1.1 netlist. Record in the decisions table above and in `pcb-v1.2/doc.md` § 3 | closed |
