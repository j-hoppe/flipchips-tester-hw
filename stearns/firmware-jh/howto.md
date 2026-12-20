<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-08; change history: git. -->

# How-to: install, operate and debug firmware-jh

Practical guide for building and running `firmware-jh/` on the `Stearns`
tester board. **firmware-jh is my (JH) development**: a C++17 port and
extension of Vince Slyngstad's `firmware-vince/`, which in turn is the
Raspberry Pi port of Warren Stearns' tester program for DEC flipchip
modules. Vince's original stays unmodified as baseline and fallback; its
bring-up guide is preserved frozen in [howto-vince.md](howto-vince.md).

Scope: software only. PCB build, Vince's three board fixes and the IC6
jumper block are in [../pcb/assembly.md](../pcb/assembly.md); the Pi adapter
cable is in [../rpi-cable/](../rpi-cable/README.md); the `.TST` file format
is in [../../module_tests/format/stearns-format.md](../../../module_tests/format/stearns-format.md).
Architecture, class table, command-line options and the regression against
firmware-vince: [README.md](README.md); inherited oddities and intentional
fixes: [quirks.md](quirks.md).

---

## 1. How the software talks to the hardware

firmware-jh still drives the board through Vince's DOS-heritage I/O stack —
an emulated LPT port on Pi GPIOs (data out BCM 8–15, status in BCM 16–23)
over which SPI is bit-banged to the five MCP23S17 port expanders (5 × 16 =
80 driver bits, 72 of which reach module slots A and B) — details in
[howto-vince.md](howto-vince.md) § 1. What still matters day to day:

- The Pi's **serial port and SPI interface must stay disabled**
  (BCM 8–11 are the SPI0 pins, BCM 14/15 the UART).
- GPIO access goes through the bundled **bcm2835 library v1.75** (Mike
  McCauley, airspayce.com; upgraded 2026-11-08 from Vince's v1.55 for Pi 4
  support) via `/dev/gpiomem` (no root needed, but group `gpio`).
- **Every line printed is also appended to `tester.log`** in the current
  directory. The log is never truncated.
- `./tester --mock` runs the complete program against a simulated board
  (`MockLptIo`) — menus, parser and test runner work on any host, no GPIO.

### Pi model compatibility

The library name "bcm2835" is historical — it started on the Pi 1's SoC,
and all later SoCs up to the Pi 4 reuse the BCM2835's GPIO block (only the
peripheral base address moved, and the BCM2711 replaced the pull-up/down
registers). There is no per-chip library or build flag: `bcm2835_init()`
detects the SoC at runtime from `/proc/device-tree/soc/ranges`, so one
source tree covers every row below.

| Board | SoC | GPIO block | Status |
|---|---|---|---|
| Pi Zero, Zero W (Pi 1) | BCM2835 | original | works — Vince's platform (Pi 0W in [3D box](../3d-print/)) |
| Pi 2 | BCM2836 | same as BCM2835 | expected to work (untested) |
| Pi 3B / 3B+ | BCM2837 / BCM2837B0 | same as BCM2835 | works — bring-up platform (`flipchiptester2`, interim controller until 2026-11-10): full module test verified 2026-11-08 on 64-bit OS (§ 8, M113 pass) |
| Pi Zero 2 W | RP3A0 (a BCM2837 die in a SiP) | same as BCM2835 | expected to work (untested) |
| Pi 4B | BCM2711 | same, but **new pull-up/down registers** | works — **current tester platform** (`flipchiptestgen`, user `tester`, Pi 4 Model B Rev 1.4 / 8 GB): full module test verified 2026-11-10 on 64-bit OS (§ 8, M113 pass). Supported since library v1.60; needed the 2026-11-08 upgrade from v1.55, which silently failed to set the pull-ups on BCM 16–23 — SPI readback over the status bits verified on this board |
| Pi 5 | BCM2712 + RP1 | GPIO moved to the RP1 southbridge | **will not work** — no bcm2835-style library can drive RP1 |

The *sources* build on every supported model; a *binary* is not portable
across all of them (the ARMv6 Zero/Zero W cannot run 64-bit or ARMv7
builds). Build on the target Pi (`make`), or use 32-bit Raspberry Pi OS on
all boards if one SD image must fit everywhere.

