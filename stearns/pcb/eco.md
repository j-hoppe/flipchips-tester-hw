<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git. -->

# Stearns PCB — ECO list (errata & mods)

Engineering change orders for the `Stearns` board (Vince Slyngstad's
Eagle capture of Warren Stearns' tester, converted to KiCad here).
Renamed 2026-11-08 from `errata.md`; the **`E<n>` numbers are stable ECO
serials** — the category, not the ID, says whether an entry is a genuine
design error (erratum), a modification, or a plan.

**Board lines** (defined in [../pcb-v1.1/README.md](../pcb-v1.1/README.md)):
**v1.0** = as fabricated from Vince's Gerbers ([../pcb/](./),
pristine reference) · **v1.1** = JH's hacked original (rework on the
physical board, schematic in [../pcb-v1.1/](../pcb-v1.1/)) ·
**v1.2** = v1.1 in KiCad-native libraries (E15), project `Stearns-v1.2` in
[../pcb-v1.2/](../pcb-v1.2/doc.md) ·
**v2** = full re-layout, project `Stearns-v2` in [../pcb-v2/](../pcb-v2/doc/doc.md)
(forks from v1.2; scope, work plan and status in its `doc.md`). Circuit background: [circuits.md](circuits.md).
Physical rework instructions/photos: [assembly.md](assembly.md).
Firmware counterpart: [../firmware-jh/quirks.md](../firmware-jh/quirks.md) (Q31).

Reference designators: `IC1`–`IC6`, `R1`–`R14` as in the Eagle import
(`Stearns.kicad_pcb`); `U3` = `IC3` after refdes normalisation in the
rework.

### Vince errata — design errors, fixed by rework on existing boards

| # | Part(s) | Change | Origin | Status |
|---|---|---|---|---|
| E1 | **R15 = 100 kΩ**, new | series resistor between IC3 (U3) pin 23 (GPA2) and `VPP` | Vince fix #1 (trace cut + the left-over 100 kΩ) | specified (below); **done on v1.1** (soldered as Vince fix #1, schematic updated 2026-11-08); v2 real part pending |
| E2 | C8 = 3.3 nF, new | IC5 pin 18 (RESET-N) to GND | Vince fix #2 (the left-over 3.3 nF) | **done on v1.1** (soldered as Vince fix #2, schematic updated 2026-11-08); v2 spec pending |
| E3 | LOADL1/LOADL3 pull-ups (R6–R9) | feed the pull-up load posts from `VPP` instead of `VCC` — these are the posts Vince's page calls "LOADHI"; schematic names per the naming caveat in [circuits.md](circuits.md#load-posts-loadl1-loadl3-loadhi1-loadhi3) | Vince fix #3 (trace cut + blue wire) | **done on v1.1** (soldered as Vince fix #3, schematic updated 2026-11-08); v2 spec pending |

### JH mods — implemented on the v1.1 board

| # | Part(s) | Change | Replaces | Status |
|---|---|---|---|---|
| E4 | **IC6 (74LS06) + socket: delete**; R16–R25 new | replace the SO readback inverters with **2:3 voltage dividers** (5 × 2.2 kΩ/3.3 kΩ, 1 %) — Pi-safe MISO at any VDD | RPi conversion mod (pull LS06, insert jumper block) | specified (below); **done on v1.1** (R16–R25 soldered, schematic updated 2026-11-08); flows into v2 layout. **Schematic defect found and fixed 2026-11-23** (netlist review for v2): the R24/R25 divider's top label read `SO-D` instead of `SO-E`, so `/SO-E` had only IC5.14 — a drawing error, the soldered board reads channel E correctly (M212B passes). Label corrected in the v1.1 schematic; v1.2 carries the fix |
| E9 | **PC1 pins 1/2 → `VCC`** | mod wires: the n.c. host-header power pins to the unswitched +5 V rail — the tester powers the Pi on copper | add-on wire near PC1 ([../rpi-cable/README.md](../rpi-cable/README.md)) | **done on v1.1** (mod wires soldered, schematic updated 2026-11-08); v2: superseded by E10, **removed from the v2 schematic 2026-11-24** with PC1 |
| E16 | **R12 = 470 Ω, R13 removed, R14 = 100 Ω** | pilot-LED series resistors: the yellow `UUT_PWR` LED gets one 470 Ω instead of 1 kΩ ∥ 1 kΩ (same ≈ 6 mA), the green `PWR` LED 100 Ω instead of 300 Ω (≈ 16 mA instead of 5 mA at VDD 3.6 V — visible also at the E5 2.5 V setting) | Vince's 2 × 1 kΩ / 300 Ω | **done on v1.1** (soldered by JH; found in the v1.2 schematic 2026-11-24, confirmed as board rework, v1.1 schematic updated 2026-11-24: R13 DNP); flows into v1.2/v2 as drawn |
| E17 | **POWER0 = screw terminal Reichelt `AKL 059-06`** (RIA/Metz Connect Type 59, 6-pole, 3.5 mm) | replaces the TE MTA-156 header as the +5 V input connector; pin order unchanged (1–2 `GND`, 3 `VCC`, 4–6 n.c.) | Vince's MTA06-156 | **done on v1.1** (fitted by JH on the board; confirmed 2026-11-24, v1.1 schematic value updated — footprint there stays the fabricated 3.96 mm MTA hole pattern); v1.2/v2 use the KiCad library footprint (E15 mapping) |

### Planned — v2 re-layout

(E1–E4 flow into v2 as real parts; their status is tracked above.
**E15 comes first**: no v2 design change is drawn until the project is
free of Eagle-exhumer symbols and footprints.)

