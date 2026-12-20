<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-08; change history: git. -->

# MCP23S17 VDD vs. TTL and RPi thresholds — the VDD compromise

The tester's five MCP23S17 expanders share a `VDD` rail, which sets
*every* logic level of the tester at once: the stimulus levels driven into
the UUT, the read thresholds applied to UUT outputs, and the SPI levels
toward the Raspberry Pi. No single VDD value is optimal for all of them —
this file derives the bounds, quantifies the compromise, corrects the
current D1/D2 diode solution and specifies the fix (E5: jumper to break
VDD from the diodes + header for an external supply — settable VDD for
bench runs, revised 2026-11-24 from the earlier trimmable-LDO idea).

Board: [circuits.md](circuits.md) § Power and § MISO path.
Related ECO: E1 (VPP-sense clamp) — [circuits.md](circuits.md) § Changes against the v1 board.

## The three parties and their specs

All values verified against the primary sources (listed at the end).

### UUT side: TTL (74xx standard / 74H / 74LS, as on M-series modules)

| Parameter | 74xx std | 74LS | Meaning for the tester |
|---|---|---|---|
| VIH min | 2.0 V | 2.0 V | stimulus high must exceed this |
| VIL max | 0.8 V | 0.8 V | stimulus low must stay below this |
| VOH min | 2.4 V @ −400 µA | 2.7 V @ −400 µA | worst *legal* high the tester must accept |
| VOH unloaded, typ | ≈ 3.4–3.6 V | ≈ 3.4 V | what the tester actually sees (CMOS input ≈ no load) |
| VOL max | 0.4 V @ 16 mA | 0.5 V @ 8 mA | worst legal low the tester must accept |
| IIL (input low current) | −1.6 mA (74H: −2 mA) | −0.4 mA | tester output must *sink* this per driven-low input |
| IIH (input high current) | 40 µA | 20 µA | tester output sources this per driven-high input |

Note: 2.0 V is the *guaranteed* VIH band edge; the actual switching point
of a TTL input is ≈ 1.3–1.4 V. Driving 2.4 V therefore tests spec
compliance, not the physical threshold.

### Tester side: MCP23S17 (Microchip DS20001952, Table 1-1 / abs max)

| Parameter | Value | At VDD = 3.3 V | At VDD = 3.6 V (board as-is) |
|---|---|---|---|
| Operating VDD | 1.8–5.5 V | ✔ | ✔ |
| GPIO VIH min (Schmitt trigger) | **0.8 · VDD** | 2.64 V | 2.88 V |
| GPIO VIL max (Schmitt trigger) | **0.2 · VDD** | 0.66 V | 0.72 V |
| GPIO VOL max | 0.6 V @ 8 mA (→ Ron ≈ 75 Ω) | ≈ 0.12 V @ 1.6 mA | same |
| GPIO VOH min | VDD − 0.7 @ −3 mA (→ Rout ≈ 230 Ω) | ≈ VDD @ 40 µA | same |
| Abs max, any pin | **−0.6 V … VDD + 0.6 V** | 3.9 V | 4.2 V |
| Abs max, clamp current | ±20 mA | | |
| Abs max, per pin sink/source | 25 mA | | |
| Abs max, VSS / VDD pin current | 150 mA / 125 mA per chip | | |
| IDD | 1 mA max @ 1 MHz SCK | | |

The datasheet calls the GPIO inputs Schmitt triggers but specifies **no
hysteresis value** — only the static 0.8/0.2 · VDD bands are guaranteed.
Design to those.

### Host side: Raspberry Pi GPIO (Zero W and Pi 4)