---

## 2. Installation

### 2.1 Prepare the Pi

Unchanged from the baseline bring-up — follow
[howto-vince.md](howto-vince.md) § 2.1 (flash Raspberry Pi OS Lite with user
`tester`, enable SSH, disable serial and SPI in `raspi-config`, install
`build-essential` and `git`, check group `gpio` on `/dev/gpiomem`). Current
tester controller: RPi 4 **`flipchiptestgen`**, user `tester` (since 2026-11-10;
the bring-up host was the RPi 3B `flipchiptester2`). Fresh-Pi sequence from
the PC (all in [../../rpi/flipchiptestgen/bootstrap/](../../rpi/flipchiptestgen/bootstrap/README.md)):

```sh
python tester-hw/rpi/flipchiptestgen/bootstrap/fct_sync.py --install-key     # key login; the one password prompt
python tester-hw/rpi/flipchiptestgen/bootstrap/fct_sync.py --no-pull         # mirror the tree to ~/retrocmp
ssh -t tester@flipchiptestgen bash ~/retrocmp/dec/flipchiptester/tester-hw/rpi/flipchiptestgen/bootstrap/bootstrap-debian.sh
```

The bootstrap installs the cocotb/Icarus toolchain (decision 005:
everything runs on the Pi) and grants the user **sudo NOPASSWD**
(`/etc/sudoers.d/020_tester-nopasswd`), so it asks for the password once
(`sudo`) and every later remote command — `fct_sync.py`, `make`,
`sudo ./test_bcm2835` — runs without prompts. Done on `flipchiptestgen`
2026-11-10. Password login over ssh stays enabled (not hardened).

### 2.2 Get the sources and test vectors

The program needs `firmware-jh/` and a module test directory — by default
`TESTS` next to the binary, or any directory given with `-t <dir>`.
Vince's original set lives in the read-only mirror
[../../mirrors/so-much-stuff-tester/RasPi/TESTS/](../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS/):

```sh
# tree arrives via fct_sync.py from the PC (decision 006) — no clone on the Pi
cd ~/retrocmp/dec/flipchiptester/tester-hw/stearns/firmware-jh
ln -s ../../mirrors/so-much-stuff-tester/RasPi/TESTS TESTS
ls TESTS/M216.TST                                 # must exist
```

### 2.3 Build

```sh
make            # g++, C++17; clean build with -Wall -Wextra
```

`make clean` removes objects and binaries; `make test_bcm2835` builds the
optional GPIO library self-test (needs root, see quirks.md Q28). `make`
also (re)generates a convenience launcher **`~/tester.sh`** that `cd`s
into this build directory and then runs `./tester` with all arguments —
so `TESTS/` and `tester.log` (both resolved relative to the *current*
directory) are found without a manual `cd` (§4.1). A `~/tester` symlink
from builds before 2026-11-08 is obsolete; remove it by hand. From the
PC, `python tester-hw/rpi/flipchiptestgen/bootstrap/fct_sync.py --build` (or its wrapper
[sync-and-build.cmd](sync-and-build.cmd)) syncs the tree to the Pi
and builds there (decision 006; the pre-2026-11-09 copy at
`~/flipchiptester` was retired to `~/flipchiptester.pre-fct-sync`).

---

## 3. Before the first start

Program-independent checks, each with a clear stop point:

1. **Hardware** done per [../pcb/assembly.md](../pcb/assembly.md):
   Vince's three board fixes, **IC6 replaced by the jumper block** (without
   it, all status bits arrive inverted and register verification fails).
   firmware-jh additionally **requires fix #1 / ECO E1 (R15 = 100 kΩ)**
   — see quirks.md Q31.
2. **Adapter cable** built and plugged in the correct orientation
   ([../rpi-cable/](../rpi-cable/README.md)).
3. **Tester power on, UUT power switch off** (yellow UUT LED dark),
   **no module inserted**.
4. **Nothing else uses the GPIOs.** With PiDP-8 software installed, SIMH
   must be killed — asking PiDP to "stop" is not enough
   (`ps -aef | grep pidp`, then `sudo kill <pid>`).

---

## 4. Operation

### 4.1 Start and exit

