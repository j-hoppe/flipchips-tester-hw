<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git. -->

# FCT26 — firmware specs: the tester as a DUT adapter in a Verilog testbench

Status: **BRAINSTORM** — nothing here is decided; options deliberately kept
open, incl. ones that would reopen earlier decisions (controller choice).
Companion to [doc.md](doc.md) (FCT26 — **parked** 2026-11-01). An LLM-driven
test-generation concept that uses this kind of infrastructure on the
Stearns26 hardware: [../module_tests/concept.md](../../module_tests/concept.md).

> **Decisions taken outside this file (2026-11-01, [../workflow.md](../../organization/workflow.md)):**
> **cocotb is the execution engine** of the test-generation workflow
> (option (b) below) — the VPI/PLI proxy route (a) is **superseded**, kept
> here as the record of the analysis; (e) "simulator on the tester" lives
> on in resolved placement question workflow.md § 7 (old Q2): decision
> [005](../../organization/decisions/005-execution-placement-fctpin.md)
> (2026-11-09) puts cocotb + Icarus on the tester's RPi, hardware access
> in-process via the `fctpin` shared library. The
> tester-neutral material of § 3.3–§ 5 (LLM interactive with the DUT,
> Path A/B, semantics gap, firmware primitives) is needed by WF-3.0; where
> it should live is open (workflow.md § 7 Q4).

## 1. The idea (from project notes)

A Verilog testbench defines an input signal pattern and the expected outputs
for a design under test (DUT). The DUT is embedded in the testbench as a
module instance.

**The flipchip module tester FCT26 shall work exactly the same way:** the physical
DEC M-module specimen takes the place of the DUT instance. This requires a "Verilog
interpreter" that stimulates the physical specimen electrically and measures it
electrically — the testbench talks to real hardware instead of a simulation
model.

```verilog
// the same testbench, two interchangeable DUTs:
M113 dut (.D1(a), .E1(b), .F1(y), ...);   // (a) simulated netlist from module_models
M113 dut (.D1(a), .E1(b), .F1(y), ...);   // (b) physical specimen in the FCT26
```

## 2. Why this is attractive

- **One oracle, two worlds.** `module_models` already generates per-module Verilog
  netlists and `tst2tb.py` testbenches. If the identical testbench can run
  against (a) the simulated netlist and (b) the physical specimen, then:
  - generated module tests (module_tests/) are directly executable on hardware with
    no format conversion at all — the testbench *is* the vector program;
  - a failing specimen can be diffed against the golden simulation
    signal-by-signal, step-by-step;
  - the simulation models (componentlib `<PART>.v`, digests) get validated against real
    silicon — closing the evidence loop from the datasheet workflow.
- The Stearns `.TST` replay path stays available (tst2tb already consumes it),
  so legacy vectors ride along for free.

## 3. What "a Verilog interpreter" really means here

A full Verilog interpreter in firmware is neither feasible nor necessary.
The established pattern is **co-simulation / hardware-in-the-loop**: the
simulator runs on the host, and a proxy module forwards DUT pin activity to
the physical world.

### Terminology

- **PLI** (Programming Language Interface): the original Verilog mechanism
  (1980s, "PLI 1.0 / TF+ACC") for linking user C code into a simulator —
  user functions callable from Verilog (`$my_task(...)`) that can read/write
  signals and react to events. Legacy, superseded by VPI.
- **VPI** (Verilog Procedural Interface): PLI's modern successor, part of the
  IEEE 1364/1800 standard (sometimes called "PLI 2.0"). A C API with which a
  shared library can traverse the design hierarchy, register callbacks on
  value changes / time steps, and force/read signal values at runtime.
  Icarus Verilog loads such libraries as `.vpi` modules (`vvp -M. -mmymod`).
  This is exactly the hook needed here: a VPI module that mirrors the pins of
  a dummy DUT instance onto the physical tester.
- **cocotb** ("coroutine-based co-simulation testbench"): an open-source
  Python framework that uses VPI (and its VHDL equivalents) under the hood:
  the testbench is *not* written in Verilog but as Python coroutines that
  drive/await signals of the DUT running in any supported simulator (Icarus
  included). Popular for complex, reactive testbenches; here it would replace
  the generated Verilog testbenches with Python, which is why it's listed as
  an alternative rather than the baseline.

