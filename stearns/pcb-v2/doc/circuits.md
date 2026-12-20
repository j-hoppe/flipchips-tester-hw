<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-12-19 (derived from ../../pcb/circuits.md of 2026-11-01); change history: git. -->

# Stearns Flipchip Tester v2 — Circuit Description

Applies to the **`Stearns-v2` board** (KiCad project in the parent
directory, rev `v2.0-draft`). Net and part names below are from the
schematic netlist (`kicad-cli sch export netlist`, 2026-12-19). Every
difference to the original Vince Slyngstad / Warren Stearns board
(v1.0/v1.1: LPT host, 74LS06 readback) is an ECO `E<n>`, listed in
§ Changes against the v1 board below. Design history and status of this
board: [doc.md](doc.md).

## Architecture

```mermaid
flowchart LR
    HOST["Raspberry Pi\nZero W / Pi 4, GPIO\n(bit-banged SPI)"] --> J3["J3\n2x20 RPi header\nVCC_PI via R28/C9"]
    J3 --> EXP["IC1..IC5\n5x MCP23S17\n80 GPIO"]
    EXP -- "SO-x via 2.2k/3.3k\ndividers R16..R25" --> J3
    VDD["VDD supply\nD1 D2 + JP1 / J2 ext"] --> EXP
    EXP --> FARM["Jumper farm\nAX1 AX2 BX1 BX2\n4x 2x18"]
    FARM --> J1["J1 module connector\nA + B, 72 fingers\n(double height)"]
    J1 --> UUT["flipchip module\nunder test"]
    SW["UUT0 710X switch\nUUT power VPP"] --> J1
    FARM --> LAMPS["Lamp headers\nAL1 AL2 BL1 BL2 1x20\n(plug-on lamp boards)"]
    J1 --> PROBEHDR["Probe headers\nAP1 AP2 BP1 BP2 1x22"]
    LOADS["Load posts\nLOADL1/3 LOADHI1/3"] -.jumper wire.-> UUT
    PROBES["Probe posts PROBE1..4\n+ PL1 probe lamp header"] -.jumper wire.-> UUT
```

The Raspberry Pi plays SPI master in software; the five expanders
drive/read all 72 module fingers (channels 0..71) plus LEDs and probe
inputs. Compared with v1 the host is the Pi **only**: the LPT header PC1
and the 74LS06 readback buffer IC6 are gone (E10, E4), the Pi plugs
straight onto `J3`.

## Host interface (J3, RPi 2×20 header)

`J3` is a 2×20 IDC header (`Connector_IDC:IDC-Header_2x20_P2.54mm_Horizontal`)
with the standard Raspberry Pi J8 pin-out, so a 40-wire ribbon cable 1:1 —
or the Pi directly — connects the tester. Assignment from the netlist
(2026-12-19):

