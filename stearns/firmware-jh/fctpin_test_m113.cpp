// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-11-11; change history: git.
//
// fctpin_test_m113.cpp - tutorial for the fctpin API (fctpin.h):
// the complete M113.TST procedure, hand-translated into fctpin calls.
//
// WHAT THIS IS
//   A minimal, self-contained C++ client of libfctpin-stearns26.so.  It
//   includes ONLY fctpin.h - no firmware classes, no .TST parser.  The 83
//   test steps of data/mirrors/so-much-stuff-tester/RasPi/TESTS/M113.TST are
//   hard-coded below, each with its original .TST source line as a comment,
//   so you can follow file line -> vector -> fctpin call.
//   (The firmware's TstReader/TestRunner do the same job generically; this
//   program shows what they boil down to at the pin level.)
//
// WHAT IT DOES (the whole fctpin lifecycle)
//   1. declare the pin table      - the PINS block of M113.TST, plus the
//                                   power/ground pins that .TST files never
//                                   list (they come from the module manifest;
//                                   fctpin rule R3: declared, never driven)
//   2. fctpin_open()              - validates the table against the board,
//                                   inits the expanders, checks UUT power
//   3. build 83 drive vectors     - 'I' columns: drive 0/1
//      and 83 expected vectors    - 'O' columns: expect 0/1
//   4. run STEP BY STEP           - one fctpin_exchange() per step: the
//                                   classic cycle "set inputs -> settle ->
//                                   get outputs", one transaction per call
//   5. run again BATCHED          - the same 83 steps in ONE exchange call
//                                   (rule R4) - same verdict, and the
//                                   timing printout shows why batching is
//                                   the native shape (R-TOGGLE)
//   6. fctpin_close()             - park pins, restore defaults
//
// BUILD AND RUN (on the tester Pi)
//   make fctpin_test_m113                       # also builds the .so
//   ./fctpin_test_m113                          # real tester, M113 in slot A
//   ./fctpin_test_m113 --mock                   # no hardware: demonstrates
//       the mechanics only - the mock has no module model behind the pins,
//       so output expectations fail by design (driven pins still verify)
//
// Exit code: 0 = all steps pass, 1 = mismatches or error.

#include "fctpin.h"

#include <chrono>
#include <cstdio>
#include <cstring>

/* ---- 1. the pin table --------------------------------------------------
 *
 * The PINS block of M113.TST, one entry per test column ("M113  10 2-input
 * NAND": ten 7410-style gates, wired as 2-input, one gate per 3 columns).
 * Column index in the .TST = index in this array = byte index in every
 * vector below.  Class 'I' (module input)  -> FCTPIN_DRIVE,
 *                 class 'O' (module output) -> FCTPIN_SENSE.
 * The comment column on each line is the original .TST pin line.
 */
struct Column { const char *location; fctpin_role role; };

