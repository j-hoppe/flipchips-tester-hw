<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# FCT26 — Flipchip Module Tester Hardware

Working title: **FlipchipTester2026**, abbreviated **FCT26**.
(Deliberately not tied to the M-series or the 72-pin socket pair — current
scope is M-modules only, future extent undecided.)

Status: concept study — **parked** (decided 2026-11-01, see
[../workflow.md](../../organization/workflow.md) § 0): the module-test workflow targets the
Stearns tester ([../stearns/](../stearns/README.md)), and `.fctest` is
implemented there. FCT26 is the concept for the advanced hardware beyond the
Stearns capabilities (analog measurements § 7, timing/pulse testing § 11);
to be revived once the workflow runs on Stearns26.

## 1. Goal

A modernized rebuild of the classic flipchip module tester concept
([Warren Stearns tester, so-much-stuff.com](https://so-much-stuff.com/pdp8/repair/fc-tester.php)):

> Insert the specimen under test (UUT), apply power, drive a sequence of
> electrical test patterns to the UUT inputs, read back and verify the outputs.

### Scope limits (same as Stearns tester)

- Only **+5V DEC "M"-series** modules are testable
  (TTL levels: 0 V = logic 0, +3 V = logic 1; mostly 74xx-series chips inside,
  sometimes mixed with discrete transistor/diode logic).
- No negative-logic (R/S/B series, −15 V/+10 V) support, no analog (A series) support.
- **v1 is static/functional testing only.** Timed pulse testing (one-shots,
  delay lines) is deferred — proposed solution documented in §11 (TODO later).

## 2. Prior art

**Moved to [prior-art.md](prior-art.md).** Five tester lineages (Stearns,
RICM SPI, G-Wiley, brs-tester, Gooijen/Slyngstad, Philippe) with key
take-aways; survey saturated 2026-10-20 — open gap: no tester covers the
A series or the +5 V-era W/G modules. The brs-tester (B/R/S, parametric DC
tests + logic) is analysed in depth in prior-art.md §2.1 (2026-10-27) — its
measurement-bus/load/self-test concept is the template for the §7 "analog
measurements" extension.

## 3.–5. Physical design

**Moved to [physical-design.md](physical-design.md).** Contents (section
numbers kept stable, R-numbers defined there):
- §3 physical requirements **R1–R8** (2 sockets / 72 fingers, one channel per
  finger, power matrix, Pico-class controller, host interface, protection,
  Stearns-vector compatibility, deferred pulse testing)
- §4 architecture: pin electronics (MCP23S17 baseline, switchable pull-ups),
  power switch matrix (**6-pin set confirmed** by both surveys; deviant-module
  list), controller decision (**Pico + host PC**), host interface & software,
  expander SPI topology (**5-lane parallel baseline**, PIO-friendly)
- §5 safety / fault-tolerance checklist

## 6. Relation to module test generation (module_tests/)

Independent. Interface = test vector format. The hardware must be able to:
- apply an input vector, wait a settle time, read all outputs (static test),
- optionally pulse a designated clock pin between vectors (for sequential modules),
- report mismatches per pin per vector to the host,
- *(later, §11)* generate a timed pulse on a pin and measure response width/delay.

## 7. Possible extensions (out of scope for v1)

- **Fast pulse pins** — deferred R8, proposed solution in §11.
- Analog measurements per pin (ADC mux) for marginal-level diagnostics —
  model: brs-tester measurement bus + shared load + self-test
  ([prior-art.md](prior-art.md) §2.1.6).
- Negative-logic series support (R/S/B) — different pin electronics entirely.

## 8. Decisions so far (2026-10-20)

1. Power matrix: **reduced pin set** (survey of module database pending, see §10).
2. Controller: **RPi Pico + host PC via USB**.
3. Timed pulse testing: **deferred** to a later phase (revised 2026-10-20,
   initially planned for v1); v1 board reserves provisions. See §11.
4. Stearns compatibility both ways: import old vectors, and vector generation exports
   to the old tester format. The so-much-stuff files are **free to use, copyright
   notice must be retained** (attribution to Stearns/Ingraham/Slyngstad).
5. Pull-ups: **switchable per pin**.
6. PCB: **single board**. DEC module edge-connector sockets are already in stock.

## 9. Open questions

1. Completeness of the pin-capability survey (see §10).
2. **MCP23S17 read thresholds at VDD = 5 V — §4.1 figures contradict the
   datasheet** (raised 2026-11-08): §4.1 and [prior-art.md](prior-art.md)
   § 2.1.6 use "V_IL ≤ 1.0 V, V_IH ≥ 2.25 V"; datasheet DS20001952C
   Table 1-1 (verified against the PDF 2026-11-08, see
   [../stearns/pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md](../stearns/pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md))
   specifies GPIO Schmitt VIH = **0.8 · VDD = 4.0 V** at VDD = 5 V
   (VIL = 0.2 · VDD = 1.0 V — that one matches). Source of the 2.25 V
   figure unknown (possibly the A0–A2 TTL-buffer row, 0.25 · VDD + 0.8 =
   2.05 V, which does **not** apply to GPIO). If 4.0 V stands, the
   VDD = 5 V baseline **cannot read TTL highs** (≈ 3.4–3.6 V real,
   2.4 V guaranteed) and §4.1 — including the high-Z pull-down sizing
   and the "5 V-tolerant at VDD = 5 V" advantage — needs rework: likely
   VDD ≈ 3.3 V plus per-pin protection (series R already planned), as
   analyzed for stearns26. Same wrong figure also in
   [../stearns/pcb/assembly.md](../stearns/pcb/assembly.md)
   § Planned mods (220 k pull-down sizing). To resolve before any §4.1
   detail design.

## 10. Universal vs. optimized pin capabilities (discussion)

R3 (power matrix) — and later R8 (pulse pins, §11) — raise the same structural
question:

> Do we know, for **all** existing M-series modules, which pins need power
> switching and which pins need pulse capability?
> If yes → the circuitry can be optimized to exactly those pins.
> If no → the tester must be "universal" (every pin can do everything), at high cost.

### 10.1 What a survey can realistically deliver

**Power pins — good prospects.** Three machine-readable / systematic sources:
1. The **Stearns/Ingraham vector library** encodes per-module pin setup (power
   pins, directions) for hundreds of module types — it can be data-mined.
2. The **so-much-stuff flipchip module database** documents module pinouts.
3. DEC conventions are strong: M-series power is almost always +5 V on pin A2
   and GND on C2/T1 of each connector half; deviations are rare and enumerable.

Residual risk: modules *not* covered by the vector library (rare types, non-PDP-8
modules). The handbook scans on bitsavers close most of that gap.

(Pulse-pin survey prospects: see §11.3 — deferred together with the feature.)

### 10.2 The cost asymmetry

| Capability | Cost to make universal (all 72 pins) | Cost of muxed/escape-hatch variant |
|---|---|---|
| Static GPIO + switchable pull-up | already universal, cheap | — |
| Power switching | ~144 power MOSFETs + interlocks — **expensive**, big board area | ~16 switch pairs + patch header |
| Fast pulse drive/measure *(deferred, §11)* | 72 fast drivers + capture logic (FPGA territory) — **very expensive** | 4–8 PIO channels + analog mux/crosspoint |

### 10.3 Proposed resolution: universality without 72-fold cost

The binary choice (optimized vs. universal) is avoidable. Tiered architecture:

1. **All 72 pins**: static GPIO, switchable pull-up. Universal by construction.
2. **Power**: reduced matrix on the surveyed superset of power pins, **plus an
   escape hatch**: a patch/jumper field that can route +5 V or GND to any pin
   manually. An exotic module then needs one jumper wire instead of new hardware.
3. **Pulse** *(deferred)*: muxed fast PIO channels — full proposal in §11.

Consequence: **the survey no longer gates the architecture** — it only decides
convenience. If the survey is complete, every known module runs without manual
jumpering; if a gap shows up later, the patch field covers it. The survey is
still worth doing first, because it fixes the size of the power matrix (and,
later, confirms N for the pulse mux, §11).

### 10.4 Concrete survey task (feeds vector generation too)

- Parse the Ingraham/Stearns vector files: extract per module → power pins,
  pin directions. Output: table `module × pin × role`. (Files are free to use,
  retain copyright notice.)
- Cross-check against the so-much-stuff flipchip module database and bitsavers prints.
- From the handbooks: enumerate modules containing one-shots/delay lines/clock
  circuits → pulse-pin list and worst-case simultaneous-fast-pin count N
  (input for §11, can run alongside the power survey).
- Results go to the flipchips DB leafs (`d:\retrocmp\dec\flipchips`; the
  former `module_tests/research/flipchip-data/` was deleted 2026-12-20).

## 11. TODO later: fast pulse pins (deferred feature)

Deferred from v1 (decision 2026-10-20). Needed to test one-shots (74121/74123/
9602), delay lines, clock generators and pulse amplifiers — these cannot be
tested with static vectors. Until implemented, such modules are only partially
testable (static paths only), with documented coverage gaps.

### 11.1 Requirement (was R8)

Generate pulses and measure response timing in the µs range on designated pins.
Open parameters: required timing resolution; worst-case number of *simultaneous*
fast pins per module (expected 2–4: trigger in + response out).

### 11.2 Proposed solution: N fast PIO channels + connection matrix

Fast electronics on all 72 pins would be FPGA territory. Instead: N ≈ 4–8 fast
channels, driven/captured directly by RP2040 PIO, routed through an
**electronically switched analog mux/crosspoint** to *any* of the 72 pins —
selected in software per module type, **no manual jumpering** (pulse pins change
with every module type, unlike the rare exotic power pins). Any pin can be a
pulse pin, but only N at a time — universal in practice.

**Matrix sizing** (N=8 channels × 72 pins):

| Topology | Switch points / parts | Constraint |
|---|---|---|
| Full crosspoint 8×72 | 576 points = 6 × ADG2128 (8×12, I²C) | none; one channel can drive several pins (shared clock) |
| Per-channel 72:1 mux tree | ~48 × 74HC4067-class chips | 2×R_on in path, large board area |
| **Banked**: 8 banks of 9 pins, one 9:1 mux each | **8 × 74HC4067** — minimal | max one fast pin per bank |
| Survey-reduced, e.g. 8×24 candidate pins | 2 × ADG2128 | only surveyed pins can pulse |

Baseline: **banked with interleaved assignment** (pin *i* → bank *i* mod 8;
adjacent pins always in different banks). Fallback if the survey finds bank
collisions: full ADG2128 crosspoint (~6 chips). Analog switches are
bidirectional — the same matrix serves pulse drive and capture. R_on (35–70 Ω)
in series with the 220–470 Ω protection resistor is harmless at µs timing;
verify mux capacitance in design phase.

### 11.3 Pulse-pin survey (prerequisite)

The Stearns tester was static-only, so its vector files say **nothing** about
pulse needs. Enumerate pulse-needy modules from schematics/handbooks instead
(identifiable by their contents: one-shots, delay lines, clock circuits) —
bounded but manual work. Output: pulse-pin list, bank-collision check, and the
simultaneous-fast-pin count N.

### 11.4 v1 provisions

- Reserve PCB footprints/routing for the mux chips and N PIO lines (single-board
  decision makes retrofit otherwise impossible).
- Keep N PIO pins unallocated on the Pico.
- Module test format (module_tests/format/): design timing annotations (pulse width, expected
  delay windows) into the format from the start, even if v1 ignores them.
