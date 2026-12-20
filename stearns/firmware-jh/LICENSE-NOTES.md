<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# firmware-jh — license notes and provenance

Status 2026-10-28. This records what is *known* about the rights situation of
the code and hardware this directory derives from, so the question does not
get lost. It is a findings list, not legal advice.

## 1. Provenance chain of the firmware

| Stage | Who / when | Where | License statement |
|---|---|---|---|
| DOS tester program `tester.c` (MSVC 1.52, LPT port) | Warren Stearns, ~2012–2017 | — (Warren's PC) | none |
| Release of software + test vectors to the community | Doug Ingraham, early 2018 | so-much-stuff.com SVN `trunk/pdp8/warren/` | none |
| Raspberry Pi port (`dos.c` GPIO-LPT emulation, `conio.c`, Makefile; `tester.c` edits tagged `VRS`) | Vince Slyngstad, 2018–2021 (`$Id: tester.c 5169 2021-12-17 vrs $`) | `trunk/pdp8/warren/RasPi/src/` → [../firmware-vince/](../firmware-vince/) | none |
| C++ port and extension (this directory) | J. Hoppe, 2026 | `tester-hw/stearns/firmware-jh/` | **to be decided** (see § 5) |

The hardware repository's [LICENSE](../../LICENSE) grants MIT terms for
original software to the extent Joerg Hoppe can license it. It does not
license this derived firmware as a whole; the permissions below are still
needed.

Searched for license text: every file of `firmware-vince/`, the full SVN
trees upstream (<https://svn.so-much-stuff.com/svn/trunk/pdp8/warren/> and
`…/trunk/Eagle/projects/Stearns Tester/`; the former local checkout
`data/mirrors/so-much-stuff-svn/` was deleted 2026-10-31) and
the HEAD snapshot `data/mirrors/so-much-stuff-tester/` (`.c .h .txt .md .sch .brd`),
plus the project pages
<https://so-much-stuff.com/pdp8/repair/fc-tester.php> and
<https://so-much-stuff.com/pdp8/repair/fc-tester/pi-tester.php>.
Result: **no license, no copyright line** on any Stearns/Ingraham/Slyngstad
file. The only statement of intent is on the project page:

> "Along with the software from Doug, it was hoped that we could commemorate
> Warren's work and make testers available for those who need them."

Default legal position therefore: ordinary copyright ("all rights
reserved") held by Warren Stearns' heirs, Doug Ingraham and Vince Slyngstad
for their respective contributions — published with an evident wish to be
reused, but without a formal grant. The note "free to use, copyright notice
must be retained" in [../../mirrors/README.md](../../../data/mirrors/README.md) is
our own summary, not a quotation.

## 2. Provenance of the hardware

| Item | Who | Where | License |
|---|---|---|---|
| Tester prototype (hand-wired, MCP23S17 × 5 on LPT) | Warren Stearns | — | none |
| Eagle capture `Stearns.sch/.brd`, variants `StearnsN2b`, RPi adapter `raspi.sch/.brd`, Gerbers | Vince Slyngstad, 2014–2021 | `trunk/Eagle/projects/Stearns Tester/` → [../pcb/](../pcb/) (KiCad conversion), [../rpi-cable.mirror/](../rpi-cable.mirror/) | none |
| 3D box / card guides | Vince Slyngstad | `trunk/3D/FCTester/` → [../3d-print/](../3d-print/) | none |

Same situation: no license declared anywhere.

## 3. Third-party components inside firmware-vince / firmware-jh — these DO have licenses

| Component | Files here | Author | License | Consequence |
|---|---|---|---|---|
| bcm2835 library **v1.75** (2022; upgraded 2026-11-08 from Vince's v1.55 for Pi 4/BCM2711 support) | `bcm2835.c`, `bcm2835.h`, `test_bcm2835.c` | Mike McCauley, © 2011-2013 | **GPL v3** since v1.63 (2020-03-07): header § "Open Source Licensing GPL V3", upstream `COPYING` = plain GPL-3.0 text (no "or later" grant beyond the GPL's own § 14 option); or paid commercial license (airspayce.com). Vince's bundled v1.55 was GPL v2. | `tester` links this statically → **a distributed binary must be GPLv3-compatible**, source must be offered. |
| `_kbhit()` termios snippet | formerly `conio.c` (and Vince's reference copy `kbhit.txt`, deleted here), now in `console.cpp` (`Console::init_terminal/kbhit`) | Morgan McGuire (morgan@cs.brown.edu), as circulated on the web | none stated | Trivial (≈10 lines, standard termios idiom); rewritten in the port. Attribution kept as a comment in `console.cpp`. |
| MS-DOS `_inp/_outp/_strupr/_getch` API names | `dos_compat.h`, `lpt_port.h`, `console.h` | Microsoft (API names only) | n/a | Names only, no Microsoft code. |

## 4. Related community derivatives (precedent, not permission)

| Project | License | Note |
|---|---|---|
| RICM "Warrens_Flipchip_Tester" (M. Thompson), [../../mirrors/ricm-tester/](../../../data/mirrors/ricm-tester/) | GPL-3.0 | C# GUI + FTDI SPI cable + curated vectors; same Stearns vector format. Published under GPL-3.0 although the upstream is unlicensed — presumably with the authors' blessing, but RICM cannot relicense Warren's code for third parties. |
| brs-tester (A. Sandahl / M. Thompson), [../../mirrors/brs-tester-main/](../../../data/mirrors/brs-tester-main/) | GPL-2.0 (code), GFDL-1.3 (manual) | Independent design, not derived. |
| G-Wiley Flip_Chip_Test_System | **none** | Private study only (see data/mirrors/README.md). |

## 5. Consequences for firmware-jh

1. **Private use / in-house builds:** no issue.
2. **Publishing firmware-jh** (repo, binaries, boards) makes it a *derivative work*
   of code and hardware with no previously identified license. On 2026-12-20,
   JH confirmed permission to publicly redistribute the full repository
   snapshot and its history, including Vince Slyngstad's firmware and hardware
   contributions and Warren Stearns' original program and vectors (permission
   from Vince Slyngstad and Doug Ingraham or Warren's authorized rights holder).
   The permission was described as permission to redistribute; it is not
   treated here as a general license for downstream use, modification, or
   sublicensing. Observe any conditions from the permission and retain the
   attribution in § 5.4.
3. **Downstream license choice for the combined firmware (still open):**
   **GPL-2.0-or-later** remains the practical option — compatible with
   RICM's habit of GPL'ing the family and with McCauley's bcm2835 v1.75
   (GPLv3 since v1.63): the
   combined *distributed binary* is then effectively GPLv3.
   **GPL-2.0-only would now conflict** with the upgraded library (until
   2026-11-08 the bundled v1.55 was GPLv2 and the conflict ran the other
   way). If GPLv3 must be avoided: bcm2835 v1.60–1.62 are the last GPLv2
   releases that already support the Pi 4, or replace the dependency (own
   `/dev/gpiomem` mmap inside `Bcm2835Gpio`, or libgpiod = LGPL-2.1).
4. **Attribution regardless of license:** keep the names Warren Stearns,
   Doug Ingraham, Vince Slyngstad (and Mike McCauley, Morgan McGuire) in the
   README and keep the `$Id … vrs $` lineage in the program banner.
5. **Test vectors** (`../../mirrors/so-much-stuff-tester/`, `../../mirrors/ricm-tester/`, flipchips DB `*.tst`): same unlicensed status
   (Stearns/Ingraham, some RICM GPL-3.0, some G-Wiley unlicensed) — see
   [../../module_tests/format/stearns-format.md](../../../module_tests/format/stearns-format.md) and
   [../../mirrors/README.md](../../../data/mirrors/README.md) for per-set origin.

## 6. Open actions

- [x] Obtain permission to publicly redistribute the full repository snapshot
  and history, including the upstream firmware, hardware, program, and vectors
  — confirmed by JH 2026-12-20. Permission to redistribute does not itself
  settle downstream licensing.
- [ ] Record the permission details and any conditions alongside this file.
- [ ] Decide the license for the combined firmware. The
  [hardware LICENSE](../../LICENSE) already licenses original JH software
  under MIT; that grant does not cover the combined firmware. The GPL
  compatibility considerations in § 5 still apply.
- [x] Check upstream bcm2835 `COPYING` for "or later" wording; decide whether to keep or replace `bcm2835.c` — **done 2026-11-08**: kept McCauley's library (well-tested mainstream, timers/SPI/I2C available if ever needed) and upgraded to v1.75 for Pi 4 support; upstream `COPYING` is the plain GPL-3.0 text (license changed GPLv2 → GPLv3 at v1.63), consequences in § 3 and § 5.3.
