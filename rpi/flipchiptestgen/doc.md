<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-13; change history: git. -->

# flipchiptestgen — development RPi (Pi 4, separate case)

JH's **private test-development machine**: verifies Verilog models and test
procedures against the **Icarus simulation model and the physical module**
(dual execution, decision
[005](../../../organization/decisions/005-execution-placement-fctpin.md)).
Built into a **separate case** and connected to the Stearns tester board via
the RPi cable ([tester-hw/stearns/rpi-cable/](../../stearns/rpi-cable/README.md)).
The production counterpart is [flipchiptester](../flipchiptester/doc.md)
(Pi Zero W, in the tester case, multiple users).

| | |
|---|---|
| Pi model | Raspberry Pi 4 Model B Rev 1.4, 8 GB (BCM2711) |
| Hostname | `flipchiptestgen`, user `tester` |
| OS | Raspberry Pi OS 13 trixie 64-bit desktop (aarch64), root on USB-SATA SSD |
| Role | **test generator** — test development: cocotb + Icarus + `libfctpin-stearns26.so`, firmware builds, `.TST`/`.fctest` runs |
| Users | private (JH only) |
| Status | tester controller at JH's site since 2026-11-10 (bring-up history: [firmware-jh/howto.md](../../stearns/firmware-jh/howto.md) § 8, [workflow.md](../../../organization/workflow.md) RES-HW) |

## BOM

Why a Pi 4 and not the Zero W of the production unit:

- **The only model that fits both ends** (noted 2026-11-14): the Pi 4 is
  the **last generation whose GPIO/SPI block is the BCM2835 one** — the
  firmware drives it through the bcm2835 library exactly as on the Zero W
  production unit, one source tree for both (Pi 5: GPIO moved to the RP1
  southbridge, bcm2835 library unusable — table in
  [firmware-jh/howto.md](../../stearns/firmware-jh/howto.md) "Pi model
  compatibility"; the 40-pin header *pinout* is the same on every Pi, the
  register interface is not); and it is the **first generation with
  USB 3.0** (own PCIe lane, no longer shared with Ethernet as on the
  Pi 3) — the prerequisite for the SATA SSD below.  Pi 3 and earlier fail
  the second criterion, the Pi 5 the first.
- **CPU power for simulation** — Icarus compiles and cocotb replays run on
  this machine (decision 005); the Pi 4 is ≈ 4× faster than a Pi 3
  (M113/M212 replays 2.4 s / 2.6 s vs. 9.5 s / 10.4 s) and builds cocotb
  from source in ≈ 3 min instead of ≈ 10.
- **RAM 8 GB** — two consumers (noted 2026-11-14): (a) the test trace
  is held **in memory until interpreter exit** and written once
  (`module_tests/tools/dut.py`, ≈ 90 B per set/get/check record): realistic
  runs are MBs, but a worst-case exhaustive sweep (10⁶ steps, every finger
  recorded) reaches ≈ 4 GB — 8 GB makes a streaming trace design
  unnecessary (requires the 64-bit OS: 32-bit caps a process at ≈ 3 GB);
  (b) headroom for the development toolchain on the Pi itself (desktop
  image, VS Code server / Remote-SSH with GitHub Copilot, remote debugger,
  GTKWave for waveforms, KiCad) instead of only via ssh.
- **External SSD instead of microSD** — the USB 3.0 SATA SSD as root
  filesystem is markedly faster (random I/O for compiles, pip, git) and
  far more robust against write wear than an SD card.  The wear argument
  is the one that matters for test runs: the `.fst` waveform is the only
  artifact **streamed to disk during a run** (Icarus writes value changes
  continuously; small per step, never I/O-bound, but exactly the pattern
  that kills SD cards), the trace is a single write at exit.

### RPi core

