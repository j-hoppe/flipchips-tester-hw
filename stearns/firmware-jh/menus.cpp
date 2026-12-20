// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "menus.h"

#include "cmdline.h"
#include "console.h"
#include "dos_compat.h"
#include "lpt_port.h"
#include "mcp23s17.h"
#include "pin_map.h"
#include "spi_bus5.h"
#include "module_test.h"
#include "tester_hw.h"
#include "tst_reader.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <unistd.h>     /* usleep: step pacing in edge_finger_output_test (Q33 fix) */

namespace
{
    constexpr unsigned EDGE_TEST_CHANNELS = PinMap::CH_PROBE_4 + 1;
}

/* ================================================================ RunMenu */

RunMenu::RunMenu(TestRunner &runner, Console &con)
    : runner_(runner), con_(con)
{
}

void RunMenu::adjust_delay(int key, unsigned &delay, bool announce)
{
    if (key == '+')
    {
        if (delay > 0) delay--;
        if (announce) con_.printf("the delay is now %u\r\n", delay);
    }
    if (key == '-')
    {
        if (delay < 100) delay++;
        if (announce) con_.printf("the delay is now %u\r\n", delay);
    }
}

void RunMenu::print_start_menu(bool comment_flag)
{
    con_.print(" space  single step\r\n");
    con_.print(" O      run once (one test, all steps)\r\n");
    con_.print(" F      run, stop on fail\r\n");
    con_.print(" G      go (run tests\r\n");
    con_.print(" N      run, stop on fail, no print\r\n");
    con_.print(" S      scope (run, no print)\r\n");
    con_.print(" C      turn ");
    con_.print((comment_flag) ? "off" : "on");
    con_.print(" comment printout\r\n");
    con_.print(" +      increase speed (less delay)\r\n");
    con_.print(" -      decrease speed (more delay)(slower)\r\n");
    con_.print(" Q      quit test\r\n");
}

void RunMenu::print_step_menu(bool comment_flag)
{
    con_.print("\r\n");
    con_.print("\r\n");
    con_.print(" space  single step\r\n");
    con_.print(" B      go back one step\r\n");
    con_.print(" T      toggle (previous and current step)\r\n");
    con_.print(" O      run one test (all steps)\r\n");
    con_.print(" G      go\r\n");
    con_.print(" F      go, stop on failure\r\n");
    con_.print(" N      run, stop on fail, no print\r\n");
    con_.print(" S      scope (run, no print)\r\n");
    con_.print(" P      show pins\r\n");
    con_.print(" M      mapping\r\n");
    con_.print(" R      show registers\r\n");
    con_.print(" D      diagnostics\r\n");
    con_.print(" C      turn ");
    con_.print((comment_flag) ? "off" : "on");
    con_.print(" comment printout\r\n");
    con_.print(" A      failure mode analysis\r\n");
    con_.print(" +      increase speed (less delay)\r\n");
    con_.print(" -      decrease speed (more delay)(slower)\r\n");
    con_.print(" Q      quit\r\n");
}

void RunMenu::apply_mode(RunMode mode, bool &print_flag, bool &stop_on_fail_flag, int &toggle_value)
{
    print_flag        = true;   /* assume printing is on    */
    stop_on_fail_flag = false;  /* assume not stop on fail  */
    toggle_value      = 0;      /* assume no toggle         */
    if (mode == RunMode::StopOnFail)
    {
        stop_on_fail_flag = true;
    }
    if (mode == RunMode::StopOnFailNoPrint)
    {
        print_flag        = false;
        stop_on_fail_flag = true;
        con_.print("run, stop on fail, no print\r\n");
    }
    if (mode == RunMode::Scope)
    {
        print_flag = false;
        con_.print("scope (run, no print)\r\n");
    }
    if (mode == RunMode::Toggle)
    {
        toggle_value = -1;
    }
}

