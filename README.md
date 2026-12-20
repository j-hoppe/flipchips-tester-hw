<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-26; change history: git. -->

# WBS 1 — Tester hardware & firmware

The physical processor of the workflows (`P-TESTER`,
[organization.md](../organization/organization.md) § 4): the module tester
that drives and reads a specimen's fingers, its firmware, the `fctpin`
backend, and the RPi machines that control it. Folders moved here
2026-11-26 from the repo root (organization.md § 8.1). On 2026-12-20,
`tester/stearns26/` was renamed to `tester/stearns/`; the Stearns26
hardware name and `stearns26` backend ID did not change. Same day the
folder itself was renamed `tester/` → `tester-hw/` (avoids the name clash
with the repo `flipchiptester`). Git tracking was split on the same day;
the separate checkout stays at `flipchiptester/tester-hw/` for builds and
Pi sync. Links to the parent project assume that workspace layout.

The public destination is [j-hoppe/flipchips-tester-hw](https://github.com/j-hoppe/flipchips-tester-hw).
Public redistribution clearance for the full snapshot and its history was
confirmed by JH on 2026-12-20. The permission is for redistribution; it does
not itself grant broader downstream reuse rights. See the [LICENSE](LICENSE)
and [firmware and hardware license notes](stearns/firmware-jh/LICENSE-NOTES.md).

| Folder | WBS | Content |
|---|---|---|
| [stearns/](stearns/README.md) | 1.1 | own (JH) evolution of the Warren Stearns tester: PCB reworks, RPi cable, 3D prints, socket labels, `firmware-jh/` (C++17 line, `.TST` runner, `libfctpin-stearns26.so`), `firmware-vince/` (untouched baseline, excluded material) |
| [rpi/](rpi/README.md) | 1.2 | the tester RPi machines: `flipchiptestgen` (RPi 4, test development, incl. `bootstrap/` = per-OS toolchain setup and `fct_sync.py`) and `flipchiptester` (Pi Zero W, production unit) |
| [fct26-concept/](fct26-concept/doc.md) | 1.3 | FlipchipTester2026 — concept for an advanced tester (analog, timing); **parked** 2026-11-01 |
| [fault-interposer/](fault-interposer/doc.md) | 1.4 | DIL-16 fault interposer (2026-11-26): breakout between IC and socket, every pin individually isolable — the bench tool that injects open-pin faults (decision [022](../organization/decisions/022-gate-stuck-at-fault-class.md) came out of its first use on the M212B's E5.8); also a general DIL breakout box |

Contracts owned here: `C-FCTPIN` — [stearns/firmware-jh/fctpin.h](stearns/firmware-jh/fctpin.h)
(API v2 incl. the aux interface, decision
[011](../organization/decisions/011-tester-aux-interface.md)).
