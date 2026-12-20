<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git. -->

# FCT26 hardware — §3–§5 Physical design

Split out of [doc.md](doc.md) (master); section numbers kept stable.
R-numbers (R1–R8) defined here are referenced throughout the project.

## 3. Physical Requirements

| # | Requirement |
|---|---|
| R1 | Two DEC flipchip module sockets: double-height, double-sided = 2 × 2 × 18 = **72 fingers** total. Accepts single- and double-height, single- and double-sided modules. |
| R2 | Every one of the 72 fingers has its own **channel**: a GPIO, configurable as input or output (TTL levels). |
| R3 | A **transistor-based switch matrix** applies **+5 V POWER and GND** to the power pins of the UUT (power pin positions differ between module types). |
| R4 | Controller: **Raspberry Pi or Arduino-class MCU**; configures pin directions and power routing per module type, applies test patterns, reads responses. |
| R5 | **Host-PC interface** (USB/serial or Ethernet/SSH): select module type, select test parameters, start test, read back results/reports. |
| R6 | Protection: a faulty/shorted UUT, a wrong module type, or a wrong pin configuration must not damage the tester (current limiting, controlled power-up sequencing). |
| R7 | Able to execute the existing so-much-stuff/Stearns test vector library (imported/converted on the host). *(confirmed 2026-10-20)* |
| R8 | *(deferred, see [doc.md](doc.md) §11)* Timed testing: generate pulses and measure response timing in the µs range on designated pins (one-shots, delay lines). v1 PCB reserves provisions. |

## 4. Architecture sketch

```mermaid
flowchart LR
    PC[Host PC<br/>UI, module database,<br/>test vectors] -- USB / Ethernet --> CTRL[Controller<br/>RPi / Pico / Arduino]
    CTRL -- SPI/I2C --> PIN[72 channels<br/>GPIO expanders,<br/>dir + level + readback]
    CTRL -- control --> PWR[Power switch matrix<br/>+5V high-side / GND low-side<br/>per-finger transistors]
    CTRL -- ADC --> MON[Current / voltage monitor]
    PIN --- SOCK[2 x flipchip module socket<br/>72 fingers]
    PWR --- SOCK
    MON --- PWR
```

### 4.1 Pin electronics (R2)

72 GPIOs are beyond any RPi/Arduino natively. Options:

| Option | Pros | Cons |
|---|---|---|
| **a) I/O expanders** e.g. 5 × MCP23S17 (16 bit, SPI) = 80 GPIO | True bidirectional GPIO, per-pin direction, internal pull-ups, interrupt-on-change; simple firmware | ~2 MHz max pattern rate; expander is 5V-tolerant at VDD=5V (good) |
| b) Shift registers 74HC595 (out) + 74HC597/165 (in) + direction buffers (Stearns style) | Dirt cheap, proven | Direction control needs extra logic; no per-pin readback of own output |
| c) FPGA/CPLD pin card | Fast, at-speed tests possible | Overkill for static tests; toolchain burden |

Baseline suggestion: **(a) MCP23S17 bank**, one series resistor (~220–470 Ω) per pin
for contention/short protection, and a **switchable pull-up per pin**
(decision 2026-10-20): TTL inputs float high; open-collector UUT outputs *need*
a pull-up to be observable; on driven pins the pull-up must be removable.
Implementation candidate: pull-up resistor switched by a small P-MOSFET per pin,
controlled from a second expander bank (or shift-register chain — slow is fine).

**High-Z detection (for the `Z` finger class of
[../module_tests/format/format3.md](../../module_tests/format/format3.md) § 3.3) — design requirement: reliable
detection, using a fixed pull-down per finger + the switchable pull-up.**
Double read toggling only the pull-up: a released pin reads 0 (pull-up off,
pull-down wins) then 1 (pull-up on, pull-up wins); a driven pin reads the
same level twice. "Reliable" = correct even at spec-worst tri-state leakage,
which dictates a stiff pull-down (read threshold = MCP23S17 at VDD 5 V:
V_IL ≤ 1.0 V, V_IH ≥ 2.25 V):

