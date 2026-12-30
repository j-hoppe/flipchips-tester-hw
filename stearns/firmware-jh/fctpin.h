// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-11-11; change history: git.
//
// fctpin.h - tester-neutral pin-level access API for physical flipchip
// module testers (workflow.md backlog I1, decision 005).
//
// One header, many backends: each physical tester ships a shared library
// libfctpin-<tester>.so implementing exactly these functions.  The first
// backend, libfctpin-stearns26.so, is built from the firmware-jh sources
// (wraps TesterHw/PinMap/Mcp23s17Bank/SpiBus5).  Consumers load the .so
// in-process (decision 005: no link in the loop); the primary consumer is
// the Python `fctpin` ctypes wrapper used by the cocotb `PhysicalDut` class
// (module_tests/research/cocotb-multidut-concept.md).
//
// Design rules (the pin-level contract):
//
//  R1  STATIC ONLY.  The API models "drive levels -> settle -> read pads".
//      No UUT edges, pulses or timing guarantees; one-shots and delay lines are
//      out of scope (workflow.md section 7 Q2, static-only).  Inside ONE
//      vector the order and skew in which the driven pins change are
//      UNSPECIFIED (decision 026, 2026-12-12): a caller may not rely on
//      simultaneity - a vector whose effect depends on pin order is
//      invalid, split it.  Informative, stearns26: the five expanders
//      change together, but port A (OLATA) lands ~6 us before port B
//      (OLATB) - see Mcp23s17Bank::write() and the PinMap channel table.
//  R2  LOCATIONS, NOT FINGERS.  Pins are addressed by tester location
//      strings - slot letter + DEC row letter + side, e.g. "AA1", "BV2"
//      (glossary.md: location).  Mapping module finger names to locations
//      is the caller's job (Python knows the manifest and the chosen slot);
//      the backend knows only its own socket.
//  R3  THE MANIFEST IS AUTHORITATIVE, HANDED OVER AS DATA.  The caller
//      derives the pin table (directions, pull-ups, power rails) from the
//      module manifest and passes it to fctpin_open().  The backend never
//      parses manifests - but it MUST refuse a pin table that contradicts
//      its board knowledge (a declared +5V rail on a non-power location, a
//      driven pin on a hard-wired ground, a GROUND declared on the +5V
//      finger ...).  A module may ground any OTHER finger (spare fingers
//      on M-series modules): such a pin is a plain input, verified low,
//      never driven - the refusal of GND off the four board-wired
//      channels was dropped 2026-12-12 (M611B grounds C1/M2/N2).
//      Nothing is ever driven onto a power or ground location (the
//      Q31/E1 lesson).
//  R4  BATCHED EXCHANGE.  fctpin_exchange() applies N vectors in one call:
//      per vector drive -> settle -> read back ALL declared pins (real pad
//      levels, including the driven ones).  Requirement R-TOGGLE: per-call
//      overhead must be negligible against the tester's own floor
//      (stearns26: bit-banged SPI, measured 2026-11-11 on the RPi 4:
//      55 us/vector with readback, 31 us drive-only - a 10^6-toggle
//      sweep takes ~55 s).  Enrolled aux items ride in the same sample
//      (R13, fctpin_exchange_sampled).
//  R5  READBACK IS EMPIRICAL TRUTH.  The returned levels are what the
//      expanders sampled on the pads - 0 or 1, never 'x'/'z'.  Comparing
//      against expectations, 4-state semantics and divergence policy live
//      in the caller (lockstep comparator, backlog I4).
//  R6  FAIL LOUDLY.  Every function returns 0 on success or a negative
//      FCTPIN_E* code; fctpin_error() gives a human-readable sentence for
//      the last failure.  No silent degradation, no retries behind the
//      caller's back.
//  R7  EVIDENCE LOG.  If a log path is given, the backend appends a
//      timestamped record of open/close, pin table, power checks and
//      exchange batch summaries (not every vector) - the hardware-side
//      evidence trail of a WF-3 run.
//  R8  SINGLE OWNER.  A session is not thread-safe and claims the tester
//      hardware exclusively; at most one session per process.  All calls
//      from one thread.
//  R9  UNDECLARED LOCATIONS FLOAT - DECLARING IS THE CALLER'S DUTY.
//      A location absent from the pin table stays a high-Z tester input
//      without pull-up: a module pin there is ELECTRICALLY FLOATING
//      (unspecified level; its simulation twin reads 'x' - the worst kind
//      of divergence).  The backend cannot detect the omission - only the
//      caller has the manifest (R3) and an empty socket position looks the
//      same as a forgotten pin.  Therefore the caller MUST declare every
//      signal finger of the UUT; module inputs the test does
//      not exercise are declared FCTPIN_DRIVE and driven 1 in every vector
//      (the project's tie-unused-inputs-high convention, same as the
//      simulation side).  The Python wrapper enforces this from the
//      manifest; hand-written pin tables carry the risk themselves.
//
// The AUX INTERFACE (API v2, 2026-11-15; decision 011, specification
// module_tests/research/tester-aux-concept.md): everything a tester offers
// BESIDE the fingers - indicators, probes, sensors, future actuators -
// as string-named scalar items with int32 values, through the same
// session (R8: one owner of the hardware, so no second library).
//
//  R10 ROLES, NOT LAMPS.  Indicator items carry run-state roles
//      (indicator.busy/.pass/.fail/.attention); the backend owns the
//      mapping to its hardware (stearns26: YELLOW/GREEN/RED/RED2) and
//      documents it.  Callers never address colours - except through the
//      non-portable raw.<tester>.* items (R12).
//  R11 PERSISTENCE.  A FULL open (pin table given) clears all indicators
//      and resets probes to their defaults (input, pull-up on);
//      fctpin_close() leaves indicators LATCHED (the verdict stays visible
//      until the next run or power cycle) and resets probes.  An AUX-ONLY
//      open (config.aux_only = 1: no pin table, no UUT power check, no
//      parking) touches nothing on open and nothing on close - it exists
//      for the launcher's verdict after the run process exited and for
//      diagnostics ("what do the lamps show?").  An aux-only session has
//      no pins: fctpin_exchange() and fctpin_verify_power() return
//      FCTPIN_E_STATE.
//  R12 DISCOVERY AND REFUSAL.  Every item is self-describing
//      (fctpin_aux_describe: name, unit, range, access, portability); the
//      list is the capability query.  An unknown name is
//      FCTPIN_E_CAPABILITY - never a silent no-op; a write to a read-only
//      item or a value outside [min, max] is FCTPIN_E_ARG.  Portable names
//      come from the registry in the concept document (unit and meaning of
//      a name never change; a new meaning gets a new name); raw.<tester>.*
//      items are published with portable = 0 and may vanish any day.
//      Aux set/get are IMMEDIATE and outside the vector step model: one
//      register transaction each, re-driving the current finger shadow
//      (levels persist, so unobservable at the fingers).  Every aux
//      operation goes to the evidence log (R7).
//
// SAMPLED AUX (API v3, 2026-12-13; decision 011 amendment, repair workflow
// decision 027 / fielduse/repair/doc.md section 3.6): the stearns26
// readback is ONE 80-bit sample that already contains the probe posts
// (channels 72-75) and the UUT power sense - R12's immediate get would
// read a second time, later and at extra cost.
//
//  R13 SAMPLED AUX.  A readable aux item whose value lives in the same
//      hardware sample as the pin readback may be ENROLLED
//      (fctpin_sample_aux); enrolled items are returned by every
//      fctpin_exchange_sampled() vector from the SAME sample instant as
//      the pins - zero additional transactions on stearns26.  Enrolment
//      never touches the hardware; a probe driven as output (scope
//      trigger) still reports its pad level (R5).  Items that would need
//      their own transaction are refused (FCTPIN_E_CAPABILITY), never
//      sampled late and silently.  The descriptor says which items
//      qualify (sampleable).  R12's immediate get/set stay for everything
//      else.
//
//  R14 STEP CLOCK (API v4, decision 011 amendment).  An optional pair of
//      tester outputs synchronizes an external observer, NOT the UUT (R1).
//      In a strobed exchange apply the vector and its marker with the clock
//      low, settle, raise the clock ONCE, take the usual R13 sample, then
//      lower the clock.  Equal adjacent vectors still need separate edges.
//      The observer samples BEFORE the tester, not in its R13 sample.
//      The caller owns marker coding, arming and framing; a backend unable
//      to clock inside the vector loop must refuse with FCTPIN_E_CAPABILITY.
//
// Why a C API (the implementation behind it is ordinary C++17): the primary
// consumer is Python ctypes, which can only call C linkage and C data
// layouts; C++ has no stable ABI across a .so boundary (mangling, exception
// propagation, std:: layouts differ per compiler/version), while the C ABI
// is contractually frozen - the usual C-header-over-C++-core pattern
// (sqlite3, libgit2, bcm2835).  Exceptions never cross this boundary: the
// backend catches everything at the extern "C" surface and translates to
// FCTPIN_E* codes (R6).  fctpin_session is the C idiom for exporting an
// object: an opaque struct holding the backend's C++ objects (RAII inside).
//
// Versioning: FCTPIN_API_VERSION identifies the complete entry-point set;
// wrappers must check fctpin_api_version() at load time.
//   v1  2026-11-11  pins only (R1-R9)
//   v2  2026-11-15  aux interface (R10-R12): fctpin_aux_*, fctpin_aux_desc,
//                   FCTPIN_E_CAPABILITY, fctpin_config.aux_only appended
//   v3  2026-12-13  sampled aux (R13): fctpin_sample_aux,
//                   fctpin_exchange_sampled (with per-vector timestamps,
//                   added the same evening before any consumer existed),
//                   fctpin_aux_desc.sampleable appended (the struct grows -
//                   hence a version bump)
//   v4  2026-12-29  step clock (R14): three new functions, no change to
//                   previous signatures, structs or array strides