| J3 pin | RPi GPIO | Tester net | Function |
|---|---|---|---|
| 24 | GPIO 8 | `RESET-N` | reset to all expanders (IC1–IC5 pins 15–18, also their address pins A0–A2); C8 3.3 nF to GND (E2) |
| 21 | GPIO 9 | `CS-N` | chip select to all expanders (pin 11) |
| 19 | GPIO 10 | `CLK` | SPI SCK to all expanders (pin 12) |
| 23, 32, 33, 8, 10 | GPIO 11, 12, 13, 14, 15 | `SI-A` … `SI-E` | private MOSI per chip (pin 13 of IC1 … IC5) |
| 35, 38, 40, 15, 16 | GPIO 19, 20, 21, 22, 23 | `SO-AN` … `SO-EN` | private MISO per chip, divided (see below) |
| 2, 4 | 5 V | `VCC_PI` | +5 V exchange with the Pi: `VCC` → R28 (0 Ω) → `VCC_PI`, C9 1000 µF to GND (E10; the former cable adapter's R1/C1) |
| 3, 5 | GPIO 2, 3 (SDA, SCL) | `SDA`, `SCL` | reserved for the I²C VDD readout E6 (deferred) — labels only, no other node |
| 6, 9, 14, 20, 25, 30, 34, 39 | GND | `GND` | all eight Pi ground pins |
| 1, 17 | 3V3 | — | not connected |
| 7, 11–13, 18, 22, 26–29, 31, 36, 37 | other GPIO | — | not connected |

The `SO-xN` net names are inherited from v1, where the "N" marked the
inverted output of IC6. In v2 the signals are **non-inverted**; the
tester firmware accounts for the polarity.

### The SPI scheme (why bit-banging)

This is **not** a standard shared SPI bus: all five MCP23S17 share `CLK`,
`CS-N` and `RESET-N`, but **each chip has a private SI (MOSI) and SO
(MISO) line**. The host shifts five data streams simultaneously, one bit
per chip per clock. A hardware SPI peripheral can't do that, which is why
the tester firmware bit-bangs the Pi's GPIO.

The expander address pins A0–A2 are tied to the `RESET-N` line: all chips
share one hardware address; chip selection is implicit in the private
data lines.

### MISO path — dividers R16–R25 (E4)

Each expander's SO output reaches the Pi through a resistive divider:
`SO-x` → 2.2 kΩ (R16/R18/R20/R22/R24) → `SO-xN` → 3.3 kΩ (R17/R19/R21/R23/R25)
→ GND, i.e. the Pi sees 0.6 × the expander's output high. That keeps
the Pi's 3.3 V inputs safe at every VDD setting of the board (even a
+5 V fault) at the price of margin at low VDD — the numbers, and a
proposed 5.6 kΩ shunt, are in
[mcp23s17-vdd-and-ttl-thresholds.md](mcp23s17-vdd-and-ttl-thresholds.md) § MISO divider.

## Power

Three rails:

| Rail (net) | Source | Level | Powers |
|---|---|---|---|
| `VCC` | `POWER0` pin 3, **unswitched** | +5 V | UUT0 switch input, D1/D2 chain, `VCC_PI` to the Pi (R28/C9) |
| `VDD` | `VCC` via diodes D1, D2 and jumper JP1 (**unswitched** — SPI must work with UUT power off), *or* external supply on J2 | ≈ 3.6 V internal (settable, E5) | MCP23S17 expanders IC1–IC5, bypass caps C2–C7, green `PWR0` LED, pin 1 of the lamp headers and of PL1 (lamp-board supply) |
| `VPP` | `VCC` via the front **UUT0 710X switch** | +5 V switched | **M-module supply**: power fingers `AA2`/`BA2`, bulk cap C1 47 µF, yellow `UUT_PWR0` LED, `VPP0` post, pin 1 of the probe headers, LOADL pull-ups (E3) |

- Input: +5 V on `POWER0`, a 6-pole 3.5 mm screw terminal (Reichelt
  `AKL 059-06`, E17): pins 1–2 `GND`, 3 `VCC`, 4–6 n.c. The raw,
  **unswitched** input rail is net `VCC`.
- **Power exchange with the Pi** is on `J3` pins 2/4 (`VCC_PI`) through
  R28 = 0 Ω and C9 = 1000 µF. On the production unit
  `flipchiptester` (Zero W in the tester case) the tester powers the Pi from `POWER0`; on the development
  setup `flipchiptestgen` (Pi 4, separate case) the direction is reversed — the Pi's USB-C PSU feeds
  board and UUT through `J3`, `POWER0` unused. R28 = 0 Ω in both cases;
  the footprint exists for an inrush limiter if ever needed.
- **`VDD` — settable (E5):** internally `VCC` dropped through the two
  series diodes D1, D2 (1N4001, ≈ 1.2 V → ≈ 3.6 V), reaching the rail
  through jumper **JP1** (`VDD int/ext`). With JP1 open, VDD is fed from
  the 2-pin header **J2** (`VDD ext`: pin 1 `VDD`, pin 2 `GND`) by an
  external bench supply; silkscreen (E8): `extern ~2.5-4V` /
  `VDD intern ~3.6V`. Why VDD is a compromise, which values are
  legal and what each setting buys:
  [mcp23s17-vdd-and-ttl-thresholds.md](mcp23s17-vdd-and-ttl-thresholds.md)
  (its "Practical guide" section is the bench procedure). Short form:
  stay between ≈ 2.5 V and ≈ 4 V; **+5 V is a fault**, not a setting —
  the expanders are not 5 V tolerant and the Pi's 3.3 V outputs would no
  longer reach the expander's VIH.