// Q27 fix (2026-11-08): delay is a reference - tester.c took a by-value copy,
// so +/- speed changes during a run were lost when returning to the main menu.
void RunMenu::run_interactive(unsigned &delay, unsigned trigger)
{
    RunMode mode;
    int      key;
    bool     print_flag;
    bool     stop_on_fail_flag;
    int      toggle_value;
    bool     comment_flag = false;      /* no comment printout */

    runner_.begin();

    do
    {
        mode = RunMode::Unknown;
        print_start_menu(comment_flag);
        key = con_.get_key_upper();
        adjust_delay(key, delay, true);
        if (key == ' ') mode = RunMode::SingleStep;
        if (key == 'O') mode = RunMode::RunOnce;
        if (key == 'F') mode = RunMode::StopOnFail;
        if (key == 'G') mode = RunMode::Go;
        if (key == 'N') mode = RunMode::StopOnFailNoPrint;
        if (key == 'S') mode = RunMode::Scope;
        if (key == 'Q') mode = RunMode::Quit;
        if (key == 'C')
        {
            comment_flag = !comment_flag;
            con_.printf("comment_flag is %u\r\n", comment_flag ? 1u : 0u);
        }
    } while (mode == RunMode::Unknown);

    apply_mode(mode, print_flag, stop_on_fail_flag, toggle_value);

    while (mode != RunMode::Quit)
    {
        runner_.execute_step(trigger);

        if (runner_.error() && stop_on_fail_flag)
        {
            if (!print_flag) con_.print("\r\n");
            print_flag = true;
            mode = RunMode::SingleStep;
        }
        if (print_flag)
        {
            runner_.print_step_report(mode == RunMode::SingleStep, comment_flag);
        }
        if (runner_.is_last_step())    /* last test?   */
        {
            if (mode == RunMode::RunOnce) mode = RunMode::SingleStep;
            runner_.finish_run();
            if (!print_flag)
            {
                runner_.print_scope_char();
            }
            else if (mode != RunMode::Toggle)
            {
                runner_.print_run_result();
            }
        }

        if (mode != RunMode::SingleStep)
        {
            if (print_flag)
            {
                /* extra slow when printing */
                for (unsigned long delay_count = 0; delay_count < (delay * 20000UL); delay_count++)
                {
                    if (con_.kbhit()) break;
                }
            }
        }

        key = 0;
        if (con_.kbhit()) key = con_.get_key_upper();
        if ((key == '+') || (key == '=') || (key == Console::KEY_CURSOR_UP))
        {
            if (delay > 0) delay--;
            key = 0;        /* key is used up   */
        }
        if ((key == '-') || (key == Console::KEY_CURSOR_DOWN))
        {
            if (delay < 100) delay++;
            key = 0;        /* key is used up   */
        }

        if ((key != 0) || (mode == RunMode::SingleStep))
        {
            key = 0;        /* key is used up   */
            do
            {
                mode = RunMode::Unknown;
                print_step_menu(comment_flag);
                key = con_.get_key_upper();
                adjust_delay(key, delay, true);

                if (key == ' ') mode = RunMode::SingleStep;
                if (key == 'O') mode = RunMode::RunOnce;
                if (key == 'B') mode = RunMode::Backup;
                if (key == 'T') mode = RunMode::Toggle;
                if (key == 'F') mode = RunMode::StopOnFail;
                if (key == 'G') mode = RunMode::Go;
                if (key == 'N') mode = RunMode::StopOnFailNoPrint;
                if (key == 'S') mode = RunMode::Scope;
                if (key == 'Q') mode = RunMode::Quit;
                if (key == 'C')
                {
                    comment_flag = !comment_flag;
                    con_.printf("comment_flag is %u\r\n", comment_flag ? 1u : 0u);
                }
                if (key == 'P') runner_.print_pins();
                if (key == 'M') runner_.print_mapping();
                if (key == 'R') runner_.print_registers();
                if (key == 'D') runner_.print_diagnostics();
                if (key == 'A') runner_.print_failure_analysis();

                apply_mode(mode, print_flag, stop_on_fail_flag, toggle_value);
            } while (mode == RunMode::Unknown);
        }

        runner_.advance(mode, toggle_value);
    }

    runner_.print_summary();
}

int RunMenu::run_once(unsigned trigger)
{
    RunMode mode = RunMode::RunOnce;
    int      toggle_value = 0;

    runner_.begin();
    for (;;)
    {
        runner_.execute_step(trigger);
        runner_.print_step_report(false, false);
        if (runner_.is_last_step())
        {
            runner_.finish_run();
            runner_.print_run_result();
            break;
        }
        runner_.advance(mode, toggle_value);
    }
    runner_.print_summary();
    return runner_.failed_steps_in_run();
}

/* ============================================================== DiagsMenu */

DiagsMenu::DiagsMenu(TesterHw &hw, Console &con)
    : hw_(hw),
      regs_(hw.regs()),
      spi_(hw.regs().spi()),
      lpt_(hw.regs().spi().lpt()),
      con_(con)
{
}

void DiagsMenu::print_edge_header(const char *title_line)
{
    con_.print("\r\n");
    con_.print(title_line);
    con_.print("<----------------SLOT A-------------> <----------------SLOT B-------------> <PROBE>\r\n");
    for (unsigned i = 0; i < PinMap::FINGERS; i++)
    {
        if (i > 0 && (i % 18) == 0) con_.print(" ");
        con_.printf("%c", PinMap::channel_type_char(i));
    }
    con_.print("\r\n");
    con_.print("AAAAAAAAAAAAAAAAAA AAAAAAAAAAAAAAAAAA BBBBBBBBBBBBBBBBBB BBBBBBBBBBBBBBBBBB  PPPP\r\n");
    con_.print("ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV  1234\r\n");
    con_.print("111111111111111111 222222222222222222 111111111111111111 222222222222222222  ::::\r\n");
}