#ifndef FCTPIN_H
#define FCTPIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FCTPIN_API_VERSION 4

/* ---- error codes (negative; 0 = success) ------------------------------ */

#define FCTPIN_OK             0
#define FCTPIN_E_ARG         -1   /* bad argument / bad pin table entry     */
#define FCTPIN_E_HARDWARE    -2   /* GPIO/SPI init or register verify failed */
#define FCTPIN_E_POWER       -3   /* UUT power check failed (switch off?)   */
#define FCTPIN_E_LOCATION    -4   /* unknown location string for this tester */
#define FCTPIN_E_CONFLICT    -5   /* pin table contradicts board knowledge  */
#define FCTPIN_E_STATE       -6   /* call not valid in this session state   */
#define FCTPIN_E_IO          -7   /* log file / OS level failure            */
#define FCTPIN_E_CAPABILITY  -8   /* item or operation not provided by tester */

/* ---- pin table (derived from the module manifest by the caller) ------- */

/* What the TESTER does on one location (module perspective inverted:
 * a module input is tester-driven, a module output is tester-sensed). */
typedef enum {
    FCTPIN_DRIVE = 0,     /* tester drives this pin (module input)     */
    FCTPIN_SENSE = 1,     /* tester senses this pin (module output)    */
    FCTPIN_POWER = 2,     /* power rail: declared, verified, never driven */
    FCTPIN_GROUND = 3     /* ground: declared, verified, never driven  */
} fctpin_role;

