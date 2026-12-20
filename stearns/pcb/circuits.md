<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# Stearns Flipchip Tester — Circuit Description

Applies to the **original `Stearns` board** (Eagle schematic
[Stearns.sch](Stearns.sch) / [StearnsSCH.pdf](https://so-much-stuff.com/pdp8/trunk/Eagle/projects/Stearns%20Tester/StearnsSCH.pdf),
KiCad conversion in this folder). Net and part names below are from the
schematic netlist. **The v2 re-layout** (RPi header, no IC6, settable VDD,
probe/lamp headers) has its own description:
[../pcb-v2/doc/circuits.md](../pcb-v2/doc/circuits.md) (derived from this file 2026-12-19).

## Architecture

```mermaid
flowchart LR
    HOST["Host\nLPT port or RPi GPIO\n(bit-banged SPI)"] --> PC1["PC1\n2x13 header"]
    PC1 --> IC6["IC6 74LS06\nSO readback buffers\n(RPi: jumper block)"]
    PC1 --> EXP["IC1..IC5\n5x MCP23S17\n80 GPIO"]
    IC6 --> EXP
    EXP --> FARM["Jumper farm\nAX1 AX2 BX1 BX2\n4x 2x18"]
    FARM --> CONN["Module connectors\nA + B, 36 pins each\n(double height)"]
    CONN --> UUT["flipchip module\nunder test"]
    SW["710X switch\nUUT power"] --> CONN
    LOADS["Load posts\nLOADL1/3 LOADHI1/3"] -.jumper wire.-> UUT
    PROBES["Probe posts\nPROBE1..4"] -.jumper wire.-> UUT
```

The host plays SPI master in software; the five expanders drive/read all 72
module fingers (channels 0..71) plus LEDs and probe inputs.

## Host interface (PC1)

PC1 is a 2x13 header, connected by ribbon cable to a PC parallel port
(DB-25) or to the RPi via the adapter cable (see
[../rpi-cable/](../rpi-cable/)). LPT-side assignment per
[tester_wiring.txt](../rpi-cable.mirror/tester_wiring.txt):

| LPT pin (DB-25) | LPT signal | Function |
|---|---|---|
| 2 | D0 | `RESET-N` to all expanders |
| 3 | D1 | `CS-N` to all expanders |
| 4 | D2 | `CLK` (SPI SCK) to all expanders |
| 5–9 | D3–D7 | `SI-A` … `SI-E` — private MOSI per chip |
| 15, 13, 12, 10, 11 | S3–S7 (status) | `SO-AN` … `SO-EN` — buffered MISO per chip |
| 18–25 | GND | ground returns |
| 1, 14, 16, 17 | C0–C3 | spare |

**Caution:** PC1's on-board pin order is mirrored relative to standard
ribbon pinning ("swapped from the original") — see assembly notes.

### The SPI scheme (why bit-banging)

This is **not** a standard shared SPI bus: all five MCP23S17 share `CLK`,
`CS-N` and `RESET-N`, but **each chip has a private SI (MOSI) and SO
(MISO) line**. The host shifts five data streams simultaneously, one bit
per chip per clock. A hardware SPI peripheral can't do that, which is why
both the LPT and the RPi implementations bit-bang GPIO (see
[../firmware-vince/tester.c](../firmware-vince/tester.c)).

The expander address pins A0–A2 are tied to the `RESET-N` line: all chips
share one hardware address; chip selection is implicit in the private
data lines.

### IC6 — 74LS06 readback buffer

Each expander's SO output feeds one gate of IC6 (hex open-collector
inverter); the inverted outputs `SO-xN` drive the LPT status lines
(suited to the long PC cable and LPT input conventions).

**RPi operation:** IC6 is removed and replaced by a jumper block (14-pin
socket, jumpers 1-2, 3-4, 5-6, 8-9, 10-11, 12-13) — SO then goes to the
connector unbuffered and non-inverted; the RPi software accounts for the
polarity change. The KiCad rework deletes IC6 entirely and replaces it
with 2:3 voltage dividers that make the MISO path Pi-safe at any VDD
([eco.md](eco.md) E4, RPi-only board).

## Power

Three rails:

| Rail (net) | Source | Level | Powers |
|---|---|---|---|
| `VCC` | POWER connector pin 3, **unswitched** | +5 V | 710X switch input, D1/D2 chain, LOADL pull-ups |
| `VDD` | `VCC` via diodes D1, D2 (**unswitched** — SPI must work with UUT power off) | ≈3.6 V | MCP23S17 expanders (IC1–IC5), bypass caps C2–C7, green `PWR` LED |
| `VPP` | `VCC` via front **710X switch** | +5 V switched | **M-module supply**: module power pins (`AA2`/`BA2`), bulk cap C1, yellow `UUT_PWR` LED, `VPP` post |