```sh
cd ~/retrocmp/dec/flipchiptester/tester-hw/stearns/firmware-jh   # TESTS and tester.log are relative
./tester                                    # options: see ./tester -h and README.md
```

Or from anywhere: `~/tester.sh [options]` — the `make`-generated launcher
(§2.3) does the `cd` itself before starting `./tester`.

Useful options: `-t <dir>` test directory, `-f <file>` load a test at start,
`--run` headless single pass (exit 0 = pass), `--check` parse-only,
`--mock` simulated hardware. The program initializes the port-expander
registers at start-up, then shows:

```
Main menu   <timestamp>
   test file is: <none>
   delay is:   0
   trigger is: 1
 1 read test file
 2 set test delay
 3 set test trigger
 4 run test
 5 output loading test
 8 diags
 9 exit
```

Menu choices are single keys (no Enter); file names and numbers are typed
with Enter. Exit with `9`, `Q` or `Esc`.

### 4.2 Main menu

| Key | Function |
|---|---|
| `1` | Load a test file. The typed name is upper-cased and opened in the test directory, e.g. `m216.tst` → **`TESTS/M216.TST`**. On failure it lists the directory. |
| `2` | Step delay 0–100 (only slows printing modes) |
| `3` | Trigger step 1…n: the red2 LED lights on that step — scope trigger |
| `4` | Run test: first checks registers and **UUT power**, then opens the test menu (§4.3) |
| `5` | Output loading test (only for files with `O` columns) |
| `8` | Diagnostics (§5 acceptance test, §6.3) |

**File-name caveat:** because the typed name is always upper-cased, files
with lower-case names on the (case-sensitive) Pi file system cannot be
loaded. Load those via an upper-case symlink, e.g.
`ln -s 74h00.tst TESTS/74H00.TST`. (A directory given with `-t` is *not*
upper-cased, quirks.md Q7.)

### 4.3 Test menu (after `4`)

| Key | Mode |
|---|---|
| `space` | single step |
| `O` | run once (all steps, one pass) |
| `F` | run continuously, stop on first failing pass |
| `G` | run continuously |
| `N` | like `F`, without printing |
| `S` | scope mode: run continuously without printing |
| `C` | toggle printing of comment lines |
| `+` / `-` | less / more delay |
| `Q` | back to the main menu |

While running, **any key** interrupts and opens the extended menu, which adds
`B` step back, `T` toggle between previous and current step, `P` show pins,
`M` mapping, `R` registers, `D` diagnostics, `A` failure-mode analysis.

After each pass the program prints `pass` or `*** FAIL *** n steps failed`,
followed by per-pin summary lines (`this fail`, `all fails`, `was hi`,
`rising`, `falling`, `was lo`) and running totals.

### 4.4 Typical session (M216)

1. `./tester`, then `1`, enter `m216.tst`.
2. UUT power switch **off** (yellow LED dark), insert the module.
3. `4` → must report **UUT power is OFF** (proves power sensing works).
4. Switch UUT power **on** (yellow LED lit), `4` again → `UUT power is okay`
   and the test menu.
5. `O` for one pass; check for `pass`. Use `F` for a soak run, any key to stop.
6. `Q` to the main menu, switch UUT power **off**, then remove the module.

The program does not switch UUT power itself, and output latches keep their
last state after exit — always switch UUT power off before changing modules.

---

## 5. Acceptance test (diags `8`, edge-finger tests `1` and `2`)

Board acceptance after assembly, rework or transport: main menu `8` opens
the diagnostics menu; its sub-tests `1` and `2` together exercise the 66
plain edge fingers and four free probes as inputs and outputs. Ground and
power-sense channels remain inputs. Run both **without a module inserted**;
disconnect probe leads from external circuits before the output test.
A quick register verify first (`8` → `6` → `2`) rules out SPI/cabling problems.

Both tests append P1--P4 to the right of slot B, labeled vertically as
`P`, `1`--`4`, `:`. The live data rows need 81 terminal columns; the
`<PROBE>` heading needs 83. Probe columns have no ground/power type marker.

Software regression (no hardware access): `make test_diags && ./test_diags`
checks probe ground touches and RED2 counting, a complete output sweep,
grounded-probe failures, column alignment, and exit-state restoration.

### 5.1 Diag `1` — edge-finger input test