typedef struct {
    const char *location;  /* e.g. "AA1" (slot + DEC row letter + side)  */
    fctpin_role role;
    uint8_t     pullup;    /* 1 = enable input pull-up (FCTPIN_SENSE only) */
} fctpin_pin;

typedef struct {
    /* pin table: one entry per module pin in use; the order here defines
     * the byte order of all exchange vectors (R4). */
    const fctpin_pin *pins;
    size_t            pin_count;

    /* settle time after driving, before sampling, per vector [us].
     * 0 = backend default (stearns26: 0 - the bit-banged SPI readback is
     * slower than TTL settling anyway; firmware "delay" equivalent). */
    uint32_t settle_us;

    /* evidence log file, appended (R7); NULL = no log. */
    const char *log_path;

    /* 1 = simulated hardware (stearns26: MockLptIo, same as tester --mock);
     * power checks succeed, readback comes from the mock expander model. */
    uint8_t mock;

    /* 1 = aux-only session (R11): pins/pin_count are ignored (may be
     * NULL/0), no UUT power check, nothing is written at open or close;
     * only the fctpin_aux_* functions are usable.  Appended in API v2. */
    uint8_t aux_only;
} fctpin_config;

/* ---- session ----------------------------------------------------------- */

typedef struct fctpin_session fctpin_session;   /* opaque */