| Qty | Part | Note |
|---|---|---|
| 1 | Raspberry Pi 4 B, 4/8 GB | 8 GB unit in use |
| 1 | RPi power supply 5.1 V 3 A (USB-C) | **feeds the whole chain**: Pi, Stearns board and UUT (see "Power" below) |
| 1 | USB-C inline power meter (V/A, QC/PD capable) | ebay [800294165107](https://www.ebay.de/itm/800294165107) "USB C Tester Strommessgerät Spannungsmesser Multimeter QC PD", 19,95 €; plugged between PSU and Pi to **verify that the RPi PSU can drive the UUT** — read the total current with a module inserted and UUT power switched on, compare against the 3 A rating |
| 1 | Set of glue-on heatsinks for the RPi chips | ebay "Kühlkörper Aluminium für Raspberry Pi 4 Model B 8 Stück mit Wärmeleitband", 8,99 € |
| 1 | USB 3.0 → SATA adapter, **chip must be ASMedia ASM1153** | ebay "USB 3.1 Typ A Festplattenadapter für SATA SSDs, 2,5 / 3,5\" (ohne Netzteil)", 12,28 €; carries the 2.5″ SSD (root filesystem) |

For the interactive first-time setup only: HDMI cable, USB keyboard, mouse.

### Power

One supply: the Pi's USB-C PSU powers the Pi 4, and the +5 V travels on
through the RPi cable (PC1 pins 1/2, ECO
[E9](../../stearns/pcb/eco.md) wires) into the Stearns board's `VCC`
rail — unswitched board logic, and via the front switch the UUT (`VPP`).
This is the **reverse of the direction used by the production unit
[`flipchiptester`](../flipchiptester/doc.md)** and described in
[pcb/circuits.md](../../stearns/pcb/circuits.md) "Power" / the
[rpi-cable readme](../../stearns/rpi-cable/README.md) (tester powers
the Pi; both carry an update note dated 2026-11-13). Nothing is
connected to the board's MTA `POWER` connector in this setup. The cable
adapter is identical in both directions — **R1 = 0 Ω always** (Vince's
1 Ω inrush value is not used on any JH build).

Budget check (open): Pi 4 under cocotb load ≈ 1–1.5 A, board logic
(5 × MCP23S17, LEDs) well under 0.1 A, M-series module typically
0.1–0.5 A — the USB-C meter above gives the measured total; record it
here.

### Case mechanics

3D prints — origin:
[thingiverse.com/thing:4715068](https://www.thingiverse.com/thing:4715068/files)
"Raspberry Pi 4 super silent case with 2.5 HDD(SSD) mount" by Zdendys.
Originals + JH's modifications in [case-4715068/](case-4715068/)
(moved 2026-11-13 from `tester/stearns26/3d-print/`); printed parts:

| File (in `case-4715068/files/`) | Part |
|---|---|
| `flipchiptestdev-bedna3logo.stl` | case body, JH mod (logo) |
| `flipchiptestdev-bok1-cable.stl` | side 1, JH mod (cable cutout) |
| `flipchiptestdev-bok2-cable.stl` | side 2, JH mod (cable cutout) |
| `HDD_frame_to_RPI.STL` | HDD/SSD frame, unmodified original |

(The `flipchiptestdev-` prefix is an earlier working name of this machine —
the hostname is `flipchiptestgen`.)

Screws:

| Qty | Screw | Joins |
|---|---|---|
| 2 | M3 × 10 | SSD on HDD frame |
| 4 | M2 self-cutting | RPi to HDD frame |
| 4 | M3 × 15 countersunk (Senkkopf) | HDD frame – SSD |
| 8 | Spax 3 × 15 | bok1, bok2 to bedna3logo |

## Provisioning

Toolchain scripts live here in [bootstrap/](bootstrap/README.md)
(`bootstrap-win.ps1` for the PC, `bootstrap-debian.sh` for this Pi,
`fct_sync.py`, `requirements.txt`; moved 2026-11-13 from the repo root).
Fresh-Pi sequence (all details in [bootstrap/README.md](bootstrap/README.md)
and [firmware-jh/howto.md](../../stearns/firmware-jh/howto.md) § 2):

1. **OS flashing with [Raspberry Pi Imager](https://www.raspberrypi.com/software/)**:
   Raspberry Pi OS 64-bit desktop (trixie) directly onto the USB-SATA SSD
   (the Pi 4 boots from USB without an SD card; EEPROM boot order default
   is SD first, then USB); in *OS customisation* set hostname
   `flipchiptestgen`, user `tester`.
2. **Enter the WiFi SSID and key** (Imager "OS customisation" or
   `raspi-config` → System Options → Wireless LAN) and enable SSH
   (Interface Options); reboot.
3. **Verify ssh access** from the PC: `ssh tester@flipchiptestgen` (password
   login; must work before HDMI/keyboard are removed).
4. From the PC: `fct_sync.py --install-key`, then `fct_sync.py` (pushes the
   managed tree to `~/retrocmp` — decision
   [006](../../../organization/decisions/006-pc-pi-sync-fct-sync.md)).
5. `ssh -t tester@flipchiptestgen bash ~/retrocmp/dec/flipchiptester/tester-hw/rpi/flipchiptestgen/bootstrap/bootstrap-debian.sh`
   — Icarus, venv, cocotb (from sdist, ≈ 3 min), sudo NOPASSWD drop-in.
6. `fct_sync.py --build` — builds firmware-jh on the Pi.

First run protocolled 2026-11-10 in
[cocotb-install-notes.md](../../../module_tests/research/tools/cocotb-install-notes.md).
