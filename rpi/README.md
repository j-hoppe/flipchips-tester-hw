<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-13; change history: git. -->

# tester-hw/rpi/ — the tester's Raspberry Pi machines

The **same Stearns tester board with the same RPi cable**
([tester-hw/stearns/rpi-cable/](../stearns/rpi-cable/README.md)) is driven by two
different Raspberry Pi setups, one per role. Each machine has its own
`doc.md` (single source of truth: role, BOM, case, provisioning, status):

| | [flipchiptester/](flipchiptester/doc.md) | [flipchiptestgen/](flipchiptestgen/doc.md) |
|---|---|---|
| **Role** | **test executor** — runs prepared and exported tests | **test generator** — verifies Verilog models and test procedures against the Icarus model *and* a physical module |
| **Users** | multiple users | private (JH only) |
| **Pi model** | RPi Zero W | RPi 4 B, 4/8 GB |
| **Hostname** | `flipchiptester` | `flipchiptestgen` |
| **Case** | built into the same case as the Stearns tester board (JH's print `stearnstester-box-jh.stl`, source `stearnstester-box-jh.scad` in [../stearns/3d-print/](../stearns/3d-print/)) | separate case ([case-4715068/](flipchiptestgen/case-4715068/)), connected via the RPi cable to J3 (angled IDC on the tester PCB solder side, through the −X rim slot of the same box) |
| **Power** | tester is powered (MTA `POWER` connector) and feeds the Zero W through the cable — as [circuits.md](../stearns/pcb/circuits.md) describes | Pi USB-C PSU 5.1 V 3 A feeds Pi + board + UUT through the cable; budget checked with a USB-C inline meter ([doc.md](flipchiptestgen/doc.md) "Power"). Cable adapter R1 = 0 Ω on both |
| **Toolchain** | the `fctrun` **bundle** (end-user `.fctest` runner, C, menus — [fielduse/fctrun/](../../fielduse/fctrun/doc.md); implemented, first Zero W build W7 pending) which also builds firmware-jh's `tester` for `.TST`/diags — gcc/make only, no cocotb/Icarus, no Python, no DB sync | full: [flipchiptestgen/bootstrap/](flipchiptestgen/bootstrap/README.md) (Icarus, cocotb, venv, `fct_sync.py`) |
| **Status** | built and provisioned | operational tester controller since 2026-11-10 |

At JH's site only the RPi 4 `flipchiptestgen` is connected to the board;
the Zero-W configuration `flipchiptester` is the production deployment used
by other users.

Related: [flipchiptestgen/bootstrap/](flipchiptestgen/bootstrap/README.md) = per-OS
toolchain scripts (PC + `flipchiptestgen` only; moved here 2026-11-13 from the
repo root);
Vince's historic provisioning notes (firmware-vince era):
[Pi-Setup.txt](https://so-much-stuff.com/pdp8/trunk/pdp8/warren/RasPi/Pi-Setup.txt)
upstream (mirror copy in `../mirrors/so-much-stuff-tester/RasPi/`).