/* Library/API handshake for dynamic loaders (call before anything else). */
int fctpin_api_version(void);

/* Backend self-description, e.g. "stearns26 (firmware-jh)"; static string. */
const char *fctpin_tester_name(void);

/* Open the one session: validate the pin table against board knowledge
 * (R3), initialize the hardware, verify the port expanders, set
 * directions and pull-ups, park all driven pins at level 1 (floating-TTL
 * convention), clear the indicators (R11), verify UUT power (declared
 * FCTPIN_POWER locations high, FCTPIN_GROUND low).  On success *out is
 * the session handle.  The config and all strings it points to are
 * copied; the caller may free them after return.  If the power check
 * fails (FCTPIN_E_POWER) the pin table is undone again - nothing stays
 * driven into an unpowered module, the expanders are left in the default
 * state with the indicators cleared, so a following aux-only open can
 * light ATTENTION without a reset.
 * With config->aux_only = 1 (R11) the pin table is ignored, the expanders
 * are verified WITHOUT resetting them (a reset would clear the latched
 * indicators) and nothing is written; if that non-destructive check fails
 * because the chips are in an unexpected state (fresh power-up, the legacy
 * tester left them), they are reset and brought to the default state -
 * the previous lamp state is lost, which the log records. */
int fctpin_open(const fctpin_config *config, fctpin_session **out);

/* Re-check UUT power on demand (operator may flip the switch mid-session):
 * the DECLARED rails at the socket (module view).  The tester's own power
 * sense is the aux item power.uut.ok (tester view); on stearns26 both read
 * the same VPP line, on a multi-rail tester they differ.
 * Returns FCTPIN_OK, FCTPIN_E_POWER, or FCTPIN_E_STATE (aux-only). */
int fctpin_verify_power(fctpin_session *s);

/* Change the per-vector settle time [us] for subsequent exchanges. */
int fctpin_set_settle_us(fctpin_session *s, uint32_t settle_us);

/* THE transaction (R4).  For each of `count` vectors:
 *   1. drive:  drive[v*pin_count + i] is applied to every FCTPIN_DRIVE
 *              pin i (value 0 or 1; anything else fails the whole call
 *              with FCTPIN_E_ARG before touching the hardware); bytes of
 *              non-driven pins are ignored;
 *   2. settle: wait settle_us;
 *   3. read:   readback[v*pin_count + i] receives the sampled pad level
 *              (0 or 1) of EVERY pin i, driven pins included.
 * Performance contract: readback == NULL skips phase 3 entirely (drive-only
 * batches run at ~half the SPI cost - for stimulus stretches whose outputs
 * the caller will not look at); the backend MAY skip the drive phase of a
 * vector that is bit-identical to the pin state it would replace (levels
 * persist, see below, so this is unobservable).  Per-chip optimizations do
 * not exist on stearns26: the 5-lane parallel SPI writes all five
 * expanders in the same clocks - one transaction costs the same as five.
 * Both arrays hold count * pin_count bytes, pin order = pin table order.
 * Vectors are COMPLETE STATES, never deltas: every FCTPIN_DRIVE pin gets
 * its level in every vector.  After the call the pins REMAIN at the last
 * vector's levels (the expander output latches hold them) until the next
 * exchange or fctpin_close() - but the API offers no "keep previous"
 * shorthand: an interactive caller that wants to flip one pin keeps its
 * own shadow vector and resubmits it (the Python wrapper's set_pin/settle
 * surface does exactly that - one shadow, shared by cocotb and manual use).
 * Stops at the first hardware error; *done (may be NULL) receives the
 * number of completed vectors either way. */
