<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git. -->

# FCT26 hardware — §2 Prior art

Split out of [doc.md](doc.md) (master); section number kept stable.

> Scope: prior art for the tester **hardware**. Prior art for the
> *dual-execution test software* (one Python sequence against HDL
> simulation and physical pins, WF-3) is a separate sweep:
> [module_tests/research/prior-art-dual-execution.md](../../module_tests/research/prior-art-dual-execution.md)
> (2026-11-11).

| Tester | Notes |
|---|---|
| **Warren Stearns tester** (~2012) | De-facto community standard. Hardware captured by Vince Slyngstad (so-much-stuff) as Eagle PCB; software + large library of hand-crafted test vectors released by Doug Ingraham 2018. Variants: SPI-attached to Windows (FTDI cable, M. Thompson) and Raspberry Pi 0W (SSH-operated). |
| **RICM SPI variant** (M. Thompson, 2018–2021) | C# GUI + FTDI USB/SPI cable; curated, revision-tagged vector set. GPL-3.0, cloned to `data/mirrors/ricm-tester/`. |
| **G-Wiley Flip_Chip_Test_System** (github.com/G-Wiley/Flip_Chip_Test_System, ~2022) | **Closest prior art to our concept**: updated StearnsMTvrs PCB (Thompson/Slyngstad) with **SPI GPIO expanders** per pin, improved grounding, separate chip-select per expander + **ESP32 controller board with microSD** holding the `.TST` files; original Stearns software ported to Arduino/ESP32. Accessory "IC Test Jig" plugs into the UUT socket for bare-IC tests (explains the `7410.tst`-style files). Includes schematics (PDF), gerbers, BOM, and *known-issues* docs for PCB + software. **No license declared.** |
| **brs-tester** (Anders Sandahl, github.com/anders-bzn/brs-tester, **actively developed 2023–2026**) | Tester for **B/R/S series** (0/−3 V logic), built for the PDP-9 #203 restoration. Architecture highly relevant for us: RPi + per-2-pin **level-shifter boards with relay disconnect**, **measurement bus with ADC** (ADS1115, I²C), switchable **load module**, hardware self-test, detects *electrical* failures (thresholds/margins) not just logic. Own vector format (`*.fct`) incl. vectors for W-series pulse amplifiers and G-series memory drivers. GPL-2.0 (manual GFDL-1.3); contributors incl. M. Thompson (RICM), M. Lind. Snapshot in `data/mirrors/brs-tester-main/`; **detailed analysis in §2.1 below.** |
| **Gooijen/Slyngstad 6809 tester** (2006) | Documented on pdp-11.nl (Rev.1/1a): per-pin tri-state buffer (software switch) + DIP switch (manual disconnect) per finger, readback of own drive for short detection, power pins handled manually. Languished for lack of software and vectors; its own text-based vector format (`m113data.txt`: `dA1/dA2` direction lines, `tP/tQ/tR` vector lines with don't-care templates). |
| **Philippe (sonnet.be)** | Simplest ancestor: PC digital-I/O card wired to a flipchip module — port-granular direction only, re-wiring per module type; documented as a cautionary example. |

Key take-aways from the Stearns design:
- Pin electronics built from shift-register chains (SPI-accessible) — cheap, scalable.
- The *software + test vector library* is the hard part, not the hardware.
- Community compatibility with the existing vector library is valuable.

Key take-aways from the brs-tester (full analysis in §2.1):
- Measurement bus + ADC + switchable loads → detects degraded (not just dead)
  modules; its threshold/margin concept could extend our vector format later.
- Per-pin relay disconnect as protection concept.
- Proof that an RPi + libgpiod suffices as tester controller — but also a
  warning about its speed (see §2.1.5).
- Hard-wired power pins bit them (R210) — confirms our configurable power
  matrix + escape hatch ([doc.md](doc.md) §10).

Key take-aways from the G-Wiley system (validates several of our choices):
- SPI GPIO expanders as pin electronics work in practice on a Stearns-class
  tester (our option (a) in [physical-design.md](physical-design.md) §4.1);
  separate chip select per expander is their hard-earned fix — adopt from the start.
- ESP32 + microSD is a working *standalone* controller topology — an
  alternative to our Pico+host-PC decision worth revisiting only if standalone
  operation becomes a requirement.
- Their ported Stearns software = reference implementation for running `.TST`
  files on a microcontroller (our R7 importer).
- Their known-issues files (PCB grounding, SPI integrity) are a checklist of
  mistakes to avoid in our layout.
- An **IC-test-jig socket adapter** for bare 74xx chips is cheap and reuses the
  tester as chip verifier — candidate for our extensions list ([doc.md](doc.md) §7).

## 2.1 brs-tester — detailed analysis (2026-10-27)

Source: `data/mirrors/brs-tester-main/` (GitHub `main` zip, files dated 2026-08-07).
Contents: C sources (`brs.c`, `hal.c`, `tests.c`, `vector.c`), user manual
(`docs/BRS-Tester-User-s-Manual.md`, 11-Oct-24, Sandahl/Thompson, GFDL-1.3),
hardware as **PDF schematics + gerber zips + BOMs only** (`electronic/`; the
TODO still lists "Add design files for electronics (KiCad)" — no editable CAD
published), 48 module vector files (`vectors/*.fct` + template) with a
curation-status table,
~110 module prints mirrored from so-much-stuff (`drawings/`), Emacs/Vim
syntax files (`support/`). A Go/Fyne GUI is mentioned in the manual but is not
in this snapshot.

### 2.1.1 Scope and module coverage

- Target: discrete-transistor **B/R/S** modules (PDP-7, PDP-8 classic, 8/S,
  PDP-9, PDP-10 KA). Logic levels 0 V / −3 V; UUT supplies **+10 V and −15 V**,
  hard-wired to connector pins A/B (and GND on C) of both connectors — i.e.
  the DEC single-sided 18-pin connector convention, **36 pins total** (two
  connectors "A" and "B", pins AA…AV / BA…BV), 30 of them signal pins.
- The vector library reaches beyond B/R/S: **W-series** 0/−3 V modules
  (W005, W050, W300, W501, W607, W612, W640) and **G-series** memory drivers
  (G208 inhibit driver, G209, G219 memory selector) — the latter only with
  add-on jigs and oscilloscope (procedures in the vector-file comments).
  A System-Module adapter is "under development".
- Status table (`vectors/README.md`): 33 module files `OK` (verified, reviewed,
  tested), 14 `I` (incomplete); `r220`/`s202` exist but are not listed yet.
  Blockers named: pulse generation/capture
  (B213, S602, S603), hardware jigs (G209, G219), "needs '0' output load tests".
- **Hazard documented in `r210.fct`:** the R210 carries *signals* on BA/BB,
  which the tester hard-wires to +10 V/−15 V → "at best you'll blow the 10 V
  fuse"; a hardware mod is required. Exactly the universality problem we
  discuss in [doc.md](doc.md) §10.

### 2.1.2 Hardware architecture

Modular backplane with plug-in cards, RPi 3/4/5 on the 40-pin header:

| Board | Rev | Function |
|---|---|---|
| **Backplane** | 2.1 | Carries RPi, PSU, load board and 15 level-converter cards. Glue logic: 2 × 74LVC138 (board select 0–15), 4 × 74LVC573 input latches, 74LVC04 buffers. **Measurement circuit**: INA141 instrumentation amp (current), OPA333/ADA4097 buffers (voltage), LM4040-2.5 reference, **ADS1115 16-bit I²C ADC** (AIN0 = current, AIN1 = voltage, AIN3 = 1.7 V reference check). UUT power +10 V / −15 V via **250 mA fuses + relays** (ENABLE_POWER GPIO). **BNC X1 exposes the measurement bus to a scope.** Two 2×20 headers → ribbon cables → connector board. |
| **Level converter** | 4.1 | **One card per 2 UUT pins** (15 cards). 74LVC573 latch holds 8 control bits: MEAS_EN, PIN_EN, PD, D_OUT per pin. Per pin: **two V23079 (Axicom P2) 5 V signal relays** — one connects the pin to the measurement bus (MEAS1 directly, MEAS2 through a **10 Ω shunt** → current), one connects the pin to driver/comparator (open = pin electrically floating). Driver: 2N7002 pulls pin to **GND** (D_OUT), BSS84 pulls pin to **−3 V** (PD; same transistor doubles as the pull-down load for open-collector outputs). Receiver: **LM319 comparator** (one half per pin) against an on-board divider reference → 3.3 V logic D_IN. |
| **Load** | 1 | 74LVC573 latch + 6 binary-weighted current sinks to −3 V (**2/4/8/16/32/64 mA**, AO3400A FETs + resistors) + relay onto MEAS1. Composite load 0–126 mA in 2 mA steps; only loads outputs that sit at 0 V (measures V_sat of the output transistor). I²C and a LOAD_PWM line are wired but unused. |
| **PSU** | 2 | Takes external ±15 V @ 1 A and ±5 V @ 2 A; LM317 → +10 V, LM1117 → 3.3 V, LM1085, AD825 + IRF9530 → −3 V; −15 V passed through. |
| **Connector** | 1 | Two DEC flipchip module connectors + four 2×20 headers — the **socket is remote from the backplane**, swappable (a G219 extender board exists; the System-Module adapter will be another). |

Control path RPi → cards is **not SPI**: an 8-bit parallel data bus
(D0–D7) + 4-bit board address + `/SELECT_OUT` strobe writes one latch per
card; reading uses `LATCH_IN` (freeze all 30 D_IN lines in the backplane
latches) and four `/INP_x` output enables onto the same 8-bit bus. ~20 RPi
GPIOs in total. Every write reconfigures the 8 data lines via libgpiod
(active-low polarity differs between card types) — functionally fine, slow.

### 2.1.3 Software and test flow

Single C binary `brs-tester` (argp sub-commands `init | selftest | test |
debug`), libgpiod **v2** (built from source — distro package too old), ADC
read through the Linux IIO sysfs (`/sys/bus/iio/devices/iio:device0/
in_voltage*_raw`, device-tree overlay `ads1115`) — no user-space I²C code.
A udev rule runs `brs-tester init` at boot so the relays start in a known
state.

`brs-tester test --vector=x.fct --iterations=N` executes, in this order:
1. UUT power on, 1 s settle. (A pre-check "all output pins within
   −4 V…+10 mV else abort" exists but is **commented out**.)
2. **Setup board** from the `config=` string (relays, pull-downs, grounds).
3. **Check pull-downs** (`d` pins): voltage unloaded, voltage and current when
   tester grounds the pin → compared to `load-low/high/current` ± margins.
4. **Check inputs** (`i` pins): drive 1 (−3 V) then 0 (GND), measure pin
   voltage and current via the shunt → `input-voltage-*`, `input-current-*`
   ± margin. Catches shorted/open input diodes and wrong input loading.
5. **Logic loop** × N: for each `vector=` line set inputs, read all outputs
   via comparator+latch, print per-pin `F` on mismatch, `-`/`x` for
   not-checked. A `T` cell toggles that input `toggles` times (~130 kHz on
   RPi 4) — a poor man's pulse train for pulse amplifiers and for scope
   tracing through the UUT (`w607.fct`: "capture on an oscilloscope").
6. **Drive strength** (`output-drive=` lines): `L` marks the output under
   test; the load board is switched onto that pin via the measurement bus
   at `output-drive-strength` mA, inputs are set, V_sat is measured and
   compared to `output-voltage-high ± output-voltage-margin`.
7. Power off. `debug-exit` key aborts after step 6; `--single-step` waits for
   Enter after each line.

`selftest` (no UUT) drives every pin to 1/0 and reads back level + voltage,
then sinks 4 mA through the shunt and checks ±0.1 mA; then verifies the six
load steps and the 32 mA drive-strength path. Output is a colour-coded
`[ OK ]/[FAIL]` table per pin.

Settling times are relay-class: 10 ms (selftest), 100–200 ms per measurement
in the DC tests; the logic loop has no explicit settle (latency of the
libgpiod writes suffices).

### 2.1.4 Vector-file format (`*.fct`, brs flavour)

Line-oriented `key='value'`, `#` comments, values with units (`mV`, `mA`).
Positional **36-character strings** in connector order
`AAAAAAAAAAAAAAAAAABBBBBBBBBBBBBBBBBB` / `ABCDEFHJKLMNPRSTUVABCDEFHJKLMNPRSTUV`:

| Key | Cells | Meaning |
|---|---|---|
| `config=` | `p i o O d g -` | power / UUT input / UUT output / open-collector output (tester adds −3 V pull-down) / pull-down network under test / tester grounds pin / unused → **relay-disconnected** |
| `vector=` | `0 1 T -` | drive input to GND / −3 V / toggle; expect output 0 / 1; `-` = don't check |
| `output-drive=` | `0 1 L -` | set inputs; `L` = output to be loaded and measured |
| `load-*`, `input-*`, `output-*`, `toggles=` | scalars | DC limits + margins, **global per file** (per-pin limits are an open TODO) |
| `debug-exit` | — | stop after this point |

**Name collision (historical):** our own format ([../module_tests/format/format.md](../../module_tests/format/format.md),
e.g. `../module_tests/examples/M212.fctest`) originally also used `.fct`;
resolved 2026-10-28 by renaming our extension to `.fctest`. The grammars
were never confusable (named pins, groups, `test` blocks vs. `config='…'`
positional strings); importers/tools still sniff the first non-comment
line (`format <n>` vs. `config='…'`) as defense-in-depth.

### 2.1.5 Known limitations (own TODO + code reading)

- No timed pulses: no pulse generation, no pulse capture (blocks B213, S602,
  S603); `T` toggling at ~130 kHz is the only dynamic stimulus.
- One pin on the measurement bus at a time; no software guard against
  enabling two (`pin_setMeasure` comment: "be careful").
- DC limits are per file, not per pin (TODO), output load only toward −3 V,
  output drive-strength test per `L` cell only.
- Slow: relay settling + libgpiod reconfigure on every bus write; DC tests
  dominate the run time, logic loop rate is a few hundred vectors/s at best.
- Power pins fixed (A/B/C of each connector), 250 mA fuses — not universal
  (R210), no soft current limit/measurement on the UUT supplies.
- No editable schematic/PCB files; forking the hardware means redrawing.

### 2.1.6 What FCT26 takes from it

| brs-tester feature | Relevance for FCT26 (+5 V TTL, 72 pins) |
|---|---|
| **Two-tier test**: DC/parametric pass (inputs, pull-downs, drive strength) **before** the logic loop, limits in the vector file header | Adopt as the model for the "margins" extension of our format: per module/pin `I_IL` (TTL −1.6 mA/load), `V_OL @ 16 mA`, `V_OH @ −400 µA`. A degraded 74xx or a leaky DTL input is invisible to logic-only vectors. |
| **Measurement bus** (per-pin relay → 1 shared shunt + ADC) + **1 shared programmable load** | Cheapest way to parametric testing: cost = 72 switches + one ADC + one load, not 72 ADCs. For 0–5 V TTL an **analog mux** (e.g. 74HC4067/ADG706 class) replaces the relays — relays were needed in brs for the −15 V domain and for galvanic disconnect. Candidate for [doc.md](doc.md) §7 "Analog measurements per pin". |
| **Hardware self-test** without UUT (drive, read back, sink 4 mA, verify) | Adopt (R6 + confidence). Needs the per-pin readback of own drive + the shunt path. |
| **Comparator receiver** with set reference | Our MCP23S17 thresholds are fixed (V_IL 1.0 / V_IH 2.25 V at 5 V) — adequate for TTL but not adjustable; the brs approach would allow spec-exact 0.8/2.0 V tests. Note for a later "margin" variant, not for v1. |
| **BNC on the measurement bus** | Adopt: one test point/BNC on the analog-mux output costs nothing and makes scope-assisted procedures (G208/G219 style) possible. |
| **`T` toggle stimulus + scope instructions in the vector file** | Interim path for our deferred R8 (pulse amplifiers, one-shots): software toggle + documented manual scope check, before real PIO pulse hardware exists. |
| **Hard-wired power pins + fuse** → R210 incident | Confirms the configurable 6-pin power matrix **plus patch field** ([doc.md](doc.md) §10.3) and a measured, soft-limited UUT supply (physical-design.md §4.2). |
| **Remote socket on ribbon cable**, swappable connector board | Decouples socket mechanics from pin electronics; cheap way to offer a second socket type or an "IC test jig" (G-Wiley) later. |
| **Latched parallel bus, 15 identical 2-pin cards** | Not for us (72 pins → 36 cards; Pico + SPI expanders are faster and denser), but confirms per-pin **relay/switch disconnect** as a robust "unused pin" state (our `-`/unused class). |
| **Curation status table** per vector file (`OK / I / T / F`) | Adopt for our module test library index (module_models inventory / module_tests/generated/). |
| **Vector-file header comments** carrying the manual test procedure | Keep as a convention: procedures that cannot be automated live in the file, not in a wiki. |
| Gaps: no editable CAD, no pulse capture, global limits, slow relays | Explicit non-goals to avoid: publish KiCad sources, keep per-pin limits in the format from the start, use semiconductor switches. |

**Survey status (2026-10-20): saturated.** Repeated heuristic searches (GitHub,
DuckDuckGo, vcfed, Hackaday) converge on the five lineages above; no further
tester projects found. Community discussion (vcfed) confirms the open gap:
no tester covers the A series or the +5 V-era W/G modules; brs-tester covers
B/R/S plus the 0/−3 V W- and G-series modules (the latter via add-on jigs).