void DiagsMenu::print_edge_changes(const Regs80 &reg_in, const Regs80 &reg_in_old, const Regs80 &fixed_function,
                                   unsigned char &lo_count, unsigned char &hi_count)
{
    lo_count = 0;
    hi_count = 0;
    for (unsigned i = 0; i < EDGE_TEST_CHANNELS; i++)
    {
        unsigned offset = PinMap::bit(i).offset;
        unsigned mask   = PinMap::bit(i).mask;

        if (i == PinMap::FINGERS) con_.print("  ");
        else if (i > 0 && (i % 18) == 0) con_.print(" ");

        if (reg_in[offset] & mask)
        {
            /* new bit is high  */
            if (reg_in_old[offset] & mask)
            {
                con_.print(".");    /* old bit is high (no change)  */
            }
            else
            {
                con_.print("H");    /* old bit is low (changed)     */
            }
            if ((fixed_function[offset] & mask) == 0)   /* test pin?    */
            {
                hi_count++;
            }
        }
        else
        {
            /* new bit is low   */
            if (reg_in_old[offset] & mask)
            {
                con_.print("L");    /* old bit is high (changed)    */
            }
            else
            {
                con_.print(".");    /* old bit is low (no change)   */
            }
            if ((fixed_function[offset] & mask) == 0)   /* test pin?    */
            {
                lo_count++;
            }
        }
    }
    con_.print("\r\n");
}

void DiagsMenu::edge_finger_input_test(const Regs80 &fixed_function)
{
    Regs80        reg_out;
    Regs80        reg_in;
    Regs80        reg_in_old;
    unsigned char lo_count = 0;
    unsigned char hi_count = 0;
    int           index = 999;
    unsigned      i;

    for (i = 0; i < 5; i++) reg_in_old[i] = 0;
    do
    {
        if (index > 20)
        {
            index = 0;
            con_.print("\r\n");
            con_.print("GREEN LED:  on = all power good (VPP UUT Power Pins (5V) high; Ground pins low\r\n");
            con_.print("            on->off: UUT power off delayed by discharge of C1\r\n");
            con_.print("RED2  LED:  on = exactly one plain finger or probe grounded\r\n");
            print_edge_header("~100k pullups on GPIOs, test with ~5.6k to ground; Ground Pin; Power pin\r\n");
        }

        PinMap::default_directions(reg_out);    /* all inputs + fixed outputs   */
        regs_.write(Mcp23s17Bank::REG_IODIR, reg_out);

        PinMap::default_pullups(reg_out);
        for (i = 0; i < 5; i++) reg_out[i] |= (~fixed_function[i]);   /* pullups on all plain test fingers */
        regs_.write(Mcp23s17Bank::REG_GPPU, reg_out);

        regs_.read(Mcp23s17Bank::REG_GPIO, reg_in);
        if (index == 0)
        {
            for (i = 0; i < 5; i++) reg_in_old[i] = ~reg_in[i];    /* force printout   */
        }

        for (i = 0; i < 5; i++) if (reg_in[i] != reg_in_old[i]) break;
        if (i != 5)
        {
            index++;
            print_edge_changes(reg_in, reg_in_old, fixed_function, lo_count, hi_count);
        }
        reg_in_old = reg_in;
        PinMap::default_outputs(reg_out);
        if (PinMap::verify_power(reg_in)) PinMap::stage_channel(PinMap::CH_LED_GREEN, true, reg_out);
        if (lo_count == 1) PinMap::stage_channel(PinMap::CH_LED_RED2, true, reg_out);
        regs_.write(Mcp23s17Bank::REG_OLAT, reg_out);
    } while (!con_.kbhit());
    if (con_.kbhit()) con_.get_key();
}