- **UUT power sensing:** `VPP` is read back twice through 100 kΩ —
  R1 from `AA2J` into IC1 GPA7 (pin 28, net `VPP_SENSE_A`) and R15 from
  `BA2J` into IC3 GPA2 (pin 23, net `VPP_SENSE_B`, E1 — on v1.0 this pin
  sat directly on the +5 V rail). This is how the software detects
  "UUT power is off"; the two power fingers' channels are **not**
  universal finger channels (E1; the firmware treats them
  accordingly).
- Pilot LEDs (E16): green `PWR0` on `VDD` via R14 = 100 Ω — lit whenever
  input power is present, regardless of the UUT switch — and yellow
  `UUT_PWR0` on `VPP` via R12 = 470 Ω.
- The switch bracket pads (`UUT0` pad `MP`) are grounded.

## Module connector and jumper farm

One footprint `J1` (`stearns26:DEC_FlipChip_2x36_H807-ECS-EDAC`, own
library in `../stearns26-lib/`) carries the two 36-pin single-height
card-edge connectors `A` and `B` stacked for double-height modules, with
**three alternative hole patterns** (DEC H807, ECS 2418, EDAC 346-36) as
same-numbered pads. Fingers follow the DEC grid (`AA1`…`BV2`; naming and
geometry: [socket-labels.md](socket-labels.md), [flipchip-dimensions.pdf](flipchip-dimensions.pdf)),
and the finger names are printed on the silkscreen along the farm rows
(E7). Each signal passes through one position of the **jumper farm**
(`AX1`/`AX2`/`BX1`/`BX2`, 2×18 each): finger → jumper → net `<finger>J`
→ expander GPIO.

Pulling a jumper isolates that finger from its expander pin — needed
when a pin carries non-TTL voltages, for routing external loads /
instruments, or to protect the expander. Normal operation: all jumpers
closed (except where a test says otherwise).

The farm-side nets of the six power/ground fingers are strapped to the
rails through **1×2 pin headers with shunts**: `AA2-JP1`/`BA2-JP1`
(`AA2J`/`BA2J` → `VPP`) and `AC2-JP1`/`AT1-JP1`/`BC2-JP1`/`BT1-JP1`
(→ `GND`). The strap is the single injection point of the rail into the
finger net; pulling a shunt frees that finger for a non-standard module —
the spare expander GPIOs sit on the ground fingers' `J` nets, so a
ground finger then becomes an ordinary channel.

The `VPP0` post taps the switched UUT rail (see Power above), e.g. for
module pins that need +5 V beyond the standard power fingers; `GND0` is
the matching ground post.

### Probe headers (E11) and lamp headers (E12)

Two header rows per connector half give pin access to every finger:

| Headers | Pins | Pin 1 | Pins 2–19 | Last pins | Side of the farm |
|---|---|---|---|---|---|
| `AP1`, `AP2`, `BP1`, `BP2` (probe) | 1×22 | `VPP` | the 18 **finger nets** of that row (`AA1`…`AV1`, …) | 20–22 `GND` | module side — live even with the farm jumper pulled |
| `AL1`, `AL2`, `BL1`, `BL2` (lamps) | 1×20 | `VDD` | the 18 **`J` nets** of that row (`AA1J`…`AV1J`, …) | 20 `GND` | expander side — shows what the expander drives/reads |

The probe headers replace jumper wires to the module fingers for scope
and logic-analyser work. The lamp headers take the plug-on **lamp boards**
(one LED + 6.8 kΩ per channel, lit = HIGH, pilot LED on pin 1) — design,
brightness budget and fabrication: [lamp_rows_doc.md](lamp_rows_doc.md).
Both header families share one scheme: supply on pin 1, 18 signals, ground
at the end.

