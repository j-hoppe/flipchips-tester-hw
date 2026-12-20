<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-25; change history: git. -->

# Lamp-row projects — plug-on LED rows for the Stearns v2 lamp headers

Tracking file of the original KiCad projects **`lamp_rows`** (1×20, for
`AL1`/`AL2`/`BL1`/`BL2`) and **`lamp_rows_probe`** (1×6, for `PL1`), plus the
revised parallel projects **`lamp_rows_v2_flipchip`** and
**`lamp_rows_v2_flipchip_probe`**. All live next to `Stearns-v2` in this
directory. They are the "pluggable lamp
boards" of ECOs E12 and E14 ([circuits.md](circuits.md) § Probe headers and
lamp headers); this file owns the lamp-board *design* (part
choice, dimensioning, geometry, fabrication) and its status.

All four projects are **generated** by [tools/gen_lamp_rows.py](../tools/gen_lamp_rows.py)
(run with KiCad's `python.exe`, see its docstring): schematic, fully placed
and routed board, project file — and the script verifies its output with
`kicad-cli` ERC, DRC (incl. schematic parity) and a pad-level netlist
comparison. Do not hand-edit the KiCad files; change the generator.

## 1. What a lamp board does

**Binding spec (JH, 2026-11-25): a lamp shines when a positive voltage is
applied to its header pin — ON = logic HIGH — and every lamp returns to the
common `GND` pin of the header.** One LED per header pin, chain per channel

```
header pin ──► LED (KT-0603R) anode … cathode ──► R 6.8 kΩ ──► GND (pin 20 / pin 6)
```

On the original projects, the **signal source powers its own lamp** — the MCP23S17 expander output or
the module's TTL output behind a closed breaker jumper. No buffers, no
pull-ups, no supply current except the pilot lamp: pin 1 `VDD` feeds the same
chain once (D1/R1), so a lit pilot says "board plugged, seated, `VDD` up".
Unplugged, the tester's nets are untouched (E12: removable by design).

### V2 prototype pair (added 2026-12-06)

The original `lamp_rows` projects remain unchanged. The two new projects are
separate prototypes with the same connector, pinout and geometry:

- `lamp_rows_v2_flipchip`: 1×20, 18 signal LEDs plus the VDD pilot.
- `lamp_rows_v2_flipchip_probe`: 1×6, four probe LEDs plus the VDD pilot.

The signal LEDs are red with 15 kΩ series resistors; the VDD pilot is yellow
with an 8.2 kΩ series resistor. Each signal net (not the VDD pilot) also gets
a 4.7 kΩ 1% 0402 pull-up to VDD. JH's
2026-12-06 revision: the board is **a display with a defined electrical load
on flip-chip outputs**, not a display that leaves circuit behaviour unchanged.
The external pull-up is an alternative to the MCP's approximately 100 kΩ
internal pull-up, not electrically equivalent to it. If the internal pull-up
is enabled too, it is in parallel. Unplugging the board removes both the LED
load and its pull-up. A floating channel is pulled HIGH and may light its LED;
it is not a distinct indication of an actively driven HIGH.

The intended undriven HIGH depends on KT-0603R Vf staying at or above 1.2 V
at low current and on the leakage budget in § 3. The datasheet specifies Vf
only at 20 mA, so this is an engineering assumption to verify on prototypes,
not a datasheet guarantee. Other connected circuits can add leakage or loading.

**Power-finger caveat:** JH chose pull-ups on all signal positions, including
those strapped to GND or VPP on the main board. Each GND position draws about
0.77 mA at VDD = 3.6 V. When VPP is off and held at 0 V, each VPP position
can feed about 0.77 mA from VDD into that switched rail; it may back-power
the UUT. If VPP exceeds VDD, current also flows from VPP to VDD through
these resistors. Check power sequencing, rail voltages and permitted loads;
unplug the lamp boards when these effects are unacceptable.

### Why source (to `GND`), not sink (from `VDD`) — spec'd 2026-11-25 (JH)

The alternative "LED from `VDD` to the pin, lit = LOW" was examined and
rejected; the spec above excludes it anyway:

- it would pull every one of the 72 `J` nets toward `VDD − V_f ≈ 2 V` while
  the expander channel is an input and the jumper open — the undefined band;
- with UUT power off and jumpers closed it would push ≈ 0.3 mA into every
  unpowered module input through the input protection diodes;
- its current and meaning would follow the adjustable `VDD` (E5: 2.5–4 V).

Sourcing 0.27 mA from a TTL output is far inside the −400 µA I_OH guarantee
(≈ 7 standard TTL input loads at HIGH); the MCP23S17 sources that with a
drop of a few tens of mV.

## 2. Original-project parts (JLCPCB, verified 2026-11-25)

| Ref | Part | JLCPCB # | Class | KiCad symbol / footprint |
|---|---|---|---|---|
| D1–D19 | **KT-0603R**, Hubei KENTO — red 615–630 nm, water-clear 0603, 120°, **Iv 145–300 mcd @ 20 mA**, V_f 1.8–2.4 V @ 20 mA | **C2286** | basic | `Device:LED` / `LED_SMD:LED_0603_1608Metric` |
| R1–R19 | **6.8 kΩ 1 % 0402**, UNI-ROYAL 0402WGF6801TCE | **C25917** | *extended* (≈ $3 loading fee once per order) | `Device:R` / `Resistor_SMD:R_0402_1005Metric` |
| J1 | female header 1×20 (1×6) 2.54 mm, THT, **on the back** | — (pick at order time if JLC solders it) | THT | `Connector:Conn_01x20_Socket` / `Connector_PinSocket_2.54mm:PinSocket_1x20_P2.54mm_Vertical` |

The LCSC numbers are in the `LCSC` field of every symbol and footprint
(`kicad-cli sch export bom --fields "Reference,Value,Footprint,LCSC,MPN"`).
Drop-in **basic** alternatives if the extended fee matters: 10 kΩ 0402
C25744 (0.19 mA, ≈ 1 mcd), 5.1 kΩ 0402 C25905 (0.37 mA). Green basic LEDs
(V_f ≈ 3.3 V) are out — no headroom at a 3.4 V TTL high; red/orange AlInGaP
with V_f ≈ 1.7 V at these currents is the only family that works down to
the 2.4 V TTL worst case and the 2.5 V `VDD` setting.

### V2 prototype parts

| Ref | Part | KiCad footprint | Ordering note |
|---|---|---|---|
| D1 | Yellow KT-0603Y, Hubei KENTO, [C2287](https://jlcpcb.com/partdetail/HubeiKENTOElec-KT_0603Y/C2287) | 0603 | JLCPCB extended; confirm stock and polarity before ordering |
| D2–D19 / D2–D5 | Red KT-0603R, Hubei KENTO, LCSC C2286 | 0603 | unchanged |
| R1 | 8.2 kΩ 1% UNI-ROYAL 0402WGF8201TCE, [C25924](https://jlcpcb.com/partdetail/UniroyalElec-0402WGF8201TCE/C25924) | 0402 | JLCPCB extended; confirm stock before ordering |
| R2–R19 / R2–R5 | 15 kΩ 1% UNI-ROYAL 0402WGF1502TCE, [C25756](https://jlcpcb.com/partdetail/UniroyalElec-0402WGF1502TCE/C25756) | 0402 | JLCPCB basic; confirm stock before ordering |
| RPU2–RPU19 / RPU2–RPU5 | 4.7 kΩ 1% UNI-ROYAL 0402WGF4701TCE, [C25900](https://jlcpcb.com/partdetail/UniroyalElec-0402WGF4701TCE/C25900) | 0402 | JLCPCB basic; confirm stock before ordering |

JLCPCB Economic PCBA's published minimum package is 0402. Part identities
and classifications were checked 2026-12-06 / 2026-12-07; live stock was
not verified and must be checked before ordering.

## 3. Dimensioning: as faint as still clearly visible

### Current per lamp (R = 6.8 kΩ, V_f ≈ 1.7 V at 0.1–0.5 mA)

| Source | V_high | I_LED | Iv (5–10 mcd/mA¹) |
|---|---|---|---|
| MCP23S17 output high, `VDD` 3.6 V | ≈ 3.55 V | **0.27 mA** | 1.4–2.7 mcd |
| TTL output high, typical lightly loaded | ≈ 3.4 V | 0.25 mA | 1.2–2.5 mcd |
| TTL output high, **worst-case spec** | 2.4 V | 0.10 mA | 0.5–1.0 mcd |
| expander high at `VDD` = 2.5 V (E5 external) | ≈ 2.45 V | 0.11 mA | 0.55–1.1 mcd |
| `VPP` power fingers `AA2`/`BA2` | 5.0 V | 0.48 mA | 2.4–4.8 mcd (brighter — doubles as UUT-power pilot) |

¹ KT-0603R min/max bin 145–300 mcd at 20 mA = 7.25–15 mcd/mA, derated ×0.7
for the lower efficiency of AlInGaP below 1 mA.

Budget: 72 lamps × 0.27 mA ≈ **19 mA worst case**, drawn from the signal
sources, ≈ 4.3 mA per expander (16 channels), ≈ 2 mA per port — negligible
against the MCP23S17's 125 mA/port. Resistor dissipation ≤ 1.6 mW.

### V2 series resistor calculation for 4.7 kΩ pull-up

At VDD = 4.0 V, MCP23S17 VIH(min) = 0.8·VDD = 3.2 V. At the +1%
pull-up limit of 4.747 kΩ the current available at that threshold is
0.8 V / 4.747 kΩ = 168.5 µA. Reserving 1 µA for MCP input leakage and
assuming LED Vf ≥ 1.2 V gives Rseries(actual) ≥ 2.0 V / 167.5 µA =
11.94 kΩ, or **12.06 kΩ nominal** with 1% series-resistor tolerance.
The next E24 value, 13 kΩ, would meet this model, but JH chose to retain
**15 kΩ**. At the respective worst resistor limits, the constant-Vf model
gives a floating input of **3.318 V**, about 118 mV above VIH at 4.0 V.

This is not a guaranteed HIGH: the 1.2 V low-current Vf floor is not
specified by the LED datasheet, and the 1 µA allowance covers only the MCP
input, not a connected UUT. Check the actual undriven input voltage over
the intended VDD and temperature range and with connected loads on the
first assembled boards before relying on it. At 4.0 V a driven LOW must
sink up to 4.0 V / (4.7 kΩ × 0.99) ≈ **0.86 mA per channel**, plus any
other loads; the load varies with voltage and is not a constant current.

### V2 yellow VDD pilot brightness

The [yellow LED datasheet](https://datasheet.lcsc.com/datasheet/pdf/ba7b73648918210433b88ee1f2fd7ebf.pdf?productCode=C2287)
specifies 70–175 mcd at 20 mA; the
[red datasheet](https://datasheet.lcsc.com/datasheet/pdf/011ec3e8cb1e825f6961d29bc4db4c7a.pdf?productCode=C2286)
specifies 145–300 mcd at 20 mA. Both specify a 120° viewing angle.
Using the midpoints as estimates, equal low-current voltage drops, and
intensity proportional to current, the yellow series resistance is
15 kΩ × 122.5 / 222.5 ≈ 8.26 kΩ; choose **8.2 kΩ**. At VDD = 3.6 V
and an assumed 1.7 V low-current Vf, this gives ≈ 0.23 mA for yellow
versus ≈ 0.13 mA for a red signal driven to VDD.

This is a provisional brightness match, not a guarantee: the catalog ranges
are bins, not typical values, the LEDs' low-current Vf and efficiency are
not specified by these figures, signal HIGH can be below VDD, and perceived
brightness differs by color and viewing conditions. Compare assembled
prototypes visually at the intended supply and adjust R1 if necessary.

### Visibility at office light (why ≈ 1 mcd is the target)

- Office illuminance 500 lx (EN 12464-1 desk level); background luminance
  L = ρ·E/π: green solder mask (ρ ≈ 0.25) ≈ **40 cd/m²**, white silkscreen
  (ρ ≈ 0.7) ≈ 110 cd/m².
- A 0603 LED radiates from ≈ 0.5 mm² (die + reflector): L_LED = Iv / A.
  **0.1 mcd → 200 cd/m²** (contrast 2–5 against mask/silk — dim, glints of
  the clear lens compete), **0.3 mcd → 600 cd/m²** (contrast 6–15, clearly
  "on"), **1 mcd → 2000 cd/m²** (unmistakable, still ≥ 10× background in a
  1000 lx daylit office).
- Threshold for "clearly lit" ≈ 0.3 mcd ≈ **60 µA** with this LED; the
  chosen 6.8 kΩ gives 4–8× that in the normal case and 2–3× in the TTL
  worst case / 2.5 V `VDD` case. 10 kΩ would still work (JH's call on
  2026-11-25: 6.8 kΩ); 22 kΩ would drop the worst cases below threshold.

## 4. Geometry and mechanics

```
    farm-side edge (toward the module connector)
 y 0.0  ┌──────────────────────────────────────────────┐
 y 1.4  │  V  U  T  S  R  P  N  M  L  K  J  H  F  E  D  C  B  A      finger letters 1.5 mm
 y 2.85 │GND                                              VDD     end labels 0.8 mm
 y 4.3  │  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o  o   socket pads (body on the back)
 y 6.6  │  ▯  ▯  ▯ …                                               LED 0603, upright, anode up
 y 8.6  │  ▭  ▭  ▭ …                                               R 0402
 y 9.45 │  ═══════════════════════════════════════════   GND rail
 y 10.16└──────────────────────────────────────────────┘
    probe-side edge (toward the operator)            pin 20 ◄── … ──► pin 1
```

- **Board** 53.34 × 10.16 mm (`lamp_rows`), 17.78 × 10.16 mm
  (`lamp_rows_probe`); 2 layers, 1.6 mm. The width is set by JLCPCB's
  **10 × 10 mm minimum** for economic assembly, not by the circuit.
- **Pin 1 at the right end** — as on the v2 headers, whose pin 1 is at
  x ≈ 160 mm (A side) / 94 mm (B side) and whose pins run toward −x. One
  board fits all four rows; the letters A…V are the finger *letters*, the
  row (A1/A2/B1/B2) is read from the main board.
- **Flat, LEDs up**: the socket on the back mates with the 1×20 male header;
  board underside ≈ 11 mm above the main PCB (2.5 mm header insulator +
  8.5 mm socket), LED tops ≈ 13 mm. That clears the jumper caps of the farm
  (≈ 9 mm). This supersedes the "lamp boards vertically / edge-wise" hedge
  of [doc.md](doc.md) Q1 — flat boards fit without touching the outline.
- **Clearances on the v2 board as placed 2026-11-25** (socket row 4.3 mm
  from the farm-side edge): `AL2`/`BL2` at y ≈ 80 → farm-side edge 1.5 mm
  from the `AX2`/`BX2` header insulator, probe-side edge 4.4 mm from the
  `AP1`/`BP1` pins (grabbers fit); `AL1`/`BL1` at y ≈ 104 → 2.0 mm to the
  farm insulator, nothing but the flat solder jumpers on the probe side.
  Suggestion for the layout (doc.md Q8): move `AL2`/`BL2` ≈ 1 mm *away*
  from the farm (toward `AP1`/`BP1`) to balance 2.5 / 3.4 mm.
- At 2.54 mm pitch an 0603 courtyard (2.96 mm) does not fit sideways: LEDs
  stand along y; an 0603 resistor would push the width beyond 10.16 mm or
  need a trace squeezed between socket pads per channel — hence **0402**
  (JH 2026-11-25: no hand soldering intended, JLCPCB assembles).
- Silkscreen: letters/`VDD`/`GND` on the top (farm-side band), `1` and
  `20`/`6` plus the name/copyright on the back (readable while plugging).
  The v2 prototypes also say `4.7K pullup` on the back between the pin
  numbers; the front has no clear space without crowding the channel labels.
  References are on `F.Fab` (no room on silk; the CPL carries them).

## 5. Fabrication at JLCPCB

| Item | Economic PCBA (default) | Standard PCBA |
|---|---|---|
| PCB | 2 layers, 1.6 mm, 5 pcs (minimum; 4 needed + 1 spare), lead-free HASL, green | same |
| SMT, original | top side only: 19 × C2286 + 19 × C25917 (extended-part fee once) | same |
| SMT, v2 prototype | per board: 1 × C2287 + 1 × C25924; plus 18 × C2286 + 18 × C25756 + 18 × C25900 (20-pin), or 4 × each of those three (probe) | same; verify current stock and extended-part fees |
| Socket J1 (THT, back side) | **hand-soldered** (20 joints per board) — Economic places on one side only | placed by JLC, but minimum board/panel 70 × 70 mm → rail panel ("Panel by JLCPCB" with edge rails), higher setup |
| LED polarity | KiCad: pad 1 = cathode (probe-side pad), anode toward the socket row. **Check the rotation of C2286 and C2287 in JLC's DFM preview** — JLC's library orientation often differs from KiCad's by 180°; fix with the rotation offset in the CPL, not on the board | same |

Export (from the project directory, KiCad 10):

```
kicad-cli pcb export gerbers --output fab/ lamp_rows.kicad_pcb
kicad-cli pcb export drill   --output fab/ lamp_rows.kicad_pcb
kicad-cli pcb export pos --format csv --units mm --side front --use-drill-file-origin lamp_rows.kicad_pcb
kicad-cli sch export bom --fields "Reference,Value,Footprint,LCSC,MPN,Manufacturer" --group-by Value lamp_rows.kicad_sch
```

(JLC's CPL wants the columns `Designator, Mid X, Mid Y, Layer, Rotation`;
rename the KiCad header or use the Fabrication Toolkit plugin.) The two
projects are two separate orders or one order with "different designs" —
JLC charges extra for the latter.

## 6. Status

- **2026-11-25** — Decisions (JH, via the design questions of this
  session): lit = HIGH / source to `GND` (confirms E12); **R = 6.8 kΩ**,
  0402, JLC solders; LED KT-0603R C2286; flat board with socket on the back;
  both boards now, as the two projects `lamp_rows` and `lamp_rows_probe`
  directly in `pcb-v2/` (prefix `lamp_rows`); pilot LED on pin 1; LLM label
  `Claude Fable 5.1`. Generator written; both projects generated and
  verified: **ERC 0, DRC 0 (0 unconnected, 0 parity findings), netlists
  identical schematic ↔ board (39 resp. 11 nets)**. the E12/E14 specs and
  doc.md updated the same day. Not yet done: fabrication exports and the
  JLC order (§ 5), real-world brightness check of the first batch.
- **2026-12-06, initial revision** — Added `lamp_rows_v2_flipchip` and
  `lamp_rows_v2_flipchip_probe` as separate generated prototypes: 15 kΩ
  series resistors and 5.76 kΩ VDD pull-ups on signal nets. The pull-up
  calculation assumes low-current LED Vf ≥ 1.2 V. Both generated projects
  pass ERC 0, DRC 0 (including schematic parity), and pad-level netlist
  comparison (39 and 11 nets respectively). Low-current Vf validation on
  assembled hardware and exact LCSC order codes remain pending.
- **2026-12-06, revised** — JH selected 4.7 kΩ pull-ups on all signal
  positions and retained 15 kΩ series resistors. C25900 / C25756 are
  identified for JLCPCB. Both regenerated projects pass ERC 0, DRC 0
  (including schematic parity), and pad-level netlist comparison (39 and 11
  nets); the resistor values, order codes and pull-up connections were
  checked. Stock, low-current Vf and the power-rail interaction remain to
  be checked before ordering and use.
- **2026-12-07** — The v2 prototypes' VDD pilot changed to yellow C2287
  with 8.2 kΩ C25924; signal parts remain unchanged. Both regenerated
  projects pass ERC and DRC with zero findings, including schematic parity
  and pad-level netlist comparison (39 and 11 nets). The brightness match
  and stock remain to be checked as described above.

## 7. Open questions

| # | Question | Proposal |
|---|---|---|
| L1 | Socket soldered by hand or by JLCPCB (Standard PCBA + rail panel)? | decide at order time; design is identical |
| L2 | 6.8 kΩ is an extended part at JLC (C25917) — accept the fee or switch to a basic value (10 kΩ C25744 ≈ 1 mcd)? | accept; swap the value in `gen_lamp_rows.py` `RES` if not |
| L3 | Brightness verdict on the first boards (lit `VPP` lamp vs. ordinary channels, visibility at the bench) — may change R for a v1.1 | after the first batch |
