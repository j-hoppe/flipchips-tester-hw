<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git. -->

# Stearns Tester — Assembly Notes and Vince's Board Fixes

Condensed from Vince Slyngstad's pages (as of 2026):
[assembly.php](https://so-much-stuff.com/pdp8/repair/fc-tester/assembly.php)
(kit assembly) and
[pi-tester.php](https://so-much-stuff.com/pdp8/repair/fc-tester/pi-tester.php)
(RPi 0W conversion). Applies to the original `Stearns` board.

## Assembly sequence (highlights)

1. **Make the cable first** — it doubles as an alignment jig later.
   For RPi use, build the GPIO adapter cable instead
   (see [../rpi-cable/](../rpi-cable/)) and skip the LPT cable, the LPT
   header orientation issue below still applies.
2. **PC1 is mirrored** ("swapped from the original") on the board.
   Work-arounds: install the 26-pin header on the **solder side**, or use
   the right-angle header (recommended; cable exits under the left edge).
   Attach the ribbon before soldering the right-angle header to keep
   insertion clearance.
3. **Nylon screws + nuts** in the corners and in front of the module
   connectors act as standoffs (nuts have tapered threads — don't force,
   flip if they won't start). An enclosure can come later
   (see [../3d-print/](../3d-print/)).
4. Resistors per BOM, bypass caps (not the electrolytic yet), leads bent
   tight. **A 100 kΩ resistor and a 3.3 nF cap are intentionally left
   over** — they are for the fixes below.
5. Rectifiers D1, D2 — **orientations differ from each other!**
6. IC sockets: notches toward the switch/LED side.
7. LEDs: green = PWR, yellow = UUT_PWR, others per silk; align flats.
8. Headers: trim the 2-row headers to 2x18 for the jumper farm. For the
   single pins, press them into the ribbon-cable IDC connector (every
   third position) and use the cable as an installation jig.
9. Populate the jumper farm — one jumper across each pair; ~8 jumpers and
   possibly one pin are left over.
10. Electrolytic: with the switch position front-left, **stripe ("−") to
    the right**.
11. Switch: tack one pin, align vertical, then solder the rest.
12. Power connector: vertical keying tab matches the double line on silk.
    Mating IDC plug, from the rear: unused, GND, +5 V (rest unused).
13. **Module connectors: use a double-height module as alignment jig** —
    plug the connectors onto the module, insert into the PCB, tack one pin
    per connector, verify straight/flush, then solder fully. Keying tabs
    to the left per silk. They are impossible to straighten later.

## Vince's three board fixes

Vince's assembly page: *"There are at least three modification that will
improve the function of your tester. (These are problems with my
implementation, and do not reflect on Warren's original tester.)"* — i.e.
PCB-implementation errors, not design errors. Fix 1 is a trace cut plus
resistor, fix 2 an added capacitor, fix 3 a trace cut plus wire (the only
literal "blue wire"). Their proper-part equivalents for the KiCad rework
are specified in [eco.md](eco.md) (E1 = fix 1, E2 = fix 2, E3 = fix 3).

1. **UUT power sense, IC3 pin 23:** the pin connects directly to the UUT
   supply; nominally a 3 V input, and it drags the tester supply.
   Cut the wide trace from IC3 pin 23 to the nearby via and install the
   left-over **100 kΩ** from the via to the pin.
   Photos: [overview](https://so-much-stuff.com/pdp8/repair/fc-tester/p1070373.jpg),
   [close-up](https://so-much-stuff.com/pdp8/repair/fc-tester/p1070374.jpg),
   [repaired](https://so-much-stuff.com/pdp8/repair/fc-tester/p1070376.jpg).
2. **Reset glitch with long cables:** install the left-over **3.3 nF**
   between RESET-N (IC5 pin 18) and GND (IC5 pin 10). Prevents
   intermittent resets with cables longer than ~1 ft.
3. **Load posts not switched with UUT_PWR:** the LOADHI1/LOADHI3 posts
   (front) are powered regardless of the UUT power switch — unsafe while
   inserting/removing modules. Make the cut and run a blue wire to the via
   as shown ([photo](https://so-much-stuff.com/pdp8/repair/fc-tester/p1070377.jpg));
   route the wire clear of the mounting hole.
   See the naming caveat in [circuits.md](circuits.md#load-posts-loadl1-loadl3-loadhi1-loadhi3).

## Planned mods (TODO)

- [ ] **Settable `VDD` (E5, revised 2026-11-24): jumper JP1 between D2 and `VDD`, 1×2 header J2 (pin 1 `VDD`, pin 2 `GND`) for a bench supply** — D1/D2 stay —
  the two-diode drop leaves VDD load/temperature-dependent at ≈ 3.5–3.7 V,
  above the 3.0–3.3 V design window; pulling the jumper and feeding VDD
  from a bench supply makes the stimulus level settable for calibration
  and margin runs (formerly planned as an on-board trimmable LDO). Full
  analysis and bounds:
  [mcp23s17-vdd-and-ttl-thresholds.md](../pcb-v2/doc/mcp23s17-vdd-and-ttl-thresholds.md)
  (ECO **E5**; v2 only, no rework path on existing boards).

- [ ] **Fixed 220 k pull-down resistor on all 72 edge fingers** —
  groundwork for high-Z detection (`Z` pin class,
  [../../module_tests/format/format.md](../../../module_tests/format/format.md)). Mounting candidate:
  from each jumper-farm pin (module side, AX1/AX2/BX1/BX2) to the ground
  plane, so pulled jumpers still isolate the expander.

  Sizing for the internal-pull-up double read (MCP at 5 V: V_IL ≤ 1.0 V,
  V_IH ≥ 2.25 V; R_PU 100 k typ, ≤ 150 k assumed worst):

  | Constraint | Condition | Bound |
  |---|---|---|
  | high-Z reads 1, pull-up on | 5 V · R_d/(R_PU+R_d) ≥ 2.25 V | R_d ≥ 0.82 R_PU → ≥ 123 k |
  | high-Z reads 0, pull-up off | R_d · I_leak ≤ 1.0 V, budget 3 µA (MCP ±1 µA + DUT ~2 µA) | R_d ≤ 330 k |

  Window 123–330 k → **220 k** (E12 middle): high-Z reads ≥ 2.97 V with
  pull-up on even at R_PU = 150 k, tolerates 4.5 µA leakage with pull-up
  off. `P` reads survive (OC released ≥ 2.97 V → still 1); normal operation
  unaffected (23 µA load on a driven-high output).

  Caveats:
  - **Best-effort detection only**: a healthy tri-state pin may leak up to
    spec I_OZ = 20–40 µA → reads as "driven" → false fail of `Z` checks.
    Against spec-worst leakage no window exists with 100 k pull-ups
    (needs ≤ 48 k vs. ≥ 123 k); reliable detection needs the FCT26 pin cell
    (stiff pull-down + switched 1–4.7 k pull-up,
    [../../fct26-concept/physical-design.md](../../fct26-concept/physical-design.md) § 4.1) —
    the two pull-down values are **not** interchangeable.
  - Settle 220 k × ~100 pF ≈ 22 µs → firmware must wait ≥ ~100 µs after
    toggling GPPU before reading; needs a firmware-* firmware line with the
    double-read sequence (firmware-vince has none).

## RPi 0W conversion mods

See [../rpi-cable/README.md](../rpi-cable/README.md) for the cable build.
Board-side changes:

- **IC6:** remove the 74LS06, insert a jumper block — 14-pin socket with
  jumpers 1-2, 3-4, 5-6, 8-9, 10-11, 12-13 (pins 7, 14 empty). The KiCad
  rework replaces IC6 with 2:3 MISO dividers ([eco.md](eco.md) E4).
  [Photo](https://so-much-stuff.com/pdp8/repair/fc-tester/IMG_20191216_163800413.jpg).
- **PC1:** 2x13 IDC pin header on the **solder side** ("PC1flipped" —
  even and odd pins exchanged, see
  [../rpi-cable/README.md](../rpi-cable/README.md)); flush-trim the
  IC6 socket pins nearest the header.
- **Power:** the inrush parts R1 + C1 sit on the **cable adapter PCB** —
  values and power direction in
  [../rpi-cable/README.md](../rpi-cable/README.md).
- **Pilot-LED resistors (JH, ECO E16):** R12 = 470 Ω replaces the
  R12 ∥ R13 pair (R13 position empty), R14 = 100 Ω instead of 300 Ω —
  brighter green `PWR` LED; details and currents in [eco.md](eco.md) E16.
- **POWER0 (JH, ECO E17):** 6-pole screw terminal Reichelt AKL 059-06 in
  place of the MTA-156 header (pins 1–2 GND, 3 +5 V) — [eco.md](eco.md) E17.

## Continuity check: PC1

Verified 2026-10-24 with a continuity tester, all 26 PC1 pads vs. the
KiCad netlist (dump with `python pc1_nets.py [REF]` in this folder):

| PC1 pad | Net | Beeps at |
|---|---|---|
| 1, 2, 5, 7 | — | nothing |
| 3 / 26 / 24 / 20 / 22 | SO-AN / BN / CN / DN / EN | IC6 pin 2 / 4 / 6 / 8 / 10 |
| 4 | RESET-N | IC1..IC5 pins 15–18 |
| 6 | CS-N | IC1..IC5 pin 11 |
| 8 | CLK | IC1..IC5 pin 12 |
| 10 / 12 / 14 / 16 / 18 | SI-A / B / C / D / E | IC1 / IC2 / IC3 / IC4 / IC5 pin 13 |
| 9, 11, 13, 15, 17, 19, 21, 23, 25 | GND | IC6 pin 7, GND post |

Pad numbers are the PCB pad numbers (square pad = 1), not ribbon-cable
pin numbers — see the mirroring note above.

## Tools / consumables

Soldering iron, (preferably leaded) rosin-core solder, vice or press for
IDC crimping, small screwdriver, flush cutter, hobby knife, thin wire for
fix #3, 26-way ribbon cable.
