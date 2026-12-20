<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# How-to: install, operate and debug Vince's original tester firmware

> **Frozen legacy document** (copied 2026-11-08 from `howto.md`, no longer
> updated). It describes bring-up of Vince's unmodified `firmware-vince/`
> as the known-good baseline. The live guide for the current firmware is
> [howto.md](howto.md).

Practical guide for getting `firmware-vince/` — Vince Slyngstad's Raspberry Pi port
of Warren Stearns' tester program for DEC flipchip modules — running unmodified on the original
`Stearns` board, as the known-good baseline before any rework.

> **Status: source-grounded draft.** Every statement below is derived from the
> code in this directory ([tester.c](../firmware-vince/tester.c), [dos.c](../firmware-vince/dos.c),
> [conio.c](../firmware-vince/conio.c), [Makefile](../firmware-vince/Makefile)) and Vince's notes
> ([README](README), [Pi-Setup.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/RasPi/Pi-Setup.txt) — upstream; mirror copy [../../mirrors/so-much-stuff-tester/RasPi/Pi-Setup.txt](../../../data/mirrors/so-much-stuff-tester/RasPi/Pi-Setup.txt)).
> Nothing has been verified on our own hardware yet. Mark steps as verified in
> [§7 Bring-up log](#7-bring-up-log) as the real bring-up proceeds.

Scope: this guide covers software only. PCB build, Vince's three board fixes and the
IC6 jumper block are in [../pcb/assembly.md](../pcb/assembly.md); the Pi
adapter cable is in [../rpi-cable/](../rpi-cable/README.md); the `.TST` file
format is in [../../module_tests/format/stearns-format.md](../../../module_tests/format/stearns-format.md).

---

## 1. How the software talks to the hardware

Useful to know before debugging anything:

- The program is the **old DOS/Windows LPT program**, nearly unchanged.
  Vince replaced only the port I/O: [dos.c](../firmware-vince/dos.c) emulates `_inp()`/`_outp()`
  on Pi GPIOs, [conio.c](../firmware-vince/conio.c) emulates `_getch()`/`_kbhit()`.
- GPIO mapping (BCM numbers, from `dos_bcm2835()` / `do_inp()` / `do_outp()`):

  | LPT register | Pi GPIO | Pi direction | Notes |
  |---|---|---|---|
  | Data (0x378) D0–D7 | BCM 8–15 | output, no pull | only register actually written |
  | Status (0x379) | BCM 16–23 | input, pull-up | inversion compensates for the removed LS06 (IC6) |
  | Control (0x37A) | (BCM 24–31) | — | writes ignored |

  BCM 8–11 are also the SPI0 pins and BCM 14/15 the UART, which is why the
  Pi's **serial port and SPI interface must stay disabled**.
- Over these bits the program bit-bangs SPI to the tester's port-expander
  chips (5 × 16 bit = 80 driver bits, 72 of which reach the two module
  slots A and B).
- GPIO access goes through the bundled **bcm2835 library v1.55 (2018)** via
  `/dev/gpiomem` (no root needed, but group `gpio`).
- **Every line printed is also appended to `tester.log`** in the current
  directory (`print()` in [tester.c](../firmware-vince/tester.c)). The log is never truncated.

### Pi model compatibility

| Pi | Expectation |
|---|---|
| Pi Zero W, Pi 3 | Vince's platform (Pi 0W in [3D box](../3d-print/)) — expected to work |
| Pi 4 | **Unverified.** Library 1.55 predates BCM2711; its pull-up/down code uses the old registers, so the Pi-side pull-ups on BCM 16–23 may not be set |
| Pi 5 | **Will not work** — GPIO is on the RP1 chip, which the bcm2835 library cannot drive |

---

## 2. Installation

### 2.1 Prepare the Pi

Vince's [Pi-Setup.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/RasPi/Pi-Setup.txt) was written for an older
Raspberry Pi OS with the default user `pi`. With today's images:

1. Flash **Raspberry Pi OS Lite** (32-bit works on every supported model) with
   Raspberry Pi Imager. In the Imager settings (*OS customisation*):
   - hostname **`flipchiptester`**
   - username **`tester`**, password **`tester`**, Wi-Fi, locale
   - **enable SSH**

   No monitor/keyboard needed. The user created by Imager is the primary
   user of the image and is automatically a member of `gpio` and `sudo`,
   so Vince's separate `adduser` step is not needed.
2. Boot the Pi and **wait — first boot takes several minutes** on a Pi Zero
   (filesystem resize, user creation, SSH host keys, one automatic reboot).
   During that time the Pi already answers pings, partly with losses, but
   SSH is refused. Observed 2026-10-26: SSH open about 5 minutes after the
   first ping reply. Check from the PC:

   ```powershell
   ping flipchiptester                        # resolved via the router's DNS
   Test-NetConnection flipchiptester -Port 22 # TcpTestSucceeded must be True
   ```

   If the hostname does not resolve, find the Pi by its MAC prefix
   (`B8-27-EB` = Pi Zero W / Pi 3, `DC-A6-32`/`E4-5F-01` = Pi 4):
   `Get-NetNeighbor -AddressFamily IPv4 | Where-Object LinkLayerAddress -match '^B8-27-EB'`
   (after a broadcast ping or a look at the router's client list).
   `flipchiptester.local` (mDNS) does not resolve from every Windows PC.
3. Log in via SSH (`ssh tester@flipchiptester`, password `tester`), then
   `sudo raspi-config`:
   - *Interface Options → Serial Port*: login shell **No**, hardware **No**
   - *Interface Options → SPI*: **disabled** (default)
   - *Localisation*: anything not already set in Imager
4. Install the build tools:

   ```sh
   sudo apt-get update
   sudo apt-get install -y build-essential git
   ```

   Only if the image already has a different primary user (e.g. an old
   image with `pi`), create `tester` the way Vince did — by hand:

   ```sh
   sudo adduser --ingroup gpio --add_extra_groups tester
   sudo usermod -aG sudo tester
   ```
5. Check as `tester`: `id` must list group `gpio`, and
   `ls -l /dev/gpiomem` must show group `gpio` with `rw`.

For development, connect from the PC with **VS Code Remote-SSH** to
`tester@flipchiptester` (see the
[Stearns26 overview](../README.md#development-workflow)).

### 2.2 Get the sources and test vectors

The program needs `firmware-vince/` and a test vector directory linked as
`TESTS` — Vince's original set from the read-only mirror
[../../mirrors/so-much-stuff-tester/RasPi/TESTS/](../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS/):

```sh
git clone <this-repository> ~/flipchiptester     # or copy the tree over
cd ~/flipchiptester/tester-hw/stearns/firmware-vince
ln -s ../../mirrors/so-much-stuff-tester/RasPi/TESTS TESTS
ls TESTS/M216.TST                                 # must exist
```

(The historic SVN layout was `RasPi/src` + `RasPi/TESTS`, with `src/TESTS`
a symlink; the `TESTS` link above reproduces that.)

### 2.3 Build

```sh
make tester
```

Use **`make tester`, not plain `make`**: the default target `all` also builds
`tarball.gz`, which runs `tar` over `../src` and `../TESTS` — directories that
exist only in the historic SVN layout. Plain `make` therefore builds the
binary and then fails with a tar error.

**Verified 2026-10-26** on Raspbian 13 (trixie), gcc 14.2.0, Pi Zero W:
builds cleanly with only 2 warnings (`-Wpointer-to-int-cast` in the bcm2835
library), 80 kB ARM binary, starts and shows the main menu. Expect the same
on any current image; if a future compiler stops with *errors*, record it in
[§7](#7-bring-up-log); a non-invasive workaround would be
`make tester CFLAGS="-I. -std=gnu89"`.

`make clean` removes the objects and the binary.

---

## 3. Before the first start

Program-independent checks, each with a clear stop point:

1. **Hardware** done per [../pcb/assembly.md](../pcb/assembly.md):
   Vince's three board fixes, **IC6 replaced by the jumper block** (without it, all status
   bits arrive inverted and register verification fails).
2. **Adapter cable** built and plugged in the correct orientation
   ([../rpi-cable/](../rpi-cable/README.md)).
3. **Tester power on, UUT power switch off** (yellow UUT LED dark),
   **no module inserted**.
4. **Nothing else uses the GPIOs.** With PiDP-8 software installed, SIMH must
   be killed — asking PiDP to "stop" is not enough
   (`ps -aef | grep pidp`, then `sudo kill <pid>`, per [README](README)).

---

## 4. Operation

### 4.1 Start and exit

```sh
cd ~/flipchiptester/tester-hw/stearns/firmware-vince    # TESTS and tester.log are relative
./tester                                  # no arguments: any argument = silent exit(1)
```

The program initializes the port-expander registers at start-up, then shows:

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

Menu choices are single keys (no Enter); file names and numbers are typed with
Enter. Exit with `9`, `Q` or `Esc`.

### 4.2 Main menu

| Key | Function |
|---|---|
| `1` | Load a test file. Type e.g. `m216.tst`; the program builds `tests\m216.tst`, upper-cases it and turns `\` into `/` → opens **`TESTS/M216.TST`**. On failure it lists `TESTS/`. |
| `2` | Step delay 0–100 (only slows printing modes) |
| `3` | Trigger step 1…n: the red2 LED lights on that step — scope trigger |
| `4` | Run test: first checks registers and **UUT power**, then opens the test menu (§4.3) |
| `5` | Output loading test (only for files with `O` columns) |
| `8` | Diagnostics (§5.3) |

**File-name caveat:** because the name is always upper-cased, files with
lower-case names on the (case-sensitive) Pi file system cannot be loaded —
currently `7410.tst`, `74h00.tst`, `16dip.tst`, `z_really_big.tst` and all
`*.new` drafts. Load those via an upper-case symlink, e.g.
`ln -s 74h00.tst TESTS/74H00.TST`.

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

This reconstructs the end of Vince's sequence, which is garbled in
[Pi-Setup.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/RasPi/Pi-Setup.txt):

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

## 5. Debugging

Classify the failure first — installation, tester communication, or the
module under test.

### 5.1 Installation and start-up

| Symptom | Cause / remedy |
|---|---|
| PuTTY: "Couldn't agree a key exchange algorithm" | PuTTY older than 0.68. Raspbian 13's OpenSSH 10 offers only curve25519/ecdh/mlkem kex, no classic DH groups. Update PuTTY (≥0.68, better current) or use Windows' built-in `ssh tester@flipchiptester` |
| `bcm2835_init: Unable to open /dev/gpiomem` | user not in group `gpio` (log in again after `adduser`/`usermod`), or `/dev/gpiomem` missing |
| `FATAL ERROR: could not open 'log file': tester.log` | current directory not writable |
| program exits immediately without output beyond the banner | started with arguments |
| `could not open test file.` | wrong directory, missing/broken `TESTS` link, or lower-case file name (§4.2) |
| terminal shows no echo after the program was killed (`Ctrl-C`) | the terminal reset only runs on normal exit; type `stty sane` + Enter |
| everything fails although wiring is right | another GPIO user (PiDP/SIMH), or serial/SPI still enabled on BCM 8–15 |

### 5.2 Tester communication

| Message | Meaning |
|---|---|
| `did not verify registers after initialize (chip reset)` | SPI read-back of the port expanders failed: tester not powered, cable missing/reversed, IC6 jumper block missing, Pi model incompatible (§1) |
| `UUT power is OFF` | UUT switch off — or, if the yellow LED is lit, a power-pin sensing problem (power on AA2, GND on AT1/AC2/BT1/BC2) |

Narrow it down in the diagnostics menu (§5.3): first `3`, then `6 → 2`, then
`6 → 6`.

### 5.3 Diagnostics menu (`8`)

Safety column: what the function drives. **Run the driving functions only
without a module inserted.**

| Key | Function | Drives pins? |
|---|---|---|
| `1` | Edge-finger **input** test (Vince: "card edge input test"): shows every pin level change live on a slot A/B map; pull-ups on — touch pins with ~100 kΩ to ground. Green LED = power pins OK, red2 = exactly one pin low | no (inputs only) |
| `2` | Edge-finger **output** test: walking one across all pins — follow with a logic probe | **yes** |
| `3` | `tester_init_and_uut_power_verify` — same check as before every test run | no |
| `6` | Register tests: `1` init, `2` init + verify (reset chips), `3` inputs with pull-ups, `4` **toggle all outputs**, `5` read all registers, `6` read GPIO registers (no changes), `9` back | `4`: **yes — every driver bit including power/ground positions**; never with a module inserted |
| `7` | SPI primitives: init/open/close, open+close loop and transfer loop for the scope | SPI lines only |
| `8` | Raw emulated-LPT access — the lowest level, below SPI: `S` watch status bits live, `D` then `0`–`7` toggle data bits (check on BCM 8–15 / adapter with a probe), `C` control (ignored on the Pi), `R` SPI init; any other key leaves | data bits |
| `9` | back to the main menu | |

Loops (diag `1`, `2`, scope modes) end with any key.

### 5.4 Module failures

- Confirm the tester first with a known-good module of the same type.
- Re-run with `space` (single step) and `P`/`A` to see the failing pins.
- Use `3` (trigger) + `S` (scope mode) to look at a failing step on the scope.
- The full session is in `tester.log` — keep it with the bring-up notes.

---

## 6. Ground rules for this directory

- `firmware-vince/` stays **Vince's code, unmodified** (baseline and fallback).
  Fixes and new features go to sibling `firmware-*/` directories.
- Build products (`*.o`, `tester`, `tester.log`, the `TESTS` link) are local
  to the Pi and are not committed.

---

## 7. Bring-up log

Record each verified configuration; promote steps above from "derived" to
"verified" when a row confirms them.

| Date | Pi model / OS | GCC | Build | Reg verify (diag `6→2`) | UUT power check | Module / result | Notes |
|---|---|---|---|---|---|---|---|
| 2026-10-26 | Pi Zero W Rev 1.1, Raspbian 13 trixie Lite 32-bit, kernel 6.18 | 14.2.0 | OK, 2 warnings | — | — | — | Imager user `tester` is in `gpio`; `build-essential` preinstalled, only `git` added; first boot ≈5 min before SSH; program starts, menu + `tester.log` OK (no tester board attached yet) |