| Constraint | Condition | Bound |
|---|---|---|
| high-Z reads 0 (pull-up off) at spec-worst tri-state leakage I_OZ = 40 µA | R_d · 40 µA ≤ 1.0 V | R_d ≤ 25 k |
| driven-high output keeps V_OH ≥ 2.4 V (TTL I_OH budget 400 µA; tester is the only load) | 2.4 V / R_d ≤ 400 µA | R_d ≥ 6 k (≥ 10 k for weak DTL outputs) |
| high-Z reads 1 with pull-up R_u on | 5 V · R_d/(R_u+R_d) ≥ 2.25 V | R_u ≤ 0.8 R_d, with margin R_u ≤ R_d/3 |

Window 10–25 k → **R_d = 15 k** (E12 mid-window), **switched pull-up
R_u = 1–4.7 k** (high-Z node ≥ 4.0 V). Consequences: the MCP23S17 internal
~100 k pull-ups are useless here — the external switched pull-up is
mandatory on every pin; settle ≈ 1.5 µs at 100 pF; a driven-high output is
loaded with 227 µA (within the 400 µA budget, tester is the only load); all
72 fingers high = 16 mA total; released TTL inputs still float high (pulling
them low would need ≤ 500 Ω against I_IL = 1.6 mA).
The stearns26 retrofit (no external pull-ups, toggles the MCP internal ones)
must use a far weaker pull-down and is only best-effort — see
[../stearns/pcb/assembly.md](../stearns/pcb/assembly.md) § Planned mods;
the two pull-down values are **not** interchangeable.

**Timed pulses (deferred R8):** SPI expanders are too slow for precise µs pulse
timing. The deferred solution ([doc.md](doc.md) §11) muxes a few fast PIO
channels onto arbitrary pins; the single v1 board should reserve
footprints/routing for it.

Open point: some M-series outputs are open-collector; some inputs source
significant low-level current (TTL ≈ −1.6 mA per load). Channel drivers must sink that.

### 4.2 Power switch matrix (R3)

Standard M-series power pins are mostly fixed (+5 V on A2/B2, GND on C2/T1 etc. of
each connector half), but not for *all* module types — hence a configurable matrix.

- +5 V: high-side P-MOSFET per switchable pin, driven via level shifter.
- GND: low-side N-MOSFET per switchable pin.
- Interlock in firmware **and** hardware (never +5 V and GND on the same pin simultaneously — a hardware lockout gate per pin is cheap insurance).
- Inrush/current limit: polyfuse or electronic current limit with ADC monitoring
  (catches tantalum-short specimens, a very common real-world fault).

**Decision (2026-10-20): reduced matrix.** Power switching only on the ~8–16 pins
that are power pins on any known M-series module, plain GPIO on the rest.

**Survey result (2026-10-20, G2):** across all 71 module types with Stearns
test vectors, the pins never used as signals are exactly
**AA2, BA2 (+5 V convention) and AC2, AT1, BC2, BT1 (GND)** — a **6-pin power
matrix** suffices for every Stearns-testable module. Caveat: the sample is
self-selecting (the Stearns tester hardwires exactly these pins — modules with
exotic power placement were never testable on it); the Eagle netlist survey
(module_models G3) must confirm the long tail. Data:
`module_models/_inventory/pin_usage_summary.csv`.

**Eagle power-net survey (2026-10-21, all schematics):** 190 M-series modules
with detectable power nets — **127 fully standard** (A2/AA2/BA2 = +5 V,
C2/T1/… = GND), **46 standard + extra grounded fingers** (harmless), **17 with
other rails**, of which most are the **+3 V bias output** (DEC 750/330 Ω
divider on a finger — a constant-high *output*, not a supply; tester reads it
as logic 1). True non-+5V modules (exclusion/caution list):
**M420 (+21/+10/−15 V), M503 (±15 V, AGND), M869/M885 (±15 V), M307 (extra
+5 V on B1/U2), M930 (B2 grounded)**. Full data:
`module_models/_inventory/power_survey.csv`, `power_deviants.csv`.
**Conclusion: the 6-pin power set stands for the M-series**; the handful of
exceptions is enumerable and lands in the manifests (`supply_voltages:`).