// Q33 fix (2026-11-08, quirks.md): the walking one is now really driven.
// tester.c kept all fingers as inputs, so the pattern only ever reached OLAT
// and no finger moved (the LED re-staging feedback made the display appear to
// walk). Now the 66 plain fingers and four probes become push-pull outputs;
// the fixed channels stay inputs - driving the hard-wired ground fingers
// would short the drivers, and the power-sense pins are exactly the Q31/E1
// lesson. The 1 walks via OLAT writes only; the pads are read back through
// GPIO, which always returns the real pad level (no direction reconfiguring).
// Expected pattern = the walking 1 on the test points + L on the 4 ground
// fingers; power-sense channels are informational. Mismatches are flagged and
// the walk continues, so one sweep maps every fault (shorts, bridges, dead
// drivers); opens stay the input test's job (diag 1). Run WITHOUT a module
// (contention). The original 66-finger walk was verified on real hardware
// (2026-11-08, Pi 3B + board: clean sweeps, 0 mismatches). The four-probe
// extension is covered by the scripted-console test_diags regression.
void DiagsMenu::edge_finger_output_test(const Regs80 &fixed_function)
{
    Regs80        reg_dir;
    Regs80        reg_out;
    Regs80        reg_in;
    Regs80        reg_in_old;
    unsigned char lo_count = 0;
    unsigned char hi_count = 0;
    unsigned      mismatch_total = 0;
    int           line_count = 999;     /* force header on first pass */

    /* one-time setup: plain fingers and probes -> outputs, fixed channels stay inputs
       (IODIR 1 = input; the default is all inputs except LEDs, so '&= fixed'
       clears exactly the test-point bits); pullups as usual (only relevant
       for the channels that remain inputs); all outputs parked L */
    PinMap::default_directions(reg_dir);
    for (unsigned i = 0; i < 5; i++) reg_dir[i] &= fixed_function[i];
    regs_.write(Mcp23s17Bank::REG_IODIR, reg_dir);

    PinMap::default_pullups(reg_out);
    regs_.write(Mcp23s17Bank::REG_GPPU, reg_out);

    PinMap::default_outputs(reg_out);
    regs_.write(Mcp23s17Bank::REG_GPIO, reg_out);

    /* Readback covers the 70 driven test points and the four ground fingers. */
    Regs80 check_mask;
    for (unsigned i = 0; i < 5; i++) check_mask[i] = 0;
    for (unsigned ch = 0; ch < EDGE_TEST_CHANNELS; ch++)
    {
        if ((fixed_function[PinMap::bit(ch).offset] & PinMap::bit(ch).mask) == 0)
            check_mask[PinMap::bit(ch).offset] |= PinMap::bit(ch).mask;
    }
    const unsigned ground_fingers[] = { PinMap::CH_GROUND_AT1, PinMap::CH_GROUND_AC2,
                                        PinMap::CH_GROUND_BT1, PinMap::CH_GROUND_BC2 };
    for (unsigned ch : ground_fingers)
        check_mask[PinMap::bit(ch).offset] |= PinMap::bit(ch).mask;         /* must read L */

    auto next_test_channel = [&fixed_function](unsigned ch)
    {
        do { ch = (ch + 1) % EDGE_TEST_CHANNELS; }
        while (fixed_function[PinMap::bit(ch).offset] & PinMap::bit(ch).mask);
        return ch;
    };

    for (unsigned i = 0; i < 5; i++) reg_in_old[i] = 0;
    unsigned channel  = next_test_channel(EDGE_TEST_CHANNELS - 1);
    bool     power_ok = false;
    bool     step_ok  = false;

    do
    {
        if (line_count > 20)
        {
            line_count = 0;
            con_.print("\r\n");
            con_.print("walking a driven 1 over 66 plain fingers and 4 probes, reading pads back;\r\n");
            con_.print("run WITHOUT a module inserted - loops until any key\r\n");
            con_.print("disconnect probe leads from external circuits before this test\r\n");
            con_.print("GREEN LED: on = all power good; RED LED: on = pattern reads back ok\r\n");
            print_edge_header("walking one output                       Ground Pin; Power pin\r\n");
        }

        /* drive the pattern: all L except the current finger; the LED states
           from the previous step's verdict ride along in the same write */
        PinMap::default_outputs(reg_out);
        reg_out[PinMap::bit(channel).offset] |= PinMap::bit(channel).mask;
        if (power_ok) PinMap::stage_channel(PinMap::CH_LED_GREEN, true, reg_out);
        if (step_ok)  PinMap::stage_channel(PinMap::CH_LED_RED,   true, reg_out);
        regs_.write(Mcp23s17Bank::REG_GPIO, reg_out);
        regs_.read(Mcp23s17Bank::REG_GPIO, reg_in);

        /* verify the pad levels against the driven pattern */
        Regs80 mismatch;
        step_ok = true;
        for (unsigned i = 0; i < 5; i++)
        {
            mismatch[i] = (reg_in[i] ^ reg_out[i]) & check_mask[i];
            if (mismatch[i]) step_ok = false;
        }
        power_ok = PinMap::verify_power(reg_in);

        print_edge_changes(reg_in, reg_in_old, fixed_function, lo_count, hi_count);
        reg_in_old = reg_in;
        line_count++;

        if (!step_ok)       /* flag and keep walking: one sweep maps every fault */
        {
            mismatch_total++;
            for (unsigned i = 0; i < EDGE_TEST_CHANNELS; i++)
            {
                if (i == PinMap::FINGERS) con_.print("  ");
                else if (i > 0 && (i % 18) == 0) con_.print(" ");
                con_.print((mismatch[PinMap::bit(i).offset] & PinMap::bit(i).mask) ? "E" : " ");
            }
            con_.print(" <- pattern mismatch\r\n");
            line_count++;
        }

        channel = next_test_channel(channel);
        usleep(100 * 1000);     /* ~10 steps/s: readable output, responsive kbhit */
    } while (!con_.kbhit());
    if (con_.kbhit()) con_.get_key();

    /* restore on every exit: default directions (fingers and probes inputs),
       outputs parked L */
    PinMap::default_directions(reg_dir);
    regs_.write(Mcp23s17Bank::REG_IODIR, reg_dir);
    PinMap::default_outputs(reg_out);
    regs_.write(Mcp23s17Bank::REG_GPIO, reg_out);
    con_.printf("%u steps with pattern mismatch\r\n", mismatch_total);
}