static const Column COLUMNS[] = {
    { "AA1", FCTPIN_DRIVE },   //  1 I AA1 E1-1
    { "AB1", FCTPIN_DRIVE },   //  2 I AB1 E1-2
    { "AC1", FCTPIN_SENSE },   //  3 O AC1 E1-3
    { "AD1", FCTPIN_DRIVE },   //  4 I AD1 E1-4
    { "AE1", FCTPIN_DRIVE },   //  5 I AE1 E1-5
    { "AF1", FCTPIN_SENSE },   //  6 O AF1 E1-6
    { "AD2", FCTPIN_DRIVE },   //  7 I AD2 E1-13
    { "AE2", FCTPIN_DRIVE },   //  8 I AE2 E1-12
    { "AF2", FCTPIN_SENSE },   //  9 O AF2 E1-11
    { "AH1", FCTPIN_DRIVE },   // 10 I AH1 E3-4
    { "AJ1", FCTPIN_DRIVE },   // 11 I AJ1 E3-5
    { "AK1", FCTPIN_SENSE },   // 12 O AK1 E3-6
    { "AH2", FCTPIN_DRIVE },   // 13 I AH2 E3-10
    { "AJ2", FCTPIN_DRIVE },   // 14 I AJ2 E3-9
    { "AK2", FCTPIN_SENSE },   // 15 O AK2 E3-8
    { "AL1", FCTPIN_DRIVE },   // 16 I AL1 E2-1
    { "AM1", FCTPIN_DRIVE },   // 17 I AM1 E2-2
    { "AN1", FCTPIN_SENSE },   // 18 O AN1 E2-3
    { "AL2", FCTPIN_DRIVE },   // 19 I AL2 E3-10
    { "AM2", FCTPIN_DRIVE },   // 20 I AM2 E3-9
    { "AN2", FCTPIN_SENSE },   // 21 O AN2 E3-8
    { "AP1", FCTPIN_DRIVE },   // 22 I AP1 E2-4
    { "AR1", FCTPIN_DRIVE },   // 23 I AR1 E2-5
    { "AS1", FCTPIN_SENSE },   // 24 O AS1 E2-6
    { "AP2", FCTPIN_DRIVE },   // 25 I AP2 E2-13
    { "AR2", FCTPIN_DRIVE },   // 26 I AR2 E2-12
    { "AS2", FCTPIN_SENSE },   // 27 O AS2 E2-11
    { "AT2", FCTPIN_DRIVE },   // 28 I AT2 E2-10
    { "AU2", FCTPIN_DRIVE },   // 29 I AU2 E2-9
    { "AV2", FCTPIN_SENSE },   // 30 O AV2 E2-8
};
static const size_t NCOLS = sizeof COLUMNS / sizeof COLUMNS[0];   // 30

/* Power and ground.  NOT in the .TST (the format has no power pins) - this
 * knowledge comes from the module manifest (flipchips DB, M113.yaml:
 * A2 = +5V, C2/T1 = GND; module in slot A -> locations AA2/AC2/AT1).
 * fctpin verifies them at open() and never drives them (the Q31/E1 lesson). */
static const Column RAILS[] = {
    { "AA2", FCTPIN_POWER  },  // manifest: A2 {rail: +5V}
    { "AC2", FCTPIN_GROUND },  // manifest: C2 {rail: GND}
    { "AT1", FCTPIN_GROUND },  // manifest: T1 {rail: GND}
};
static const size_t NRAILS = sizeof RAILS / sizeof RAILS[0];      // 3
static const size_t NPINS  = NCOLS + NRAILS;                      // 33

/* ---- 3. the test steps -------------------------------------------------
 *
 * The 83 vector lines of M113.TST, with the file's "space = column keeps
 * its previous value" convention already resolved: every string is the
 * complete 30-column state of that step (one char per column, file order).
 * On an 'I' column the char is the level to DRIVE, on an 'O' column the
 * level to EXPECT - same reading as in the .TST.  The trailing comment is
 * the original (unexpanded) file line.
 *
 * The procedure: steps 1-2 exercise all ten gates in parallel (all-0 ->
 * out 1, all-1 -> out 0); steps 3-42 walk gate by gate through the input
 * combinations 01/00/10/11 while the other nine gates sit at 1·1; step 43
 * resets all gates to 0·0; steps 44-83 walk again in a different order.
 * Direction line:  IIOIIOIIOIIOIIOIIOIIOIIOIIOIIO
 */