## Load posts (LOADL1, LOADL3, LOADHI1, LOADHI3)

Passive dummy loads near the front edge. Many module outputs
(open-collector bus drivers, current-loop transmitters) develop no valid
level unloaded; tests may also want to prove drive strength under fan-out.
When a test file calls for it, run a jumper wire from the module output
pin to the specified post.

| Post | Circuit | Effective | Loads which state |
|---|---|---|---|
| LOADL1 | R8 ∥ R9 = 560 Ω ∥ 560 Ω | **280 Ω → `VPP`** (switched, E3) | LOW: output sinks ≈ 16 mA |
| LOADL3 | R6 ∥ R7 = 180 Ω ∥ 180 Ω | **90 Ω → `VPP`** (switched, E3) | LOW: ≈ 50 mA (heavy bus load) |
| LOADHI1 | R11 | **5.6 kΩ → GND** | HIGH: ≈ 0.4 mA at 2.4 V (≈ 1 TTL unit load) |
| LOADHI3 | R10 | **2 kΩ → GND** | HIGH: ≈ 1.2 mA (≈ 3 unit loads) |

Naming refers to **which output state is loaded** ("L" = low state via
pull-up, "HI" = high state via pull-down), suffix 1/3 ≈ unit-load count.
Warren's design rationale (from
[tester_wiring.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/msvc152/tester/save_20170702/tester_wiring.txt)):

```
 H   5.6K to ground           @2.4v, about  -420 uA (7400 spec:  -400uA)
3H   2.0K to ground           @2.4v, about -1200 uA (7440 spec: -1200uA)
 L   280 (560 || 560) to +5v  @0.4v, about 16 ma    (7400 spec: 16 ma)
3L    90 (180 || 180) to +5v  @0.4v, about 51 ma    (7440 spec: 48 ma)
```

i.e. "1" = one 7400 gate's rated drive, "3" = a 7440 power gate's.

Usage example, `M707C_MA.TST` (TTY transmitter, 20 mA loop output;
mirror of Warren's tests in the repo's `data/mirrors/so-much-stuff-tester/RasPi/TESTS/`):

```
connect AV2  20MA OUTPUT (PNP to +) to
    '3H' load resistor (2K to ground)
```

"3H" = LOADHI3. Without the jumper, `M707C.TST` treats that output as
don't-care.