void DiagsMenu::power_verify()
{
    con_.print("calling 'tester_init_and_uut_power_verify'\r\n");
    unsigned uTemp = hw_.init_and_verify_power();
    con_.printf("tester_init_and_uut_power_verify() returns %u\r\n", uTemp);
    if (uTemp == 0) con_.print("UUT power is okay\r\n");
    if (uTemp != 0) con_.print("Error occurred or power is not on\r\n");
}

void DiagsMenu::register_tests()
{
    Regs80        reg_out;
    Regs80        reg_in;
    uint8_t       reg;
    unsigned      i;
    int           key;
    int           index;
    unsigned      uTemp;
    unsigned char byte0;
    unsigned char byte1;

    do
    {
        con_.print("\r\n");
        con_.print(" 1 reg_init()\r\n");
        con_.print(" 2 reg_init_and_verify (reset chips)\r\n");
        con_.print(" 3 inputs (with pullups)\r\n");
        con_.print(" 4 outputs toggle\r\n");
        con_.print(" 5 read all registers\r\n");
        con_.print(" 6 read GPIO registers (no changes)\r\n");
        con_.print(" 9 quit register tests\r\n");

        key = con_.get_key_upper();
        switch (key)
        {
        case '1':   /* reg_init()  */
            con_.print("calling 'reg_init'\r\n");
            regs_.reset();
            break;

        case '2':   /* reg_init_and_verify      */
            con_.print("calling 'reg_init_and_verify()'\r\n");
            uTemp = regs_.reset_and_verify();   /* leaves all pins inputs; output latches = 0   */
            con_.printf("reg_init_and_verify() returns %u\r\n", uTemp);
            if (uTemp == 0) con_.print("initialize was verified\r\n");
            if (uTemp != 0) con_.print("ERROR, initialize did not verify\r\n");
            break;

        case '3':   /* inputs (with pullups)    */
            con_.print("  A print chip A in binary\r\n");
            con_.print("  B print chip B in binary\r\n");
            con_.print("  C print chip C in binary\r\n");
            con_.print("  D print chip D in binary\r\n");
            con_.print("  E print chip E in binary\r\n");
            con_.print("  F no print (scope)\r\n");
            key = con_.get_key_upper();

            con_.print("setting to inputs\r\n");
            PinMap::default_directions(reg_out);    /* all inputs + fixed outputs   */
            regs_.write(Mcp23s17Bank::REG_IODIR, reg_out);

            con_.print("setting pullups\r\n");
            for (i = 0; i < 5; i++) reg_out[i] = 0xFFFF;    /* direction in     */
            regs_.write(Mcp23s17Bank::REG_GPPU, reg_out);

            reg = 0x12;
            do
            {
                if (key != 'F')
                {
                    con_.print(Mcp23s17Bank::reg_name(reg));
                    con_.printf(" %02X/%02X", reg + 1, reg);
                }
                regs_.read(reg, reg_in);
                if (key != 'F')
                {
                    for (i = 0; i < 5; i++)
                    {
                        byte0 = static_cast<unsigned char>(reg_in[i] >> 0);
                        byte1 = static_cast<unsigned char>(reg_in[i] >> 8);
                        con_.printf("  %04Xh", reg_in[i]);
                        if (static_cast<int>(i) == (key - 'A'))
                        {
                            con_.print(" "); con_.print_bin8(byte1);
                            con_.print(" "); con_.print_bin8(byte0);
                        }
                    }
                    con_.print("\r\n");
                }
                if (con_.kbhit()) key = con_.get_key_upper();
            } while ((key >= 'A') && (key <= 'F'));
            key = '3';      /* make sure it's not 'quit'    */
            break;

        case '4':   /* output toggle    */
            con_.print("toggling outputs\r\n");

            for (i = 0; i < 5; i++) reg_out[i] = 0;     /* direction out    */
            regs_.write(Mcp23s17Bank::REG_IODIR, reg_out);

            do
            {
                con_.print(" S or space  single step\r\n");
                con_.print(" G           go (run)\r\n");
                con_.print(" Q           quit\r\n");
                key = con_.get_key_upper();

                index = 0;
                do
                {
                    for (i = 0; i < 5; i++) reg_out[i] = ~reg_out[i];
                    regs_.write(Mcp23s17Bank::REG_OLAT, reg_out);   /* set output latches   */
                    index++;
                    if (index > 20)
                    {
                        index = 0;
                        if (con_.kbhit()) break;
                    }
                } while (key == 'G');
            } while (key != 'Q');
            if (con_.kbhit()) key = con_.get_key();
            key = '4';      /* make sure it's not 'quit'    */
            break;

        case '5':   /* read all registers   */
            con_.print("\r\n");
            con_.print("\r\n");
            con_.print("  A print chip A in binary\r\n");
            con_.print("  B print chip B in binary\r\n");
            con_.print("  C print chip C in binary\r\n");
            con_.print("  D print chip D in binary\r\n");
            con_.print("  E print chip E in binary\r\n");
            con_.print("  F no print (scope)\r\n");
            key = con_.get_key_upper();
            do
            {
                if (key != 'F') con_.print("\r\n");
                for (reg = 0; reg < 0x16; reg += 2)
                {
                    if (key != 'F')
                    {
                        con_.print(Mcp23s17Bank::reg_name(reg));
                        con_.printf(" %02X/%02X", reg, reg + 1);
                    }
                    regs_.read(reg, reg_in);
                    if (key != 'F')
                    {
                        for (i = 0; i < 5; i++)
                        {
                            byte0 = static_cast<unsigned char>(reg_in[i] >> 0);
                            byte1 = static_cast<unsigned char>(reg_in[i] >> 8);
                            con_.printf("  %02Xh %02Xh", byte0, byte1);
                            if (static_cast<int>(i) == (key - 'A'))
                            {
                                con_.print(" "); con_.print_bin8(byte0);
                                con_.print(" "); con_.print_bin8(byte1);
                            }
                        }
                        con_.print("\r\n");
                    }
                }
                for (unsigned long delay = 0UL; delay < 100000UL; delay++) spi_.output();
                if (con_.kbhit()) key = con_.get_key_upper();
            } while ((key >= 'A') && (key <= 'F'));
            key = '5';      /* make sure it's not 'quit'    */
            break;

        case '6':   /* read GPIO registers (no changes) */
            con_.print("\r\n");
            con_.print("\r\n");
            con_.print("  A print chip A in binary\r\n");
            con_.print("  B print chip B in binary\r\n");
            con_.print("  C print chip C in binary\r\n");
            con_.print("  D print chip D in binary\r\n");
            con_.print("  E print chip E in binary\r\n");
            con_.print("  F no print (scope)\r\n");
            key = con_.get_key_upper();
            reg = 0x12;
            do
            {
                if (key != 'F')
                {
                    con_.print(Mcp23s17Bank::reg_name(reg));
                    con_.printf(" %02X/%02X", reg + 1, reg);
                }
                regs_.read(reg, reg_in);
                if (key != 'F')
                {
                    for (i = 0; i < 5; i++)
                    {
                        byte0 = static_cast<unsigned char>(reg_in[i] >> 0);
                        byte1 = static_cast<unsigned char>(reg_in[i] >> 8);
                        con_.printf("  %04Xh", reg_in[i]);
                        if (static_cast<int>(i) == (key - 'A'))
                        {
                            con_.print(" "); con_.print_bin8(byte1);
                            con_.print(" "); con_.print_bin8(byte0);
                        }
                    }
                    con_.print("\r\n");
                }
                if (con_.kbhit()) key = con_.get_key_upper();
            } while ((key >= 'A') && (key <= 'F'));
            key = '6';      /* make sure it's not 'quit'    */
            break;

        case '9':   /* quit register tests  */
            break;
        }
    } while (key != '9');
}

