<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# firmware-jh — JH's firmware line for the Stearns tester

My (JH) version and extension of Vince Slyngstad's Raspberry Pi firmware
for the Warren Stearns tester of **DEC flipchip modules** (currently the
M-series). Started 2026-10-28 as a verbatim copy of [../firmware-vince/](../firmware-vince/)
(Vince's original, seeded from `warren/RasPi/src`), which stays
**unmodified** as baseline and fallback per the ground rules in
[howto.md](howto.md) § 7. All fixes and new features
for the stearns26 project go here.

**State:** C++17 port of the C code, class per functional unit, behaviour
and `tester.log` output identical to firmware-vince (verified, see
[Verification](#verification)) **except for intentional fixes**, listed at
the top of [quirks.md](quirks.md) — currently Q31 (the slot-B power
channel, IC3 pin 23, is a sensed input instead of an output driven into
`VPP`), Q32 (EOF on stdin exits with code 2 instead of looping
forever), Q30 (banner and diag-menu wording: "DEC flipchip module
tester", "edge finger … test"), Q1 (the four probe pullups are now
actually enabled — tester.c's `&=` no-op corrected to `|=`) and the
2026-11-08 bug-fix batch Q2/Q5/Q8/Q25/Q26/Q27 (trigger message, `'P'`-only
loading tests accepted, diag bit index, malformed PINS lines rejected,
failure-analysis labels, `+`/`-` delay persists) and Q33 (the edge-finger
output test really drives its walking one; verified on real hardware
2026-11-08). **Operational on the physical tester** since 2026-11-08
(RPi 3B `flipchiptester2` + Stearns board): M113 tested with the original
`M113.TST`, pass — see the bring-up log in [howto.md](howto.md) § 8.
Since 2026-11-10 the controller is the **RPi 4 `flipchiptestgen`**
(BCM2711): clean build, SPI contact, diag `2` sweeps and the M113 test
re-verified on it the same day (§ 8 rows 2026-11-10).
**firmware-jh requires Vince's fix #1 / ECO E1 (R15 = 100 kΩ) on the
board.** All other inherited oddities are catalogued in quirks.md and kept.
Rights situation (upstream has **no license**; `bcm2835.c` v1.75 is GPLv3):
[LICENSE-NOTES.md](LICENSE-NOTES.md).

## Structure

```
main.cpp → CmdLine → MainMenu ─┬─ DiagsMenu
                               ├─ RunMenu ──► TestRunner ──► TesterHw ──► Mcp23s17Bank ──► SpiBus5 ──► LptPort ──► ILptIo
                               └─ TstReader ──► ModuleTest              PinMap ─┘                        ├─ GpioLptIo ──► Bcm2835Gpio ──► bcm2835.c
Console ◄── everyone                                                                                       └─ MockLptIo (--mock)
```

Identifiers follow the project vocabulary in
[organization/glossary.md](../../../organization/glossary.md) (module
test, pin table, step, stimulus/check, vector, run); the *printed* UI text is still Vince's
(log compatibility), see quirks.md Q29.

| Files | Class | Replaces (firmware-vince) | Responsibility |
|---|---|---|---|
| `console.h/.cpp` | `Console` | `print()`, `print_buffer`, `print_timestamp()`, `print_bin8()`, `get_a_key*()`, `conio.c` | Teed stdout + `tester.log` output (`printf`-style; log line-buffered since 2026-11-15, quirks Q34), termios raw mode, `kbhit/getch/get_line`; `echo_stdout=false` (2026-11-19) builds a **quiet** Console that writes the log file only — used by the `fctpin` backend, which lives inside a host process (`fctrun`, Python) and must not print there |
| `bcm2835_gpio.h/.cpp` | `Bcm2835Gpio` | `dos.c: dos_bcm2835()` | RAII wrapper around the C library; only file including `bcm2835.h` |
| `lpt_port.h/.cpp` | `ILptIo`, `GpioLptIo`, `LptPort` | `dos.c: _inp/_outp`, `tester.c: lpt_*` | LPT register bytes on GPIO 8–23 incl. LS06 inversion; data/status/control shadows + bit staging |
| `mock_lpt_io.h/.cpp` | `MockLptIo` | — (new) | Simulated LPT port with a model of the 5 MCP23S17 (POR, IODIR/GPPU/OLAT/GPIO, SPI protocol) |
| `spi_bus5.h/.cpp` | `SpiBus5` | `spi_*()`, `SPI_*_PIN_*` macros | 5-lane bit-banged SPI, one lane per chip; `attach()` (2026-11-15) joins a bus without the `init()` read-back/re-output glitch on RESET_N — for fctpin aux-only sessions (quirks Q19) |
| `mcp23s17.h/.cpp` | `Mcp23s17Bank`, `Regs80` | `reg_*()`, `REG_*` | 5 chips as one 80-bit register file; reset + verify |
| `pin_map.h/.cpp` | `PinMap` | `mapping[]`, `edge_pins`, pin tables, `set_default_*()`, `verify_power()`, `stage_pin()`, `verify_mapping()` | Board knowledge: finger ↔ channel ↔ chip/bit (`ChannelBit`), fixed channels (`CH_*`), defaults, self-check |
| `tester_hw.h/.cpp` | `TesterHw` | `tester_init_and_uut_power_verify()` | Façade: init+power check, set directions/pullups, drive, sample |
| `module_test.h` | `ModuleTest`, `PinColumn`, `Step`, `Vector` | `struct test`, `struct raw_test` | One loaded module test: pin table, direction/pullup masks, steps, source lines. For `.TST` each step *is* one vector (`TestRunner::resolve()` = identity) |
| `tst_reader.h/.cpp` | `TstReader` | `read_test()` | Parser for the classic `.TST` format. `.fctest` (format 3) is **not** read here: that is the separate end-user tool [../fctrun/](../../../fielduse/fctrun/doc.md) (decision 018, 2026-11-18), a client of `libfctpin-stearns26.so` |
| `test_runner.h/.cpp` | `TestRunner`, `RunMode` | `run_a_test()` body, `output_load_test()`, `print_*_heading()` | Run engine: resolve step → vector, drive/sample/compare, pin history, failure-mode matrix, run results and reports |
| `menus.h/.cpp` | `MainMenu`, `RunMenu`, `DiagsMenu` | `main()` loop, prompts in `run_a_test()`, `do_diags()` | Key → action dispatch only |
| `cmdline.h/.cpp` | `CmdLine`, `Options` | — (new; `argc != 1` used to `exit(1)`) | `-t -l -f --delay --run --check --mock -h` |
| `fctpin.h/.cpp` | C ABI (opaque `fctpin_session`) | — (new, 2026-11-11; **API v2** 2026-11-15; **API v3** 2026-12-13; **API v4** 2026-12-29) | `libfctpin-stearns26.so`: tester-neutral pin-level access API (decision 005, I1) over the same stack — batched `drive → settle → read`, pin table validated against `PinMap`, mock via `MockLptIo`; **aux interface** (decision 011, rules R10–R12): string-named `int32` items for the indicator roles, `probe[1..4]`, `power.uut.ok`, `raw.stearns26.*`, aux-only sessions that verify the expanders without resetting them; **sampled aux** (R13): `fctpin_sample_aux` enrols `probe[n].level` / `power.uut.ok`, `fctpin_exchange_sampled` returns them per vector from the pins' own 80-bit sample; **optional step clock** (R14): strobe and marker within the batch. Consumers: Python ctypes / cocotb `PhysicalDut`, `fctrun` |
| `fctpin_test_m113.cpp` | — (plain `main()`) | — (new, 2026-11-11) | **tutorial/reference client** of `fctpin.h`: the complete M113.TST procedure hard-coded (83 steps, original `.TST` lines as comments), run as one batched exchange — shows what `TstReader`+`TestRunner` boil down to at the pin level (`make fctpin_test_m113`; verified on the real M113: 83/0). Level 1 of the learning ladder in [module_tests/tutorials/](../../../module_tests/tutorials/README.md) (decision 007) |
| `dos_compat.h` | `dos_strupr()` | `dos.c: _strupr()` | DOS-style uppercasing (`\` → `/`) |
| `main.cpp` | — | `main()` head | Wires the stack, banner, mapping self-check, `--check`/`--run` paths |

Unchanged C: `bcm2835.c/.h` (McCauley; upgraded 2026-11-08 from Vince's
v1.55 to upstream v1.75 for Pi 4/BCM2711 support — Pi model table in
[howto.md](howto.md) § 1), `test_bcm2835.c` (its self-test, was
`test.c`). Kept for reference: Vince's `README`, `TODO`; the bring-up guide
for the unmodified baseline is frozen in [howto-vince.md](howto-vince.md)
(the live guide is [howto.md](howto.md)).

Deleted: `tester.c`, `dos.c/.h`, `conio.c/.h`, `kbhit.txt` — they live on in
[../firmware-vince/](../firmware-vince/).

## Building and running

On the Pi (`tester@flipchiptestgen`, the RPi 4 since 2026-11-10; the 3B
`flipchiptester2` was used for the bring-up; g++ 14, `gpio` group), in the tree
synced by [../../rpi/flipchiptestgen/bootstrap/fct_sync.py](../../rpi/flipchiptestgen/bootstrap/fct_sync.py)
(decision [006](../../../organization/decisions/006-pc-pi-sync-fct-sync.md)),
with a `TESTS` link to a module test set — Vince's original set in the
read-only mirror
[../../mirrors/so-much-stuff-tester/RasPi/TESTS/](../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS/)
(incl. 74xx chip tests and selftests; synced to the Pi), or the curated
per-module `.tst` files from the flipchips DB (`~/flipchips`, a symlink
onto the synced DB):

```sh
cd ~/retrocmp/dec/flipchiptester/tester-hw/stearns/firmware-jh
ln -sfn ../../mirrors/so-much-stuff-tester/RasPi/TESTS TESTS   # once (fct_sync --build does it too)
make                                    # builds ./tester
make test_bcm2835                       # optional: McCauley's library self-test (needs root)
./tester                                # interactive main menu, exactly as firmware-vince
```

From the PC, `python tester-hw/rpi/flipchiptestgen/bootstrap/fct_sync.py --build [target]` syncs the
whole managed tree (incl. these sources) **and** runs `make` remotely;
[sync-and-build.cmd](sync-and-build.cmd) is a thin wrapper around exactly
that (host via env `FCT_PI_HOST`, default `tester@flipchiptestgen`).

Command line (all optional; without options behaviour is firmware-vince's):

| Option | Meaning |
|---|---|
| `-t DIR` | test file directory (default `TESTS`) |
| `-l FILE` | log file (default `tester.log`, append) |
| `-f NAME` | load `DIR/NAME` at start (NAME uppercased like the menu does) |
| `--delay N` | initial test delay 0..100 |
| `--run` | with `-f`: init tester, run the test once, exit 0 = pass / 1 = fail |
| `--check` | with `-f`: parse only, no hardware access, exit 0 = ok / 1 = bad |
| `--mock` | simulated tester hardware (`MockLptIo`): menus, parser and runner work without the board |
| `-h` | usage |

Exit codes: `0` normal exit (`9`/`Q`, or `--run` pass, `--check` ok),
`1` error / run failed / bad file, `2` stdin closed (EOF) while a menu or
prompt was waiting for input. Scripted use: `printf '1M113.TST\n9' | ./tester`.

Build products (`*.o`, `*.d`, `tester`, `test_bcm2835`, `tester.log`, the
`TESTS` link) are local to the Pi and are not committed.

## Verification

[regress_vs_vince.sh](regress_vs_vince.sh) (run on the Pi) builds Vince's
`tester.c` with a **stubbed** `dos.c` (no GPIO), feeds the same keystrokes
(`1`, file name, `9`) to it and to `tester --mock` for every file in
`data/mirrors/so-much-stuff-tester/RasPi/TESTS/`, and diffs the logs with only timestamps and the banner
filtered; intentional fixes (quirks.md "Fixed" table) are applied to the
firmware-vince log by `vince_expected()` so everything else must still match
byte for byte. Then it runs `--check` on every file and a `--mock --run` of
`M113.TST`. Result: **87/87 logs identical**; build has no warnings in
the C++ code (`-Wall -Wextra`).

Hardware bring-up of the port is done (2026-11-08: RPi 3B + Stearns board,
M113 pass with the original `M113.TST`; 2026-11-10 repeated on the RPi 4
`flipchiptestgen`, the final controller) — bring-up log in
[howto.md](howto.md) § 8.

## Planned extensions

- ~~**`libfctpin-stearns26.so`**~~ **implemented 2026-11-11** (workflow.md
  backlog **I1** done, phase WF-3.0; decision
  [005](../../../organization/decisions/005-execution-placement-fctpin.md)):
  [fctpin.h](fctpin.h) (tester-neutral C ABI, design rules R1–R9) +
  [fctpin.cpp](fctpin.cpp) (this backend: wraps `TesterHw`/`PinMap`/
  `Mcp23s17Bank`/`SpiBus5`, mock via `MockLptIo`; `make
  libfctpin-stearns26.so`). Verified by
  [module_tests/tools/fctpin_smoke.py](../../../module_tests/tools/fctpin_smoke.py)
  (ctypes; 31/31: mock semantics, pin-table refusals, real-hardware rails,
  **M113 NAND truth table through the real pin electronics**) and the
  literal done-criterion run: **10⁶ toggles on the physical M113 in 55.2 s
  (55 µs/vector with readback, 31 µs drive-only — the assumed ~1 ms SPI
  floor was 18× too pessimistic)**. R-TOGGLE settled. Tutorial client:
  [fctpin_test_m113.cpp](fctpin_test_m113.cpp) (the M113.TST procedure as
  plain fctpin calls, verified 83/0 on the real specimen; Python twin
  `module_tests/tutorials/fctpin_test_m113.py` — both ordered into the
  learning ladder of [module_tests/tutorials/](../../../module_tests/tutorials/README.md)).
  The Python wrapper exists:
  `module_tests/tools/fctpin.py` (`FctpinSession` — manifest-driven pin
  table per rule R9, shadow vector, `set_pin/settle/get_pin`). Next: the
  cocotb `PhysicalDut` on top of it (I3).
  **Rule R3 relaxed 2026-12-12:** a manifest `GND` on any finger other
  than the +5 V one is accepted (M-series modules ground spare fingers —
  M611B: C1/M2/N2 besides C2/T1); the pin stays an undriven input and is
  verified low at open and in `fctpin_verify_power()` alongside the four
  board-wired grounds. Before, only AT1/AC2/BT1/BC2 were accepted — a
  mirror of `PinMap::verify_power()`'s fixed table, not an electrical
  constraint. Applies to `fctrun` too (statically linked copy).
- **`fctpin` API v4 — optional step clock, 2026-12-29, software only**
  ([011](../../../organization/decisions/011-tester-aux-interface.md), R14).
  Rebuild `make libfctpin-stearns26.so` for the matching Python wrapper.
  [fctpin_sync](fctpin.h) reserves two initially undriven posts, e.g.
  PROBE3 for strobe and PROBE4 for marker. Both share IC5 port A.
  `fctpin_exchange_strobed` drives stimulus and marker, waits, raises
  the strobe, takes the requested R13 sample and lowers the strobe.
  A repeated vector still gets an edge. `fctpin_sync_clocks` supplies
  framing only, without changing the finger drive. Stop the observer
  before releasing the posts: the input pull-up can raise the clock.
  `fctpin_smoke.py` passed 96/96 on the mock. The mock checks edges
  and marker setup/hold at decoded register writes, **not** electrical
  margins. See [instrument checks](../../../fielduse/fctrun/instruments/doc.md)
  § 1 for timing and the separate slot B experiment.
- ~~**`fctpin` API v3 — sampled aux items**~~ **implemented and verified on the
  tester 2026-12-13** (decision [011](../../../organization/decisions/011-tester-aux-interface.md)
  amendment, repair workflow decision 027, spec [fielduse/repair/doc.md](../../../fielduse/repair/doc.md)
  § 3.6): rule **R13** — `fctpin_sample_aux(s, names, n)` enrols items whose value
  is a bit of the exchange loop's own `Regs80` read (`probe[1..4].level`,
  `power.uut.ok`; descriptor `sampleable`), `fctpin_exchange_sampled(...,
  aux_readback, ...)` copies them out of that read — same instant as the
  fingers, no extra SPI transaction; `fctpin_exchange()` unchanged (=
  `aux_readback == NULL`); refusals `E_CAPABILITY` (unknown / not
  sampleable), `E_ARG` (duplicate), `E_STATE` (aux-only). `fctpin_smoke.py`
  73/73 mock, 125/126 `--real` — the one failure is the bench state (all
  four probe posts read 0 with pull-up on, something is clipped to them),
  the sampled bits equal `aux_get` of the same posts and a driven post is
  sampled at its pad level (R5). `fctrun` rebuilt: `--version` reports
  `fctpin api 3`, consumer `make check` 0 failures; its Makefile now lists
  `fctpin.h` as a dependency of the runner objects (the version bump had
  left `fctrun.o` at api 2).
- ~~**`fctpin` API v2 — the aux interface**~~ **implemented and verified
  on the tester 2026-11-15** (specified the same day, decision
  [011](../../../organization/decisions/011-tester-aux-interface.md),
  spec [tester-aux-concept.md](../../../module_tests/research/tester-aux-concept.md),
  workflow I13 done): `fctpin_aux_count/describe/get/set` over
  string-named `int32` items, `aux_only` open, rules R10–R12,
  `FCTPIN_E_CAPABILITY`. Stearns26 items:
  indicators as **roles** — `indicator.busy` = YELLOW (`CH_LED_YELLOW`),
  `.pass` = GREEN, `.fail` = RED, `.attention` = RED2 — cleared at a full
  open, latched across close; `probe[1..4].level/.dir/.pullup` on
  `CH_PROBE_1..4`; `power.uut.ok` = the VPP sense on the `AA2` channel;
  `raw.stearns26.led.*` for diagnostics. Implementation notes: the
  aux-only open verifies the expanders by reading `IODIR` against
  `PinMap::default_directions()` instead of `reset_and_verify()` — the
  reset pulse would clear the latched verdict — and joins the bus with
  the new `SpiBus5::attach()` instead of `init()`: `LptPort::init()`
  re-outputs the *inverted* read-back of the data register (quirks Q19)
  and thereby pulsed RESET_N, which lost the lamps on every aux-only open
  in the first build (`fctpin_smoke.py --real`, 2026-11-15). A failed
  UUT-power check at the full open undoes the pin table before returning
  `E_POWER`; the `Console` log is line-buffered so a killed run keeps its
  evidence (quirks Q34). Verified: smoke 54/54 mock + 90/90 real, M113
  physical/lockstep → GREEN latched, `kill -9` → RED2, switch off → RED2.
  The legacy `tester` binary keeps Vince's LED usage unchanged
  (regression parity; the two never run concurrently, rule R8).
- Fix the inherited bugs in [quirks.md](quirks.md) (Q1 probe pullups next).
- ~~`FctestReader` for the `.fctest` module test format **3**~~ — **withdrawn
  2026-11-18** (decision
  [018](../../../organization/decisions/018-fctrun-end-user-runner.md)):
  `.fctest` execution on physical testers is the separate C++17 tool (C11 until decision 029, 2026-12-18)
  [../fctrun/](../../../fielduse/fctrun/doc.md) (format 3 via cJSON, decision-016
  diagnosis, result JSON for the PC control center — workflow.md I8/I18).
  firmware-jh keeps the `.TST` tester, the Stearns diagnostics and the
  `fctpin` backend **sources**: `fctrun`'s deployment bundle copies the
  backend sources (`fctpin.cpp` + stack + `bcm2835.c`) and links them
  **statically** (`make TESTER=stearns26`, 018 amendment 2026-11-19) and
  builds the legacy `tester` from the same copy — no install target and
  no `.so` are needed by `fctrun`; `libfctpin-stearns26.so` stays the
  Python chain's backend. The glossary § 4 items "deferred until
  `FctestReader` exists" (a `TestCase` layer, source-level `Step`) are
  no longer owed by this code base.
- Headless/scripted runs (`--run`) as the base for automated regression of
  `.TST` module tests.