| # | Part(s) | Change | Replaces | Status |
|---|---|---|---|---|
| E15 | **all symbols + footprints** | **library migration (prerequisite, added 2026-11-23):** replace every symbol/footprint that the Eagle exhumer generated (`Stearns-eagle-import:*`, `Stearns:*`) with KiCad 10 standard-library parts; where the standard library has none (module connector, MTA-156 power connector, toggle switch with bracket), draw **own KiCad-native** parts in an own library. Netlist must stay identical (verification = netlist diff) | Eagle-exhumer libraries of the 2024 conversion | **done 2026-11-23 as board line v1.2** ([../pcb-v1.2/](../pcb-v1.2/doc.md): regenerated schematic + placement-only board, own parts in [../kicad-lib/](../kicad-lib/)); netlist verified identical to v1.1, 72/79 footprints pad-exact. v2 forks from v1.2 after JH's hand-tidy |
| E5 | **JP1 jumper in the `VDD` feed + J2 1×2 header `VDD`/`GND`** | poor man's trimmable VDD (revised 2026-11-24, replaces the trimmable-LDO plan): D1/D2 stay; a jumper breaks `VDD` from the diode output, a pin header lets a bench supply feed `VDD` directly | ~~trimmable LDO~~ (analysis done, part never chosen) | specified (below); **in the v2 schematic 2026-11-24** (D2.K–JP1.1 — unlabelled net, KiCad's `Net-(D2-K)`; JP1.2 = `VDD`; J2 1 `VDD` / 2 `GND` — pin order as JH drew it, supply first like the other headers) |
| E6 | **IC7 (I2C ADC) + R26/R27**, new | VDD via precision 1:2 divider into an I2C ADC on Pi GPIO 2/3 — firmware can measure VDD | DMM-only calibration | specified (below); **deferred 2026-11-24 (JH): optional, for a later board version** — not in v2.0; `SDA`/`SCL` stay routed to J3 pins 3/5 so a retrofit (breakout module on a header) remains possible |
| E7 | **silkscreen: finger names** | label the 2 × 2×18 module-connector fingers with DEC names `AA1`…`BV2` | glue-on paper strips ([../pcb-v2/doc/socket-labels.md](../pcb-v2/doc/socket-labels.md)) | **drawn on the v2 board 2026-11-24 (JH)**: names along all four farm rows (plain and dashed variants for the two post columns) plus the full pinout of each E11 probe header (`VPP`, 18 names, `GND` × 3) |
| E8 | **silkscreen: warnings** | big print: "VDD never > 4 V" (at the E5 external-VDD header J2), "Max input voltage depends on VDD — check table!" (at the jumper farm) | — | **on the v2 board 2026-11-24 (JH)** as `extern ~2.5-4V` at J2 and `VDD intern ~3.6V` at JP1; the farm-side "max input depends on VDD" text is not placed (see section) |
| E10 | **PC1 → RPi 2×20 header J3**; R28/C9 on board | direct RPi GPIO header replaces the ex-LPT 2×13; inrush parts R28 (0 Ω) + C9 (**1000 µF**, was 220 µF until 2026-11-25) (the cable adapter's R1/C1) move onto the board, net `VCC_PI` | E9 and the whole [../rpi-cable/](../rpi-cable/) adapter chain | specified (below); **in the v2 schematic 2026-11-24**; J3 = shrouded right-angle box header (2026-11-25) |
| E11 | **4 × 1×22 probe headers** on the finger nets | per farm row: pin 1 `VPP`, pins 2–19 one pin per module finger (`AA1`…`BV2`), pins 20–22 `GND`, on the **module side** of the jumper farm — scope/DMM/logic-analyzer access and a landing point for external loads, with supply and return on the same header | clipping onto jumper-farm pins or the connector solder side | specified (below), added 2026-11-13; **in the v2 schematic 2026-11-24** (`AP1`/`AP2`/`BP1`/`BP2`); revised to 1×22 with `VPP`/`GND` pins the same day (JH) |
| E12 | **4 × 1×20 lamp headers** on the `<pin>J` nets + pluggable **lamp boards** | per farm row: pin 1 `VDD`, pins 2–19 the 18 fingers, pin 20 `GND`; the finger LEDs sit on optional plug-on lamp boards (own KiCad project) — removable when non-TTL voltages or loading problems occur | — (no level indication today) | specified (below); revised 2026-11-15 (was: LEDs soldered on board behind buffers); **in the v2 schematic 2026-11-24** (`AL1`/`AL2`/`BL1`/`BL2`; pin order `VDD` first since JH's revision; positions `AA2`/`BA2` = `VPP`, `AC2`/`AT1`/`BC2`/`BT1` = `GND` through **1×2 pin headers with shunts `AA2-JP1` … `BT1-JP1`** (2026-11-25; were solder bridges for a day) — see section); **original lamp board designed 2026-11-25** as project `lamp_rows` in [../pcb-v2/](../pcb-v2/doc/lamp_rows_doc.md) (6.8 kΩ + KT-0603R, generated + ERC/DRC-verified; fab order pending); separate 15 kΩ / 4.7 kΩ VDD-pull-up prototype pair added 2026-12-06 — see the same tracking file |
| E18 | **R2 = 220 Ω** (v2) | series resistor of the green `LED0` indicator lamp (`GREEN0`), was 300 Ω — brighter, in line with E16's pilot-LED values; the red/yellow indicator resistors R3–R5 stay 330 Ω | Vince's 300 Ω | **in the v2 schematic 2026-11-25 (JH)**; v1.x boards unchanged |
| E13 | ~~**dedicated `GND` and `VCC` test pins**; F1 polyfuse~~ | grounding/reference points for scope, DMM, logic-analyzer pods near the probe/lamp headers | single `GNDPROBE` post | **dropped 2026-11-24 (JH)**: the instrument grounds are pins 20–22 of every E11/E12 header, `VCC` taps not wanted; **polyfuse in the `VCC` feed: later** (own ECO when it comes). Was in the v2 schematic for a day as `GND1`–`GND4`, `VCC1`/`VCC2`, F1 + JP2 — removed again |
| E14 | **1×6 probe lamp header** (`PROBE1`–`PROBE4`) | pin 1 `VDD`, pins 2–5 the four probe nets, pin 6 `GND`; takes a 4-LED lamp board of the E12 family | — | specified (below), added 2026-11-15; **in the v2 schematic 2026-11-24** (`PL1`, `Conn_01x06`); pin 1/6 swapped to `VDD`/`GND` the same day (JH, same order as E11/E12); **original lamp board designed 2026-11-25** as project `lamp_rows_probe` in [../pcb-v2/](../pcb-v2/doc/lamp_rows_doc.md); revised probe prototype `lamp_rows_v2_flipchip_probe` added 2026-12-06 |

---

## E1 — R15 = 100 kΩ in series with IC3 (U3) pin 23

### The defect

IC3 pin 23 (`GPA2`) is connected **directly** to net `VPP`, the switched
+5 V UUT rail (`Stearns.kicad_pcb`, net 178: C1 `+`, UUT_PWR LED, VPP post,
switch pin 3, jumper-farm positions AX2.2 / BX2.2, **IC3.23**).

This channel is the expander input for the **slot-B power finger `BA2`**
(firmware `mapping[54]` = chip C bit 2 = IC3 GPA2). Its slot-A twin, finger
`AA2`, is sensed by IC1 pin 28 (`GPA7`) **through R1 = 100 kΩ** (Vince's
net name `AA2J` → R1 → `VPP`; from v1.2 on `VPP_SENSE_A`, see "Net names"
below). Vince mirrored the sense path for slot B but omitted the resistor:
the two sides are asymmetric.

### Why that violates the datasheet

MCP23S17 (Microchip DS20001952) absolute maximum ratings:

- Voltage on any pin w.r.t. VSS: **−0.6 V … VDD + 0.6 V**. The part is
  *not* 5 V-tolerant (that is the MCP23018).
- VDD on this board ≈ **3.6 V** (`VCC` 5 V through D1, D2 — see
  circuits.md § Power), so the limit is ≈ **4.2 V**; `VPP` is 5.0 V.

Two things happen on an unmodified board with UUT power on:

1. **Clamp conduction.** The pin's ESD diode to VDD conducts
   `VPP → pin → VDD`, limited only by the rail impedance. The current
   lifts the VDD rail — this is the symptom on Vince's assembly page
   ("the current available at this pin actually drags the tester's supply
   voltage up noticeably"). Every other channel's logic thresholds
   (VIH = 0.8·VDD) move with it.
2. **Output stage shorted against the rail.** Warren's firmware treats
   `BA2`'s channel as *not connected* (his prototype left the pin open) and
   parks it as an **output driven low** (`PIN_POWER_BA2_NC` in
   `tester_output_lo[]`, applied by `tester_init_and_uut_power_verify()` and
   on every test step). So IC3's GPA2 N-FET sinks from +5 V — bounded only
   by the driver itself (abs max 25 mA per pin, 125 mA per port) — in
   addition to the clamp path.

### What R15 does

Insert **R15 = 100 kΩ** between IC3.23 and `VPP`; the IC3-side segment
becomes net **`VPP_SENSE_B`**, exactly parallel to `VPP_SENSE_A`/R1 on
slot A.

| Condition | Pin | Current through R15 |
|---|---|---|
| input mode, UUT power on | clamped at ≈ VDD + 0.6 ≈ 4.2 V → reads **1** (VIH ≈ 2.9 V) | (5.0 − 4.2) / 100 k ≈ **8 µA** into VDD — negligible, no rail lift |
| input mode, UUT power off | `VPP` ≈ 0 V → reads **0** | ≈ 0 |
| output low (today's firmware) | ≈ 0 V | 5.0 / 100 k = **50 µA**, 0.25 mW — harmless |
| output high | ≈ VDD | (5.0 − 3.6) / 100 k ≈ 14 µA |

Why 100 kΩ: identical to R1 (symmetry, one BOM value); the expander's
input leakage (±1 µA) drops ≤ 0.1 V across it, so the logic level is
unambiguous; and it is the value Vince already chose for his fix #1,
so existing boards and reworked boards behave the same.

What R15 does **not** do: the pin still sits ≈ 0.6 V above VDD in input
mode — a resistor-limited clamp at µA level, universally tolerated in
practice (and exactly how Warren's own `AA2` sensing works), but strictly
outside the absolute-maximum wording. A fully in-spec version needs a
divider that keeps the pin below VDD, which is awkward while VDD floats at
3.6–3.9 V with the diode drops (VIH margin shrinks to ≈ 0.2 V). The clean
fix would be a regulated 3.3 V VDD plus ≈ 3.0 V dividers on both sense
inputs — a rework-level decision, analyzed in
[mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md);
with E5 in its revised form (external bench supply instead of an on-board
regulator) the as-built 3.6 V rail remains the everyday state, so this
in-spec variant stays optional and is not part of E1.

### Net names — these are not finger channels (corrected 2026-11-24)

Earlier revisions of this entry called the R15 net `BA2J`, by analogy to
Vince's `AA2J`. That is misleading (JH, 2026-11-24): everywhere else a
`<finger>J` net is the **expander side of a jumper-farm position**, i.e. a
universal stimulus/monitor channel for that module finger. The two module
**power fingers `AA2` and `BA2` are different**: their farm positions
(AX2 / BX2 pins 1–2) tie the finger to **`VPP`**, not to an expander pin,
and the expander channels that *would* serve them (IC1 GPA7, IC3 GPA2) do
not reach the connector at all — they **monitor `VPP`** through R1 / R15.
The 100 kΩ is not optional: the MCP23S17 runs at VDD ≈ 3.6 V for TTL
levels, and a 5 V input is outside its absolute-maximum rating
(VDD + 0.6 V) — the discussion is the constraint ledger of
[mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md#the-constraint-ledger--one-vdd-eight-requirements),
in particular [constraint #8](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md#constraint-8-5-v-capable-uut-pins--excluded-by-rule-not-by-vdd): no VDD choice makes +5 V-tied
pins legal, protection has to be a series resistance. Consequently these
two channels are **no longer universal flipchip monitor pins**: the
firmware's `power_pin[]` reads them as "UUT power present" and nothing
else (Q31), and a test file cannot address `AA2`/`BA2` as signal fingers.

Net names from v1.2 on: **`VPP_SENSE_A`** (IC1.28 – R1.1) and
**`VPP_SENSE_B`** (IC3.23 – R15.1); the v1.1 schematic keeps Vince's
`AA2J` label as the record of his drawing.

**v2 addendum (2026-11-24/25, JH's drawing):** the farm side of the two
power fingers is a real net again, **`AA2J`** = AX2 pin 2 + lamp pin AL2.2
+ R1 pin 2, and **`BA2J`** likewise (BX2.2, BL2.2, R15.2) — each tied to
`VPP` through a **1×2 pin header with shunt, `AA2-JP1` / `BA2-JP1`** (E12
§ "The six fingers"; was a solder bridge in the 11-24 draft). The header
is first of all a routing anchor — one defined injection point of `VPP`
into the finger net, the rest routed 1:1 like a signal. Shunt in
(delivered state): everything above holds, R1/R15 see `VPP`. Shunt
pulled: R1/R15 see the *finger* through the farm jumper — a
100 kΩ-protected monitor of `AA2`/`BA2`, no stimulus; the firmware's
`power_pin[]` then reports "UUT power missing". The four ground fingers
have the same headers (`AC2-JP1` …) and their spare GPIOs IC1.26 / IC2.1
/ IC3.25 / IC5.7 moved from hard `GND` onto the `J` nets — shunt pulled,
they are ordinary expander channels (firmware does not know them yet).

### Complementary firmware change (Q31) — done 2026-10-29

With R15 in place the board is safe with the unchanged firmware. The
remaining nonsense — driving an output against a supply rail — was a
firmware matter: firmware-jh has moved `PIN_POWER_BA2` (formerly `_NC`) from
`tester_output_lo[]` to `power_pin[]`, so channel 54 is an **input that
must read high** (slot-B power verified like slot-A) and is never driven.
firmware-jh therefore **requires** R15 / Vince's fix #1 on the board — without
it the input would still clamp hard against `VPP`. Either change alone
makes the board safe; both together make it correct.

### Implementation notes

- **KiCad:** add R15 (`Stearns:0207_10`, 100 kΩ) in series between IC3.23
  and `VPP`; the IC3 pin and R15 pin 1 form new net `VPP_SENSE_B`; R15 pin 2
  on `VPP`. Place where Vince cut the trace (between IC3.23 and the nearby
  via) so the layout change is minimal.
- **Existing boards:** Vince's fix #1 *is* R15 — the "left-over 100 kΩ"
  from the kit, installed from the via to the pin after cutting the wide
  trace (photos linked in assembly.md). Nothing further to do.
- **BOM:** +1 × 100 kΩ 0207 (R1, R15).
- **Verification:** with UUT power on, VDD must stay at its unloaded value
  (≈ 3.6 V, no lift when the UUT switch is thrown); diag menu `6 → 6`
  (read GPIO registers) shows chip C bit 2 following the UUT switch (firmware-jh;
  firmware-vince drives the pin low, so it always reads 0 there).

---

## E4 — delete IC6 (74LS06) and its socket, replace by 2:3 MISO dividers

### Background

IC6 buffers/inverts the five expander SO (MISO) lines toward the host
(`SO-x` → open-collector inverter → `SO-xN`, [circuits.md](circuits.md)
§ IC6) — a concession to the **LPT host**: long PC cable, LPT
status-line conventions. For **RPi operation** the chip is already
removed and replaced by a jumper block (14-pin socket, jumpers 1-2, 3-4,
5-6, 8-9, 10-11, 12-13 — [assembly.md](assembly.md) § RPi conversion):
SO reaches the host unbuffered and non-inverted, and both RPi firmware
lines (firmware-vince RPi build, firmware-jh) expect exactly that.

With the jumper block, SO highs sit at ≈ `VDD` and go straight into the
Pi's GPIO 19–23 — the only path that can push over-3.3 V levels into the
Pi (constraint #6 in
[mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md)).
Since the rework targets an RPi-only board, the socket arrangement is
replaced not by plain bridges but by **dividers that make the MISO path
Pi-safe at any VDD**.

### The change

- **KiCad:** delete IC6 and its 14-pin socket; in place of each of the
  five used gates, insert a **2:3 voltage divider** into the SO line:

  - series **2.2 kΩ** from the expander SO pin toward the host connector,
  - shunt **3.3 kΩ** from the host side of the series resistor to GND,
  - both **1 %**, refdes **R16–R25** (5 pairs; the sixth gate position,
    pads 12/13, is an unused spare — no parts).

  The Pi then sees 3.3 / 5.5 = **0.6 · VDD** (the "2:3" names the
  series:shunt ratio; with the SO driver's ≈ 233 Ω output impedance
  0.576 · VDD — re-check 2026-11-24 in the threshold doc). Rename the merged nets `SO-AN`…`SO-EN` →
  `SO-A`…`SO-E` (expander side) / `SO-A3`…`SO-E3` (divided host side) —
  the signals are no longer inverted.
- **Values, checked against the E5 VDD range 2.5–3.6 V** (external supply on J2)
  ([mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md)
  § Practical guide):

  | VDD | Pi sees 0.6 · VDD | Margin over Pi VIH ≈ 1.3 V |
  |---|---|---|
  | 2.26 V (functional floor, no margin) | 1.30 V | 0 |
  | 2.5 V (margin setting; effective floor 2.7 V, constraint #9) | 1.50 V | 0.20 V |
  | 3.3 V (default) | 1.98 V | 0.68 V |
  | 3.6 V (VOH stress) | 2.16 V | 0.86 V |
  | 5.0 V (regulator fault) | 3.00 V | **still Pi-safe** |

  Timing: Thévenin ≈ 1.32 kΩ into ~50 pF cable/pin ≈ 66 ns ≪ bit-bang
  bit times. Load: ≈ VDD/5.5 kΩ ≤ 0.9 mA per line, only while SO drives
  high during CS low.
- **BOM:** −1 × 74LS06, −1 × 14-pin socket, +10 × resistor (5 × 2.2 kΩ,
  5 × 3.3 kΩ, 1 %).
- **Existing boards:** keep the jumper block — it has **no divider
  protection**; there the VDD ≤ 3.3 V bound (constraint #6) remains in
  force, and the as-built 3.6 V diode rail remains the documented
  typical-value risk.

### Consequences

- The reworked board **drops LPT-host capability** (deliberate). Original
  boards keep it by re-inserting the LS06.
- **Constraint #6 disappears** on reworked boards: the VDD ceiling moves
  to #7 (Pi-write, ≈ 3.6 V practical / 4.1 V hard), which enables E5's
  full 2.5–3.6 V VDD range including the 3.6 V VOH-stress row — and a
  mis-set external supply on J2 can no longer damage the Pi (failure
  degrades to "SPI stops").
- Idle level: with SO tri-stated (CS high), the 3.3 kΩ leg outpulls the
  Pi's internal ~50 kΩ pull-up — the line idles at 0 instead of 1.
  Harmless, SO is only sampled during CS low.
- **Verification:** any SPI readback, e.g. diag menu `6 → 6` (read GPIO
  registers), at both ends of the trim range.

---

## E5 — poor man's trimmable `VDD`: jumper JP1 + external-supply header J2

Revised 2026-11-24 (JH: "no trimmable LDO. Poor man's solution: make a
jumper to break VDD from the D1-D2 supply; add a VDD+GND pin header to
allow feeding VDD from an external power supply" — JH's note said "VPP";
confirmed the same day: **`VDD` behind the diodes** is meant). The earlier plan — an
1117-ADJ-class LDO with multiturn trimmer replacing D1/D2 — is dropped:
analysis done, part never chosen, and a bench supply does the same job
for the rare calibration/margin runs without adding an analog part that
can be mis-trimmed in daily use.

### Background

`VDD` (MCP23S17 supply = stimulus-high level = read-threshold reference)
is `VCC` minus two diode drops (D1, D2), ≈ 3.6 V as built instead of the
3.0–3.3 V design window — the full analysis, bounds and the daily-use
table are in [mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md).
What that analysis needs is a *settable* VDD for calibration and margin
runs; it does not need the setting to live on the board.

### The change

- **D1/D2 stay** as the default supply — the as-built behaviour is
  unchanged with the jumper closed.
- **JP1** — 2-pin jumper (1×2 header, 2.54 mm, with shunt) **in series
  between the D2 cathode and the `VDD` net**: D2 cathode → JP1 pin 1;
  JP1 pin 2 → `VDD` (the short D2–JP1 net is unlabelled in the v2
  drawing, KiCad names it `Net-(D2-K)`; the first draft called it
  `VDD_DIODE`). Shunt in: Vince's diode
  supply. Shunt out: `VDD` is isolated from the board's +5 V and must be
  fed via J2.
- **J2** — 1×2 pin header, 2.54 mm: **pin 1 `VDD`, pin 2 `GND`** (square
  pad on pin 1 = `VDD`; order fixed 2026-11-24 as JH drew it — supply on
  pin 1 like the E11/E12/E14 headers; the first spec had `GND` on
  pin 1), for a bench supply or lab-grade adjustable regulator
  module. Place next to JP1; both near D1/D2 and C1, away from the
  module connector.
- **Silkscreen** (E8): "VDD never > 4 V" at J2; "JP1 closed = internal
  3.6 V" at JP1.
- **BOM:** +2 × 1×2 pin header, +1 × shunt. (−0 × LDO, −0 × trimmer: the
  parts of the old plan were never added.)
- **Existing boards:** no rework path — the trace D2 → `VDD` would have to
  be cut and bridged with a header; v2 only.

### Operating rules (go into the threshold doc's practical guide)

- Default: JP1 closed, J2 open — the board runs as built.
- Calibration / margin run: tester powered **first** (VCC present, Pi
  up), *then* pull the JP1 shunt and connect the external supply to J2,
  **current limit ≈ 100 mA**, set 2.5–3.6 V per the
  [practical guide](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md#practical-guide-vdd-settings-for-the-bench);
  **never above 4 V** — above ≈ 4.1 V the Pi can no longer write to the
  expanders (Schmitt VIH = 0.8 · VDD exceeds the Pi's 3.3 V, constraint
  #7 of the threshold doc); the Pi's own inputs are divider-protected
  (E4) up to ≈ 5 V.
- Never both: shunt in *and* external supply on J2 (two sources on one
  rail; the diodes would back-feed into the external supply's sink
  path or vice versa).
- With the shunt pulled and nothing on J2 the expanders are unpowered —
  SPI readback fails loudly, not subtly; E6 (VDD readout) makes the
  firmware able to say so.

### Consequences

- The **E6 ADC keeps its purpose** — it measures `VDD` whichever source
  feeds it, so the firmware can log the actual level of a margin run.
- **E1 interaction unchanged**: the `VPP`-sense inputs (R1/R15, 100 kΩ)
  still clamp ≈ 0.6 V above whatever `VDD` is.
- The 2.5 V stimulus-margin mode and the 3.0 V "VOH spec-exact" mode of
  the practical guide remain available — set on the bench supply instead
  of a trimmer; the 3.6 V default is the as-built diode rail.
- **Verification:** with JP1 open and 3.3 V on J2, any SPI readback
  (diag menu `6 → 6`) works and a module-finger GPIO driven high reads
  3.3 V at the UUT connector; with JP1 closed and J2 open, ≈ 3.6 V.

---

## E6 — VDD measurement: precision 1:2 divider into an I2C ADC

*Deferred 2026-11-24 (JH): optional, for a later board version. v2.0
keeps only the enabler — `SDA`/`SCL` on J3 pins 3/5 are reserved, so a
breakout-module retrofit on a header needs no board change. The
specification below stays as written.*

### Background

With the settable VDD (E5: external supply on J2), every threshold of the tester depends on an
analog value that firmware currently cannot see — calibration is
DMM-only. **The Pi has no analog input** (no Pi model has an ADC on the
GPIO header), so a divider alone has nothing to land on; a small I2C ADC
closes the loop.

### The change

- **IC7**: I2C ADC with **internal voltage reference** (ADS1115-class;
  exact part to be chosen), powered from `VDD` — the internal reference
  makes the reading absolute even though the supply is the measured rail
  (supply range must cover the 2.5–3.6 V trim window).
- **R26/R27 = 2 × 10.0 kΩ, 0.1 %** (high-precision): 1:2 divider
  `VDD` → ADC input, i.e. VDD/2 = 1.25–1.8 V — inside a 2.048 V
  full-scale range at every trim.
- **I2C routing**: Pi GPIO 2/3 (I2C1) are free in this design (only
  GPIO 8–15 and 19–23 are used). On v2 they arrive natively on the E10
  2×20 header — no extra routing. (A v1.x retrofit would instead need
  two spare host-connector positions — ex-LPT `C0`–`C3` control lines;
  note PC1 pin 1 is the +5 V feed, E9 — plus two added cable wires.)
  Pull-ups: the Pi's onboard 1.8 kΩ on GPIO 2/3 suffice.
- **Firmware**: read via `/dev/i2c-1`; extend the diag menu with a VDD
  readout, and optionally verify the trim against the selected row of
  the practical-guide table
  ([mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md))
  before each test run — turning mis-trim from a silent threshold shift
  into a warning.
- **BOM:** +1 × I2C ADC, +2 × 10.0 kΩ 0.1 %.

### Consequences

- Accuracy ≈ divider tolerance (0.2 %) + ADC ref tolerance — a few mV at
  3.3 V, far better than needed to pin a trim row.
- The DMM procedure remains the primary *calibration*; E6 provides the
  continuous *verification*.
- **Verification:** compare ADC readout against a DMM at the `VDD` rail
  over the full trim range.

---

## E7 — silkscreen: DEC finger names on the module connectors

Label **every finger of the two 2×18 module-connector sockets** (blocks
A and B, sides 1/2) with its DEC name — `AA1`…`AV2`, `BA1`…`BV2`;
18 rows per side (letters A–V skipping G, I, O, Q), 2 × 2 × 18 = 72
fingers. Today this is done with glue-on paper strips (spec, generator
and pitch/font details in
[../pcb-v2/doc/socket-labels.md](../pcb-v2/doc/socket-labels.md));
on reworked boards the silkscreen replaces them — one printing, cannot
peel. Paper strips remain the solution for existing boards. Layout
reality check: 0.125" (3.18 mm) finger pitch allows ≈ 1 mm text beside
each finger; if the socket body leaves no room, label every second
finger plus a counting aid, as on the paper strips. Optional extension:
repeat the names at the matching jumper-farm positions
(AX1/AX2/BX1/BX2) if silk space permits — each farm position maps 1:1
to a finger.

---

## E8 — silkscreen: operating warnings

Two prominent prints:

- at the **E5 external-VDD header J2**: **"VDD never > 4 V"** — above ≈ 4.1 V the Pi can
  no longer write to the expanders (Schmitt VIH = 0.8 · VDD exceeds
  3.3 V, constraint #7); the Pi itself is divider-protected (E4), so
  this guards *function*, with 0.1 V margin;
- at the **jumper farm / load posts**: **"Max input voltage depends on
  VDD — check table!"** — the expander abs-max is VDD + 0.6, i.e. it
  *shrinks with the trim* (3.1 V at the 2.5 V margin trim); the table is
  the practical guide in
  [mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md).

Both texts in the largest font the respective free area allows.

*As drawn 2026-11-24 (JH): `extern ~2.5-4V` beside J2 and `VDD intern
~3.6V` beside JP1 — the range states the limit instead of the "never"
wording. The farm-side text is not on the board; the room along the
farm rows went to the E7 finger names. Open: either accept that the
practical guide's table is the only carrier of the "max input depends on
VDD" rule, or find a short form for a free corner — JH decides at the
P7 silkscreen review.*

---

## E9 — PC1 pins 1/2 → `VCC` (host power feed, v1.1)

### Background

PC1 pins 1 and 2 are **unconnected on the Stearns board**; the +5 V feed
to the RPi (the tester powers the Pi, not the other way round —
[../rpi-cable/README.md](../rpi-cable/README.md)) exists only through
add-on wires near PC1. The cable's +5 V conductor lands on these pins
(verified table in the rpi-cable readme).

### The change

Mod wires from **PC1 pin 1 and pin 2 to `VCC`** (the unswitched +5 V
input rail). The inrush/filter parts stay on the cable adapter PCB for
the v1.x line: **R1 = 0 Ω** (all JH builds, both power directions —
settled 2026-11-13; 1 Ω only in Vince's legacy Pi-powers-tester variant)
and **C1 = 220 µF**.

- **Verification:** Pi boots from tester power with no separate PSU —
  the production unit [`flipchiptester`](../../rpi/flipchiptester/doc.md).
  *Update 2026-11-13: the same wires carry power the other way on the
  development setup [`flipchiptestgen`](../../rpi/flipchiptestgen/doc.md)
  — Pi USB-C PSU → PC1 1/2 → `VCC`; verified operational 2026-11-10 (M113
  pass), current budget measured with a USB-C inline meter (its doc "Power").*
- **v2:** superseded by E10, which deletes PC1 and puts the power path
  and R1/C1 on the board.

---

## E16 — pilot-LED series resistors: R12 = 470 Ω, R13 removed, R14 = 100 Ω (v1.1 rework)

Added 2026-11-24. Found as a deviation of the hand-tidied v1.2 schematic
from the v1.1 netlist; JH: "so übernehmen, meine Änderungen am realen
Board" — i.e. rework already soldered on the v1.1 board, previously
undocumented.

### Background

Two pilot LEDs ([circuits.md](circuits.md) § Power): the **yellow
`UUT_PWR0`** on the switched `VPP` rail (anode `VPP`, cathode via
R12 ∥ R13 to `GND`) and the **green `PWR0`** on the unswitched `VDD`
rail (anode `VDD`, cathode via R14 to `GND`). Vince's values: R12 = R13 =
1 kΩ (two in parallel = 500 Ω — presumably what was in the drawer),
R14 = 300 Ω.

### The change

| LED | Rail | v1.0 | v1.1 after E16 | Current (U_F ≈ 2 V) |
|---|---|---|---|---|
| `UUT_PWR0` yellow | `VPP` 5 V | R12 ∥ R13 = 1 kΩ ∥ 1 kΩ = 500 Ω | **R12 = 470 Ω**, R13 removed | 6.0 → 6.4 mA (unchanged in effect) |
| `PWR0` green | `VDD` ≈ 3.6 V | R14 = 300 Ω | **R14 = 100 Ω** | 5 → 16 mA (brighter); at the E5 2.5 V setting still ≈ 5 mA instead of 1.7 mA |

- **Schematics:** v1.1 — R12 `470`, R14 `100`, **R13 marked DNP** (kept in
  the drawing per the v1.1 rule "DNP-mark removed parts"); v1.2/v2 —
  R13 deleted, values as above (already so since JH's tidy).
- **BOM:** 1 kΩ: −2; +1 × 470 Ω; 300 Ω → 100 Ω.
- **Existing boards:** done on JH's board (rework; empty R13 position).

### Consequences

- VDD branch current ≈ 30 → ≈ 41 mA — well inside D1/D2 (1N4001) and
  the budget in [mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md);
  the diode drop and therefore VDD shift by a few 10 mV with the extra
  current (cosmetic).
- 16 mA is within a standard 5 mm LED's 20 mA rating; a dimmer v2 could
  use 150 Ω — not decided.
- **Verification:** both LEDs lit with tester power on, `UUT_PWR0` follows
  the 710X switch — as before.

---

## E17 — POWER0 = screw terminal Reichelt AKL 059-06 (v1.1 rework)

Added 2026-11-24 (JH: "power0 = AKL bleibt, ist auch auf realem Board").

### Background

Vince's +5 V input connector `POWER0` is a TE **MTA-156** 6-position
header (3.96 mm pitch, friction-lock housing on the cable). JH fitted a
6-pole **screw terminal** instead — Reichelt `AKL 059-06` = RIA/Metz
Connect Type 59, order no. 310591-06: pitch 3.5 mm, 21 × 6.5 mm, pins
Ø 0.9 mm, 6 A, 1.5 mm² (datasheet
`cdn-reichelt.de/documents/datenblatt/C100/AKL059~RIA.pdf`). Stock part,
no special cable housing, wires clamp directly.

### The change

- **Part:** `AKL 059-06`, pin order as before — pins 1–2 `GND`, 3 `VCC`
  (+5 V in), 4–6 unused ([circuits.md](circuits.md) § Power).
- **Schematics:** v1.1 — value `AKL 059-06`, footprint unchanged (the
  exhumed `1X6MTA` *is* the fabricated 3.96 mm hole pattern the terminal
  sits in; the pitch mismatch 3.5 vs. 3.96 mm = up to 2.3 mm at pin 6 is
  JH's fitting problem on the real board, not the drawing's). v1.2/v2 —
  KiCad library footprint
  `TerminalBlock_MetzConnect:…Type059_RT06306HBWC_1x06_P3.50mm_Horizontal`
  (E15 mapping); on the v1.2 placement board anchored on pad 1 of the
  old position.
- **BOM:** −1 × MTA06-156 header (+ MTA-156 cable housing/contacts),
  +1 × AKL 059-06.

### Consequences

- The own footprint `stearns26:TE_MTA-156_1x06_P3.96mm` in
  [../kicad-lib/](../kicad-lib/) is unused (kept as geometry record of
  Vince's connector).
- v2 drills 3.5 mm pitch for the terminal — the MTA is gone for good
  there.

---

## E10 — v2: direct RPi 2×20 header replaces PC1, R1/C1 on board

### Background

PC1 carries the LPT-era pinout; the RPi reaches it only through the
adapter chain (`PC1flipped` solder-side header → 26-wire cable →
cable-rpi PCB — [../rpi-cable/README.md](../rpi-cable/README.md)), plus
the E9 power wires. On an RPi-only v2 board (E4) none of that has a
remaining function. Prior art: Vince's later board spin `StearnsN2b`
already integrates a Pi header (SVN map in [../README.md](../README.md)).

### The change

- **KiCad (v2):** delete PC1 (and with it the `PC1flipped` workaround);
  add a **2×20 RPi GPIO header**. Net assignment per the verified table
  in [../rpi-cable/README.md](../rpi-cable/README.md):
  - GPIO 8–15 → `RESET-N`, `CS-N`, `CLK`, `SI-A`…`SI-E`;
  - GPIO 19–23 ← `SO-A`…`SO-E` (through the E4 dividers);
  - all J8 GND pins → ground plane;
  - **5 V pins 2/4 ← `VCC`** through the on-board power parts:
    **R28 = 0 Ω** (inrush-limiter position, value per the rpi-cable
    rationale) and **C9 = 1000 µF** (JH 2026-11-25, was 220 µF in the
    first draft — more hold-up for the Pi's load steps; 8 mm radial),
    moved from the cable adapter (there
    they are R1/C1 — those refdes are taken on the board by the `VPP`
    sense resistor and the bulk cap); net between them and the header:
    **`VCC_PI`**;
  - Vince's ex-GPIO16/17/18-to-GND oddity is dropped (already removed
    from the adapter schematic).
  - I2C SDA/SCL (GPIO 2/3) arrive natively for E6.
- **BOM:** −1 × 2×13 header; +1 × 2×20 header/socket, +R28, +C9.
- **Done in v2 2026-11-24** (`pcb-v2/tools/apply_eco.py e9_e10`): header
  **J3** = `Connector:Raspberry_Pi_2_3` (40-pin symbol with GPIO names,
  footprint now `IDC-Header_2x20_P2.54mm_Horizontal` — a **shrouded,
  right-angle box header** for a 40-wire ribbon to the Pi, JH's choice at
  placement 2026-11-25), all 13 signal nets per
  the rpi-cable table, GND on J8 6/9/14/20/25/30/34/39, SDA/SCL labelled
  for E6, remaining GPIOs no-connect.

### Consequences

- The entire [../rpi-cable/](../rpi-cable/) adapter chain (cable-rpi
  PCB, 26-wire cable, PC1flipped header) and E9 become **obsolete on
  v2**; both remain valid and documented for the v1.x boards.
- Mounting (header vs. stacking socket vs. 40-pin ribbon to a remote Pi)
  is an enclosure decision at layout time.
- **Verification:** Pi boots from tester power; any SPI readback
  (diag menu `6 → 6`).

---

## E11 — v2: 1×22 probe headers on the module fingers

### Background

The only places to measure a module finger today are the solder side of
the M916 connectors and the jumper-farm pins — both cramped, and the
farm pins carry the finger net only on one of their two posts. Test
files that call for a dummy load or an external instrument ("run a
jumper wire from the module output pin to the specified post",
[circuits.md](circuits.md) § Load posts) have no clean landing point.

### The change

- **KiCad (v2):** four **1×22 pin headers, 2.54 mm** (refdes `AP1`,
  `AP2`, `BP1`, `BP2` — *P* = probe), one row per connector side:
  - pin 1 `VPP` — the module supply, so a load or pull-up hung on the
    header has its supply right there;
  - pins 2–19 the 18 fingers of the row, row *n* on pin *n*+1
    (`AA1`…`AV1`, `AA2`…`AV2`, `BA1`…`BV1`, `BA2`…`BV2`; 4 × 18 = 72
    pins), connected on the **module side of the jumper farm** (nets
    `<pin>`, not `<pin>J`), so a pin shows the finger even when its
    jumper is pulled, and whatever is hung on it (load, generator,
    scope) reaches the module without passing the expander;
  - pins 20–22 `GND` — return for loads and instrument grounds (scope
    probe clip, DMM, LA pod); 12 ground pins along the farm plus the
    lamp headers' pin 20, which is why E13 was dropped.
  Revised 2026-11-24 (JH): was 1×18 fingers only.
- Place the rows parallel to the farm blocks AX1/AX2/BX1/BX2 so the
  probe pin, the breaker jumper and the finger name (E7 silkscreen,
  repeated along the header) line up per row.
- Pin 1 marking per row (`VPP` — the E8 silkscreen should say so).
- **BOM:** +4 × 1×22 pin header (or 3 × 1×36, cut).

### Consequences

- Load wiring in test files can reference `<finger> → LOADxx` with a
  defined pin to plug onto; no change to the file format.
- The module-side nets are the ones that may carry non-TTL voltages —
  the headers expose them deliberately; the E8 warning text applies.
- **Verification:** continuity header pin ↔ connector finger for all 72
  positions, plus `VPP` on pin 1 and `GND` on pins 20–22 of each row
  (one-off, after fabrication).

---

## E12 — v2: lamp headers on the expander side, LEDs on pluggable lamp boards

*Revised 2026-11-15: the first draft (2026-11-13) had 72 LEDs plus
9 × 74HCT541 buffers soldered on the main PCB. Superseded — the main
PCB now carries only headers, the LEDs move to pluggable lamp boards,
the buffers are dropped.*

### Background

Neither the tester nor the firmware gives a live picture of the 72
finger levels; the four software LEDs (IC5 GPB0–3, circuits.md § LEDs)
show only pass/fail state. One LED per finger makes stuck pins, missing
module power and vector activity visible at a glance — useful when
bringing up a new module test and when debugging the tester itself.

### The change

- **Where:** on the **`<pin>J` nets**, i.e. the expander side of the
  breaker jumpers. That side is bounded to **0 … 5 V by design** — but
  only as long as the jumpers are maintained correctly: a mistakenly
  closed jumper puts whatever the module finger carries onto the `J`
  net. That residual risk, and the chance that the LED load disturbs a
  sensitive measurement, is why the LEDs are now **removable**. Side
  effect kept from the first draft: with a jumper open the LED shows
  the *expander's* drive level — a direct check of the output path.
- **Main PCB (KiCad v2): headers only.** Four **1×20 pin headers,
  2.54 mm** (refdes `AL1`, `AL2`, `BL1`, `BL2` — *L* = lamp),
  one per farm row: **pin 1 = `VDD`, pins 2–19 = the 18 finger `J`
  nets of the row (row *n* on pin *n*+1), pin 20 = `GND`** — the
  same order as the probe headers (E11: `VPP`, fingers, `GND`), so
  the two rows read alike. `VDD` is the MCP expander supply — the
  first sketch said `VPP`, corrected 2026-11-15: the lamp board shares
  the expander's operating envelope and stays alive with UUT power
  off. Pin order revised 2026-11-24 (JH): was `GND` on pin 1 and `VDD`
  on pin 20; a 1×22 variant with three `GND` pins existed for a few
  hours the same day and was taken back — the lamp board needs one
  return, the extra instrument grounds sit on the probe headers.
  Placed parallel to the farm blocks so header pin, breaker
  jumper, probe pin (E11) and finger name (E7) line up per row.
- **Lamp board (own KiCad projects `lamp_rows` / `lamp_rows_probe` in
  [../pcb-v2/](../pcb-v2/doc/lamp_rows_doc.md); the 2026-11-15 plan said
  "future `../pcb-lampboard/`", location decided 2026-11-25 by JH):** a
  plug-on board with 18 small SMT low-current LEDs, **LED + series
  resistor from the signal pin to `GND`, lit = logic HIGH** (settled
  2026-11-15; **made a binding spec 2026-11-25 by JH: "ON = logic H,
  LEDs shine when a positive voltage is applied, drive against the
  common `GND`"** — the sink alternative was examined and excluded,
  reasons in lamp_rows_doc.md § 1), **no
  driver/buffer**. The signal source powers its LED, so the LED load
  must stay within what a TTL output may source: **R > 1 kΩ**; the
  first proposal was ≈ 4.7 kΩ / 0.35 mA, **fixed 2026-11-25 at 6.8 kΩ
  with the KT-0603R (JLCPCB C2286, 145–300 mcd @ 20 mA)**: ≈ 0.27 mA at
  a 3.5 V high (≈ 1.4–2.7 mcd, 4–8× the "clearly visible at 500 lx"
  threshold), 0.10 mA at the 2.4 V TTL worst case, 0.48 mA on the 5 V
  `VPP` fingers — **≤ one TTL unit load (−400 µA)**, the same as the
  LOADHI1 post; the expander's highs (≈ VDD − 0.05 V) source the same.
  1 kΩ would be ≈ 1.6 mA = four unit loads — works on real TTL, but
  outside spec. Dimensioning, visibility calculation, board geometry
  and JLCPCB notes: [../pcb-v2/doc/lamp_rows_doc.md](../pcb-v2/doc/lamp_rows_doc.md).
- **Parallel lamp-row prototypes added 2026-12-06:** the original projects
  remain unchanged; `lamp_rows_v2_flipchip` / `lamp_rows_v2_flipchip_probe`
  use 15 kΩ signal LED resistors and 4.7 kΩ pull-ups from all signal nets to
  `VDD`; their VDD pilot uses a yellow LED and 8.2 kΩ series resistor.
  The intended purpose is display **and a defined load**, as an alternative
  to the MCP's internal ≈ 100 kΩ pull-ups, not a non-invasive display. The
  pull-ups also affect strapped ground and VPP fingers and can back-power
  VPP when it is off. The HIGH calculation assumes KT-0603R Vf ≥ 1.2 V at
  low current; that is an engineering assumption, not a datasheet guarantee.
  See the prototype calculation and power-sequencing caveat in
  [../pcb-v2/doc/lamp_rows_doc.md](../pcb-v2/doc/lamp_rows_doc.md).
- **Pin 1 `VDD`** is **not needed** by the original signal-LED circuit (lit =
  HIGH is powered by the signal); it is kept on the header to power a
  per-board **`VDD` pilot LED** and to leave the option of a driver
  variant of the lamp board open. The revised prototypes use it for the
  pull-ups as well. **Pin 20 `GND`** is the LED return.
- **Removable by design:** unplug the lamp board whenever a finger
  must carry a non-TTL voltage past a closed jumper, or the ≈ 0.27 mA
  per lit LED disturbs a measurement. Unplugged, the headers leave the
  `J` nets completely untouched.
- **Budget:** the LED current is drawn from the **signal sources**
  (module outputs or expander outputs), not from a rail: 72 ×
  ≈ 0.27 mA ≈ 19 mA worst case spread over them, ≈ 2 mA per expander
  port at most. `VDD` carries only the pilot LEDs (≈ 0.3 mA per board).
- **Silkscreen:** finger name at each header pin (E7); the lamp rows
  double as a readable 4 × 18 map of the module.
- **The six fingers without an expander channel** (found when drawing
  it, 2026-11-24): the DEC power fingers `AA2`/`BA2` have farm pin 2 on
  `VPP`, the DEC ground fingers `AC2`/`AT1`/`BC2`/`BT1` have farm pin 2
  on `GND` (Vince strapped the four spare expander GPIOs there). The
  lamp header pins at those positions carry **`VPP`** resp. **`GND`** —
  the power lamps follow the UUT switch, the ground lamps stay dark; both
  make the 4 × 18 map complete.
  **Revised 2026-11-25 (JH; supersedes the solder-jumper text of
  2026-11-24): the six straps are 1×2 pin headers with shunts**, refdes
  `AA2-JP1`, `BA2-JP1` (`VPP` ↔ net `AA2J`/`BA2J` = farm pin 2 + lamp
  pin + the R1/R15 sense divider, see E1 § Net names) and `AC2-JP1`,
  `AT1-JP1`, `BC2-JP1`, `BT1-JP1` (`GND` ↔ `AC2J`/`AT1J`/`BC2J`/`BT1J`,
  and **the spare GPIOs IC1.26 / IC2.1 / IC3.25 / IC5.7 now sit on those
  `J` nets**, not hard on `GND`). Two roles:
  - *layout anchor* (JH, 2026-11-24, pcb-v2 Q7): the header forces the
    router to inject `VPP`/`GND` into the finger net at exactly one
    point; from there toward the connector the `J` net is routed 1:1
    like every other finger signal, instead of the pours reaching into
    the farm field;
  - *shunt pulled*: the position behaves like any other farm position —
    a ground finger is then a plain expander channel on its spare GPIO
    (readable, and drivable — the firmware does not know these four
    channels yet: open point for firmware-jh), a power finger is
    monitored by R1/R15 through 100 kΩ (no driver). Shunts **in** is the
    delivered, DEC-standard state.
- **BOM main board:** +4 × 1×20 pin header (with E11's 4 × 1×22: or
  5 × 1×36 cut), +6 × 1×2 header + 6 shunts for the straps (counted in
  the pin-header/shunt totals of `pcb-v2/bom.ods`). Lamp-board BOM
  lives in its own project.

### Open questions

- **Floating nets:** the LED + R to `GND` path weakly pulls an
  open-jumper, input-mode channel toward `GND` once the net exceeds
  V_f — below V_f the LED blocks and the net floats between 0 and
  ≈ 1.5 V, which is in or near the expander's undefined band
  (VIL = 0.2·VDD ≈ 0.7 V). Readback of floating channels is undefined
  today anyway; note that the lamp board biases it LOW-ish, not HIGH.
- ~~**Exact R and LED type**: 4.7 kΩ / 2 mA-class red is the proposal;
  verify brightness at 0.35 mA before fixing the BOM; one value for
  all 72 or brighter on the power fingers?~~ **Settled 2026-11-25
  (JH): 6.8 kΩ + KT-0603R for all channels** (one BOM value; the `VPP`
  fingers are brighter by themselves at 5 V). Calculation in
  [../pcb-v2/doc/lamp_rows_doc.md](../pcb-v2/doc/lamp_rows_doc.md) § 3; the
  real-world check happens on the first fabricated batch (its L3). This
  decision applies to the original projects; the 2026-12-06 parallel
  prototype pair uses 15 kΩ + 4.7 kΩ pull-ups (see the lamp-board tracking
  file).
- ~~Does pin 20 stay `VDD` (pilot LED + driver option, as proposed) or
  is it dropped and the header shrinks to 1×19?~~ Settled 2026-11-24:
  `VDD` stays, moved to pin 1; `GND` on pin 20; header stays 1×20.
- ~~One lamp-board design for E12 (18 LEDs, 1×20) and E14 (4 LEDs,
  1×6), or two boards of a shared schematic cell?~~ **Settled
  2026-11-25: two projects from one generator** (`lamp_rows`,
  `lamp_rows_probe` — `pcb-v2/tools/gen_lamp_rows.py`), identical
  circuit and geometry, only the pin count differs.
- **Mounting (added 2026-11-25):** the lamp boards lie **flat** (socket
  on the back, LEDs up, ≈ 11 mm above the main PCB, 10.16 mm wide,
  extending from the header toward the probe header / away from the
  farm) — not edge-wise as pcb-v2 Q1 once hedged. Clearances on the
  2026-11-25 layout: 1.5–2 mm to the farm insulators, 4.4 mm to the
  `AP1`/`BP1` pins (lamp_rows_doc.md § 4; layout suggestion pcb-v2 Q8).

### Consequences

- The main-PCB footprint shrinks to four header rows; the first
  draft's open question "full 4 × 18 field vs. 66 plain fingers"
  disappears — a lamp board always carries all 18 LEDs of its row.
- No buffers: the only `<pin>J` loading is the LED path itself, one
  unit load per finger when plugged — note it in circuits.md once
  adopted (it adds to whatever LOADHI post is jumpered to the finger).
- **Verification:** with a known-good module and UUT power on, the
  power-finger LEDs (`AA2`/`BA2`) follow the UUT switch; diag menu `2`
  (edge-finger output test, walking one over the 66 plain fingers, run
  without a module) walks one lit LED through the dark field — the
  first time that test is observable without a logic probe.

---

## E13 — v2: dedicated GND and VCC test pins — *dropped 2026-11-24*

*Dropped by JH on 2026-11-24, after one day in the v2 schematic
(`GND1`–`GND4`, `VCC1`/`VCC2`, F1 Bourns MF-RHT050 + solder bridge JP2,
net `VCC_TAP`; all removed again by `apply_eco.py e13_drop`). What
remains of the idea:*

- *Instrument grounds* are **pins 20–22 of every E11 probe header**
  (12 `GND` pins spread along the farm rows) plus pin 20 of each E12
  lamp header — more than this ECO ever asked for. The `GNDPROBE` post
  stays.
- *`VCC` taps* for external gadgets: not wanted.
- *Polyfuse in the `VCC` feed*: **later** — if it comes, as its own
  ECO in the 5 V input path, not tied to test pins.

<details>
<summary>Original text (2026-11-15), kept for the record</summary>

### Background

The board offers exactly one grounding point for instruments
(`GNDPROBE`; `GNDL0`–`GNDL3` are paired with the `LED0`–`LED3`
posts). Connecting a logic analyzer (one ground per pod), a scope and
a DMM at the same time needs more, and small external gadgets need a
+5 V tap.

### The change

- **KiCad (v2):** several dedicated **`GND` pins** and a few **`VCC`
  pins** (unswitched +5 V input rail), 2.54 mm posts/headers,
  distributed near the probe headers (E11), the lamp headers (E12/E14)
  and the load posts — exact count and placement decided during
  layout.
- Purpose: ground an LA pod / scope probe / DMM (the "more GND test
  pins" request); `VCC` as reference or supply tap for small external
  gadgets.
- **`VCC` taps fused:** one **polyfuse (PTC, ≈ 200–500 mA hold)**
  between the rail and the `VCC` pins, with a pair of **solder-bridge
  / wire-bridge pads** across it — a short at a tap cannot pull down
  the whole tester, and the fuse is bypassed with a wire where a gadget
  needs more current or the trip current is in the way (settled
  2026-11-15).
- **Silkscreen:** `GND` / `VCC +5V` at each pin; `F? bridge` at the
  bypass pads.
- **BOM:** pin headers/posts (count fixed at layout), +1 × PTC.

### Consequences

- Supersedes E11's former "a few ground pins nearby" side note —
  instrument grounding is specified here.
- The `VCC` taps are a fused sub-rail: anything measured against them
  with current flowing sees the PTC's resistance (a few hundred mΩ);
  for a voltage *reference* use a `GND` pin plus the regulator or
  the E6 ADC path, not a loaded `VCC` tap.

</details>

---

## E14 — v2: probe lamp header (PROBE1–4)

### Background

The four probe posts `PROBE1`–`PROBE4` (flying wires to module test
points, IC5 GPA4–GPA7, aux items `probe[1..4]`) have no level
indication either; when bringing up a test that uses probes, seeing
the probe levels is as useful as seeing the fingers (E12).

### The change

- **KiCad (v2):** one **1×6 pin header, 2.54 mm** (refdes `PL1` —
  *P*robe *L*amps): **pin 1 = `VDD`, pins 2–5 = `PROBE1`–`PROBE4`,
  pin 6 = `GND`** — supply first, ground last, like E11/E12 (swapped
  2026-11-24 by JH; the first drawing had `GND` on pin 1). Electrically
  parallel to the probe posts, which stay.
- A **4-LED lamp board of the E12 family** plugs on — same rules:
  lit = HIGH, LED + R (6.8 kΩ, KT-0603R — fixed 2026-11-25) to `GND`,
  no driver, removable; pin 1 `VDD` only for the pilot LED. It is the
  project **`lamp_rows_probe`** in [../pcb-v2/](../pcb-v2/doc/lamp_rows_doc.md),
  generated together with the 1×20 board (17.78 × 10.16 mm).
- Probe wires land on arbitrary module internals, so **non-TTL
  voltages are more likely here** than on the `J` nets — unplug the
  lamp board then (E8 warning class).
- **BOM:** +1 × 1×6 pin header.

### Consequences

- Probe levels become visible without firmware interaction.
- **Verification:** the aux probe round trip (`fctpin_smoke.py
  --real`) with the lamp board plugged — each LED follows
  `probe[n].level`.

---

## E15 — library migration: no Eagle-exhumer symbols or footprints (prerequisite of v2)

Added 2026-11-23 (JH: "before all changes: convert all Eagle symbols and
footprints to the ones from KiCad 10's library").

### Background

The 2024 KiCad conversion of Vince's Eagle project was produced by the
Eagle exhumer (KiCad's Eagle importer): every symbol lives in
`Stearns-eagle-import.kicad_sym`, every footprint in `Stearns.pretty/`,
both carried as project-local copies in [../pcb/](./),
[../pcb-v1.1/](../pcb-v1.1/) and [../pcb-v2/](../pcb-v2/). They work,
but they are Eagle artefacts: pin stubs with labels under the text
(84 ERC "unconnected wire endpoint" warnings), implicit Eagle supply
pins that lost their connection (UUT0 bracket pads, see below), odd
unit structure (the module connector as **three** 72-unit symbols,
one unit per finger, for three alternative footprints stacked on one
spot), Eagle naming (`R-US_0207/10`, `C-US050-025X075`, `PINHD-2X18`),
no 3D models, no KiCad courtyards/fab layers. Only the E4 dividers
(2026-11-08) were already drawn with `Device:R` and the KiCad
`R_Axial_DIN0207…` footprint.

### The change

Replace **every** exhumed symbol and footprint before any v2 design
change (E5–E14) is drawn, in this order of preference:

1. **KiCad 10 standard library** part where one exists;
2. otherwise an **own, KiCad-native** part (drawn by KiCad conventions
   — KLC-style pin lengths, courtyard, fab layer, 3D model where
   feasible) in own libraries `Stearns-v2.kicad_sym` /
   `Stearns-v2.pretty`;
3. never keep an exhumed part.

**Mapping** (verified against the KiCad 10.0.8 libraries on 2026-11-23;
quantities from the v1.1 schematic):

| Exhumed symbol → footprint | Qty | KiCad 10 symbol → footprint | Note |
|---|---|---|---|
| `R-US_0207/10` → `Stearns:0207_10` | 15 | `Device:R` → `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | same as R16–R25 already use |
| `C-US050-025X075` → `C050-025X075` | 6 | `Device:C` → `Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm` | |
| `CPOL-USE5-8.5` → `E5-8,5` | 1 | `Device:C_Polarized` → `Capacitor_THT:CP_Radial_D8.0mm_P5.00mm` | |
| `1N4004` → `DO41-10` | 2 | `Diode:1N4001` → `Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal` | value is 1N4001 |
| `LED5MM` → `LED5MM` | 6 | `Device:LED` → `LED_THT:LED_D5.0mm` | |
| `MCP23S17SP` → `DIL28-3` | 5 | `Interface_Expansion:MCP23S17x-x-SP` → `Package_DIP:DIP-28_W7.62mm` | pin numbers identical |
| `PINHD-1X1` → `1X01` | 19 | `Connector_Generic:Conn_01x01` → `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` | posts |
| `PINHD-2X18` → `2X18` | 4 | `Connector_Generic:Conn_02x18_Counter_Clockwise` (pin order to be checked) → `Connector_PinHeader_2.54mm:PinHeader_2x18_P2.54mm_Vertical` | jumper farm AX1/AX2/BX1/BX2 |
| `MA13-2` → `MA13-2` | 1 | `Connector_Generic:Conn_02x13_Odd_Even` → `Connector_PinHeader_2.54mm:PinHeader_2x13_P2.54mm_Vertical` | PC1; superseded by E10 in v2 anyway |
| `MTA06-156` → `1X6MTA` | 1 | `Connector_Generic:Conn_01x06` → `TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type059_RT06306HBWC_1x06_P3.50mm_Horizontal` — **POWER0 is a 6-pole screw terminal, Reichelt `AKL 059-06`, on JH's board (ECO E17)** = RIA/Metz Connect Type 59, order no. 310591-06, pitch 3.5 mm, 21 × 6.5 mm, pins Ø 0.9 / hole 1.2 mm, 6 A (datasheet `cdn-reichelt.de/documents/datenblatt/C100/AKL059~RIA.pdf`); same pin order as the MTA. The own footprint `stearns26:TE_MTA-156_1x06_P3.96mm` (as-built connector of v1.0/v1.1) stays in the library, unused | no MTA-156 in KiCad 10; the terminal block is a stock part |
| `710X` → `7109MD9V3` | 1 | **own symbol** `stearns26:SW_SPDT_Bracket` (KiCad's `SW_SPDT` + bracket pin `MP`) → **own footprint** `stearns26:SW_Toggle_CK_7101_V3_Bracket` (3 pins + 8 bracket pads `MP`). **Alternative part (JH 2026-11-24): Reichelt `GOOBAY 10020`** — miniature toggle "KNX-1" (MTS-102 class), SPDT ON-ON, 3 A/250 V, M6 bushing, solder lugs at 4.7 mm = the 7101's 4.699 mm pin pitch, so it fits the same three pads; bracket pads stay empty. KiCad 10 has no MTS-102 footprint (checked installed 10.0.8 and upstream `kicad-footprints`, 2026-11-24) | no match in KiCad 10 |
| `W971` / `W971ECS` / `W971EDAC` → `H807-2` / `ECS2418-2` / `EDAC346-36-2` | 3 × 72 units | **own symbol** `stearns26:DEC_FlipChip_2x36` (72 pins named `AA1`…`BV2`, 2 units A/B side, reference `J1`) → **own footprint** `stearns26:DEC_FlipChip_2x36_H807-ECS-EDAC` — *one* footprint carrying the three alternative hole patterns as same-numbered pads, instead of three stacked footprints (done 2026-11-23) | no DEC/36-pin dual card-edge in KiCad 10 |
| `GND` (`#V…`, 10) | 10 | `power:GND` | the other 7 GND and all VCC/VDD/VPP symbols are already `power:*` |

### Import defects found while reviewing (2026-11-23)

Fixed by the migration, to be verified in the netlist diff:

- **UUT0 bracket pads:** the switch symbol's unit B (8 power-input pins
  `GND@1…8` → pads `NC@1…8`) was never placed; Eagle connected such pins
  implicitly, and Vince's board (`Stearns.brd`) indeed has all eight on
  `GND`. The KiCad netlist lost that — harmless electrically, but the
  v1.x schematics do not show it.
- **E4 label error** `SO-D`/`SO-E` on the R24/R25 divider (see E4 row).
- **`#PWR01`/`#PWR02`** are `power:VCC` symbols with value `VPP` (work,
  but mislead); `#FRAME1` is Eagle's drawing frame as a symbol.

### Verification

- `kicad-cli sch export netlist` before and after: component set and
  every net's node set identical (except the documented fixes above);
- ERC: no Eagle-import warning class left (the dangling stubs, local
  power labels, missing units);
- footprint pad positions vs. the v1.0 layout for the parts that keep
  their place in v2 (holes, module connector).

### Consequences

- v2's library is self-contained again (own libs + references to the
  KiCad 10 standard library — the standard parts are *not* copied into
  the project, a KiCad 10 installation is assumed).
- **Decided 2026-11-23 (JH): intermediate board line v1.2** = "v1.1 in pure
  KiCad", [../pcb-v1.2/](../pcb-v1.2/doc.md); v1.1 stays as the record of the
  physical fixes. Method: regeneration of the schematic from the v1.1
  netlist ([../pcb-v1.2/tools/regen_sch.py](../pcb-v1.2/tools/regen_sch.py)),
  placement-only board from the v1.0 positions
  ([../pcb-v1.2/tools/regen_pcb.py](../pcb-v1.2/tools/regen_pcb.py)), own parts
  from [../kicad-lib/tools/make_lib.py](../kicad-lib/tools/make_lib.py).