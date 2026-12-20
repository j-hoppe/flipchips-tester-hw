<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git. -->

# RPi <-> Tester Cable

Adapter between the Raspberry Pi 0W GPIO header and the Stearns tester's
former LPT connector (PC1, 2x13). Based on Vincent Slyngstad's RasPi 0W
variant: <https://so-much-stuff.com/pdp8/repair/fc-tester/pi-tester.php>

The software bit-bangs the former LPT signals on GPIO pins, so the cable is
a plain 1:1 signal mapping — no electronics except the power parts R1/C1
on the cable adapter PCB (see Build).
Applies to the **v1.x boards**; the planned v2 re-layout replaces PC1
with a direct RPi 2×20 header and moves R1/C1 onto the board
([../pcb/eco.md](../pcb/eco.md) E10), making this adapter chain obsolete
there.

## Files

| File | Content |
|---|---|
| [kicad/](kicad/) | **KiCad schematic/board of the cable adapter — the authoritative pin mapping doc** |
| [bom.ods](bom.ods) | parts list (own, working copy) |
| [photos/](photos/) | Vince's build photos (see below) |

Vince's originals (raspi.pdf pin mapping, Eagle board, Warren's
`tester_wiring.txt`) are mirrored in
[../rpi-cable.mirror/](../rpi-cable.mirror/).

Ground truth for the GPIO assignments is the code:
[../firmware-vince/dos.c](../firmware-vince/dos.c) (LPT port emulation) and
[../firmware-vince/tester.c](../firmware-vince/tester.c).

## Build

Signal flow from the tester's LPT header to the RPi Zero:

- LPT header **PC1** needs +5V power to feed the RPi; wires PC1.1 and
  PC1.2 are used for power.
- Inrush limit resistor **R1** sits on the cable adapter PCB (with
  C1 = 220 µF): **R1 = 0 Ω on all JH builds, in both power directions**
  (settled 2026-11-13). Vince's legacy variant used 1 Ω when the RPi
  powered the tester.
- **Power direction depends on the machine** (per-machine docs in
  [../../rpi/](../../rpi/README.md)): the production unit
  [`flipchiptester`](../../rpi/flipchiptester/doc.md) (Zero W in the
  tester case) is powered at the board's MTA `POWER` connector and feeds
  the Pi through this cable — "RPi is powered by the tester, not the
  other way round", the direction this readme was written for; the
  development setup [`flipchiptestgen`](../../rpi/flipchiptestgen/doc.md)
  (RPi 4) runs the reverse — its USB-C PSU feeds Pi + board + UUT through
  the same wires, current budget checked with a USB-C inline meter (its
  doc "Power"). *(Rewritten 2026-11-13; the original note "it is not
  clear whether M-modules under test can be powered from an RPi supply"
  is answered by the `flipchiptestgen` measurement.)*
- A **2x13 IDC pin header** on the tester PCB's **SOLDER side** gives
  the PC1 signal layout with even and odd pins exchanged — call it
  **"PC1flipped"** (soldering details in
  [../pcb/assembly.md](../pcb/assembly.md)).
- A **26-pin cable** with crimped sockets on both ends runs from
  PC1flipped to the cable-rpi PCB.
- The cable-rpi PCB has a **2x13 male header** for the cable.
- The cable-rpi PCB has an **angled 2x20 socket** on the other side, to
  plug into the RPi Zero GPIO header.
- **Note:** in Vince's design, RPi GPIO16, 17 and 18 were wired to the
  cable, ending on **GND** at the tester's PC1 (reason unknown — spare
  wires on the cable?). These GPIO connections are **removed from the
  schematic**; the three wires are plain GND now, the RPi pins n.c.

## Photos

| Photo | Shows |
|---|---|
| [20180920_110459.jpg](photos/20180920_110459.jpg) | Finished Pi adapter cable |
| [IMG_20191216_164412475.jpg](photos/IMG_20191216_164412475.jpg) | Cable connected to the tester (header angle) |
| [IMG_20191216_163800413.jpg](photos/IMG_20191216_163800413.jpg) | IC6 jumper block |
| [IMG_20191216_163905887.jpg](photos/IMG_20191216_163905887.jpg) | Flush-trimmed IC6 socket pins |
| [IMG_20191216_163840396.jpg](photos/IMG_20191216_163840396.jpg) | Inrush limiter parts |
| [20181130_154030.jpg](photos/20181130_154030.jpg) | Assembled Pi tester |