### 4.3 Controller (R4) — trade-off

| | Raspberry Pi (Zero 2 W / 4) | RPi Pico (RP2040/RP2350) | Arduino (AVR/SAMD) |
|---|---|---|---|
| Host interface | Ethernet/WiFi/SSH, self-hosted UI possible | USB CDC serial | USB serial |
| Pattern rate via SPI expanders | good | good (PIO!) | moderate |
| Timing determinism | poor (Linux) | excellent | good |
| Vector storage | on device (SD) | via host or flash | via host |
| Software comfort | Python on device | C/MicroPython | C++ |

**Decision (2026-10-20): RPi Pico + host PC via USB.** All UI, module database and
vector storage live on the host PC. The Pico's PIO also enables the deferred
fast-pulse feature ([doc.md](doc.md) §11) without a controller change.

### 4.4 Host interface & software (R5)

- Simple line-oriented serial protocol (configure / load vector / run / report),
  so any host program (Python CLI, GUI, web) can drive it.
- Module type database on the host: pinout, power pins, direction map, vector file.
- Test vector format: define our own (vector-generation output; spec
  [../module_tests/format/format3.md](../../module_tests/format/format3.md), JSON format 3 — tester-neutral, FCT26 adopts it unchanged), plus an importer for
  the existing Stearns/Ingraham vector files (R7).

### 4.5 Expander SPI topology: 5-lane parallel vs. shared addressed bus

Input from the stearns26 analysis (2026-11-08). Two wiring options for
controller ↔ 5 × MCP23S17:

1. **5-lane parallel** (Stearns scheme, [../stearns/pcb/circuits.md](../stearns/pcb/circuits.md)
   § SPI scheme): CLK/CS/RESET shared, **private SI and SO per chip**;
   the controller shifts five data streams per clock edge. One frame
   time serves all five chips → 5× aggregate bandwidth, and all chips
   latch on the same CS edge (**atomic update** of all 72 channels,
   no inter-chip stimulus skew). No addressing needed (A0–A2 parked);
   costs 13 controller pins; no standard SPI peripheral can drive it —
   on an RPi that means bit-banging.
2. **Shared addressed bus**: one MOSI/MISO/SCLK/CS, chips strapped to
   unique A0–A2 addresses, `IOCON.HAEN = 1` (max 8 chips/CS). Standard
   SPI peripheral at the chip's 10 MHz limit, 4–5 controller pins — but
   frames are serialized (5× per scan), chip updates are skewed by
   frame times, and the HAEN init has corner cases (all chips answer
   address 0 until HAEN is set). True **daisy-chaining is not
   available** on the MCP23S17 (no SO→SI pass-through mode).

Throughput (full scan = write 16 + read 16 bits on all 5 chips): on an
RPi, optimized bit-bang (~3 MHz SCK × 5 lanes = 15 Mbit/s aggregate)
matches or beats a 10 MHz shared bus, whose spidev syscall overhead
dominates on small frames (Zero: ~10–20 µs per ioctl). On the **Pico
(§4.3 decision), PIO removes the trade-off entirely**: a PIO program
shifts the five lanes in hardware at the full 10 MHz chip limit →
50 Mbit/s aggregate, deterministic, zero CPU busy-wait — the 5-lane
scheme becomes strictly superior. Either way the scan time (tens of µs)
is dwarfed by UUT settle times; SPI topology is not the throughput
bottleneck.

**Baseline suggestion: keep the 5-lane private-SI/SO topology** —
atomic updates, no addressing fragility, proven on Stearns, and ideal
for PIO. The shared addressed bus only wins if the controller pin
budget gets tight (e.g. extra expander banks for pull-up control,
§4.1) — then HAEN addressing on a *secondary*, slow bank is the
natural split: fast 5-lane for the 72 channels, one addressed bus for
auxiliary banks.

## 5. Safety / fault-tolerance checklist

- Current-limited, firmware-sequenced power-up (measure Icc before pattern start).
- Series resistors on all signal pins; drivers survive output-vs-output contention.
- Hardware interlock on power matrix (+5/GND never both).
- "Unknown module" probe mode: all pins input, power ramp with current monitor.