void DiagsMenu::spi_functions()
{
    uint8_t  spi_out[5];
    uint8_t  spi_in[5];
    unsigned i;
    int      index;
    int      key;

    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("  1 spi_init()\r\n");
    con_.print("  2 spi_open()\r\n");
    con_.print("  3 spi_close()\r\n");
    con_.print("  4 spi_open(),spi_close (scope)\r\n");
    con_.print("  5 spi_txrx()\r\n");
    con_.print("  6 spi_txrx(), no print (scope)\r\n");
    key = con_.get_key();
    switch (key)
    {
    case '1':
        con_.print("calling spi_init()");
        spi_.init();
        con_.print("\r\n");
        break;
    case '2':
        con_.print("calling spi_open()");
        spi_.open();
        con_.print("\r\n");
        break;
    case '3':
        con_.print("calling spi_close()");
        spi_.close();
        con_.print("\r\n");
        break;
    case '4':
        con_.print("\r\ntesting spi_open, spi_close\r\n");
        index = 0;
        for (;;)        /* break on kbhit() */
        {
            spi_.open();
            spi_.close();
            index++;
            if (index > 9)
            {
                index = 0;
                if (con_.kbhit()) break;
            }
        }
        if (con_.kbhit()) con_.get_key();
        break;
    case '5':
    case '6':
        con_.print("\r\ntesting spi_txrx\r\n");
        index = 0;
        for (;;)        /* break on kbhit() */
        {
            for (i = 0; i < 5; i++) spi_out[i] = 0;
            for (i = 0; i < 5; i++) spi_in[i]  = 0;
            spi_out[index / 8] = static_cast<uint8_t>(1 << (7 - (index % 8)));
            spi_.txrx(spi_out, spi_in);
            if (key == '5')     /* print? */
            {
                for (i = 0; i < 5; i++)
                {
                    if (static_cast<unsigned>(index / 8) == i)
                    {
                        con_.printf(" %c", (index / 8) + 'A');
                        con_.printf("%u ", 7 - (index % 8));    /* Q8 fix 2026-11-08: tester.c had % 7, wrong bit index for every 8th pattern */
                    }
                    else
                    {
                        con_.print("    ");
                    }
                    con_.print_bin8(spi_in[i]);
                }
                con_.print("b\r\n");
            }
            index++;
            if (index > 39)
            {
                index = 0;
                if (key == '6')
                {
                    if (con_.kbhit()) break;
                }
            }
            if (key == '5')     /* print?   */
            {
                for (i = 0; i < 10000; i++) spi_.output();
                if (con_.kbhit()) break;
            }
        }
        if (con_.kbhit()) con_.get_key();
        break;
    default:
        break;
    }
}