Both hosts use **3.3 V GPIO, not 5 V tolerant**. With the original IC6
jumper block of the v1 board, the Pi sees SO
directly, so a HIGH can reach VDD. With a divider, check the voltage at
the Pi pin against the [host-specific limits](#miso-divider).

## The constraint ledger — one VDD, ten requirements

The four TTL margin corners plus six constraints the corners alone miss
(#9/#10 added 2026-11-24, MISO levels rechecked 2026-12-16):

| # | Requirement | Formula | Bound on VDD | Pulls VDD… |
|---|---|---|---|---|
| 1 | stimulate UUT **high** at worst-legal TTL level (find weak VIH inputs) | VOH ≈ VDD ≈ 2.4–2.6 V | optimum ≈ **2.5 V** | down |
| 2 | stimulate UUT **low** | VOL ≈ 0.12 V @ 1.6 mA, VDD-independent | none | — |
| 3 | **read** UUT high: accept worst-legal TTL VOH 2.4 V | 0.8 · VDD ≤ 2.4 | **VDD ≤ 3.0 V** | down |
| 4 | **read** UUT low: reject ≥ worst-legal VOL 0.5 V (LS), with margin | 0.2 · VDD ≥ 0.5 + margin | **VDD ≥ 2.5 V**, ≥ 3.0 V for ≥ 0.1 V margin | up |
| 5 | abs max vs. real UUT highs (≈ 3.5 V unloaded) | VDD + 0.6 ≥ 3.5 | **VDD ≥ 2.9 V** | up |
| 6 | Pi MISO inputs (SO highs = VDD) — **v1.0 / jumper-block boards only** | VDD ≤ 3.3 | **VDD ≤ 3.3 V** | down |
| 6' | Pi MISO inputs **with a divider** | GPIO ≤ 3.3 V | At +5 V the fitted 3.3 kΩ shunt passes; the proposed 5.6 kΩ shunt does not. See [MISO divider](#miso-divider). | down |
| 7 | **Pi → expander** drive (3.3 V MOSI/CLK/CS/RESET vs. Schmitt VIH) — *unaffected by the MISO dividers* | 0.8 · VDD ≤ 3.2 − margin | VDD ≤ 3.6 V (≤ 4.1 V hard) | down |
| 8 | survive **+5 V-tied UUT pins** (OC pull-ups, LOADL posts, hard ties) | VDD + 0.6 ≥ 5.0 | **VDD ≥ 4.4 V — unsatisfiable** (collides with #3, #7); excluded by rule, see below | — |
| 9 | **Pi 3.3 V outputs vs. expander abs max** (MOSI/CLK/CS/RESET into pins rated VDD + 0.6) | VDD + 0.6 ≥ 3.3 | **VDD ≥ 2.7 V** | up |
| 10 | Pi reads SO HIGH through the divider | GPIO ≥ 1.6 V (Zero W) or 2.0 V (Pi 4) | Depends on shunt and SO drive; see [MISO divider](#miso-divider). | up |

Notes per row:

- **#1 vs. #3/#4/#5 is the core conflict** — the stimulus-stress optimum
  (≈ 2.5 V) lies *outside* the window where reading UUT outputs is in-spec.
  All 80 GPIO share one rail; stimulus and read levels cannot be set
  independently on this board.
- **#2**: the low side cannot be stress-tested at all — the NMOS sink gives
  ≈ 0.12 V regardless of VDD; emulating a worst-legal 0.4 V low would need
  series resistance per pin (FCT26 territory, not this board).
- **#3**: this is the asymmetry the whole file exists for — a 74xx output
  only *guarantees* 2.4 V, but at VDD = 3.3 V the expander demands
  **2.64 V**, at the as-built 3.6 V even **2.88 V**. The tester is stricter
  than the TTL spec: a legal-but-minimal driver would false-fail. In
  practice it works because unloaded TTL highs sit at 3.4–3.6 V — the
  strictness even helps to find genuinely weak outputs, but it must be a
  *known, calibrated* strictness, not a diode-drop accident.
- **#5**: covers *totem-pole* TTL highs only — they fit under the 3.9 V
  clamp at VDD = 3.3 V. Genuine +5 V sources are constraint **#8**.
- **#6/#7**: a divider reduces the voltage on the five SO lines only.
  It does not change **Pi → expander** drive (#7) or the input limit (#9).
- **#9** (added 2026-11-24): below VDD ≈ 2.7 V the Pi's 3.3 V highs on
  the four write lines exceed the expander's VDD + 0.6 V clamp; the Pi
  pads (≈ 37 Ω at 8 mA drive) then push ≈ 5 mA per pin into the VDD
  rail, which a bench supply on J2 cannot sink — VDD floats up to ≈ 2.7 V
  on its own. Practical floor for any VDD setting: **2.7 V**.
- **#10** can limit readback before #9 does. In particular, the fitted
  2.2 kΩ / 3.3 kΩ divider does not guarantee a Pi 4 HIGH anywhere in
  the 3.0–3.3 V UUT window. See the [MISO calculation](#miso-divider).

**UUT operating window: VDD = 3.0 … 3.3 V** (check #10 separately).

- **3.3 V** = recommended default: Pi-native levels, best read-low margin
  (0.66 V vs. 0.5 V), abs-max headroom 3.9 V, read-high threshold 2.64 V
  (deliberately stricter than TTL spec — document per test, see above).
- **3.0 V** = TTL-spec-exact read-high point (threshold exactly 2.4 V),
  at the cost of read-low margin (0.6 V vs. 0.5 V) and abs-max 3.6 V
  (unloaded TTL highs just touch it).
- **Below 3.0 V — stimulus-margin mode only**: setting ≈ 2.5–2.6 V
  drives worst-legal ≈ 2.5 V highs into the UUT, but *simultaneously*
  breaks rows #3–#5 (read-low margin → 0, UUT highs clamp through the
  TTL output impedance at ≈ 4 mA — under the ±20 mA rating but outside
  spec). Since test vectors interleave writes and reads, this is a
  deliberate, short, stimulus-focused special mode, never the default.

### Constraint #8: +5 V-capable UUT pins — excluded by rule, not by VDD

Tolerating a full +5 V input needs VDD ≥ 5.0 − 0.6 = **4.4 V**, which is
doubly out of reach: above the #7 ceiling (SPI writes fail), and at
4.4 V the read threshold 0.8 · VDD = 3.52 V would be blind to every TTL
high (#3). **No VDD choice protects against +5 V** — the protection must
come from elsewhere. The exposure at VDD = 3.3 V (clamp ≈ 3.9 V):

| +5 V source on a module finger | Source impedance | Clamp current | Verdict |
|---|---|---|---|
| OC output + on-module pull-up (e.g. 1 kΩ to +5 V) | ~1 kΩ | ≈ 1.1 mA | out of spec, tolerated in practice (same class as the E1 sense path) |
| output jumpered to **LOADL1** post (280 Ω → `VCC`) | 280 Ω | ≈ 4 mA | continuous, uncomfortably out of spec |
| output jumpered to **LOADL3** post (90 Ω → `VCC`) | 90 Ω | ≈ **12 mA** | close to the ±20 mA abs max |
| finger hard-tied to +5 V (the IC3.23-on-`VPP` class, ECO E1) | rail | unlimited | destructive / rail-lift |

Aggravating mechanism: all clamp current flows **into the VDD rail**, and
neither the diode chain nor an LDO can *sink* — the board's own ≈ 30 mA
consumption absorbs that much, beyond it VDD rises and every threshold
(0.8/0.2 · VDD) shifts. That is exactly the "supply dragged up" symptom
behind ECO E1.

Mitigations and their limits:

- **Series resistance per channel** collides with the same pins' *output*
  role: driving a standard-TTL input low requires
  VOL + IIL · R ≤ 0.8 V → R ≤ (0.8 − 0.12)/1.6 mA ≈ **425 Ω** absolute,
  ≈ 175 Ω with margin. At 175–330 Ω a 5 V source still pushes 3–6 mA of
  clamp current — reduced, not fixed.
- **External Schottky clamps to VDD** (e.g. BAT54 arrays) spare the
  chip's internal diode but divert the same current into the same
  unsinkable rail.
- The clean per-pin protection (stiff clamp, switchable drive) is the
  **FCT26 pin cell** (next-generation tester concept) —
  out of scope for this board.

**Rule for this board** (unchanged, now explicit): +5 V-capable pins are
excluded by *procedure* — the jumper-pull rule of
[circuits.md](circuits.md) § Module connector and jumper farm and the test files' explicit
"Disconnect" directives (extreme case: M040's "−15 V will kill tester
I/O pin") — with E1's 100 kΩ as the one hardwired instance.

## VDD rail current budget (correcting the 66 × 1.6 mA estimate)

The obvious estimate — "≈ 70 driven TTL inputs × IIL 1.6 mA ≈ 110 mA from
VDD" — **books the current on the wrong rail**. IIL flows *out of* the
UUT's input (sourced by the UUT's +5 V supply) *into* the expander pin and
leaves through the **VSS** pin to ground. It never touches VDD. It is
bounded by the sink ratings, not by the VDD regulator:

- per pin: 1.6 mA (74H: 2 mA) ≪ 25 mA abs max, VOL ≈ 0.12 V ✔
- per chip: worst case 16 × 1.6 = 25.6 mA ≪ 150 mA VSS abs max ✔

What the **VDD regulator** actually delivers:

| Consumer | Worst case |
|---|---|
| 5 × MCP23S17 IDD | 5 × 1 mA = 5 mA |
| sourcing driven-high UUT inputs (IIH) | ≤ 70 × 40 µA ≈ 3 mA |
| 4 software LEDs (IC5 GPB0–3, 300 Ω, Vf ≈ 2 V) | 4 × ≈ 4 mA ≈ 17 mA |
| green `PWR` LED on VDD | ≈ 5 mA |
| **Total** | **≈ 30 mA**, design for ≥ 50 mA |

A 100 mA regulator has ample headroom; the 150 mA figure from the original
estimate is a safe overbound but rests on the wrong mechanism.

## Influence of V2 lamp-row boards

The V2 lamp-row boards add a 4.7 kΩ pull-up from each signal net to the
MCP23S17 `VDD` rail ([lamp-row design](lamp_rows_doc.md)).
When a signal is driven above `VDD`, the pull-up carries current from that
output into `VDD`; below `VDD`, current flows the other way. Ignoring
resistor tolerance and output impedance:

`I = (Vsignal − VDD) / 4.7 kΩ` per connected signal.

At `VDD = 3.6 V`, a 3.6 V classic-TTL high gives no rail-injection current.
For a 4.4 V HC high, the difference is 0.8 V, so each pull-up injects
0.8 V / 4.7 kΩ = **0.170 mA**. With 30 such outputs simultaneously high,
the total is **5.1 mA**. This is the current available to raise the
rail, not a prediction of the resulting `VDD`: that depends on the rail
source's ability to sink current and the board load.

If the signal is instead tied directly to `VPP = 5 V`, use the actual
1.4 V difference: 1.4 V / 4.7 kΩ = **0.298 mA** per pull-up, or
**8.9 mA for 30**. The original lamp-row boards have no signal pull-ups;
this effect applies to the V2 boards with their pull-ups fitted.

## MISO divider

### MCP23S17 SO → Raspberry Pi GPIO: 2.2 kΩ / 5.6 kΩ

The **proposed** divider keeps the 2.2 kΩ series resistor and changes
the shunt from 3.3 kΩ (E4 as fitted) to 5.6 kΩ on each of the five MISO
lines. The nominal GPIO voltage is `5.6 / (2.2 + 5.6) × VSO ≈ 0.718 × VSO`.

```text
MCP SO ── 2.2 kΩ ──┬── Pi GPIO
                   │
                 5.6 kΩ
                   │
                  GND
```

| Pi GPIO input | LOW maximum (VIL) | HIGH minimum (VIH) | Design ceiling | Experimental ceiling |
|---|---:|---:|---:|---:|
| Zero W (BCM2835) | 0.9 V | 1.6 V | 3.3 V | 3.6 V |
| Pi 4 (BCM2711) | 0.8 V | 2.0 V | 3.3 V | 3.6 V |

The [Raspberry Pi voltage specifications](https://github.com/raspberrypi/documentation/blob/master/documentation/asciidoc/computers/raspberry-pi/gpio-on-raspberry-pi.adoc#voltage-specifications)
give the HIGH thresholds with hysteresis enabled. **3.6 V is an experimental
comparison limit, not a manufacturer rating for either Pi.**

**Calculated GPIO voltages, not bench measurements:**

| MCP output condition | Nominal | Zero W | Pi 4 |
|---|---:|---:|---:|
| LOW, SO = 0.6 V, all three supplies | 0.431 V | 0.489–0.528 V | 0.474–0.579 V |
| HIGH, VDD = 2.5 V | 1.795 V | 1.813–1.858 V | **1.801–1.888 V** |
| HIGH, VDD = 4.0 V | 2.872 V | 2.858–2.908 V | 2.849–2.922 V |
| HIGH, **accidental +5 V** | 3.590 V | **3.553–3.610 V** | **3.542–3.619 V** |

The HIGH rows assume SO reaches VDD. The LOW row uses 0.6 V as a test
case (Microchip D080), not a prediction of the loaded SO voltage. Nominal
values use the divider alone. The ranges include 1% resistors, the
firmware-enabled pull-up to 3.3 V and input
leakage (Zero W: 50–65 kΩ, ±5 µA; Pi 4: 33–73 kΩ, ±10 µA).

With an estimated 233 Ω MCP source resistance, the minimum HIGH at 2.5 V
falls to 1.764 V on the Zero W and 1.752 V on the Pi 4. The estimate
comes from 0.7 V / 3 mA at VDD = 4.5 V (Microchip D090). It is not a
guaranteed resistance and cannot be relied on for overvoltage protection.

**Verdict:** LOW passes on both hosts. At 2.5 V, only the Zero W meets
its HIGH threshold in this model. At 4.0 V, both pass. An accidental
+5 V can exceed even the experimental ceiling by 10 mV on the Zero W
and 19 mV on the Pi 4. **This divider does not guarantee +5 V fault
protection.**

### Comparison with E4 as fitted

With the same tolerances and pull-ups, the minimum **loaded SO voltage**
needed for a HIGH (#10) and the maximum Pi voltage at SO = 5 V (#6') are:

| Series / shunt | SO needed, Zero W | SO needed, Pi 4 | GPIO max at +5 V, Zero W | GPIO max at +5 V, Pi 4 |
|---|---:|---:|---:|---:|
| 2.2 kΩ / 3.3 kΩ (fitted) | 2.641 V | 3.343 V | 3.037 V | 3.047 V |
| 2.2 kΩ / 5.6 kΩ (proposed) | 2.194 V | 2.784 V | 3.610 V | 3.619 V |

These are MISO checks only. At 2.5 V the Pi's 3.3 V outputs exceed
VDD + 0.6 V (#9). At 5 V the expander requires 4.0 V for HIGH, above
both the Pi drive (#7) and typical TTL highs (#3). **+5 V is a fault,
not a bench setting.**

### Bench observation: RPi Zero, 2.2 kΩ / 5.6 kΩ (2026-12-19)

A test with a Raspberry Pi Zero and the proposed 2.2 kΩ / 5.6 kΩ divider
fitted showed working MISO readback **down to VDD = 2.0 V** — below the
2.194 V loaded-SO minimum the worst-case model above predicts for the
Zero W. The model stacks 1 % resistors, pull-up and leakage against the
datasheet VIH of 1.6 V; the typical input threshold is evidently lower.
This is a single bench observation, not a margin: #10 still has to be
designed to the model, not to this figure.

VDD could **not** be set below 2.0 V at the external-supply header:
the rail apparently is back-fed by the Pi. The Pi's 3.3 V outputs
(SCK, MOSI, CS) stand above VDD + 0.6 V (#9), so the MCP23S17 input
protection diodes conduct and lift the rail, and a bench supply that
only sources current cannot pull it back down (see the sink note under
"Why the D1/D2 diode drop is the wrong part"). So 2.0 V is the lower
limit of what this setup can *reach*, not a measured lower limit of
MISO operation.

## Why the D1/D2 diode drop is the wrong part

As built, VDD = `VCC` (5 V) − D1 − D2 (two **1N4001**,
[circuits.md](circuits.md) § Power). Objections:

1. **Load-dependent.** 1N4001 Vf ≈ 0.6 V @ 1 mA … 0.8 V @ 100 mA per
   diode, so the *curve* spans VDD ≈ 3.8 … 3.4 V. With the realistic
   10–45 mA load above (LED states!), VDD wanders ≈ 3.7 … 3.5 V as LEDs
   switch — every logic threshold (0.8/0.2 · VDD) wanders with it.
2. **The dangerous corner is *light* load, not heavy.** At minimum load Vf
   drops toward 0.6 V/diode → VDD toward 3.8 V: on jumper-block boards
   SO highs exceed 3.3 V (#6), and the Pi-drive margin (#7) shrinks to
   3.3 − 0.8 · 3.8 ≈ 0.26 V.
3. **Temperature and tolerance.** ≈ −4 mV/°C for the pair, plus the ±5 %
   tolerance of the 5 V input (±0.25 V passed straight through) — together
   larger than the entire 3.0–3.3 V design window.
4. **Not adjustable** — none of the window/margin choices above can be set
   or calibrated.

The as-built 3.6 V nominal sits *above* the 3.0–3.3 V window: read
thresholds stricter than intended (2.88 V), Pi margins thinner than
intended. It works — Vince's boards run — but by typical-value grace, not
by design margin.

On PCB v2, E5 allows `VDD` to be supplied at J2 instead of through the
D1/D2 two-diode reducer (open JP1; E5, see [circuits.md](circuits.md) § Power). Typical bench
supplies source current but do not actively sink it, so they may not hold
`VDD` at the setpoint if another source back-feeds the rail. Monitor the
actual rail, or use a supply specified to sink current.

## The fix: settable VDD — jumper + external-supply header (planned mod E5)

Originally proposed here as an adjustable LDO replacing D1/D2; **revised
2026-11-24 to the "poor man's" form** (E5): D1/D2 stay,
a jumper **JP1** breaks `VDD` from the diode output, and a 1×2 header
**J2** (pin 1 `VDD`, pin 2 `GND`) takes a bench supply for calibration and margin
runs. The analysis below is unchanged — only *where* the setting lives
moved from a trimmer on the board to the bench supply's knob:

- requirements on the external source: 2.5–3.6 V, ≥ 100 mA, current
  limit ≈ 100 mA; **never above 4 V** (constraint #7, Pi-write);
  the range above 3.3 V is usable only with the E4 MISO dividers — see
  the 3.6 V stress row below;
- **calibration**: drive any module-finger GPIO high (diag menu), measure
  at the UUT connector with a DMM, set the supply to target — this turns
  the stimulus-high level from an accident into a calibrated test
  parameter, and makes the stimulus-margin mode (≈ 2.5 V, caveats above)
  possible; E6's ADC lets the firmware log the actual value;
- interaction with **ECO E1**: the `VPP`-sense inputs (R1/R15, 100 kΩ
  to the 5 V rail) still clamp ≈ 0.6 V above VDD; at VDD = 3.3 V the clamp
  current stays ≈ 11 µA — tolerable as before, the fully in-spec divider
  variant remains optional (E1);
- LED brightness varies with VDD (software LEDs are sourced from
  VDD) — cosmetic only;
- default operation (JP1 closed, J2 open) is the as-built ≈ 3.6 V diode
  rail — the "typical-value grace" of the previous section remains the
  everyday state; the settable VDD is a bench procedure, not a daily knob.

Status: analysis done (this file); built into the v2 board as ECO **E5**
(JP1 + J2, [circuits.md](circuits.md) § Power).

## Practical guide: VDD settings for the bench

Presumes E5 (JP1 open, external supply on J2). The setting moves three
things at once —
stimulus high ≈ VDD, read thresholds 0.8/0.2 · VDD, abs-max input
VDD + 0.6 — so each TTL margin check gets its own trim point:

| Use case | Set VDD to | Test level achieved | Read thresholds VIH / VIL | Max tolerable input (VDD + 0.6) | Caveats |
|---|---|---|---|---|---|
| **Normal functional run** (default) | **3.3 V** | stimulus high 3.3 V | 2.64 / 0.66 V | 3.9 V | read-high +0.24 V stricter than TTL spec (documented strictness) |
| **UUT VOH spec-exact** (no false fails on legal 2.4 V highs) | 3.0 V | read threshold = 2.40 V | 2.40 / 0.60 V | 3.6 V | unloaded highs (≈ 3.5 V) graze abs max (µA clamp); pair with LOADHI posts for rated-load VOH |
| **UUT VOH stress** | 3.3 V (3.6 V only with the E4 MISO dividers, which remove #6) | demands 2.64 V (2.88 V) | 2.64 / 0.66 V (2.88 / 0.72 V) | 3.9 V (4.2 V) | 3.6 V: Pi-unsafe without the dividers; Pi-write margin 0.42 V |
| **UUT VIH margin** ("weak inputs") + **UUT VOL margin** (LS-spec-exact) | 2.5 V (**effectively 2.7 V**, constraint #9: the Pi's write lines clamp into VDD below that — set 2.7 V) | stimulus high ≈ 2.5–2.7 V (worst-legal ≈ 2.4 V); read-low threshold 0.50–0.54 V | 2.00 / 0.50 V | **3.1 V** | short runs only: UUT highs clamp ≈ 3 mA via the totem-pole impedance; legal-max LS lows (0.5 V) read marginal; **never with LOADL posts** (clamp (5 − 3.1)/90 Ω ≈ 21 mA > ±20 mA abs max); LEDs dim |
| **UUT VIL margin** | — | not achievable: stimulus low ≈ 0.12 V at any VDD (#2) | — | — | FCT26 pin cell territory |

Notes:

- The two low-trim checks share the 2.5 V point by coincidence of the
  formulas — one "margin trim" serves both VIH-margin stimulation and
  LS-exact VOL reading. Std-TTL-exact VOL (0.4 V threshold) would need
  VDD = 2.0 V, where the stimulus high also drops to 2.0 V = zero drive
  margin into UUT inputs — not practical, unreachable on this board.
- **+5 V-capable pins stay excluded at every trim** (#8) — the
  max-tolerable-input column never reaches 5 V; the jumper-pull rule
  applies in all rows, and hardest at low trims.
- **LOADL posts and reduced trims don't mix** (see the 2.5 V row): a
  LOADL-jumpered channel sees ≈ 5 V whenever that output is high. Run
  VOL-under-load tests at ≥ 3.0 V trim, or keep the loaded output
  low-only in the vector.
- Re-calibrate after each trim change: drive a module-finger GPIO high,
  measure at the UUT connector with a DMM (see Calibration above).
- Check [MISO levels](#miso-divider) for the host and fitted resistors
  before relying on a trim. Verify SPI readback (diag `6 → 6`) at the
  intended operating voltage; a passing read alone does not establish
  voltage margin.


## Sources

- Microchip MCP23017/MCP23S17 datasheet DS20001952C — abs max ratings,
  Table 1-1 DC characteristics (values re-extracted from the PDF
  2026-11-08).
- TI/Fairchild 74xx / 74LS datasheets (7400, 74LS00): standard TTL DC
  characteristics.
- elinux.org, *RPi Low-level peripherals*: "GPIO voltage levels are 3.3 V
  and are not 5 V tolerant. There is no over-voltage protection."
- Raspberry Pi, [GPIO voltage specifications](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#voltage-specifications):
  BCM2835 and BCM2711 input thresholds, pull-ups and leakage.
- Board facts: [circuits.md](circuits.md), [Stearns-v2.kicad_sch](../Stearns-v2.kicad_sch)
  (D1/D2 = 1N4001).