| Option | Mechanism | Assessment |
|---|---|---|
| **(a) VPI/PLI proxy in Icarus, host-side** — *superseded 2026-11-01 by (b)* | Testbench instantiates `M113_hw` (generated shell); a VPI C module traps value changes, sends pin states to the Pico over serial, reads back outputs, applies them to the sim | Icarus 12 is already our simulator; VPI is its standard extension API. Transparent to the testbench. Timing bounded by USB round trip (~1 ms/step). |
| **(e) Icarus ON the controller (RPi)** | Controller = RPi (Linux); Icarus + VPI module run *on the tester itself*, VPI talks directly to the local SPI expanders — no host round trip in the loop | **Timing argument for firmware residency**: removes USB latency entirely; step rate bounded only by SPI + settle. An RPi compiles/runs Icarus without trouble. Cost: reopens the §4.3 controller decision (Pico → RPi or RPi+Pico combo); Linux jitter is irrelevant for quasi-static steps but remains a limit for the §11 pulse feature (which wants PIO anyway). |
| **(b) cocotb (Python testbench)** — **chosen 2026-11-01** (workflow.md) | Testbench logic in Python; a DUT driver class either binds to the simulator or to the pin-level protocol of the tester | Most flexible; the AI works in Python; one pin API for simulation and hardware. `tst2tb` Verilog testbenches remain for batch `.TST` replay (WF-2.4a) |
| (c) Interpreter on a Pico-class MCU | Pico parses/executes Verilog | Unrealistic (memory, complexity) — rejected; note the *RPi* variant of "interpreter in the tester" is (e), which is realistic |
| (d) Offline compile to vectors | Simulate once, record stimulus/expect per step, replay file on tester | Simplest; but loses reactive testbenches (feedback, conditional stimulus) |

**Brainstorm state — two live candidates:** (a) keeps the Pico decision and is
fast enough for Stearns-scale static runs; (e) puts the "Verilog interpreter"
in the tester (RPi) for timing reasons and makes the tester self-contained.
(d) remains the degenerate fast path in either case. The pin-level firmware
primitives (§5) are identical for all options, so this choice does not block
hardware design — except that (e) prefers an RPi(-combo) controller.

### 3.1 Platform implications of (e): full RPi Debian (brainstorm)

Icarus + VPI effectively require a **full Linux userland** (Raspberry Pi OS /
Debian): `iverilog`, `vvp`, `iverilog-vpi` and **gcc are all stock apt
packages** — the VPI proxy can even be compiled *on the tester itself*.
A bare-metal/RTOS controller (Pico) cannot host this; that is the real
substance of the (a)-vs-(e) choice.

**Boot time is a non-issue** given one operational rule: the tester boots
**once per session**, not per DUT. Module change does *not* require a reboot —
it requires a **powerless socket**:

- `DUT-CHANGE` state: power matrix off, all 72 pins Hi-Z (input), pull-ups
  off ⇒ the socket is electrically dead; the specimen may be swapped safely.
- This state is **required regardless of controller choice** — hot-plugging
  a specimen into a driven socket risks specimen and tester (and the Stearns
  procedure also powers down to swap). It is the same OFF state the safety
  concept (§5) already defines; re-power always goes through the sequenced
  power-up with Icc check (R6), which doubles as the "new specimen inserted
  correctly?" smoke test.

Further consequences of a full Debian controller:
- + self-contained tester: SSH access, on-device storage for `module_models`
  manifests/vectors, host-PC software can run on-device (host becomes
  optional thin UI);
- + proven path: brs-tester runs exactly this stack (RPi + Linux + libgpiod);
- − SD-card corruption on power loss → read-only rootfs or overlayfs, proper
  shutdown button;
- − Linux jitter: irrelevant for quasi-static steps, but the §11 pulse feature
  still wants deterministic timing → likely endpoint is an **RPi + Pico(PIO)
  combo** (RPi = interpreter/host brain, Pico = timing peripheral), which
  keeps both decisions partially intact.

### 3.2 Brainstorm Q&A: interactivity and dev comfort on the RPi

**Q: Can an Icarus model be controlled interactively via a GUI — single
stepping, variable readout, like the Quartus simulator/debugger?**

Not out of the box — Icarus is batch-oriented. What exists natively:
- `$stop` / Ctrl-C drops `vvp` into a rudimentary interactive prompt
  (continue/finish/inspect) — nowhere near Quartus comfort;
- GTKWave (bundled with our install) is post-mortem waveform viewing, not live.