int fctpin_exchange(fctpin_session *s,
                    size_t count,
                    const uint8_t *drive,
                    uint8_t *readback,
                    size_t *done);

/* ---- aux interface (API v2, rules R10-R12) ----------------------------- */

/* Self-description of one aux item (R12).  Strings are static and valid
 * for the lifetime of the library. */
typedef struct {
    const char *name;         /* registry name, e.g. "probe[1].level"     */
    const char *unit;         /* "bool" | "mV" | "uA" | "us" | "count"    */
    const char *description;  /* one sentence for logs, tools, operators  */
    uint8_t     readable;
    uint8_t     writable;
    uint8_t     portable;     /* 0 = tester-specific raw.<tester>.* item  */
    int32_t     min, max;     /* accepted by set / produced by get        */
    uint8_t     sampleable;   /* 1 = may be enrolled for per-vector sampling
                                 (R13); appended in API v3                */
} fctpin_aux_desc;

/* Portable item names of the registry this backend implements (the
 * complete registry and the reserved names: tester-aux-concept.md § 4). */
#define FCTPIN_AUX_BUSY          "indicator.busy"
#define FCTPIN_AUX_PASS          "indicator.pass"
#define FCTPIN_AUX_FAIL          "indicator.fail"
#define FCTPIN_AUX_ATTENTION     "indicator.attention"
#define FCTPIN_AUX_POWER_UUT_OK  "power.uut.ok"
/* probes: "probe[<n>].level" / ".dir" / ".pullup", n = printed post number */

/* Number of aux items this backend provides (static knowledge: s may be
 * NULL).  Negative = error. */
int fctpin_aux_count(fctpin_session *s);

/* Descriptor of item `index` (0 .. count-1); s may be NULL.
 * FCTPIN_E_ARG on a bad index or NULL out. */
int fctpin_aux_describe(fctpin_session *s, int index, fctpin_aux_desc *out);

/* Read an item: bool items yield 0/1; indicators yield their latched
 * state, probe levels the sampled pad (R5), power.uut.ok the switch
 * sense.  FCTPIN_E_CAPABILITY for an unknown name, FCTPIN_E_ARG for a
 * write-only item. */
int fctpin_aux_get(fctpin_session *s, const char *name, int32_t *value);

/* Write an item immediately (R12).  FCTPIN_E_CAPABILITY unknown name,
 * FCTPIN_E_ARG read-only item or value outside [min, max]. */
int fctpin_aux_set(fctpin_session *s, const char *name, int32_t value);

/* ---- sampled aux items (API v3, rule R13) ------------------------------ */

/* Enrol readable items for per-vector sampling.  Replaces the previous
 * set (names == NULL / count == 0 clears it).  Only items whose value is
 * part of the same hardware sample as the pin readback are accepted
 * (descriptor sampleable = 1; stearns26: probe[1..4].level,
 * power.uut.ok); any other or unknown name fails the whole call with
 * FCTPIN_E_CAPABILITY and leaves the set unchanged; a duplicate name is
 * FCTPIN_E_ARG.  Enrolling changes nothing on the hardware (no dir,
 * pull-up or level write).  FCTPIN_E_STATE on an aux-only session.
 * Logged (R7).  Count is limited to FCTPIN_SAMPLE_MAX. */
#define FCTPIN_SAMPLE_MAX 16
int fctpin_sample_aux(fctpin_session *s, const char *const *names, size_t count);