void DiagsMenu::lpt_functions()
{
    int           key;
    int           command;
    unsigned char status;
    unsigned char last_status;

    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("  D change DATA    output\r\n");
    con_.print("  C change CONTROL output\r\n");
    con_.print("  S read   STATUS  inputs\r\n");
    con_.print("  R SPI init\r\n");
    key = con_.get_key();
    switch (key)
    {
    case 'D':
    case 'd':
    case 'C':
    case 'c':
    case 'S':
    case 's':
        con_.print("COMMAND  -----DATA-----  ----CONTROL---  ----STATUS----  ---CHANGED----\r\n");
        command = toupper(key);
        lpt_.init();
        status      = lpt_.status_last_read();
        last_status = status;
        for (;;)
        {
            con_.printf("\r\n   %c     ", command);
            con_.printf("0x%02X ",     lpt_.last_data_out());
            con_.print_bin8(lpt_.last_data_out());
            con_.printf("b  0x%02X ",  lpt_.last_control_out());
            con_.print_bin8(lpt_.last_control_out());
            con_.printf("b  0x%02X ",  status);
            con_.print_bin8(status);
            con_.printf("b  0x%02X ",  status ^ last_status);
            con_.print_bin8(static_cast<unsigned char>(status ^ last_status));
            con_.print("b");
            last_status = status;

            do
            {
                lpt_.input_status();
                status = lpt_.status_last_read();
            } while ((status == last_status) && (!con_.kbhit()));

            if (con_.kbhit())
            {
                key = con_.get_key();
                if ((key >= '0') && (key <= '7'))
                {
                    if (command == 'D') lpt_.toggle_data_bit(key - '0');
                    if (command == 'C') lpt_.toggle_control_bit(key - '0');
                }
                else if ((key == 'D') || (key == 'd') || (key == 'C') || (key == 'c'))
                {
                    command = toupper(key);
                }
                else
                {
                    break;      /* unknown key exits    */
                }
            }
            lpt_.output_control();
            lpt_.output_data();
        }
        break;
    case 'R':
    case 'r':
        spi_.init();
        break;
    default:
        break;
    }
}

void DiagsMenu::run()
{
    Regs80 fixed_function;
    int    key;

    PinMap::default_fixed_function(fixed_function);
    /* Probes are test points only here; module tests keep the global defaults. */
    for (unsigned ch = PinMap::CH_PROBE_1; ch < EDGE_TEST_CHANNELS; ch++)
        PinMap::stage_channel(ch, false, fixed_function);
    do
    {
        con_.print("\r\n");
        con_.print("diags menu\r\n");
        con_.print(" 1 edge finger input  test\r\n");
        con_.print(" 2 edge finger output test\r\n");
        con_.print(" 3 tester_init_and_uut_power_verify\r\n");
        con_.print(" 6 register tests\r\n");
        con_.print(" 7 SPI functions\r\n");
        con_.print(" 8 LPT functions\r\n");
        con_.print(" 9 exit diags\r\n");

        key = con_.get_key();
        switch (key)
        {
        case '1':   edge_finger_input_test(fixed_function);  break;
        case '2':   edge_finger_output_test(fixed_function); break;
        case '3':   power_verify();              break;
        case '6':   register_tests();            break;
        case '7':   spi_functions();             break;
        case '8':   lpt_functions();             break;
        case '9':   break;
        }
    } while (key != '9');
}

/* =============================================================== MainMenu */

MainMenu::MainMenu(TesterHw &hw, ModuleTest &test, TstReader &reader, const Options &options, Console &con)
    : hw_(hw), test_(test), reader_(reader), options_(options), con_(con),
      runner_(hw, test, con)
{
}

bool MainMenu::load_module_test(const std::string &name)
{
    std::string upper = name;
    dos_strupr(upper);                                  /* VRS */
    std::string path = options_.test_dir + "/" + upper;

    con_.printf("trying to open test file: %s\r\n", path.c_str());
    FILE *file_test = fopen(path.c_str(), "rt");
    if (file_test == nullptr)
    {
        con_.print("could not open test file.\r\n");
        con_.print("valid test files are:\r\n");
        std::string cmd = "cd " + options_.test_dir + "; dir -C *.*";
        if (system(cmd.c_str()) != 0) { /* listing is best effort */ }
        con_.printf("reverting back to test file: %s\r\n", test_.filename.c_str());
        return false;
    }

    test_.filename = path;
    con_.printf("reading test file: %s\r\n", test_.filename.c_str());
    int bad = reader_.read(file_test, test_);
    fclose(file_test);          // tester.c never closed it (quirks.md)
    if (bad)
    {
        con_.print("bad test file\r\n");
        return false;
    }
    return true;
}

