<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-13; change history: git. -->

# flipchiptester — production RPi (Zero W, in the tester case)

The **production configuration** of the Stearns26 tester: a Raspberry Pi
Zero W built **into the same case as the Stearns tester board**, used by
**multiple users** to run **prepared and exported tests** only. No test
development happens here — no cocotb/Icarus toolchain, no Verilog models;
see the sibling [flipchiptestgen](../flipchiptestgen/doc.md) for that.

| | |
|---|---|
| Pi model | Raspberry Pi Zero W (WLAN) |
| Hostname | `flipchiptester` |
| Role | **test executor** — runs prepared/exported module tests: `.fctest` with the end-user runner [`fctrun`](../../../fielduse/fctrun/doc.md) (specified 2026-11-18, decision [018](../../../organization/decisions/018-fctrun-end-user-runner.md), not implemented), `.TST` with firmware-jh's `tester` until `tst2fctest` (workflow I9) has converted the legacy set |
| Users | multiple |
| Mounting | inside the tester case, together with the Stearns board — mounted upside down under the tester PCB, ports through the +X wall cutout of JH's case [stearnstester-box-jh.scad](../../stearns/3d-print/stearnstester-box-jh.scad) (redesigned 2026-12-20 from the print [stearnstester-box-jh.stl](../../stearns/3d-print/stearnstester-box-jh.stl); Pi height parameter `pi_z`) |
| Power | **the tester is powered and feeds the Zero W**: +5 V into the board's MTA `POWER` connector → `VCC` → PC1 pins 1/2 (ECO [E9](../../stearns/pcb/eco.md) wires) → cable → Pi; R1 on the cable adapter = 0 Ω — exactly the direction in [pcb/circuits.md](../../stearns/pcb/circuits.md) "Power" (the dev unit `flipchiptestgen` runs it the other way round) |
| Status | built and provisioned (2026-11-13) |

This follows Vince Slyngstad's original deployment (Pi 0W in the
`TesterBox0w`; Volker Herrmann's tester is the same style). At JH's site
the board is instead connected to the RPi 4
[flipchiptestgen](../flipchiptestgen/doc.md); the Zero-W units are the
deployment for other users.

## Provisioning

Setup steps on a fresh SD card (interactive first boot with HDMI/keyboard,
or preset in Raspberry Pi Imager):

1. **OS flashing with [Raspberry Pi Imager](https://www.raspberrypi.com/software/)**:
   Raspberry Pi OS **Lite, 32-bit** (the Zero W's BCM2835 is armv6 — no
   64-bit image boots on it) onto the microSD card; in *OS customisation*
   set hostname `flipchiptester`, user `tester`.
2. **Enter the WiFi SSID and key** (Imager "OS customisation" or
   `raspi-config` → System Options → Wireless LAN; the Zero W has no wired
   Ethernet, WLAN is the only link).
3. Enable SSH (`raspi-config` → Interface Options), reboot.
4. **Verify ssh access** from the PC: `ssh tester@flipchiptester` (mDNS
   `flipchiptester.local` if the hostname does not resolve) — must log in
   before the monitor/keyboard are removed.
5. Firmware and test files, see below.

References:

- Vince's original instructions (historic, firmware-vince era):
  [Pi-Setup.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/RasPi/Pi-Setup.txt)
  upstream; mirror copy
  [data/mirrors/so-much-stuff-tester/RasPi/Pi-Setup.txt](../../../data/mirrors/so-much-stuff-tester/RasPi/Pi-Setup.txt).
- The [../flipchiptestgen/bootstrap/](../flipchiptestgen/bootstrap/README.md) scripts are **not** used here —
  they install the development toolchain (cocotb builds from source would
  take hours on the Zero W's armv6 core and are not needed to run tests).
- Tests and software reach the machine as **two zips unpacked into one
  directory**, built on the PC by `fielduse/fctrun/tools/fctpack.py`
  ([fctrun doc.md](../../../fielduse/fctrun/doc.md) § 5; decision 018 amendment
  2026-11-19, JH's proposal D): the **software zip** (`fctrun` sources,
  the firmware-jh backend sources statically linked, firmware-jh's
  `tester`, C self-test — sources only, no binaries) and the
  tester-independent **tests zip** (`fctests/` — all filed `.fctest` of
  the chosen groups, optionally Vince's `.TST` set and the schematics).
  `make` (gcc/g++/make only — on Raspberry Pi OS Lite already present)
  builds `fctrun` **and** `tester` for `.TST` and the Stearns diagnostics
  ([firmware-vince howto](../../stearns/firmware-vince/howto.md),
  [firmware-jh README](../../stearns/firmware-jh/README.md)). Updating
  tests = delete `fctests/`, unpack the new tests zip; no `~/flipchips`
  sync, no Python, no apt dependencies on this machine; provenance
  checks happened at pack time.

## Open questions

- Exact OS image/version and firmware line installed on the deployed
  Zero-W unit(s) (firmware-vince or firmware-jh?) — record here when known.
  Plan since 2026-11-18: `fctrun` + firmware-jh (decision 018); first
  build on a Zero W = fctrun acceptance item M3.
- BOM for this configuration (Pi Zero W, SD card, PSU) — the
  [flipchiptestgen BOM](../flipchiptestgen/doc.md) does not apply.
- Delivery path for exported tests to multi-user machines: **solved
  2026-11-19 — the `fctrun` tests zip** (tester-independent, any
  transport: download, USB, `scp`); the way back for `fctrun` result
  files (`results/*.result.json`) = copy by hand, or
  `fct_sync --pull-results` where the PC tooling exists (fctrun doc.md
  § 12 Q2, decided).