- Input: +5 V via the `POWER` connector (Vince: MTA06-156; on JH's board a
  screw terminal AKL 059-06, ECO E17; from rear: unused pin, GND, +5 V) — or, in the **legacy variant** (Vince's original RPi build),
  from the Pi's supply through an added inrush limiter (R/C, see
  [../rpi-cable/](../rpi-cable/)).
  The raw, **unswitched** input rail is net `VCC`; it also feeds the
  LOADL pull-up resistors (hence Vince's fix #3, ECO E3).
- **Power direction in this build: the tester powers the RPi**, not the
  other way round — rationale and R1/C1 values in
  [../rpi-cable/README.md](../rpi-cable/README.md).
  *Update 2026-11-13: this is the production unit
  [`flipchiptester`](../../rpi/flipchiptester/doc.md) (Zero W in the
  tester case, supply at MTA `POWER`). On the development setup
  [`flipchiptestgen`](../../rpi/flipchiptestgen/doc.md) (RPi 4, separate
  case) the direction is reversed — the Pi's USB-C PSU feeds Pi, board and
  UUT through the cable; MTA `POWER` unused; current budget verified with
  a USB-C inline meter (see its doc "Power"). R1 = 0 Ω in both cases.*
- `VDD` (expander logic supply) is `VCC` dropped through **two series
  diodes D1, D2** (~1.2 V → ≈3.6 V).

### Logic levels (VDD ≈ 3.6 V rationale)

Full threshold analysis — TTL vs. MCP23S17 vs. RPi, why VDD is a
compromise, and the planned E5 fix (jumper + external-VDD header, D1/D2 stay):
[mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md).
Below the as-built summary:

- **Toward the RPi (3.3 V domain):** the Pi's 3.3 V GPIO must satisfy the
  expander's VIH = 0.8·VDD ≈ 2.9 V — works at VDD ≈ 3.6 V, would **fail
  at VDD = 5 V** (VIH would be 4 V). The expander's ≈3.6 V SO highs are
  also acceptable to the Pi's inputs (slightly above 3.3 V, within the
  Pi's tolerance via the cable's series impedance — and inverted/buffered
  by IC6 in LPT mode anyway).
- **Toward the module (TTL):** ≈3.6 V output highs exceed TTL VIH (2.0 V)
  — fully TTL/M-module compatible; module TTL highs (~3.4 V typ) satisfy
  the expander's ≈2.9 V VIH.