void MainMenu::prompt_and_load()
{
    std::string name;
    for (;;)            /* will break on success    */
    {
        con_.print("Enter test file name? ");
        con_.get_line(name);

        /* "tests\" + name + NUL must fit the 120 byte buffer */
        if (!name.empty() && (6 + name.size() + 2) < Console::MAX_STRING) break;   /* break on success */

        if (!name.empty()) con_.print("test file name is too long. Try again.\r\n");
    }
    load_module_test(name);
}

void MainMenu::set_test_delay()
{
    std::string buffer;
    unsigned    uTemp = 0;

    con_.print("Enter test delay (0 to 100)? ");
    con_.get_line(buffer);

    int i = sscanf(buffer.c_str(), "%u", &uTemp);
    if (i != 1)
    {
        con_.printf("could not 'sscanf(...\"%%u\"..)\r\n");
    }
    else if (uTemp > 100)
    {
        con_.print("test_delay must be 0 to 100)\r\n");
    }
    else
    {
        con_.printf("setting test delay to: %u\r\n", uTemp);
        run_delay_ = uTemp;
    }
}

void MainMenu::set_test_trigger()
{
    std::string buffer;
    unsigned    uTemp = 0;

    if (test_.step_count() == 0)
    {
        con_.print("there are no test steps\r\n");
        return;
    }
    con_.printf("Enter test trigger (1 to %u)? ", test_.step_count());
    con_.get_line(buffer);

    int i = sscanf(buffer.c_str(), "%u", &uTemp);
    if (i != 1)
    {
        con_.printf("could not 'sscanf(...\"%%u\"..)\r\n");
    }
    else if ((uTemp < 1) || (uTemp > test_.step_count()))
    {
        con_.printf("test_trigger must be 1 to %u)\r\n", test_.step_count());
    }
    else
    {
        con_.printf("setting test trigger to: %u\r\n", uTemp);  /* Q2 fix 2026-11-08: tester.c said "delay" */
        trigger_step_ = uTemp;
    }
}

void MainMenu::start_run(int key)
{
    if (!test_.is_loaded())
    {
        con_.print("there is no test file\r\n");
    }
    else if (test_.pin_count() == 0)
    {
        con_.print("there are no test columns\r\n");
    }
    else if (test_.step_count() == 0)
    {
        con_.print("there are no test steps\r\n");
    }
    else if (hw_.init_and_verify_power())
    {
        /* error already printed    */
    }
    else
    {
        if (key == '4')
        {
            RunMenu run_menu(runner_, con_);
            run_menu.run_interactive(run_delay_, trigger_step_);
        }
        else if (key == '5')
        {
            /* check for outputs (Q5 fix 2026-11-08: the loading test treats
               every non-'I' column as an output, so accept 'P' as well -
               tester.c required an 'O' and refused 'P'-only files) */
            unsigned uTemp;
            for (uTemp = 0; uTemp < test_.pin_count(); uTemp++)
            {
                if (test_.pins[uTemp].direction != 'I') break;
            }
            if (uTemp >= test_.pin_count())
            {
                con_.print("there are no outputs\r\n");
            }
            else
            {
                runner_.output_load_test();
            }
        }
    }
}

void MainMenu::run()
{
    bool exit_flag = false;

    for (;;)            /* will loop until 'exit'    */
    {
        con_.print("\r\n");
        con_.print("\r\n");
        con_.print("Main menu   ");  con_.print_timestamp();  con_.print("\r\n");
        con_.printf("   test file is: %s\r\n", test_.filename.c_str());
        con_.printf("   delay is:   %u\r\n", run_delay_);
        con_.printf("   trigger is: %u\r\n", trigger_step_);
        con_.print(" 1 read test file\r\n");
        con_.print(" 2 set test delay\r\n");
        con_.print(" 3 set test trigger\r\n");
        con_.print(" 4 run test\r\n");
        con_.print(" 5 output loading test\r\n");
        con_.print(" 8 diags\r\n");
        con_.print(" 9 exit\r\n");

        int key = con_.get_key();
        switch (key)
        {
        case '1':   prompt_and_load();   break;
        case '2':   set_test_delay();   break;
        case '3':   set_test_trigger(); break;
        case '4':   /* run test             */
        case '5':   /* output loading test  */
            start_run(key);
            break;
        case '8':   /* diags    */
        {
            DiagsMenu diags(hw_, con_);
            diags.run();
            break;
        }
        case '9':
        case 'Q':
        case 'q':
        case Console::KEY_ESCAPE:
            exit_flag = true;
            break;

        default:
            con_.printf("\r\nkey is 0x%04X\r\n", key);
            break;
        }
        if (exit_flag) break;       /* break on exit    */
    }
    con_.print("exiting\r\n");
}