But: **the VPI adapter we need anyway is exactly the hook an interactive GUI
needs.** A VPI module owns the simulation clock (callbacks per time step) and
the whole hierarchy (`vpi_handle_by_name`), so it can:
- **single-step**: block at each read-only-synch callback until the GUI says
  "step"/"run N"/"run to condition";
- **query any variable**: `vpi_get_value` on any net/reg in testbench or DUT
  netlist — live watch windows are straightforward;
- **force values**: `vpi_put_value` — manual stimulation from the GUI;
- and in hardware-DUT mode the same step boundary is where the physical
  apply→settle→read happens, so single-stepping the sim single-steps the
  **real UUT** — Quartus can't do *that*.

**Manual UUT stimulation without any simulator** is even simpler: a GUI
talking the pin-level firmware protocol directly (set pin, read pins) — a
"front panel" mode; no Icarus involved.

Alternative route: **cocotb** makes interactivity near-trivial (the testbench
is Python — drop into a REPL/Jupyter, poke signals, step time), at the cost of
leaving the Verilog-testbench toolchain. Verdict (brainstorm): a thin
GUI/TUI on top of our own VPI control plane covers the Quartus-style needs;
no off-the-shelf Icarus GUI debugger exists.

**Q: Can an RPi run VS Code with Copilot, like this session?**

Yes, two flavors:
- **Native**: official VS Code arm64 Linux builds install on Raspberry Pi OS
  (64-bit); Copilot/Copilot Chat extensions run on linux-arm64. Practical on
  a Pi 4/5 with ≥4 GB; sluggish below that (Pi 3/Zero 2W).
- **Remote-SSH** (recommended): VS Code + Copilot run on the PC, only the
  VS Code Server runs on the Pi — full Copilot comfort, near-zero Pi load,
  workspace (firmware, VPI proxy, module_models checkout) lives on the tester.
So the tester can be its own development environment — fitting the
self-contained-tester direction of (e).

### 3.3 Brainstorm: an LLM interactive with the DUT

Beyond dev comfort, the real prize: **an LLM agent designing, running and
evaluating tests against the physical specimen** — the tester as an LLM tool.

This very session is the existence proof of the loop: the agent already
generates Verilog models, runs Icarus, reads sim logs, diagnoses mismatches
and fixes models autonomously. Every ingredient is tool-driven (terminal,
files). Swap "run vvp" for "talk to the UUT over the serial protocol /
front-panel mode" and the identical loop operates on **real hardware** —
the line-oriented ASCII protocol is LLM-friendly by construction.

Use cases, increasing ambition:
1. **Test design + dual execution** (vector-generation closure): LLM derives
   vectors from schematic + digests, runs them on the sim netlist *and* the
   physical specimen, and must explain any divergence — sim-vs-silicon
   contradiction is evidence of either a bad model or a bad specimen, and the
   LLM's job is to design the experiment that tells which.