static const char *STEPS[] = {
    "001001001001001001001001001001",  // step  1  .TST: "001001001001001001001001001001"
    "110110110110110110110110110110",  // step  2  .TST: "110110110110110110110110110110"
    "011110110110110110110110110110",  // step  3  .TST: "011"
    "001110110110110110110110110110",  // step  4  .TST: "001"
    "101110110110110110110110110110",  // step  5  .TST: "101"
    "110110110110110110110110110110",  // step  6  .TST: "110"
    "110011110110110110110110110110",  // step  7  .TST: "   011"
    "110001110110110110110110110110",  // step  8  .TST: "   001"
    "110101110110110110110110110110",  // step  9  .TST: "   101"
    "110110110110110110110110110110",  // step 10  .TST: "   110"
    "110110011110110110110110110110",  // step 11  .TST: "      011"
    "110110001110110110110110110110",  // step 12  .TST: "      001"
    "110110101110110110110110110110",  // step 13  .TST: "      101"
    "110110110110110110110110110110",  // step 14  .TST: "      110"
    "110110110011110110110110110110",  // step 15  .TST: "         011"
    "110110110001110110110110110110",  // step 16  .TST: "         001"
    "110110110101110110110110110110",  // step 17  .TST: "         101"
    "110110110110110110110110110110",  // step 18  .TST: "         110"
    "110110110110011110110110110110",  // step 19  .TST: "            011"
    "110110110110001110110110110110",  // step 20  .TST: "            001"
    "110110110110101110110110110110",  // step 21  .TST: "            101"
    "110110110110110110110110110110",  // step 22  .TST: "            110"
    "110110110110110011110110110110",  // step 23  .TST: "               011"
    "110110110110110001110110110110",  // step 24  .TST: "               001"
    "110110110110110101110110110110",  // step 25  .TST: "               101"
    "110110110110110110110110110110",  // step 26  .TST: "               110"
    "110110110110110110011110110110",  // step 27  .TST: "                  011"
    "110110110110110110001110110110",  // step 28  .TST: "                  001"
    "110110110110110110101110110110",  // step 29  .TST: "                  101"
    "110110110110110110110110110110",  // step 30  .TST: "                  110"
    "110110110110110110110011110110",  // step 31  .TST: "                     011"
    "110110110110110110110001110110",  // step 32  .TST: "                     001"
    "110110110110110110110101110110",  // step 33  .TST: "                     101"
    "110110110110110110110110110110",  // step 34  .TST: "                     110"
    "110110110110110110110110011110",  // step 35  .TST: "                        011"
    "110110110110110110110110001110",  // step 36  .TST: "                        001"
    "110110110110110110110110101110",  // step 37  .TST: "                        101"
    "110110110110110110110110110110",  // step 38  .TST: "                        110"
    "110110110110110110110110110011",  // step 39  .TST: "                           011"
    "110110110110110110110110110001",  // step 40  .TST: "                           001"
    "110110110110110110110110110101",  // step 41  .TST: "                           101"
    "110110110110110110110110110110",  // step 42  .TST: "                           110"
    "001001001001001001001001001001",  // step 43  .TST: "001001001001001001001001001001"
    "011001001001001001001001001001",  // step 44  .TST: "011"
    "110001001001001001001001001001",  // step 45  .TST: "110"
    "101001001001001001001001001001",  // step 46  .TST: "101"
    "001001001001001001001001001001",  // step 47  .TST: "001"
    "001011001001001001001001001001",  // step 48  .TST: "   011"
    "001110001001001001001001001001",  // step 49  .TST: "   110"
    "001101001001001001001001001001",  // step 50  .TST: "   101"
    "001001001001001001001001001001",  // step 51  .TST: "   001"
    "001001011001001001001001001001",  // step 52  .TST: "      011"
    "001001110001001001001001001001",  // step 53  .TST: "      110"
    "001001101001001001001001001001",  // step 54  .TST: "      101"
    "001001001001001001001001001001",  // step 55  .TST: "      001"
    "001001001011001001001001001001",  // step 56  .TST: "         011"
    "001001001110001001001001001001",  // step 57  .TST: "         110"
    "001001001101001001001001001001",  // step 58  .TST: "         101"
    "001001001001001001001001001001",  // step 59  .TST: "         001"
    "001001001001011001001001001001",  // step 60  .TST: "            011"
    "001001001001110001001001001001",  // step 61  .TST: "            110"
    "001001001001101001001001001001",  // step 62  .TST: "            101"
    "001001001001001001001001001001",  // step 63  .TST: "            001"
    "001001001001001011001001001001",  // step 64  .TST: "               011"
    "001001001001001110001001001001",  // step 65  .TST: "               110"
    "001001001001001101001001001001",  // step 66  .TST: "               101"
    "001001001001001001001001001001",  // step 67  .TST: "               001"
    "001001001001001001011001001001",  // step 68  .TST: "                  011"
    "001001001001001001110001001001",  // step 69  .TST: "                  110"
    "001001001001001001101001001001",  // step 70  .TST: "                  101"
    "001001001001001001001001001001",  // step 71  .TST: "                  001"
    "001001001001001001001011001001",  // step 72  .TST: "                     011"
    "001001001001001001001110001001",  // step 73  .TST: "                     110"
    "001001001001001001001101001001",  // step 74  .TST: "                     101"
    "001001001001001001001001001001",  // step 75  .TST: "                     001"
    "001001001001001001001001011001",  // step 76  .TST: "                        011"
    "001001001001001001001001110001",  // step 77  .TST: "                        110"
    "001001001001001001001001101001",  // step 78  .TST: "                        101"
    "001001001001001001001001001001",  // step 79  .TST: "                        001"
    "001001001001001001001001001011",  // step 80  .TST: "                           011"
    "001001001001001001001001001110",  // step 81  .TST: "                           110"
    "001001001001001001001001001101",  // step 82  .TST: "                           101"
    "001001001001001001001001001001",  // step 83  .TST: "                           001"
};
static const size_t NSTEPS = sizeof STEPS / sizeof STEPS[0];      // 83