## Parts

- 2x13 and 2x20 IDC shrouds — Adafruit [#3144](https://www.adafruit.com/product/3144)
- Pre-crimped jumper cable — Adafruit [#1951](https://www.adafruit.com/product/1951)
- 2x13 and 2x20 right-angle pin headers
- Pi 0W starter kit (PSU + cables) — Adafruit [#3410](https://www.adafruit.com/product/3410)
- Inrush limiter on the cable adapter PCB: R1 (0 Ω or 1 Ω, see Build) +
  C1 220 µF

## Verified signal chain

Verified end-to-end from software to tester silicon
(sources: [../firmware-vince/dos.c](../firmware-vince/dos.c), kicad/rpi-cable.kicad_pcb,
[../pcb/Stearns.kicad_pcb](../pcb/Stearns.kicad_pcb)).

Software: `tester.c` does LPT-style `_outp`/`_inp`; `dos.c` maps the LPT
**data** byte D0–D7 to **GPIO 8–15** (outputs) and the LPT **status**
byte S0–S7 to **GPIO 16–23** (inputs, pull-ups). `test.c` is only the
bcm2835 library smoke test. On the tester, all five MCP23S17 share
CS-N (pin 11), CLK (pin 12) and RESET-N (pins 15–18: A0/A1/A2 tied to
RESET-N, so all chips are address 0); each chip has its own SI (pin 13)
and SO (pin 14). The SO readback runs through one IC6 gate per chip
(74LS06 removed, jumpered in→out; `dos.c` `lp_invert` compensates).

| Signal | LPT bit | RPi physical pin | RPi GPIO number | 2x13 cable pin | PC1 pin | Tester endpoint |
|---|---|---|---|---|---|---|
| RESET-N | D0 | 24 | 8 | 3 | 4 | IC1–IC5 pins 15–18 |
| CS-N | D1 | 21 | 9 | 5 | 6 | IC1–IC5 pin 11 |
| CLK (SCK) | D2 | 19 | 10 | 7 | 8 | IC1–IC5 pin 12 |
| SI-A | D3 | 23 | 11 | 9 | 10 | IC1 pin 13 |
| SI-B | D4 | 32 | 12 | 11 | 12 | IC2 pin 13 |
| SI-C | D5 | 33 | 13 | 13 | 14 | IC3 pin 13 |
| SI-D | D6 | 8 | 14 | 15 | 16 | IC4 pin 13 |
| SI-E | D7 | 10 | 15 | 17 | 18 | IC5 pin 13 |
| SO-AN | S3 | 35 | 19 | 4 | 3 | IC6 2←1 ← IC1 pin 14 (SO-A) |
| SO-BN | S4 | 38 | 20 | 25 | 26 | IC6 4←3 ← IC2 pin 14 (SO-B) |
| SO-CN | S5 | 40 | 21 | 23 | 24 | IC6 6←5 ← IC3 pin 14 (SO-C) |
| SO-DN | S6 | 15 | 22 | 19 | 20 | IC6 8←9 ← IC4 pin 14 (SO-D) |
| SO-EN | S7 | 16 | 23 | 21 | 22 | IC6 10←11 ← IC5 pin 14 (SO-E) |
| +5V_LPT | — | 2 (5V) | — | 2 | 1 | **n.c. on Stearns PCB** — needs mod wire to VCC |
| GND | — | 14, 34, 39 | — | 20, 16, 24 | 19, 15, 23 | ground plane |
| GND (ex-GPIO16/17/18, RPi side n.c.) | — | — | — | 22, 14, 18 | 21, 13, 17 | ground plane |

Chain per row: GPIO → Pi J8 pin → cable-rpi PCB (JRPI1 2x20 socket →
2x13 male) → 26-wire cable 1:1 → PC1flipped (odd/even swap) → PC1 →
tester net. All rows cross-check against `swizzle.csv` and
`tester_wiring.txt` (both in [../rpi-cable.mirror/](../rpi-cable.mirror/)). Notes:

- **PC1 pins 1 and 2 are unconnected on the Stearns board** — the +5V
  power path only exists after adding the wire/limiter parts near PC1.
- IC6 gate 6 (pins 12/13) is unused — a spare jumper position.
- MCP23S17 pins 19/20 (INTA/INTB) are n.c.; pin 9 = VDD (≈3.6 V),
  pin 10 = GND.