Because the pull-ups hang on `VPP` (E3, v1's "fix #3" built in), they
die with the UUT switch — a module can be inserted or removed with
pull-up posts jumpered.

## Indicators and probes

- **Software LEDs:** IC5 GPB0–GPB3 drive four front LEDs (`GREEN0`,
  `RED1`, `YELLOW0`, `RED2`; series R2 = 220 Ω (E18), R3–R5 = 330 Ω). The same
  nets are brought out on posts `LED0`–`LED3` (grounds on `GNDL0`–`GNDL3`)
  for external indicators. The six front LEDs (these four plus `PWR0`,
  `UUT_PWR0`) are named on the case by the label strip of
  [led-labels.md](led-labels.md).
- **Probe inputs:** posts `PROBE1`–`PROBE4` go to IC5 GPA4–GPA7 (plus
  `GNDPROBE0`). A jumper wire from a module test point lets test vectors
  read internal signals not on the edge connector.
  Physical order in the post column (PCB, 2026-12-14): `GNDPROBE`,
  `PROBE1`, `PROBE2`, `PROBE3`, `PROBE4` — counting from the other end
  swaps 1↔4 and 2↔3 (happened in the M205 repair case, 2026-12-13).
- **Probe lamp header `PL1`** (E14): 1×6 — pin 1 `VDD`, 2–5 `PROBE1`–`PROBE4`,
  6 `GND`; takes the 1×6 lamp board (`lamp_rows_probe`) so the probe
  levels are visible without the software.

## Changes against the v1 board (ECO list)

Every design difference between the original board and `Stearns-v2`
carries a stable ECO serial `E<n>`; the numbering continues the v1 rework
list, so E9 and E13 appear as superseded/dropped. The table is the
**as-built result in v2** (netlist of 2026-12-19); the section column
says where the circuit is described above.

| # | Part(s) | Change in v2 | Section |
|---|---|---|---|
| E1 | R15 = 100 kΩ, new | series resistor between `VPP` (via `BA2J`) and IC3 GPA2 — the second VPP-sense input no longer sits directly on +5 V (R1 does the same for IC1 GPA7) | Power |
| E2 | C8 = 3.3 nF, new | `RESET-N` to GND | Host interface |
| E3 | R6–R9 | LOADL1/LOADL3 pull-ups fed from the switched `VPP` instead of `VCC` | Load posts |
| E4 | IC6 deleted; R16–R25 new | the 74LS06 readback inverters replaced by 2.2 kΩ / 3.3 kΩ dividers on the five MISO lines | MISO path |
| E5 | JP1, J2 new | settable `VDD`: jumper in the D1/D2 feed + 1×2 header for an external bench supply | Power |
| E6 | (IC7, R26/R27) | I²C ADC for a `VDD` readout — **deferred** to a later version; `SDA`/`SCL` routed to J3 pins 3/5 so a retrofit stays possible | Host interface |
| E7 | silkscreen | finger names `AA1`…`BV2` along the farm rows and the full pinout of each probe header | Module connector |
| E8 | silkscreen | `VDD` warnings at J2/JP1 (`extern ~2.5-4V`, `VDD intern ~3.6V`); the farm-side "max input depends on VDD" text is not placed | Power |
| E9 | — | v1.1 mod wires PC1 pins 1/2 → `VCC` — superseded by E10, not in v2 | — |
| E10 | PC1 → J3; R28, C9 new | direct RPi 2×20 header; inrush parts R28 = 0 Ω / C9 = 1000 µF on board, net `VCC_PI` | Host interface |
| E11 | AP1/AP2/BP1/BP2 new | 4 × 1×22 probe headers on the finger nets (pin 1 `VPP`, 20–22 `GND`) | Probe headers and lamp headers |
| E12 | AL1/AL2/BL1/BL2 new; `AA2-JP1` … `BT1-JP1` | 4 × 1×20 lamp headers on the `J` nets (pin 1 `VDD`, 20 `GND`) for plug-on lamp boards; power/ground-finger `J` nets strapped to `VPP`/`GND` through 1×2 headers with shunts | Probe headers and lamp headers; Module connector |
| E13 | — | dedicated `GND`/`VCC` test pins + polyfuse — **dropped**; instrument grounds are on the E11/E12 headers | — |
| E14 | PL1 new | 1×6 probe lamp header (pin 1 `VDD`, 2–5 `PROBE1`–`PROBE4`, 6 `GND`) | Indicators and probes |
| E15 | all symbols and footprints | KiCad 10 standard library + the own `stearns26` library instead of the Eagle-exhumed parts (done as board line v1.2, inherited by v2) | Module connector |
| E16 | R12 = 470 Ω, R13 removed, R14 = 100 Ω | pilot-LED series resistors (`UUT_PWR0`, `PWR0`) | Power |
| E17 | POWER0 | screw terminal AKL 059-06 instead of the TE MTA-156 header; pin order unchanged | Power |
| E18 | R2 = 220 Ω | brighter green indicator `GREEN0`/`LED0` (was 300 Ω); R3–R5 stay 330 Ω | Indicators and probes |

## Related documents

- [doc.md](doc.md) — v2 board line: scope, decisions, work plan, status
- [mcp23s17-vdd-and-ttl-thresholds.md](mcp23s17-vdd-and-ttl-thresholds.md) —
  VDD vs. TTL/RPi threshold analysis, MISO divider, settable VDD (E5), bench guide
- [lamp_rows_doc.md](lamp_rows_doc.md) — plug-on lamp boards for the E12/E14 headers
- [errata.md](errata.md) — findings on the fabricated board for the next revision
- [bom.md](bom.md) / `../bom.ods` — parts list
