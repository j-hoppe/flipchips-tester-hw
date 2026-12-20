// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// Menus: the interactive layer of tester.c (main(), the two prompts inside
// run_a_test(), do_diags()).  Key -> action dispatch only; the work is done
// by TestRunner / TesterHw / Mcp23s17Bank / SpiBus5 / LptPort.
#pragma once

#include "test_runner.h"

#include <string>

class Console;
class LptPort;
class Mcp23s17Bank;
class SpiBus5;
class TesterHw;
class ModuleTest;
class TstReader;
struct Options;

/* ----------------------------------------------------------- RunMenu */

class RunMenu
{
public:
    RunMenu(TestRunner &runner, Console &con);

    // run_a_test(): interactive, returns when the operator quits.
    void run_interactive(unsigned &delay, unsigned trigger);   // by reference since the Q27 fix: +/- changes persist

    // Non-interactive: one run over all steps with printing on.
    // Returns the number of failed steps.
    int run_once(unsigned trigger);

private:
    void print_start_menu(bool comment_flag);
    void print_step_menu(bool comment_flag);
    void apply_mode(RunMode mode, bool &print_flag, bool &stop_on_fail_flag, int &toggle_value);
    void adjust_delay(int key, unsigned &delay, bool announce);

    TestRunner &runner_;
    Console    &con_;
};

/* --------------------------------------------------------- DiagsMenu */

class DiagsMenu
{
public:
    DiagsMenu(TesterHw &hw, Console &con);

    void run();     // do_diags()

private:
    void print_edge_header(const char *title_line);
    void print_edge_changes(const Regs80 &reg_in, const Regs80 &reg_in_old, const Regs80 &fixed_function,
                            unsigned char &lo_count, unsigned char &hi_count);
    void edge_finger_input_test(const Regs80 &fixed_function);
    void edge_finger_output_test(const Regs80 &fixed_function);
    void power_verify();
    void register_tests();
    void spi_functions();
    void lpt_functions();

    TesterHw     &hw_;
    Mcp23s17Bank &regs_;
    SpiBus5      &spi_;
    LptPort      &lpt_;
    Console      &con_;
};

/* ---------------------------------------------------------- MainMenu */

class MainMenu
{
public:
    MainMenu(TesterHw &hw, ModuleTest &test, TstReader &reader, const Options &options, Console &con);

    void run();     // the main() loop; returns on exit

    // Menu item 1 without the prompt: open <test_dir>/<NAME> and parse it.
    // Returns true if the file was read without error.
    bool load_module_test(const std::string &name);

    unsigned delay() const   { return run_delay_; }
    unsigned trigger() const { return trigger_step_; }
    void set_delay(unsigned d) { run_delay_ = d; }

private:
    void prompt_and_load();         // menu '1': ask for the file name, then load_module_test()
    void set_test_delay();          // menu '2'
    void set_test_trigger();        // menu '3': trigger step (lights LED RED2 on that step)
    void start_run(int key);        // menu '4' run / '5' output loading test

    TesterHw      &hw_;
    ModuleTest    &test_;
    TstReader     &reader_;
    const Options &options_;
    Console       &con_;
    TestRunner     runner_;
    unsigned       run_delay_    = 0;
    unsigned       trigger_step_ = 1;
};