- **5 V tolerance — caution:** per the MCP23x17 datasheet
  ([MCP23S17.pdf](https://so-much-stuff.com/pdp8/trunk/Eagle/projects/Stearns%20Tester/MCP23S17.pdf),
  DS20001952), absolute max on any pin is **VDD + 0.6 V ≈ 4.2 V — the
  inputs are NOT 5 V tolerant** (that's the MCP23018). A full +5 V
  signal sits **≈1.4 V above VDD**, well past the rating; excess current
  flows through the internal clamp diodes into the VDD rail.

  **What Warren/Vince say about it:** nothing explicit — the design
  implicitly relies on TTL highs (~3.4 V typ) staying under the clamp
  threshold. But the issue surfaces twice in the sources:
  1. IC3 pin 23 sits directly on the +5 V `VPP` rail; Vince's assembly
     page describes the observable symptom — *"the current available at
     this pin actually drags the tester's supply voltage up noticeably"*
     — i.e. clamp current lifting VDD. Vince's fix #1 (series 100 kΩ, ECO E1)
     limits that current rather than removing the overvoltage.
  2. Warren's test files handle genuinely hostile pins by **isolation**:
     e.g. [M040.TST](../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS/M040.TST) — *"Disconnect: Tester to AB2
     (-15V will kill tester I/O pin)"* — pull the farm jumper, test that
     pin manually.

  Practical rule: anything above ~4 V (open-collector pins pulled to raw
  +5 V, LOADL posts) or below −0.6 V on a module pin → pull the farm
  jumper or add series resistance.
- Green `PWR` LED hangs on VDD — lit whenever input power is present,
  regardless of the UUT switch.
- `VPP` is the **switched UUT rail**: `VCC` through the front **710X
  switch**. It feeds the module power pins (via jumper farm positions
  AX2/BX2 pin 2 → `AA2`/`BA2`), the bulk cap C1, the yellow `UUT_PWR`
  LED, and the front `VPP` post (switched +5 V tap).
- **UUT power sensing:** the `VPP` rail is read back by IC1 GPA7 through
  R1 (100 kΩ; net `VPP_SENSE_A`, Vince's label `AA2J`) — this is how the
  software detects "UUT Power is off". The module power fingers `AA2`/`BA2`
  themselves sit on `VPP` via their farm positions; their expander channels
  are **not** universal finger channels ([eco.md](eco.md) E1 § Net names).
  IC3 GPA2 (pin 23) sits **directly** on `VPP` on this board revision —
  exactly what the mandatory 100 kΩ fix in [assembly.md](assembly.md)
  corrects; specified as a real part (R15) in [eco.md](eco.md) E1,
  firmware side in [../firmware-jh/quirks.md](../firmware-jh/quirks.md) Q31.

## Module connectors and jumper farm

Two 36-pin single-height connectors `A` (M916) stacked for double-height
modules. Pins follow the DEC grid (A1…V2, sides 1/2). Each signal passes
through one position of the **jumper farm** (AX1/AX2/BX1/BX2, 2x18 each):
module pin → jumper → net `<pin>J` → expander GPIO.

Pulling a jumper isolates that module pin from its expander pin — needed
when a pin carries non-TTL voltages, for routing external loads/
instruments, or to protect the expander. Normal operation: all jumpers
closed (except where a test says otherwise).

The `VPP` post taps the switched UUT rail (see Power above), e.g. for
module pins that need +5 V beyond the standard power pins.

## Load posts (LOADL1, LOADL3, LOADHI1, LOADHI3)

Passive dummy loads near the front edge. Many module outputs
(open-collector bus drivers, current-loop transmitters) develop no valid
level unloaded; tests may also want to prove drive strength under fan-out.
When a test file calls for it, run a jumper wire from the module output
pin to the specified post.

| Post | Circuit | Effective | Loads which state |
|---|---|---|---|
| LOADL1 | R8 ∥ R9 = 560 Ω ∥ 560 Ω | **280 Ω → VCC (unswitched!)** | LOW: output sinks ≈16 mA |
| LOADL3 | R6 ∥ R7 = 180 Ω ∥ 180 Ω | **90 Ω → VCC (unswitched!)** | LOW: ≈50 mA (heavy bus load) |
| LOADHI1 | R11 | **5.6 kΩ → GND** | HIGH: ≈0.4 mA at 2.4 V (≈1 TTL unit load) |
| LOADHI3 | R10 | **2 kΩ → GND** | HIGH: ≈1.2 mA (≈3 unit loads) |

Naming refers to **which output state is loaded** ("L" = low state via
pull-up to VCC, "HI" = high state via pull-down to GND), suffix 1/3 ≈
unit-load count. Warren's design rationale (from
[tester_wiring.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/msvc152/tester/save_20170702/tester_wiring.txt)):

```
 H   5.6K to ground           @2.4v, about  -420 uA (7400 spec:  -400uA)
3H   2.0K to ground           @2.4v, about -1200 uA (7440 spec: -1200uA)
 L   280 (560 || 560) to +5v  @0.4v, about 16 ma    (7400 spec: 16 ma)
3L    90 (180 || 180) to +5v  @0.4v, about 51 ma    (7440 spec: 48 ma)
```

i.e. "1" = one 7400 gate's rated drive, "3" = a 7440 power gate's.

Usage example, [M707C_MA.TST](../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS/M707C_MA.TST) (TTY transmitter,
20 mA loop output):

```
connect AV2  20MA OUTPUT (PNP to +) to
    '3H' load resistor (2K to ground)
```

"3H" = LOADHI3. Without the jumper, `M707C.TST` treats that output as
don't-care.

**Caveats:**
- Vince's assembly page calls LOADHI1/3 "loads pulling high" and says they
  are unswitched — wording that fits the VCC-connected pair (LOADL per the
  schematic). Page naming and schematic naming are inconsistent: before
  use, meter which posts read to +5 V and which to GND on your board, and
  apply Vince's fix #3 (see [assembly.md](assembly.md), ECO E3) so the pull-ups
  die with UUT_PWR.
- Until that fix is applied, don't leave pull-up posts jumpered while
  inserting/removing a module.

## Indicators and probes

- **Software LEDs:** IC5 GPB0–GPB3 drive four LEDs (green, red, yellow,
  red; 300 Ω series R2–R5). The same nets are brought out on posts
  `LED0`–`LED3` (grounds on `GNDL0`–`GNDL3`) for external indicators.
- **Probe inputs:** posts `PROBE1`–`PROBE4` go to IC5 GPA4–GPA7 (plus
  `GNDPROBE`). A jumper wire from a module test point lets test vectors
  read internal signals not on the edge connector.
  Physical order in the post column (PCB, 2026-12-14): `GNDPROBE`,
  `PROBE1`, `PROBE2`, `PROBE3`, `PROBE4` — counting from the other end
  swaps 1↔4 and 2↔3 (happened in the M205 case, repair doc § 6.1).

## Related documents

- [assembly.md](assembly.md) — assembly sequence, Vince's three board fixes, RPi mods
- [eco.md](eco.md) — ECO list (errata & mods): Vince errata E1–E3, JH
  mods E4/E9, v2 plans E5–E8/E10–E14
- [mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md) —
  VDD vs. TTL/RPi threshold analysis, settable-VDD proposal (E5) (moved 2026-12-19 from `../`)
- [bom-stearns.xls](bom-stearns.xls) — Vince's partlist; own BOM: bom.ods
- [../rpi-cable/](../rpi-cable/) — host cable/adapter details