/* Compare one step's readback against its expectations.  'O' columns are
 * the actual module test; 'I' columns are checked against their own drive
 * level (as the Stearns firmware does - a mismatch there means a short or
 * a dead driver).  Returns true if the step passed; prints the first few
 * mismatches in detail. */
static bool check_step(size_t v, const uint8_t *readback_row,
                       const uint8_t *expected_row, unsigned &shown)
{
    bool ok = true;
    for (size_t i = 0; i < NCOLS; i++)
        if (readback_row[i] != expected_row[i])
        {
            if (shown < 10)
            {
                std::printf("step %2zu  %s %s: drove/expected %u, read %u"
                            "   (.TST state \"%s\")\n",
                            v + 1, COLUMNS[i].location,
                            COLUMNS[i].role == FCTPIN_SENSE ? "out" : "in ",
                            expected_row[i], readback_row[i], STEPS[v]);
                shown++;
            }
            ok = false;
        }
    return ok;
}

int main(int argc, char **argv)
{
    bool mock = (argc > 1 && std::strcmp(argv[1], "--mock") == 0);

    std::printf("fctpin_test_m113 - M113.TST procedure as fctpin calls\n");
    std::printf("backend: %s, API v%d%s\n\n",
                fctpin_tester_name(), fctpin_api_version(),
                mock ? " (MOCK - output expectations will fail, no module"
                       " model behind the simulated pins)" : "");

    /* ---- 2. open the session ------------------------------------------ */
    fctpin_pin pins[NPINS];
    for (size_t i = 0; i < NCOLS; i++)
        pins[i] = { COLUMNS[i].location, COLUMNS[i].role, 0 };
    for (size_t i = 0; i < NRAILS; i++)
        pins[NCOLS + i] = { RAILS[i].location, RAILS[i].role, 0 };

    fctpin_config cfg = {};
    cfg.pins      = pins;
    cfg.pin_count = NPINS;
    cfg.settle_us = 0;                  /* backend default: SPI is slower
                                           than TTL settling anyway */
    cfg.log_path  = "fctpin_test_m113.log";   /* evidence log, rule R7 */
    cfg.mock      = mock ? 1 : 0;

    fctpin_session *s = nullptr;
    int rc = fctpin_open(&cfg, &s);
    if (rc != FCTPIN_OK)
    {
        /* every failure has a sentence (rule R6) - e.g. E_POWER when the
         * UUT power switch is off, E_CONFLICT on a bad pin table */
        std::printf("fctpin_open failed (%d): %s\n", rc, fctpin_error(nullptr));
        return 1;
    }

    /* ---- 3. translate the steps into drive / expected arrays ----------
     * Vector layout (rule R4): one byte per pin, pin-table order, so each
     * vector is NPINS bytes and the batch is NSTEPS * NPINS bytes.  The
     * rail pins have no drive meaning (bytes ignored) and no expectation
     * from the .TST - open() already verified them. */
    static uint8_t drive   [NSTEPS * NPINS];
    static uint8_t expected[NSTEPS * NPINS];
    for (size_t v = 0; v < NSTEPS; v++)
        for (size_t i = 0; i < NCOLS; i++)
        {
            uint8_t level = STEPS[v][i] - '0';
            drive   [v * NPINS + i] = level;    /* used on DRIVE pins   */
            expected[v * NPINS + i] = level;    /* checked on SENSE pins
                                                   (and DRIVE readback) */
        }

    /* ---- 4. run STEP BY STEP -------------------------------------------
     * The classic static-test cycle, visible one step at a time:
     *
     *     set inputs   - this step's DRIVE bytes are latched on the pins
     *     settle       - wait settle_us (module logic settles; here the
     *                    backend default - the SPI is slower than TTL)
     *     get outputs  - ALL pins are sampled into readback
     *
     * fctpin has no separate set/settle/get entry points: the three phases
     * are ONE atomic transaction inside fctpin_exchange() (rule R4), and a
     * call with count == 1 executes exactly one such cycle.  This loop is
     * therefore the literal sequence the .TST semantics describe - and
     * what the firmware's TestRunner does per step.  Compare-and-report
     * happens between the calls, in the caller (rule R5: the library
     * returns pad levels, judging them is our job). */
    std::printf("--- pass 1: step by step (83 exchange calls) ---\n");
    unsigned failed_steps = 0, shown = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t v = 0; v < NSTEPS; v++)
    {
        uint8_t step_read[NPINS];
        rc = fctpin_exchange(s, 1,                      /* ONE vector:      */
                             &drive[v * NPINS],         /*   set inputs     */
                                                        /*   settle         */
                             step_read,                 /*   get outputs    */
                             nullptr);
        if (rc != FCTPIN_OK)
        {
            std::printf("step %zu: exchange failed (%d): %s\n",
                        v + 1, rc, fctpin_error(s));
            fctpin_close(s);
            return 1;
        }
        if (!check_step(v, step_read, &expected[v * NPINS], shown))
            failed_steps++;
    }
    auto t1 = std::chrono::steady_clock::now();
    double ms_single =
        std::chrono::duration<double, std::milli>(t1 - t0).count();
    if (shown == 10 && failed_steps)
        std::printf("(further mismatches not listed)\n");
    std::printf("%zu steps, %u failed, %.1f ms (%.0f us/step)\n\n",
                NSTEPS, failed_steps, ms_single,
                ms_single * 1000.0 / NSTEPS);

    /* ---- 5. run again, BATCHED ------------------------------------------
     * The same 83 cycles in ONE call: the library runs set -> settle ->
     * read per vector internally and returns all samples.  Same verdict as
     * pass 1.  From C the timings are near-identical (in-process call
     * overhead is nanoseconds - measured 56 us/step either way, the
     * bit-banged SPI dominates); the batch form matters for FFI callers
     * (Python/ctypes pays per CALL, not per vector - requirement R-TOGGLE)
     * and gives the evidence log one record per batch instead of 83. */
    std::printf("--- pass 2: batched (1 exchange call) ---\n");
    static uint8_t readback[NSTEPS * NPINS];
    size_t done = 0;
    t0 = std::chrono::steady_clock::now();
    rc = fctpin_exchange(s, NSTEPS, drive, readback, &done);
    t1 = std::chrono::steady_clock::now();
    if (rc != FCTPIN_OK)
    {
        std::printf("fctpin_exchange failed (%d) after %zu steps: %s\n",
                    rc, done, fctpin_error(s));
        fctpin_close(s);
        return 1;
    }
    double ms_batch =
        std::chrono::duration<double, std::milli>(t1 - t0).count();
    unsigned failed_batch = 0;
    shown = 10;                         /* details already shown in pass 1 */
    for (size_t v = 0; v < NSTEPS; v++)
        if (!check_step(v, &readback[v * NPINS], &expected[v * NPINS], shown))
            failed_batch++;
    std::printf("%zu steps, %u failed, %.1f ms (%.0f us/step)\n",
                NSTEPS, failed_batch, ms_batch,
                ms_batch * 1000.0 / NSTEPS);

    std::printf("\nverdict: M113 %s (step-by-step and batched agree: %s)\n",
                failed_steps ? "FAIL" : "pass",
                failed_steps == failed_batch ? "yes" : "NO - investigate!");

    /* ---- 6. close ------------------------------------------------------ */
    fctpin_close(s);
    return (failed_steps || failed_batch) ? 1 : 0;
}