2. **Interactive fault diagnosis** (the killer app): failing specimen → LLM
   reasons over netlist + mismatch pattern → forms hypothesis ("U3 gate B
   output stuck low") → designs discriminating stimuli → applies, observes,
   narrows → emits a repair hint naming chip/pin. That is a technician's
   probing workflow, automated — and economically interesting: vectors tell
   *that* a specimen fails, an agent can tell *why*.
3. **Reporting**: coverage statements, regression summaries, specimen health
   records — trivial for an LLM given the logs.

#### 3.3.1 The two LLM access paths (and how they chain)

**Path A — testbench route** (LLM → Verilog → Icarus → VPI → pins): the LLM
writes a testbench (tst2tb genre), compiled against the `<MOD>_hw` shell;
`vvp` + VPI proxy mirror every step onto the socket ("real time" = quasi-
static step rate, ~1 ms/step).
- strengths: repeatable sweeps; sequential init encoded once; **oracle in
  lockstep** — the same testbench drives the sim netlist in parallel, every
  divergence auto-flagged per step;
- weakness: slow hypothesis loop (edit → compile → run per idea).

**Path B — direct pin operation** (LLM → protocol → pins): single protocol
commands (`VEC`/`READ`/per-pin set+get) as tool calls, immediate readback —
the front-panel mode, no Verilog, no compile.
- strengths: tightest stimulate/probe loop, one tool call per experiment —
  ideal for discriminating located faults ("if U3B is dead, forcing E2 low
  must not change K1");
- weakness: **no oracle in the loop** — expectations must be fetched
  separately (ask the sim the same stimuli, or argue from the digest);
  ad hoc, so firmware/host must log everything for the evidence trail;
  sequential-state setup is manual.

**Debugging workflow chains both:**
1. Path A regression detects failure → structured mismatch list.
2. LLM reasons over netlist + mismatch pattern → ranked fault hypotheses.
3. Path B interactive session: targeted discriminating stimuli; expected
   values obtained by asking the simulator the same questions (the VPI
   control plane doubles as a front panel *to the sim*).
4. Verdict + repair hint ("U3 pin 8 stuck low").
5. After repair: the discriminating stimuli are frozen into a small
   testbench → Path A again, as permanent regression.

In short: **A is the lab notebook** (repeatable, oracle-coupled,
evidence-grade), **B is the probe in hand** (fast, interactive,
hypothesis-driven). Both ride on the identical firmware primitives — B is A
with the simulator replaced by the LLM's reasoning.

Guard rails (same philosophy as the datasheet harness):
- The LLM talks **only through the firmware safety layer** — interlocks,
  current limiting, watchdog-OFF are below it; it cannot do anything a buggy
  host program couldn't. Power-matrix configuration comes from the verified
  manifest, not from LLM free text; the agent gets VEC/READ freedom, not PWR
  freedom.
- Grounding rules carry over: hardware readback is empirical ground truth;
  simulation is the oracle hypothesis; digests are the documented behavior —
  the agent must cite which of the three it is arguing from.
- Every agent session leaves an evidence trail (commands + readbacks logged
  by the firmware/host, like `sim.log` today).

Infrastructure-wise this is nearly free once (e)+Remote-SSH exists: Copilot
attached to the tester workspace, serial protocol as terminal tool — or,
later, a small MCP server wrapping the protocol as typed tools.

## 4. Semantics gap: simulation vs. electricity

The adapter must bridge fundamental differences; these become firmware/host
requirements:

| Simulation | Physical specimen | Consequence |
|---|---|---|
| 4-state logic (0/1/X/Z) | volts | drive: X ⇒ don't drive (input mode); read: only 0/1 — X-expectations are host-side policy |
| zero-delay / `#delay` steps | real propagation + settle | every sim step that touches DUT inputs ⇒ apply + settle time (default ~100 µs) + read back; testbench time advances decoupled from wall clock |
| ideal nets | open-collector needs pull-up, floating TTL reads high | per-pin pull-up map from the module manifest (`module_models` YAML), set before the run |
| any pin drivable | power pins are power | power matrix setup from the manifest; power pins invisible to the testbench |
| instant "power-up" | inrush, Icc check | sequenced power-up (R6) happens before simulation time 0 |
| ns timing observable | static vectors only (v1) | timing checks in the testbench are sim-only until the §11 pulse feature exists; the adapter must *detect and refuse* testbenches that require sub-settle timing on the hardware path |

## 5. Firmware impact

The division of labor stays as decided (§4.3/4.4: dumb firmware, smart host):
the co-simulation proxy is **host software**; firmware needs only the
pin-level primitives it needs for vector replay anyway:

- set directions / pull-ups / power matrix (from manifest, once per run),
- sequenced power-up with Icc check,
- `apply(pins) → settle → read(pins)` as one atomic transaction (round-trip
  latency dominates co-sim speed — keep it one serial exchange),
- OFF/watchdog safety behavior.

Expected rate: a serial round trip per DUT-input change — order of 1 ms/step,
i.e. ~1000 vector steps/s. Fine for M-series static tests (Stearns runs are
<100 steps); the (d) replay path can batch steps if ever needed.

## 6. Open questions

0. **Where does Icarus live** — host (a) vs. controller RPi (e)? Timing favors
   (e); the §4.3 Pico decision favors (a). Quantify first: measure the real
   USB round-trip step rate of (a) before paying for a controller change.
1. VPI value-change granularity: per-signal callbacks vs. one callback per
   time step (prefer per-step: one serial transaction per step).
2. Who owns settle time — testbench (`#` delays mapped to real time) or
   adapter (fixed per-step settle)? Proposal: adapter-fixed, testbench `#`
   delays ignored on the hardware path (v1 is quasi-static anyway).
3. Readback of UUT *inputs* (driven by tester): compare-driven-vs-actual
   catches shorts — adopt from the 6809-tester lineage?
4. Naming/port convention: generated `<MOD>_hw` shell must use identical port
   names as the `module_models` netlist so testbenches swap DUTs by one line.
5. X-expectation policy on hardware (sim can check X, hardware cannot):
   skip, or map to "don't care"?