What it does: all 80 channels become inputs (except the LED drivers), and
the MCP23S17 internal pull-ups are switched on for the **66 plain test
fingers and four probes**. The four ground fingers (`AT1 AC2 BT1 BC2`),
the two power fingers (`AA2 BA2`, sensed through R1/R15 100 kΩ) and
the LEDs get **no pull-up**. The screen shows a live slot A/B and probe map
that prints `H`/`L` on every level change; green LED = all power pins read
correctly, red2 LED = exactly one of the 70 test points low. Unchanged
levels print `.`; ground and power-sense positions do not affect that count.

Procedure: tester powered, no module, **UUT power on** (otherwise the
power fingers read low and the green LED stays dark). Touch each plain
finger contact and each probe post through a test resistor to ground.
Verify that exactly that position drops (`L`, red2 lights) and recovers (`H`).

**Choosing the test resistor** — the banner recommends approximately
5.6 kΩ to ground. **Do not use 100 kΩ; use ≤ 5.6 kΩ, e.g. 4.7 kΩ.**
The reasoning:

- The MCP23S17 pull-up is specified as a *current*, not a resistance:
  `IPU` = 40/75/115 µA min/typ/max (DS20001952C Table 1-1, at VDD = 5 V).
  The inputs are Schmitt triggers with `VIL(max) = 0.2 VDD` and
  `VIH(min) = 0.8 VDD`.
- The expander rail on this board is **VDD = VPP ≈ 3.6 V** (measured on the
  real tester; 5 V minus the dual diode drop), so a guaranteed low needs
  the pin below `0.2 × 3.6 V = 0.72 V`.
- Worst case is the strongest pull-up, `IPU(max)` = 115 µA:

  ```
  Rt(max) = VIL / IPU(max) = 0.72 V / 115 µA ≈ 6.3 kΩ
  ```

  → largest secure standard value **5.6 kΩ**; 4.7 kΩ gives comfortable
  margin. With the legacy 100 kΩ the pin sits near half VDD (~1.8 V), in
  the undefined band between 0.72 V and 2.88 V — a part with a strong
  pull-up may never register the touch, and the Schmitt hysteresis makes
  it stick rather than flicker.
- A direct ground touch is also safe in diag `1` (all fingers are inputs);
  the series resistor only protects against slipping onto a power finger
  or probing during diag `2`.

### 5.2 Diag `2` — edge-finger output test

What it does: walks a single high across the **66 plain fingers, then
P1--P4**, one per step, repeating every 70 steps. All other test points
are driven low. Ground and power-sense channels remain inputs; LEDs keep
their indicator functions. **Never run with a module inserted or probe
leads connected to external circuits.** Follow the walking one with a
logic probe or scope on each test point and verify it appears exactly
once at the right position.

The test reads the actual pad levels back: each driven test point must
match its output latch, and the four ground fingers must read low.
Power-sense levels are informational, not pattern-failure criteria.
Green LED reflects the power-pin check; red LED reflects the previous
step's pattern check. The live map prints changes as in diag `1`;
an aligned `E` row marks mismatches, the walk continues, and the total
number of mismatching steps is printed on exit. Any key stops the test.
Exit restores default directions and low output latches; probes return
to inputs with pull-ups enabled.

Acceptance criterion: every plain finger and free probe responds
individually in diag `1` (touch) and diag `2` (scope/logic probe), no
neighbours move with it, and the power/ground positions behave as fixed
levels — then connector, expanders and pin mapping are good.

---

## 6. Debugging

Classify the failure first — installation, tester communication, or the
specimen under test.

### 6.1 Installation and start-up

| Symptom | Cause / remedy |
|---|---|
| PuTTY: "Couldn't agree a key exchange algorithm" | PuTTY older than 0.68. Update PuTTY or use Windows' built-in `ssh tester@flipchiptestgen` |
| `bcm2835_init: Unable to open /dev/gpiomem` | user not in group `gpio` (log in again after `adduser`/`usermod`), or `/dev/gpiomem` missing |
| `FATAL ERROR: bcm2835_init() failed` | same cause; firmware-jh exits cleanly instead of crashing (quirks.md Q12) |
| `FATAL ERROR: could not open 'log file': tester.log` | current directory not writable |
| `could not open test file.` | wrong directory, missing/broken `TESTS` link / `-t` path, or lower-case file name (§4.2) |
| terminal shows no echo after the program was killed (`Ctrl-C`) | the terminal reset only runs on normal exit; type `stty sane` + Enter |
| program exits with code 2, `stdin closed, exiting` | input stream ended while a menu was waiting (quirks.md Q32) — normal in scripted use |
| everything fails although wiring is right | another GPIO user (PiDP/SIMH), or serial/SPI still enabled on BCM 8–15 |