/* fctpin_exchange() plus the enrolled items and per-vector timestamps:
 * aux_readback (may be NULL) receives count * sampled_count bytes, 0/1,
 * in enrolment order, taken from the SAME sample as readback (phase 3 of
 * each vector); with no items enrolled it is left untouched.
 * stamps_ns (may be NULL) receives 2 * count values, CLOCK_MONOTONIC
 * nanoseconds: [2v] = start of the drive transaction of vector v (taken
 * even when the write was skipped as unchanged), [2v+1] = start of the
 * sample read (0 when phase 3 did not run) - the waveform's time base
 * (repair workflow, fielduse/repair/doc.md section 3.2); the read
 * transaction itself takes ~24 us on stearns26, the drive ~31 us with
 * the OLATA/OLATB skew of R1.  Phase 3 runs when either readback or
 * aux_readback is non-NULL.  drive / readback / done exactly as
 * fctpin_exchange(), which stays and equals this call with
 * aux_readback == NULL and stamps_ns == NULL. */
int fctpin_exchange_sampled(fctpin_session *s,
                            size_t count,
                            const uint8_t *drive,
                            uint8_t *readback,
                            uint8_t *aux_readback,
                            uint64_t *stamps_ns,
                            size_t *done);

/* Number of items currently enrolled (0..FCTPIN_SAMPLE_MAX); negative =
 * error (NULL session). */
int fctpin_sample_count(fctpin_session *s);

/* ---- external observer synchronization (API v4, rule R14) ------------- */

/* Reserve two distinct probe[n].level items, initially inputs, on a full
 * session.  Both latches are set low BEFORE enabling the outputs.  Arm
 * the observer only then.  NULL, NULL releases both to input (unchanged
 * pull-ups, low latches); disarm first, since a pull-up can raise the pad.
 * E_CAPABILITY: unavailable output or function; E_ARG: incomplete pair or
 * duplicate; E_CONFLICT: post already driven or aux_set of any reserved
 * post item; E_STATE: aux-only, already reserved, or ordinary exchange
 * while reserved (no marker).  R13 enrolment and aux_get remain usable.
 * Close releases the pair even if the caller did not. */
int fctpin_sync(fctpin_session *s, const char *strobe, const char *marker);

/* Like exchange_sampled, with one marker byte (0 or 1) per vector.
 * Optional strobe_ns[v] = CLOCK_MONOTONIC ns at the start of the rising
 * write, NOT a measured pad edge.  stamps_ns is still the drive/read pair.
 * Drive-only still pulses; done counts only vectors completed through
 * clock low.  On a hardware error abandon the capture (the last edge is
 * uncertain), do not clock a trailer, release the posts and close. */
int fctpin_exchange_strobed(fctpin_session *s, size_t count,
                            const uint8_t *drive, uint8_t *readback,
                            uint8_t *aux_readback, uint64_t *stamps_ns,
                            const uint8_t *markers, uint64_t *strobe_ns,
                            size_t *done);

/* Lead or completion clocks only: same marker setup and high/low writes,
 * no UUT change, vector settle or sample.  done counts clocks, NOT steps.
 * Both R14 transactions require a reserved pair (E_STATE) and validate
 * the whole batch before any write (E_ARG, done = 0). */
int fctpin_sync_clocks(fctpin_session *s, size_t count,
                       const uint8_t *markers, size_t *done);

/* Human-readable description of the session's last error; valid until the
 * next call on the session.  NULL session: last fctpin_open() failure. */
const char *fctpin_error(const fctpin_session *s);

/* Park all driven pins (level 1), restore default directions and probe
 * defaults, leave the indicators latched (R11), release the hardware,
 * close the log.  Aux-only sessions touch nothing.  The handle is invalid
 * afterwards. */
void fctpin_close(fctpin_session *s);

#ifdef __cplusplus
}   /* extern "C" */
#endif

#endif /* FCTPIN_H */