### 6.2 Tester communication

| Message | Meaning |
|---|---|
| `did not verify registers after initialize (chip reset)` | SPI read-back of the port expanders failed: tester not powered, cable missing/reversed, IC6 jumper block missing, Pi model incompatible (§1) |
| `UUT power is OFF` | UUT switch off — or, if the yellow LED is lit, a power-pin sensing problem (power on AA2/BA2, GND on AT1/AC2/BT1/BC2; a `libfctpin` session additionally wants every manifest-declared GND finger low, e.g. M611B's C1/M2/N2 — since 2026-12-12 such extra grounds are accepted anywhere except the +5 V finger). Also reported with an **empty socket** even when the switch is on (observed 2026-11-10, Pi 4): the check wants the ground *and* power fingers at their levels, which only a module's finger connections provide — run diag `3` with a module inserted |

Narrow it down in the diagnostics menu (§6.3): first `3`, then `6 → 2`,
then `6 → 6`.

### 6.3 Diagnostics menu (`8`)

Safety column: what the function drives. **Run the driving functions only
without a module inserted.**

| Key | Function | Drives pins? |
|---|---|---|
| `1` | Edge-finger **input** test — see §5.1 (use a ≤ 5.6 kΩ probe, not the 100 k from the banner) | no (inputs only) |
| `2` | Edge-finger **output** test — see §5.2 | **yes** |
| `3` | `tester_init_and_uut_power_verify` — same check as before every test run | no |
| `6` | Register tests: `1` init, `2` init + verify (reset chips), `3` inputs with pull-ups, `4` **toggle all outputs**, `5` read all registers, `6` read GPIO registers (no changes), `9` back | `4`: **yes — every driver bit including power/ground positions**; never with a module inserted |
| `7` | SPI primitives: init/open/close, open+close loop and transfer loop for the scope | SPI lines only |
| `8` | Raw emulated-LPT access — the lowest level, below SPI: `S` watch status bits live, `D` then `0`–`7` toggle data bits (check on BCM 8–15 / adapter with a probe), `C` control (ignored on the Pi), `R` SPI init; any other key leaves | data bits |
| `9` | back to the main menu | |

Loops (diag `1`, `2`, scope modes) end with any key.

### 6.4 Module failures

- Confirm the tester first with a known-good specimen of the same type.
- Re-run with `space` (single step) and `P`/`A` to see the failing pins.
- Use `3` (trigger) + `S` (scope mode) to look at a failing step on the scope.
- The full session is in `tester.log` — keep it with the bring-up notes.

---

## 7. Ground rules for this directory

- `firmware-vince/` stays **Vince's code, unmodified** (baseline and
  fallback). All fixes and new features go here (firmware-jh).
- [howto-vince.md](howto-vince.md) is the frozen legacy guide for that
  baseline — it is not updated and not a reference point for current facts.
- Build products (`*.o`, `*.d`, `tester`, `test_bcm2835`, `tester.log`, the
  `TESTS` link) are local to the Pi and are not committed.

---

## 8. Bring-up log

Record each verified configuration; promote steps above from "derived" to
"verified" when a row confirms them.

| Date | Pi model / OS | GCC/G++ | Build | Reg verify (diag `6→2`) | UUT power check | Module / result | Notes |
|---|---|---|---|---|---|---|---|
| 2026-10-26 | Pi Zero W Rev 1.1, Raspbian 13 trixie Lite 32-bit, kernel 6.18 | 14.2.0 | OK, 2 warnings | — | — | — | **firmware-vince baseline** (see [howto-vince.md](howto-vince.md) §7): program starts, menu + `tester.log` OK, no tester board attached yet |
| 2026-11-08 | Pi Zero W Rev 1.1, Raspbian 13 trixie Lite 32-bit, kernel 6.18 | 14.2.0 | OK, **0 warnings** | — | — | — | **bcm2835 library v1.55 → v1.75** (§ 1 Pi model table): clean rebuild, `sudo ./test_bcm2835` passes, `./tester` starts on real GPIO (init, directions, pull-ups), mapping verified, EOF exit 2 (Q32); the two v1.55 `-Wpointer-to-int-cast` warnings are gone (fixed upstream v1.61/v1.73). Pi 4 still untested on hardware |
| 2026-11-08 | Pi 3 Model B Rev 1.2 (`flipchiptester2`), Raspberry Pi OS 13 trixie **64-bit** (aarch64, kernel 6.18) | 14.2.0 | OK, 0 warnings | — | — | — | bcm2835 v1.75 on BCM2837/aarch64: clean build, `sudo ./test_bcm2835` passes, `./tester` starts on real GPIO, mapping verified, EOF exit 2 — first non-Zero platform confirmed (a Stearns board turned out to be attached, see next row) |
| 2026-11-08 | Pi 3B (`flipchiptester2`) **+ attached Stearns board** | 14.2.0 | OK, 0 warnings | **OK** — `reg_init_and_verify() returns 0`, all 5 MCP23S17 over the 5-lane SPI | switch off: `returns 1 / power is not on` (as expected) | — | **first SPI contact with the real expanders.** Q33-fixed diag `2` output test: 3 clean sweeps over the 66 plain fingers, **0 pattern mismatches** (walking `LH` readback correct incl. the inverted E lane); diag menus driven via scripted stdin over ssh |
| 2026-11-08 | Pi 3B (`flipchiptester2`) + Stearns board + **M113 module in socket** | 14.2.0 | OK, 0 warnings | OK | **OK** — UUT power on, verified | **M113, `M113.TST` (Vince's TESTS mirror): pass, all vectors** | **first full module test under firmware-jh on real hardware** — the whole stack (load `.TST`, init, drive/sample/compare) verified end to end; the tester is operational |
| 2026-11-10 | **Pi 4 Model B Rev 1.4, 8 GB** (`flipchiptestgen`), Raspberry Pi OS 13 trixie **64-bit** desktop (aarch64, kernel 6.18, root on USB disk) **+ attached Stearns board, empty socket** | 14.2.0 | OK, 0 warnings (via `fct_sync.py --build`) | **OK** — `reg_init_and_verify() returns 0` | switch on, empty socket: `returns 1 / UUT power is OFF` (needs a module, § 6.2) | — | **first BCM2711 platform**: bcm2835 v1.75 runs on the Pi 4 (`bcm2835_init` ok via `/dev/gpiomem`, group `gpio`), SPI readback over the status bits BCM 16–23 works (the v1.60 pull-up path); diag `2` walking one: 3+ clean sweeps, **0 steps with pattern mismatch**. Pi set up the same day: ssh key, `fct_sync.py` push (2714 files), `bootstrap-debian.sh` (Icarus 12.0, cocotb 2.1.0 from sdist) — cocotb replays M113/M212 pass in 2.4 s / 2.6 s (Pi 3: 9.5 s / 10.4 s) |
| 2026-11-10 | Pi 4B (`flipchiptestgen`) + Stearns board + **M113 module in socket** | 14.2.0 | OK | OK | **OK** — `UUT power is okay` | **M113, `M113.TST`: pass, all vectors** (`--run`, exit 0) | the RPi 4 is the tester controller from here on (decision 005 target); the 3B `flipchiptester2` is retired |
| 2026-11-11 | Pi 4B (`flipchiptestgen`) + Stearns board + M113 in slot A | 14.2.0 | OK, 0 warnings (`make libfctpin-stearns26.so`) | OK (via library) | OK (via library; switch-off correctly refused `E_POWER`) | **M113 gate E1 truth table through `libfctpin-stearns26.so`: 4/4 correct, other 9 gates checked; 10⁶-toggle sweep 55.2 s, 0 mismatches** | **I1 complete**: fctpin ABI + backend verified by `fctpin_smoke.py` (31/31 via ctypes); measured SPI floor **55 µs/vector** with readback, 31 µs drive-only — the assumed ~1 ms was 18× too pessimistic; R-TOGGLE settled |
